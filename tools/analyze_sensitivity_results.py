#!/usr/bin/env python3
"""Summarise the one-factor CPU erosion sensitivity experiment."""

from __future__ import annotations

import argparse
import csv
import math
import statistics
from dataclasses import dataclass
from html import escape
from pathlib import Path


DEFAULTS = {
    "capacity_factor": 6.0,
    "erosion_rate": 0.55,
    "deposition_rate": 0.08,
    "evaporation_rate": 0.01,
    "erosion_radius": 0.75,
}

# Parameters are stored as float32 by the simulator and emitted with enough
# digits to round-trip that representation. Compare them to the documented
# decimal defaults at a tolerance comfortably below any experimental change,
# rather than treating normal float32 representation error as a second factor.
PARAMETER_ABS_TOLERANCE = 1.0e-6

REQUIRED = {
    "build_type", "width", "height", "terrain_seed", "simulation_seed",
    "update_steps", "max_droplets", "spawn_rate", *DEFAULTS.keys(),
    "elapsed_ms", "total_eroded", "total_deposited", "total_outflow",
    "mass_error", "initial_mass", "minimum_height", "maximum_height",
    "mean_height", "height_stddev", "terrain_hash_fnv1a64",
}


@dataclass
class Case:
    label: str
    changed_parameter: str
    changed_value: float
    rows: list[dict[str, float]]
    terrain_hash: str

    def median(self, field: str) -> float:
        return statistics.median(row[field] for row in self.rows)

    def maximum_absolute(self, field: str) -> float:
        return max(abs(row[field]) for row in self.rows)


def parse_arguments() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description="Analyse sensitivity_*.csv CPU results")
    parser.add_argument("input_directory", type=Path)
    parser.add_argument("--output-dir", type=Path, required=True)
    return parser.parse_args()


def finite(row: dict[str, str], field: str, path: Path, line: int) -> float:
    try:
        value = float(row[field])
    except (KeyError, TypeError, ValueError) as error:
        raise ValueError(f"{path}:{line}: invalid {field}") from error
    if not math.isfinite(value):
        raise ValueError(f"{path}:{line}: non-finite {field}")
    return value


def identify(parameters: dict[str, float]) -> tuple[str, str, float]:
    changes = [name for name, default in DEFAULTS.items()
               if not math.isclose(
                   parameters[name],
                   default,
                   rel_tol=0.0,
                   abs_tol=PARAMETER_ABS_TOLERANCE,
               )]
    if not changes:
        return "baseline", "baseline", 1.0
    if len(changes) != 1:
        raise ValueError(f"Expected one changed parameter, found: {', '.join(changes)}")
    name = changes[0]
    value = parameters[name]
    compact_name = {
        "capacity_factor": "capacity",
        "erosion_rate": "erosion",
        "deposition_rate": "deposition",
        "evaporation_rate": "evaporation",
        "erosion_radius": "radius",
    }[name]
    return f"{compact_name}={value:g}", name, value


def read_cases(directory: Path) -> list[Case]:
    paths = sorted(directory.glob("sensitivity_*.csv"))
    if not paths:
        raise ValueError(f"No sensitivity_*.csv files in {directory}")
    cases: list[Case] = []
    for path in paths:
        rows: list[dict[str, float]] = []
        parameter_sets: set[tuple[float, ...]] = set()
        hashes: set[str] = set()
        with path.open("r", newline="", encoding="utf-8-sig") as handle:
            reader = csv.DictReader(handle)
            missing = REQUIRED.difference(reader.fieldnames or ())
            if missing:
                raise ValueError(f"{path}: missing {', '.join(sorted(missing))}")
            for line, row in enumerate(reader, 2):
                if row["build_type"] != "Release":
                    raise ValueError(f"{path}:{line}: sensitivity result is not Release")
                parameters = {name: finite(row, name, path, line) for name in DEFAULTS}
                parameter_sets.add(tuple(parameters[name] for name in DEFAULTS))
                terrain_hash = row["terrain_hash_fnv1a64"].strip().lower()
                if len(terrain_hash) != 16 or any(c not in "0123456789abcdef" for c in terrain_hash):
                    raise ValueError(f"{path}:{line}: invalid terrain hash")
                hashes.add(terrain_hash)
                fields = (
                    "elapsed_ms", "total_eroded", "total_deposited", "total_outflow",
                    "mass_error", "initial_mass", "minimum_height", "maximum_height",
                    "mean_height", "height_stddev",
                )
                rows.append({field: finite(row, field, path, line) for field in fields})
        if len(parameter_sets) != 1 or len(hashes) != 1:
            raise ValueError(f"{path}: repetitions are not configuration/output deterministic")
        parameters = dict(zip(DEFAULTS, next(iter(parameter_sets))))
        label, changed, value = identify(parameters)
        cases.append(Case(label, changed, value, rows, next(iter(hashes))))
    baseline = [case for case in cases if case.changed_parameter == "baseline"]
    if len(baseline) != 1:
        raise ValueError("Sensitivity matrix must contain exactly one baseline")
    order = {"baseline": 0, "capacity_factor": 1, "erosion_rate": 2,
             "deposition_rate": 3, "evaporation_rate": 4, "erosion_radius": 5}
    return sorted(cases, key=lambda case: (order[case.changed_parameter], case.changed_value))


def write_markdown(path: Path, cases: list[Case]) -> None:
    baseline = next(case for case in cases if case.changed_parameter == "baseline")
    lines = [
        "# One-factor CPU erosion sensitivity",
        "",
        "> Generated from deterministic Release `sensitivity_*.csv` rows. Each "
        "non-baseline case changes exactly one parameter while terrain, seeds, "
        "workload, timestep, and all other erosion parameters remain fixed.",
        "",
        "| Case | n | Eroded | Deposited | Outflow | Height SD | Elapsed median (ms) | Max relative mass error | Terrain hash |",
        "|---|---:|---:|---:|---:|---:|---:|---:|---|",
    ]
    for case in cases:
        relative_mass_error = max(
            abs(row["mass_error"]) / abs(row["initial_mass"])
            for row in case.rows if row["initial_mass"] != 0.0
        )
        lines.append(
            f"| {case.label} | {len(case.rows)} | {case.median('total_eroded'):.6g} | "
            f"{case.median('total_deposited'):.6g} | {case.median('total_outflow'):.6g} | "
            f"{case.median('height_stddev'):.6g} | {case.median('elapsed_ms'):.4f} | "
            f"{relative_mass_error:.3e} | `{case.terrain_hash}` |"
        )
    lines.extend([
        "",
        "## Relative-to-baseline effects",
        "",
        "| Case | Eroded / baseline | Deposited / baseline | Outflow / baseline | Height SD / baseline |",
        "|---|---:|---:|---:|---:|",
    ])
    for case in cases:
        ratios = []
        for field in ("total_eroded", "total_deposited", "total_outflow", "height_stddev"):
            denominator = baseline.median(field)
            ratios.append(case.median(field) / denominator if denominator != 0 else math.nan)
        lines.append(f"| {case.label} | " + " | ".join(f"{ratio:.3f}x" for ratio in ratios) + " |")
    lines.extend([
        "",
        "The experiment establishes parameter sensitivity for this procedural input "
        "and workload; it does not calibrate parameters to real soil or rainfall. "
        "Direction and effect size should be interpreted from the table rather than "
        "assumed from a parameter's name. Identical hashes across repetitions show "
        "within-executable repeatability for each case.",
    ])
    path.write_text("\n".join(lines) + "\n", encoding="utf-8")


def write_svg(path: Path, cases: list[Case]) -> None:
    baseline = next(case for case in cases if case.changed_parameter == "baseline")
    metrics = ("total_eroded", "total_deposited", "total_outflow")
    colors = ("#286ca8", "#e38124", "#6a9f3c")
    width, height = 1320, 680
    left, top, right, bottom = 80, 70, 30, 160
    plot_width, plot_height = width - left - right, height - top - bottom
    ratios = {
        (index, metric): case.median(metric) / baseline.median(metric)
        for index, case in enumerate(cases) for metric in metrics
    }
    maximum = max(ratios.values())
    upper = math.ceil(maximum * 1.1 * 2) / 2
    lines = [
        '<?xml version="1.0" encoding="UTF-8"?>',
        f'<svg xmlns="http://www.w3.org/2000/svg" width="{width}" height="{height}" viewBox="0 0 {width} {height}" role="img" aria-labelledby="title desc">',
        '<title id="title">One-factor erosion sensitivity relative to baseline</title>',
        '<desc id="desc">Eroded, deposited, and outflow totals divided by the balanced baseline.</desc>',
        '<rect width="100%" height="100%" fill="white"/>',
        '<style>text{font-family:Segoe UI,Arial,sans-serif;fill:#17212b}.title{font-size:20px;font-weight:600}.label{font-size:12px}.small{font-size:10px}.axis{stroke:#56616d;stroke-width:1}.grid{stroke:#d9dee3;stroke-width:1}</style>',
        '<text class="title" x="660" y="34" text-anchor="middle">One-factor erosion sensitivity relative to baseline</text>',
        f'<line class="axis" x1="{left}" y1="{top}" x2="{left}" y2="{top + plot_height}"/>',
        f'<line class="axis" x1="{left}" y1="{top + plot_height}" x2="{left + plot_width}" y2="{top + plot_height}"/>',
    ]
    for tick in range(6):
        fraction = tick / 5
        value = upper * fraction
        y = top + plot_height * (1 - fraction)
        lines.extend([
            f'<line class="grid" x1="{left}" y1="{y:.2f}" x2="{left + plot_width}" y2="{y:.2f}"/>',
            f'<text class="label" x="{left - 9}" y="{y + 4:.2f}" text-anchor="end">{value:.2f}x</text>',
        ])
    group_width = plot_width / len(cases)
    bar_width = min(26.0, group_width * 0.23)
    for index, case in enumerate(cases):
        centre = left + group_width * (index + 0.5)
        for metric_index, (metric, color) in enumerate(zip(metrics, colors)):
            ratio = ratios[index, metric]
            bar_height = plot_height * ratio / upper
            x = centre + (metric_index - 1.5) * bar_width
            y = top + plot_height - bar_height
            lines.append(f'<rect x="{x:.2f}" y="{y:.2f}" width="{bar_width:.2f}" height="{bar_height:.2f}" fill="{color}"/>')
        label = escape(case.label)
        lines.append(f'<text class="small" transform="translate({centre:.2f},{top + plot_height + 18}) rotate(35)" text-anchor="start">{label}</text>')
    parity_y = top + plot_height * (1 - 1.0 / upper)
    lines.append(f'<line x1="{left}" y1="{parity_y:.2f}" x2="{left + plot_width}" y2="{parity_y:.2f}" stroke="#7b2e2e" stroke-width="1.5" stroke-dasharray="6 4"/>')
    legend_x = 400
    for index, (label, color) in enumerate(zip(("Eroded", "Deposited", "Outflow"), colors)):
        x = legend_x + index * 180
        lines.extend([
            f'<rect x="{x}" y="638" width="18" height="12" fill="{color}"/>',
            f'<text class="label" x="{x + 25}" y="649">{label}</text>',
        ])
    lines.extend([
        '<text class="label" transform="translate(22,295) rotate(-90)" text-anchor="middle">Metric / balanced baseline</text>',
        '</svg>',
    ])
    path.write_text("\n".join(lines), encoding="utf-8")


def main() -> int:
    args = parse_arguments()
    cases = read_cases(args.input_directory)
    args.output_dir.mkdir(parents=True, exist_ok=True)
    write_markdown(args.output_dir / "SENSITIVITY_SUMMARY.md", cases)
    write_svg(args.output_dir / "sensitivity_outcomes.svg", cases)
    print(f"Analysed {sum(len(case.rows) for case in cases)} rows across {len(cases)} cases")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
