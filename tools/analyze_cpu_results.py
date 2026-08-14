#!/usr/bin/env python3
"""Summarise interactive CPU benchmark CSVs and create a dependency-free SVG."""

from __future__ import annotations

import argparse
import csv
import math
import statistics
from dataclasses import dataclass
from html import escape
from pathlib import Path
from typing import Sequence


REQUIRED = {
    "backend", "build_type", "compiler", "cpu_description", "hardware_threads",
    "width", "height", "max_droplets", "spawn_rate", "update_steps", "repetition",
    "elapsed_ms", "droplet_steps", "droplet_steps_per_second", "initial_mass",
    "mass_error", "total_eroded", "total_deposited", "total_outflow",
    "terrain_hash_fnv1a64",
}


@dataclass(frozen=True)
class Key:
    width: int
    height: int
    max_droplets: int
    spawn_rate: float
    update_steps: int
    compiler: str
    cpu: str
    threads: int


@dataclass
class Summary:
    key: Key
    rows: list[dict[str, float]]
    terrain_hash: str

    def values(self, field: str) -> list[float]:
        return [row[field] for row in self.rows]

    def median(self, field: str) -> float:
        return statistics.median(self.values(field))

    def mean(self, field: str) -> float:
        return statistics.fmean(self.values(field))

    def stdev(self, field: str) -> float:
        values = self.values(field)
        return statistics.stdev(values) if len(values) > 1 else 0.0


def arguments() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description="Summarise interactive CPU benchmark CSV files")
    parser.add_argument("inputs", nargs="+", type=Path)
    parser.add_argument("--output-dir", required=True, type=Path)
    return parser.parse_args()


def discover(inputs: Sequence[Path]) -> list[Path]:
    paths: list[Path] = []
    for item in inputs:
        if item.is_dir():
            paths.extend(sorted(item.glob("cpu_*.csv")))
        elif item.is_file():
            paths.append(item)
        else:
            raise FileNotFoundError(item)
    paths = sorted({path.resolve() for path in paths})
    if not paths:
        raise ValueError("No cpu_*.csv files were found")
    return paths


def number(row: dict[str, str], field: str, path: Path, line: int) -> float:
    try:
        value = float(row[field])
    except (KeyError, TypeError, ValueError) as error:
        raise ValueError(f"{path}:{line}: invalid {field}") from error
    if not math.isfinite(value):
        raise ValueError(f"{path}:{line}: non-finite {field}")
    return value


def read(paths: Sequence[Path]) -> list[Summary]:
    groups: dict[Key, list[dict[str, float]]] = {}
    repetitions: dict[Key, set[int]] = {}
    hashes: dict[Key, set[str]] = {}
    numeric = (
        "elapsed_ms", "droplet_steps", "droplet_steps_per_second", "initial_mass",
        "mass_error", "total_eroded", "total_deposited", "total_outflow",
    )
    for path in paths:
        with path.open("r", newline="", encoding="utf-8-sig") as handle:
            reader = csv.DictReader(handle)
            missing = REQUIRED.difference(reader.fieldnames or ())
            if missing:
                raise ValueError(f"{path}: missing {', '.join(sorted(missing))}")
            for line, row in enumerate(reader, 2):
                if row["backend"] != "cpu" or row["build_type"] != "Release":
                    raise ValueError(f"{path}:{line}: final timing input must be Release CPU")
                key = Key(
                    int(row["width"]), int(row["height"]), int(row["max_droplets"]),
                    float(row["spawn_rate"]), int(row["update_steps"]), row["compiler"],
                    row["cpu_description"], int(row["hardware_threads"]),
                )
                repetition = int(row["repetition"])
                if repetition in repetitions.setdefault(key, set()):
                    raise ValueError(f"{path}:{line}: duplicate repetition {repetition}")
                repetitions[key].add(repetition)
                terrain_hash = row["terrain_hash_fnv1a64"].strip().lower()
                if len(terrain_hash) != 16 or any(
                    character not in "0123456789abcdef" for character in terrain_hash
                ):
                    raise ValueError(f"{path}:{line}: invalid terrain_hash_fnv1a64")
                hashes.setdefault(key, set()).add(terrain_hash)
                groups.setdefault(key, []).append(
                    {field: number(row, field, path, line) for field in numeric}
                )
    summaries: list[Summary] = []
    for key, rows in sorted(groups.items(), key=lambda pair: (pair[0].width, pair[0].max_droplets)):
        if len(hashes[key]) != 1:
            raise ValueError(f"Repeated CPU runs produced different terrain hashes for {key}")
        summaries.append(Summary(key, rows, next(iter(hashes[key]))))
    return summaries


def format_value(value: float) -> str:
    if value != 0.0 and (abs(value) < 1e-3 or abs(value) >= 1e5):
        return f"{value:.3e}"
    return f"{value:.3f}"


def write_markdown(path: Path, summaries: Sequence[Summary], sources: Sequence[Path]) -> None:
    first = summaries[0].key
    lines = [
        "# Interactive CPU scaling summary",
        "",
        "> Generated from immutable Release CSV by `tools/analyze_cpu_results.py`. "
        "The configurations increase terrain size, spawn rate, and droplet cap "
        "together; this is workload scaling, not an isolated resolution experiment.",
        "",
        f"- Portable CPU description: {first.cpu}",
        f"- Compiler: {first.compiler}",
        f"- Hardware threads reported: {first.threads}",
        "- Exact CPU model: see `../HARDWARE_SUPPLEMENT.txt`",
        "",
        "| Terrain | Max droplets | Spawn/s | Updates | n | Elapsed median (ms) | Sample SD (ms) | Median droplet steps/s | Max abs mass error | Max relative mass error | Terrain hash |",
        "|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|",
    ]
    for summary in summaries:
        maximum_absolute = max(abs(value) for value in summary.values("mass_error"))
        relative = max(
            abs(row["mass_error"]) / abs(row["initial_mass"])
            for row in summary.rows if row["initial_mass"] != 0.0
        )
        lines.append(
            f"| {summary.key.width}x{summary.key.height} | {summary.key.max_droplets} | "
            f"{format_value(summary.key.spawn_rate)} | {summary.key.update_steps} | "
            f"{len(summary.rows)} | {format_value(summary.median('elapsed_ms'))} | "
            f"{format_value(summary.stdev('elapsed_ms'))} | "
            f"{format_value(summary.median('droplet_steps_per_second'))} | "
            f"{format_value(maximum_absolute)} | {relative:.3e} | `{summary.terrain_hash}` |"
        )
    elapsed_ratio = summaries[-1].median("elapsed_ms") / summaries[0].median("elapsed_ms")
    step_ratio = summaries[-1].median("droplet_steps") / summaries[0].median("droplet_steps")
    lines.extend([
        "",
        "## Interpretation",
        "",
        f"From the smallest to largest combined workload, the median elapsed time "
        f"increased by {elapsed_ratio:.2f}x while executed droplet steps increased "
        f"by {step_ratio:.2f}x. Droplet-step throughput is reported alongside time "
        "because the number of live trajectories changes with the workload. All "
        "runs retained finite outputs and a very small represented solid-mass error.",
        "",
        "The measurements describe the current single-threaded interactive solver. "
        "They do not isolate terrain resolution from droplet count, and they do not "
        "share the deterministic transition used by the CPU/GPU comparison.",
        "",
        "## Raw sources",
        "",
    ])
    lines.extend(f"- `{source.as_posix()}`" for source in sources)
    path.write_text("\n".join(lines) + "\n", encoding="utf-8")


def nice_upper(value: float) -> float:
    exponent = 10 ** math.floor(math.log10(max(value, 1e-12)))
    scaled = value / exponent
    factor = (
        1 if scaled <= 1 else
        2 if scaled <= 2 else
        3 if scaled <= 3 else
        5 if scaled <= 5 else
        10
    )
    return factor * exponent


def write_svg(path: Path, summaries: Sequence[Summary]) -> None:
    width, height = 980, 610
    left, top, right, bottom = 95, 70, 85, 125
    plot_width, plot_height = width - left - right, height - top - bottom
    time_upper = nice_upper(max(s.median("elapsed_ms") + s.stdev("elapsed_ms") for s in summaries) * 1.05)
    throughput_upper = nice_upper(max(s.median("droplet_steps_per_second") for s in summaries) * 1.05)
    lines = [
        '<?xml version="1.0" encoding="UTF-8"?>',
        f'<svg xmlns="http://www.w3.org/2000/svg" width="{width}" height="{height}" viewBox="0 0 {width} {height}" role="img" aria-labelledby="title desc">',
        '<title id="title">Interactive CPU workload scaling</title>',
        '<desc id="desc">Median elapsed time and droplet-step throughput from Release benchmark CSV.</desc>',
        '<rect width="100%" height="100%" fill="white"/>',
        '<style>text{font-family:Segoe UI,Arial,sans-serif;fill:#17212b}.title{font-size:20px;font-weight:600}.label{font-size:12px}.small{font-size:10px}.axis{stroke:#56616d;stroke-width:1}.grid{stroke:#d9dee3;stroke-width:1}.bar{fill:#286ca8}.rate{fill:#e38124;stroke:#e38124;stroke-width:2}</style>',
        '<text id="title-text" class="title" x="490" y="34" text-anchor="middle">Interactive CPU workload scaling</text>',
        f'<line class="axis" x1="{left}" y1="{top}" x2="{left}" y2="{top + plot_height}"/>',
        f'<line class="axis" x1="{left + plot_width}" y1="{top}" x2="{left + plot_width}" y2="{top + plot_height}"/>',
        f'<line class="axis" x1="{left}" y1="{top + plot_height}" x2="{left + plot_width}" y2="{top + plot_height}"/>',
    ]
    for tick in range(6):
        fraction = tick / 5
        y = top + plot_height * (1 - fraction)
        lines.extend([
            f'<line class="grid" x1="{left}" y1="{y:.2f}" x2="{left + plot_width}" y2="{y:.2f}"/>',
            f'<text class="label" x="{left - 10}" y="{y + 4:.2f}" text-anchor="end">{time_upper * fraction:.0f}</text>',
            f'<text class="label" x="{left + plot_width + 10}" y="{y + 4:.2f}">{throughput_upper * fraction / 1e6:.1f}M</text>',
        ])
    group_width = plot_width / len(summaries)
    bar_width = min(90, group_width * 0.4)
    points: list[str] = []
    for index, summary in enumerate(summaries):
        x = left + group_width * (index + 0.5)
        elapsed = summary.median("elapsed_ms")
        bar_height = plot_height * elapsed / time_upper
        y = top + plot_height - bar_height
        sd = summary.stdev("elapsed_ms")
        err_top = top + plot_height * (1 - min(time_upper, elapsed + sd) / time_upper)
        err_bottom = top + plot_height * (1 - max(0, elapsed - sd) / time_upper)
        rate_y = top + plot_height * (1 - summary.median("droplet_steps_per_second") / throughput_upper)
        points.append(f"{x:.2f},{rate_y:.2f}")
        lines.extend([
            f'<rect class="bar" x="{x - bar_width / 2:.2f}" y="{y:.2f}" width="{bar_width:.2f}" height="{bar_height:.2f}"/>',
            f'<line class="axis" x1="{x:.2f}" y1="{err_top:.2f}" x2="{x:.2f}" y2="{err_bottom:.2f}"/>',
            f'<circle class="rate" cx="{x:.2f}" cy="{rate_y:.2f}" r="5"/>',
            f'<text class="small" x="{x:.2f}" y="{top + plot_height + 20}" text-anchor="middle">{summary.key.width}x{summary.key.height}</text>',
            f'<text class="small" x="{x:.2f}" y="{top + plot_height + 34}" text-anchor="middle">cap {summary.key.max_droplets}</text>',
        ])
    lines.insert(10, f'<polyline points="{escape(" ".join(points))}" fill="none" stroke="#e38124" stroke-width="2"/>')
    lines.extend([
        '<rect class="bar" x="315" y="568" width="18" height="12"/><text class="label" x="340" y="579">Median elapsed time (left axis)</text>',
        '<line class="rate" x1="590" y1="574" x2="614" y2="574"/><circle class="rate" cx="602" cy="574" r="4"/><text class="label" x="622" y="579">Median droplet steps/s (right axis)</text>',
        '<text class="label" transform="translate(24,280) rotate(-90)" text-anchor="middle">Elapsed time for 600 updates (ms)</text>',
        f'<text class="label" transform="translate({width - 18},280) rotate(90)" text-anchor="middle">Droplet steps per second</text>',
        '</svg>',
    ])
    path.write_text("\n".join(lines), encoding="utf-8")


def main() -> int:
    args = arguments()
    sources = discover(args.inputs)
    summaries = read(sources)
    args.output_dir.mkdir(parents=True, exist_ok=True)
    write_markdown(args.output_dir / "CPU_SUMMARY.md", summaries, sources)
    write_svg(args.output_dir / "cpu_scaling.svg", summaries)
    print(f"Analysed {sum(len(summary.rows) for summary in summaries)} rows across {len(summaries)} configurations")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
