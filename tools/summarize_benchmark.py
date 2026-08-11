#!/usr/bin/env python3
"""Summarise erosion benchmark CSV files using only the Python standard library."""

from __future__ import annotations

import argparse
import csv
import statistics
import sys
from collections import defaultdict
from pathlib import Path


GROUP_COLUMNS = (
    "project_version",
    "backend",
    "build_type",
    "compiler",
    "operating_system",
    "cpu_description",
    "hardware_threads",
    "width",
    "height",
    "terrain_seed",
    "simulation_seed",
    "update_steps",
    "fixed_dt_seconds",
    "max_droplets",
    "spawn_rate",
    "capacity_factor",
    "erosion_rate",
    "deposition_rate",
    "evaporation_rate",
    "erosion_radius",
)

REQUIRED_COLUMNS = set(GROUP_COLUMNS) | {
    "elapsed_ms",
    "updates_per_second",
    "droplet_steps_per_second",
    "mass_error",
}


def parse_arguments() -> argparse.Namespace:
    parser = argparse.ArgumentParser(
        description="Group compatible benchmark rows and calculate timing statistics."
    )
    parser.add_argument("inputs", nargs="+", type=Path, help="Input benchmark CSV file(s)")
    parser.add_argument(
        "--output",
        "-o",
        type=Path,
        help="Summary CSV path; omit to write CSV to standard output",
    )
    return parser.parse_args()


def load_rows(paths: list[Path]) -> list[dict[str, str]]:
    rows: list[dict[str, str]] = []
    for path in paths:
        with path.open(newline="", encoding="utf-8") as source:
            reader = csv.DictReader(source)
            missing = REQUIRED_COLUMNS - set(reader.fieldnames or ())
            if missing:
                raise ValueError(f"{path}: missing columns: {', '.join(sorted(missing))}")
            rows.extend(reader)
    if not rows:
        raise ValueError("No benchmark rows were found")
    return rows


def summarise(rows: list[dict[str, str]]) -> list[dict[str, str | int | float]]:
    groups: dict[tuple[str, ...], list[dict[str, str]]] = defaultdict(list)
    for row in rows:
        groups[tuple(row[column] for column in GROUP_COLUMNS)].append(row)

    summaries: list[dict[str, str | int | float]] = []
    for key, group in sorted(groups.items()):
        elapsed = [float(row["elapsed_ms"]) for row in group]
        updates = [float(row["updates_per_second"]) for row in group]
        droplet_steps = [float(row["droplet_steps_per_second"]) for row in group]
        mass_errors = [abs(float(row["mass_error"])) for row in group]

        summary: dict[str, str | int | float] = dict(zip(GROUP_COLUMNS, key))
        summary.update(
            repetitions=len(group),
            elapsed_ms_mean=statistics.fmean(elapsed),
            elapsed_ms_median=statistics.median(elapsed),
            elapsed_ms_stdev=statistics.stdev(elapsed) if len(elapsed) > 1 else 0.0,
            elapsed_ms_min=min(elapsed),
            elapsed_ms_max=max(elapsed),
            updates_per_second_mean=statistics.fmean(updates),
            droplet_steps_per_second_mean=statistics.fmean(droplet_steps),
            absolute_mass_error_max=max(mass_errors),
        )
        summaries.append(summary)
    return summaries


def write_rows(rows: list[dict[str, str | int | float]], output_path: Path | None) -> None:
    fieldnames = list(GROUP_COLUMNS) + [
        "repetitions",
        "elapsed_ms_mean",
        "elapsed_ms_median",
        "elapsed_ms_stdev",
        "elapsed_ms_min",
        "elapsed_ms_max",
        "updates_per_second_mean",
        "droplet_steps_per_second_mean",
        "absolute_mass_error_max",
    ]

    destination = sys.stdout
    close_destination = False
    if output_path is not None:
        output_path.parent.mkdir(parents=True, exist_ok=True)
        destination = output_path.open("w", newline="", encoding="utf-8")
        close_destination = True
    try:
        writer = csv.DictWriter(destination, fieldnames=fieldnames)
        writer.writeheader()
        writer.writerows(rows)
    finally:
        if close_destination:
            destination.close()


def main() -> int:
    arguments = parse_arguments()
    try:
        write_rows(summarise(load_rows(arguments.inputs)), arguments.output)
    except (OSError, ValueError) as error:
        print(f"summarize_benchmark: {error}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
