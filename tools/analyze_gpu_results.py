#!/usr/bin/env python3
"""Summarise deterministic CPU/GPU comparison CSVs and create SVG figures.

The script intentionally uses only the Python standard library so that the raw
evidence can be re-analysed without pandas, NumPy, or a plotting package.
"""

from __future__ import annotations

import argparse
import csv
import math
import re
import statistics
import sys
from dataclasses import asdict, dataclass
from html import escape
from pathlib import Path
from typing import Iterable, Sequence


EXPECTED_COLUMNS = (
    "device",
    "width",
    "height",
    "droplets",
    "steps",
    "seed",
    "repetition",
    "cpu_kernel_ms",
    "cpu_end_to_end_ms",
    "gpu_kernel_ms",
    "gpu_end_to_end_ms",
    "kernel_speedup",
    "end_to_end_speedup",
    "height_rmse",
    "height_max_abs_diff",
    "cpu_mass_error",
    "gpu_mass_error",
    "gpu_timing_valid",
    "fixed_step_seconds",
    "spawn_rate",
    "spawn_window_policy",
    "capacity_factor",
    "erosion_rate",
    "deposition_rate",
    "evaporation_rate",
    "erosion_radius",
    "direction_inertia",
    "gravity",
    "movement_scale",
    "maximum_step",
    "minimum_downhill_drop",
    "minimum_sediment_capacity",
    "initial_water",
    "initial_speed",
    "maximum_lifetime",
    "output_hash_algorithm",
    "cpu_height_hash",
    "cpu_droplet_hash",
    "gpu_height_hash",
    "gpu_droplet_hash",
)

REQUIRED_COLUMNS = set(EXPECTED_COLUMNS)
SCHEMA_NAME = "gpu_erosion_benchmark_v2_40_columns"
SUPPORTED_HASH_ALGORITHM = "fnv1a64_field_order_u32_little_endian_float_bits_v1"
HASH_PATTERN = re.compile(r"[0-9a-fA-F]{16}\Z")

PARAMETER_FLOAT_FIELDS = (
    "capacity_factor",
    "erosion_rate",
    "deposition_rate",
    "evaporation_rate",
    "erosion_radius",
    "direction_inertia",
    "gravity",
    "movement_scale",
    "maximum_step",
    "minimum_downhill_drop",
    "minimum_sediment_capacity",
    "initial_water",
    "initial_speed",
)

HASH_FIELDS = (
    "cpu_height_hash",
    "cpu_droplet_hash",
    "gpu_height_hash",
    "gpu_droplet_hash",
)

NUMERIC_FIELDS = (
    "cpu_kernel_ms",
    "cpu_end_to_end_ms",
    "gpu_kernel_ms",
    "gpu_end_to_end_ms",
    "kernel_speedup",
    "end_to_end_speedup",
    "height_rmse",
    "height_max_abs_diff",
    "cpu_mass_error",
    "gpu_mass_error",
)


@dataclass(frozen=True)
class ParameterSet:
    fixed_step_seconds: float
    spawn_rate: float
    spawn_window_policy: str
    capacity_factor: float
    erosion_rate: float
    deposition_rate: float
    evaporation_rate: float
    erosion_radius: float
    direction_inertia: float
    gravity: float
    movement_scale: float
    maximum_step: float
    minimum_downhill_drop: float
    minimum_sediment_capacity: float
    initial_water: float
    initial_speed: float
    maximum_lifetime: int
    output_hash_algorithm: str


@dataclass(frozen=True)
class GroupKey:
    device: str
    width: int
    height: int
    droplets: int
    steps: int
    seed: int
    parameters: ParameterSet

    @property
    def label(self) -> str:
        terrain = f"{self.width}x{self.height}"
        return f"{terrain}\n{self.droplets} drops"


@dataclass
class Summary:
    key: GroupKey
    sample_count: int
    values: dict[str, list[float]]
    hashes: dict[str, str]

    def median(self, field: str) -> float:
        return statistics.median(self.values[field])

    def mean(self, field: str) -> float:
        return statistics.fmean(self.values[field])

    def stdev(self, field: str) -> float:
        values = self.values[field]
        return statistics.stdev(values) if len(values) > 1 else 0.0

    def minimum(self, field: str) -> float:
        return min(self.values[field])

    def maximum(self, field: str) -> float:
        return max(self.values[field])


@dataclass(frozen=True)
class SourceAudit:
    path: Path
    row_count: int
    first_repetition: int
    last_repetition: int
    repeatability_exercised: bool


def parse_arguments() -> argparse.Namespace:
    parser = argparse.ArgumentParser(
        description="Summarise gpu_erosion_benchmark CSV files and create SVG figures."
    )
    parser.add_argument(
        "inputs",
        nargs="+",
        type=Path,
        help="CSV files or directories containing gpu_*.csv files",
    )
    parser.add_argument(
        "--output-dir",
        type=Path,
        required=True,
        help="Directory for summary.csv, SUMMARY.md, and SVG figures",
    )
    return parser.parse_args()


def discover_csvs(inputs: Sequence[Path]) -> list[Path]:
    files: list[Path] = []
    for item in inputs:
        if item.is_dir():
            files.extend(sorted(item.glob("gpu_*.csv")))
        elif item.is_file():
            files.append(item)
        else:
            raise FileNotFoundError(f"Input does not exist: {item}")
    unique = sorted({path.resolve() for path in files})
    if not unique:
        raise ValueError("No GPU comparison CSV files were found")
    return unique


def finite_float(row: dict[str, str], field: str, path: Path, line: int) -> float:
    try:
        value = float(row[field])
    except (KeyError, TypeError, ValueError) as error:
        raise ValueError(f"{path}:{line}: invalid {field!r}") from error
    if not math.isfinite(value):
        raise ValueError(f"{path}:{line}: non-finite {field!r}")
    return value


def integer_field(
    row: dict[str, str], field: str, path: Path, line: int, minimum: int
) -> int:
    try:
        value = int(row[field])
    except (KeyError, TypeError, ValueError) as error:
        raise ValueError(f"{path}:{line}: invalid integer {field!r}") from error
    if value < minimum:
        raise ValueError(f"{path}:{line}: {field!r} must be >= {minimum}")
    return value


def validate_header(path: Path, fieldnames: Sequence[str] | None) -> None:
    if fieldnames is None:
        raise ValueError(f"{path}: empty CSV or missing header")
    actual = tuple(fieldnames)
    if actual == EXPECTED_COLUMNS:
        return
    if len(actual) != len(set(actual)):
        raise ValueError(f"{path}: duplicate column name in CSV header")
    missing = REQUIRED_COLUMNS.difference(actual)
    unexpected = set(actual).difference(REQUIRED_COLUMNS)
    legacy_columns = set(EXPECTED_COLUMNS[:18])
    if set(actual) == legacy_columns:
        raise ValueError(
            f"{path}: legacy 18-column GPU schema; {SCHEMA_NAME} is required. "
            "Regenerate the benchmark CSV so parameters and output hashes are retained."
        )
    details: list[str] = []
    if missing:
        details.append(f"missing: {', '.join(sorted(missing))}")
    if unexpected:
        details.append(f"unexpected: {', '.join(sorted(unexpected))}")
    if not details:
        details.append("column order differs from the benchmark schema")
    raise ValueError(
        f"{path}: expected exact {SCHEMA_NAME} schema ({len(EXPECTED_COLUMNS)} columns); "
        + "; ".join(details)
    )


def parse_hash(row: dict[str, str], field: str, path: Path, line: int) -> str:
    value = row[field].strip()
    if HASH_PATTERN.fullmatch(value) is None:
        raise ValueError(
            f"{path}:{line}: {field!r} must be exactly 16 hexadecimal digits"
        )
    return value.lower()


def parse_parameters(
    row: dict[str, str], path: Path, line: int
) -> ParameterSet:
    fixed_step_seconds = finite_float(row, "fixed_step_seconds", path, line)
    spawn_rate = finite_float(row, "spawn_rate", path, line)
    values = {
        field: finite_float(row, field, path, line)
        for field in PARAMETER_FLOAT_FIELDS
    }
    spawn_window_policy = row["spawn_window_policy"].strip()
    output_hash_algorithm = row["output_hash_algorithm"].strip()
    maximum_lifetime = integer_field(row, "maximum_lifetime", path, line, 1)

    if fixed_step_seconds <= 0.0:
        raise ValueError(f"{path}:{line}: fixed_step_seconds must be positive")
    if spawn_rate <= 0.0:
        raise ValueError(f"{path}:{line}: spawn_rate must be positive")
    if not spawn_window_policy:
        raise ValueError(f"{path}:{line}: spawn_window_policy is empty")
    if output_hash_algorithm != SUPPORTED_HASH_ALGORITHM:
        raise ValueError(
            f"{path}:{line}: unsupported output_hash_algorithm "
            f"{output_hash_algorithm!r}; expected {SUPPORTED_HASH_ALGORITHM!r}"
        )

    if values["capacity_factor"] < 0.0:
        raise ValueError(f"{path}:{line}: capacity_factor must be non-negative")
    for field in ("erosion_rate", "deposition_rate", "direction_inertia"):
        if not 0.0 <= values[field] <= 1.0:
            raise ValueError(f"{path}:{line}: {field} must be in [0, 1]")
    if not 0.0 <= values["evaporation_rate"] < 1.0:
        raise ValueError(f"{path}:{line}: evaporation_rate must be in [0, 1)")
    if not 0.1 <= values["erosion_radius"] <= 4.0:
        raise ValueError(f"{path}:{line}: erosion_radius must be in [0.1, 4]")
    if values["gravity"] < 0.0:
        raise ValueError(f"{path}:{line}: gravity must be non-negative")
    for field in ("movement_scale", "maximum_step"):
        if values[field] <= 0.0:
            raise ValueError(f"{path}:{line}: {field} must be positive")
    for field in (
        "minimum_downhill_drop",
        "minimum_sediment_capacity",
        "initial_water",
        "initial_speed",
    ):
        if values[field] < 0.0:
            raise ValueError(f"{path}:{line}: {field} must be non-negative")

    return ParameterSet(
        fixed_step_seconds,
        spawn_rate,
        spawn_window_policy,
        values["capacity_factor"],
        values["erosion_rate"],
        values["deposition_rate"],
        values["evaporation_rate"],
        values["erosion_radius"],
        values["direction_inertia"],
        values["gravity"],
        values["movement_scale"],
        values["maximum_step"],
        values["minimum_downhill_drop"],
        values["minimum_sediment_capacity"],
        values["initial_water"],
        values["initial_speed"],
        maximum_lifetime,
        output_hash_algorithm,
    )


def validate_metrics(
    values: dict[str, float], path: Path, line: int
) -> None:
    for field in (
        "cpu_kernel_ms",
        "cpu_end_to_end_ms",
        "gpu_kernel_ms",
        "gpu_end_to_end_ms",
        "kernel_speedup",
        "end_to_end_speedup",
    ):
        if values[field] <= 0.0:
            raise ValueError(f"{path}:{line}: {field} must be positive")
    for field in ("height_rmse", "height_max_abs_diff"):
        if values[field] < 0.0:
            raise ValueError(f"{path}:{line}: {field} must be non-negative")


def read_groups(paths: Sequence[Path]) -> tuple[list[Summary], list[SourceAudit]]:
    grouped: dict[GroupKey, dict[str, list[float]]] = {}
    repetitions: dict[GroupKey, set[int]] = {}
    hashes_by_key: dict[GroupKey, dict[str, str]] = {}
    source_by_key: dict[GroupKey, Path] = {}
    audits: list[SourceAudit] = []
    for path in paths:
        file_key: GroupKey | None = None
        file_repetitions: set[int] = set()
        file_hashes: dict[str, str] | None = None
        row_count = 0
        with path.open("r", newline="", encoding="utf-8-sig") as handle:
            reader = csv.DictReader(handle)
            validate_header(path, reader.fieldnames)
            for line, row in enumerate(reader, start=2):
                row_count += 1
                if None in row or any(row.get(field) is None for field in EXPECTED_COLUMNS):
                    raise ValueError(f"{path}:{line}: row width does not match CSV header")
                if row["gpu_timing_valid"].strip() != "1":
                    raise ValueError(f"{path}:{line}: GPU timestamp is not valid")
                device = row["device"].strip()
                if not device:
                    raise ValueError(f"{path}:{line}: device is empty")
                key = GroupKey(
                    device,
                    integer_field(row, "width", path, line, 4),
                    integer_field(row, "height", path, line, 4),
                    integer_field(row, "droplets", path, line, 1),
                    integer_field(row, "steps", path, line, 1),
                    integer_field(row, "seed", path, line, 0),
                    parse_parameters(row, path, line),
                )
                repetition = integer_field(row, "repetition", path, line, 0)
                if file_key is None:
                    file_key = key
                elif key != file_key:
                    raise ValueError(
                        f"{path}:{line}: one benchmark CSV must contain exactly one "
                        "device/workload/parameter configuration"
                    )
                previous_source = source_by_key.setdefault(key, path)
                if previous_source != path:
                    raise ValueError(
                        f"{path}:{line}: configuration duplicates {previous_source}; "
                        "analyse independent runs separately"
                    )
                if repetition in file_repetitions:
                    raise ValueError(
                        f"{path}:{line}: duplicate repetition {repetition} for {key}"
                    )
                file_repetitions.add(repetition)
                repetitions.setdefault(key, set()).add(repetition)

                row_hashes = {
                    field: parse_hash(row, field, path, line) for field in HASH_FIELDS
                }
                if file_hashes is None:
                    file_hashes = row_hashes
                else:
                    for field in HASH_FIELDS:
                        if row_hashes[field] != file_hashes[field]:
                            backend = "CPU" if field.startswith("cpu_") else "GPU"
                            raise ValueError(
                                f"{path}:{line}: {backend} {field} changed across "
                                "measured repetitions"
                            )
                hashes_by_key[key] = row_hashes

                values = grouped.setdefault(key, {field: [] for field in NUMERIC_FIELDS})
                parsed_values = {
                    field: finite_float(row, field, path, line) for field in NUMERIC_FIELDS
                }
                validate_metrics(parsed_values, path, line)
                for field in NUMERIC_FIELDS:
                    values[field].append(parsed_values[field])

        if row_count == 0:
            raise ValueError(f"{path}: CSV contains no measured rows")
        expected_repetitions = set(range(row_count))
        if file_repetitions != expected_repetitions:
            raise ValueError(
                f"{path}: repetitions must be contiguous 0..{row_count - 1}; "
                f"observed {sorted(file_repetitions)}"
            )
        audits.append(SourceAudit(
            path,
            row_count,
            min(file_repetitions),
            max(file_repetitions),
            row_count >= 2,
        ))

    summaries = [Summary(
        key,
        len(next(iter(values.values()))),
        values,
        hashes_by_key[key],
    )
                 for key, values in grouped.items()]
    sorted_summaries = sorted(summaries, key=lambda item: (
        item.key.width, item.key.height, item.key.droplets, item.key.steps, item.key.seed
    ))
    return sorted_summaries, audits


def write_summary_csv(path: Path, summaries: Sequence[Summary]) -> None:
    parameter_columns = list(EXPECTED_COLUMNS[18:36])
    fields = ["device", "width", "height", "droplets", "steps", "seed", "n"]
    fields.extend(parameter_columns)
    fields.extend(HASH_FIELDS)
    for metric in NUMERIC_FIELDS:
        fields.extend(
            f"{metric}_{suffix}" for suffix in ("mean", "median", "stdev", "min", "max")
        )
    with path.open("w", newline="", encoding="utf-8") as handle:
        writer = csv.DictWriter(handle, fieldnames=fields)
        writer.writeheader()
        for summary in summaries:
            row: dict[str, object] = {
                "device": summary.key.device,
                "width": summary.key.width,
                "height": summary.key.height,
                "droplets": summary.key.droplets,
                "steps": summary.key.steps,
                "seed": summary.key.seed,
                "n": summary.sample_count,
            }
            row.update(asdict(summary.key.parameters))
            row.update(summary.hashes)
            for metric in NUMERIC_FIELDS:
                row[f"{metric}_mean"] = f"{summary.mean(metric):.10g}"
                row[f"{metric}_median"] = f"{summary.median(metric):.10g}"
                row[f"{metric}_stdev"] = f"{summary.stdev(metric):.10g}"
                row[f"{metric}_min"] = f"{summary.minimum(metric):.10g}"
                row[f"{metric}_max"] = f"{summary.maximum(metric):.10g}"
            writer.writerow(row)


def markdown_number(value: float, precision: int = 4) -> str:
    magnitude = abs(value)
    if magnitude != 0.0 and (magnitude < 1.0e-3 or magnitude >= 1.0e4):
        return f"{value:.3e}"
    return f"{value:.{precision}f}"


def write_markdown(
    path: Path,
    summaries: Sequence[Summary],
    sources: Sequence[Path],
    audits: Sequence[SourceAudit],
) -> None:
    devices = sorted({summary.key.device for summary in summaries})
    kernel_ratios = [summary.median("kernel_speedup") for summary in summaries]
    end_to_end_ratios = [summary.median("end_to_end_speedup") for summary in summaries]
    maximum_rmse = max(summary.maximum("height_rmse") for summary in summaries)
    maximum_difference = max(summary.maximum("height_max_abs_diff") for summary in summaries)
    maximum_mass_error = max(
        max(abs(value) for value in summary.values[field])
        for summary in summaries
        for field in ("cpu_mass_error", "gpu_mass_error")
    )
    repeatability_files = sum(audit.repeatability_exercised for audit in audits)
    parameter_profiles = len({summary.key.parameters for summary in summaries})

    lines = [
        "# Deterministic CPU/GPU benchmark summary",
        "",
        "> Generated directly from the listed immutable CSV inputs by "
        "`tools/analyze_gpu_results.py`. The GPU implementation is a serial, "
        "race-free correctness baseline, not an optimized parallel solver.",
        "",
        f"- Device(s): {', '.join(devices)}",
        f"- Configurations: {len(summaries)}",
        f"- Raw CSV files: {len(sources)}",
        f"- Schema: `{SCHEMA_NAME}` ({len(EXPECTED_COLUMNS)} exact columns)",
        f"- Complete parameter profiles: {parameter_profiles}",
        f"- Files with at least two repetitions and stable per-backend hashes: "
        f"{repeatability_files}/{len(audits)}",
        f"- Largest observed height RMSE: {maximum_rmse:.6g}",
        f"- Largest observed maximum height difference: {maximum_difference:.6g}",
        f"- Largest absolute represented solid-mass error: {maximum_mass_error:.6g}",
        "",
        "| Terrain | Droplets | Steps | n | CPU kernel median (ms) | GPU kernel median (ms) | CPU/GPU kernel ratio | CPU/GPU end-to-end ratio | RMSE | Max abs diff |",
        "|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|",
    ]
    for summary in summaries:
        key = summary.key
        lines.append(
            f"| {key.width}x{key.height} | {key.droplets} | {key.steps} | "
            f"{summary.sample_count} | {markdown_number(summary.median('cpu_kernel_ms'))} | "
            f"{markdown_number(summary.median('gpu_kernel_ms'))} | "
            f"{markdown_number(summary.median('kernel_speedup'))}x | "
            f"{markdown_number(summary.median('end_to_end_speedup'))}x | "
            f"{markdown_number(summary.maximum('height_rmse'))} | "
            f"{markdown_number(summary.maximum('height_max_abs_diff'))} |"
        )

    faster_count = sum(ratio > 1.0 for ratio in kernel_ratios)
    lines.extend([
        "",
        "## Interpretation boundary",
        "",
        f"The median kernel ratio ranged from {min(kernel_ratios):.3f}x to "
        f"{max(kernel_ratios):.3f}x; {faster_count} of {len(kernel_ratios)} "
        "configurations had a ratio above 1.0. A value below 1.0 means that the "
        "deterministic GPU kernel was slower than its matched CPU reference. The "
        "end-to-end ratio ranged from "
        f"{min(end_to_end_ratios):.3f}x to {max(end_to_end_ratios):.3f}x.",
        "",
        "These ratios answer the cost-of-determinism question for this implementation "
        "and machine only. They are not evidence about a future parallel kernel or "
        "other hardware. Numerical agreement and mass accounting are reported "
        "independently from speed.",
        "",
        "## Schema, hash, and validation audit",
        "",
        "Every accepted input matched the exact 40-column schema, supplied all "
        "solver parameters, and used the declared FNV-1a-64 field-order hash. "
        "CPU height/state hashes and GPU height/state hashes were required to remain "
        "stable across repetitions within each file. CPU hashes are deliberately not "
        "required to equal GPU hashes because bounded floating-point differences are expected.",
        "",
        "| Raw source | Rows | Repetitions | Repeatability exercised |",
        "|---|---:|---:|:---:|",
    ])
    for audit in audits:
        lines.append(
            f"| `{audit.path.as_posix()}` | {audit.row_count} | "
            f"{audit.first_repetition}–{audit.last_repetition} | "
            f"{'yes' if audit.repeatability_exercised else 'no (one row only)'} |"
        )

    lines.extend([
        "",
        "### GPU validation and schema caveats",
        "",
        "- The CSV does not record whether Vulkan validation was enabled or the "
        "validation warning/error counts. Performance runs should remain validation-off; "
        "a separate retained Debug validation log is required evidence.",
        "- Warm-up count, build configuration, source revision, OS/compiler, driver "
        "version, and power state are not encoded in this CSV and must come from the "
        "companion commands/environment manifest.",
        "- Final hashes establish within-file repeatability only. Cross-process, "
        "cross-build, and cross-device repeatability require explicit comparison of "
        "separately retained files.",
        "- The schema stores final height/state hashes, not the initial-field/work-stream "
        "hashes or per-cell differences. Use the optional field CSV for a difference map.",
        "- Numerical agreement is not ground-truth or physical validation.",
        "",
        "## Raw sources",
        "",
    ])
    lines.extend(f"- `{source.as_posix()}`" for source in sources)
    path.write_text("\n".join(lines) + "\n", encoding="utf-8")


def svg_document(width: int, height: int, body: Iterable[str], title: str) -> str:
    return "\n".join([
        '<?xml version="1.0" encoding="UTF-8"?>',
        f'<svg xmlns="http://www.w3.org/2000/svg" width="{width}" height="{height}" '
        f'viewBox="0 0 {width} {height}" role="img" aria-labelledby="title desc">',
        f'<title id="title">{escape(title)}</title>',
        '<desc id="desc">Generated from raw benchmark CSV by analyze_gpu_results.py</desc>',
        '<rect width="100%" height="100%" fill="white"/>',
        '<style>text{font-family:Segoe UI,Arial,sans-serif;fill:#18212b}'
        '.axis{stroke:#56616d;stroke-width:1}.grid{stroke:#d9dee3;stroke-width:1}'
        '.label{font-size:12px}.small{font-size:10px}.title{font-size:20px;font-weight:600}'
        '.cpu{fill:#286ca8}.gpu{fill:#e38124}.point{fill:#783ca7}</style>',
        *body,
        '</svg>',
    ])


def nice_upper(value: float) -> float:
    if value <= 0.0:
        return 1.0
    exponent = 10.0 ** math.floor(math.log10(value))
    scaled = value / exponent
    step = (
        1.0 if scaled <= 1.0 else
        2.0 if scaled <= 2.0 else
        3.0 if scaled <= 3.0 else
        5.0 if scaled <= 5.0 else
        10.0
    )
    return step * exponent


def write_timing_svg(path: Path, summaries: Sequence[Summary]) -> None:
    width, height = 1180, 640
    left, top, right, bottom = 90, 70, 35, 145
    plot_width, plot_height = width - left - right, height - top - bottom
    maximum = max(
        max(summary.mean("cpu_kernel_ms") + summary.stdev("cpu_kernel_ms"),
            summary.mean("gpu_kernel_ms") + summary.stdev("gpu_kernel_ms"))
        for summary in summaries
    )
    upper = nice_upper(maximum * 1.08)
    body = [
        '<text class="title" x="590" y="34" text-anchor="middle">Deterministic kernel time by workload</text>',
        f'<line class="axis" x1="{left}" y1="{top}" x2="{left}" y2="{top + plot_height}"/>',
        f'<line class="axis" x1="{left}" y1="{top + plot_height}" x2="{left + plot_width}" y2="{top + plot_height}"/>',
    ]
    for tick in range(6):
        value = upper * tick / 5
        y = top + plot_height * (1 - tick / 5)
        body.extend([
            f'<line class="grid" x1="{left}" y1="{y:.2f}" x2="{left + plot_width}" y2="{y:.2f}"/>',
            f'<text class="label" x="{left - 10}" y="{y + 4:.2f}" text-anchor="end">{value:.2f}</text>',
        ])
    group_width = plot_width / len(summaries)
    bar_width = min(32.0, group_width * 0.32)
    for index, summary in enumerate(summaries):
        centre = left + group_width * (index + 0.5)
        for offset, field, css in ((-bar_width, "cpu_kernel_ms", "cpu"), (0, "gpu_kernel_ms", "gpu")):
            value = summary.mean(field)
            sd = summary.stdev(field)
            bar_height = plot_height * value / upper
            x = centre + offset
            y = top + plot_height - bar_height
            error_top = top + plot_height * (1 - min(upper, value + sd) / upper)
            error_bottom = top + plot_height * (1 - max(0.0, value - sd) / upper)
            body.extend([
                f'<rect class="{css}" x="{x:.2f}" y="{y:.2f}" width="{bar_width:.2f}" height="{bar_height:.2f}"/>',
                f'<line class="axis" x1="{x + bar_width / 2:.2f}" y1="{error_top:.2f}" x2="{x + bar_width / 2:.2f}" y2="{error_bottom:.2f}"/>',
            ])
        body.append(
            f'<text class="small" x="{centre:.2f}" y="{top + plot_height + 20}" text-anchor="middle">'
            f'{summary.key.width}x{summary.key.height}</text>'
        )
        body.append(
            f'<text class="small" x="{centre:.2f}" y="{top + plot_height + 34}" text-anchor="middle">'
            f'{summary.key.droplets} drops</text>'
        )
    body.extend([
        '<rect class="cpu" x="430" y="595" width="18" height="12"/><text class="label" x="455" y="606">CPU reference</text>',
        '<rect class="gpu" x="600" y="595" width="18" height="12"/><text class="label" x="625" y="606">GPU timestamp</text>',
        '<text class="label" transform="translate(24,285) rotate(-90)" text-anchor="middle">Mean kernel time (ms); error bars = sample SD</text>',
    ])
    path.write_text(svg_document(width, height, body, "Deterministic kernel time by workload"), encoding="utf-8")


def write_speedup_svg(path: Path, summaries: Sequence[Summary]) -> None:
    width, height = 1180, 590
    left, top, right, bottom = 90, 70, 35, 130
    plot_width, plot_height = width - left - right, height - top - bottom
    ratios = [summary.median("kernel_speedup") for summary in summaries]
    upper = nice_upper(max(1.0, max(ratios)) * 1.15)
    body = [
        '<text class="title" x="590" y="34" text-anchor="middle">CPU/GPU deterministic kernel-time ratio</text>',
        f'<line class="axis" x1="{left}" y1="{top}" x2="{left}" y2="{top + plot_height}"/>',
        f'<line class="axis" x1="{left}" y1="{top + plot_height}" x2="{left + plot_width}" y2="{top + plot_height}"/>',
    ]
    for tick in range(6):
        value = upper * tick / 5
        y = top + plot_height * (1 - tick / 5)
        body.extend([
            f'<line class="grid" x1="{left}" y1="{y:.2f}" x2="{left + plot_width}" y2="{y:.2f}"/>',
            f'<text class="label" x="{left - 10}" y="{y + 4:.2f}" text-anchor="end">{value:.2f}x</text>',
        ])
    parity_y = top + plot_height * (1 - 1.0 / upper)
    body.append(f'<line x1="{left}" y1="{parity_y:.2f}" x2="{left + plot_width}" y2="{parity_y:.2f}" stroke="#b33434" stroke-width="2" stroke-dasharray="7 5"/>')
    body.append(f'<text class="small" x="{left + plot_width - 4}" y="{parity_y - 7:.2f}" text-anchor="end" fill="#b33434">parity (1.0x)</text>')
    points: list[str] = []
    for index, (summary, ratio) in enumerate(zip(summaries, ratios)):
        x = left + plot_width * (index + 0.5) / len(summaries)
        y = top + plot_height * (1 - ratio / upper)
        points.append(f"{x:.2f},{y:.2f}")
        body.extend([
            f'<circle class="point" cx="{x:.2f}" cy="{y:.2f}" r="6"/>',
            f'<text class="small" x="{x:.2f}" y="{y - 12:.2f}" text-anchor="middle">{ratio:.3f}x</text>',
            f'<text class="small" x="{x:.2f}" y="{top + plot_height + 20}" text-anchor="middle">{summary.key.width}x{summary.key.height}</text>',
            f'<text class="small" x="{x:.2f}" y="{top + plot_height + 34}" text-anchor="middle">{summary.key.droplets} drops</text>',
        ])
    if len(points) > 1:
        body.insert(3, f'<polyline points="{" ".join(points)}" fill="none" stroke="#783ca7" stroke-width="2"/>')
    body.append('<text class="label" transform="translate(24,265) rotate(-90)" text-anchor="middle">CPU kernel time / GPU kernel time</text>')
    path.write_text(svg_document(width, height, body, "CPU to GPU deterministic kernel ratio"), encoding="utf-8")


def main() -> int:
    arguments = parse_arguments()
    sources = discover_csvs(arguments.inputs)
    summaries, audits = read_groups(sources)
    arguments.output_dir.mkdir(parents=True, exist_ok=True)
    write_summary_csv(arguments.output_dir / "summary.csv", summaries)
    write_markdown(arguments.output_dir / "SUMMARY.md", summaries, sources, audits)
    write_timing_svg(arguments.output_dir / "kernel_times.svg", summaries)
    write_speedup_svg(arguments.output_dir / "kernel_speedup.svg", summaries)
    print(f"Analysed {sum(summary.sample_count for summary in summaries)} rows "
          f"across {len(summaries)} configurations")
    print(f"Output: {arguments.output_dir.resolve()}")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (OSError, ValueError) as error:
        print(f"GPU result analysis failed: {error}", file=sys.stderr)
        raise SystemExit(1)
