#!/usr/bin/env python3
"""Validate a paired field CSV and create dependency-free Markdown/SVG evidence."""

from __future__ import annotations

import argparse
import csv
import math
import statistics
import sys
from dataclasses import dataclass
from html import escape
from pathlib import Path
from typing import Iterable, Sequence


EXPECTED_COLUMNS = (
    "x", "y", "initial_height", "cpu_height", "gpu_height", "gpu_minus_cpu"
)
DIFFERENCE_ABS_TOLERANCE = 1.0e-12
DIFFERENCE_REL_TOLERANCE = 1.0e-12


@dataclass(frozen=True)
class Cell:
    x: int
    y: int
    initial: float
    cpu: float
    gpu: float
    difference: float


@dataclass(frozen=True)
class Field:
    source: Path
    width: int
    height: int
    cells: tuple[Cell, ...]

    def at(self, x: int, y: int) -> Cell:
        return self.cells[y * self.width + x]


def parse_arguments() -> argparse.Namespace:
    parser = argparse.ArgumentParser(
        description="Validate --field-csv output and generate comparison evidence."
    )
    parser.add_argument("input", type=Path, help="Field CSV produced by --field-csv")
    parser.add_argument("--output-dir", type=Path, required=True)
    return parser.parse_args()


def finite(value: str | None, field: str, path: Path, line: int) -> float:
    try:
        parsed = float(value)  # type: ignore[arg-type]
    except (TypeError, ValueError) as error:
        raise ValueError(f"{path}:{line}: invalid {field!r}") from error
    if not math.isfinite(parsed):
        raise ValueError(f"{path}:{line}: non-finite {field!r}")
    return parsed


def coordinate(value: str | None, field: str, path: Path, line: int) -> int:
    try:
        parsed = int(value)  # type: ignore[arg-type]
    except (TypeError, ValueError) as error:
        raise ValueError(f"{path}:{line}: invalid integer {field!r}") from error
    if parsed < 0:
        raise ValueError(f"{path}:{line}: {field!r} must be non-negative")
    return parsed


def read_field(path: Path) -> Field:
    if not path.is_file():
        raise FileNotFoundError(f"Input does not exist: {path}")
    by_coordinate: dict[tuple[int, int], Cell] = {}
    with path.open("r", newline="", encoding="utf-8-sig") as handle:
        reader = csv.DictReader(handle)
        if tuple(reader.fieldnames or ()) != EXPECTED_COLUMNS:
            raise ValueError(
                f"{path}: expected exact columns {', '.join(EXPECTED_COLUMNS)}"
            )
        for line, row in enumerate(reader, start=2):
            if None in row or any(row.get(name) is None for name in EXPECTED_COLUMNS):
                raise ValueError(f"{path}:{line}: row width does not match header")
            x = coordinate(row["x"], "x", path, line)
            y = coordinate(row["y"], "y", path, line)
            initial = finite(row["initial_height"], "initial_height", path, line)
            cpu = finite(row["cpu_height"], "cpu_height", path, line)
            gpu = finite(row["gpu_height"], "gpu_height", path, line)
            declared = finite(row["gpu_minus_cpu"], "gpu_minus_cpu", path, line)
            calculated = gpu - cpu
            if not math.isclose(
                declared,
                calculated,
                rel_tol=DIFFERENCE_REL_TOLERANCE,
                abs_tol=DIFFERENCE_ABS_TOLERANCE,
            ):
                raise ValueError(
                    f"{path}:{line}: gpu_minus_cpu={declared:.17g} but "
                    f"gpu_height-cpu_height={calculated:.17g}"
                )
            key = (x, y)
            if key in by_coordinate:
                raise ValueError(f"{path}:{line}: duplicate coordinate {key}")
            by_coordinate[key] = Cell(x, y, initial, cpu, gpu, calculated)

    if not by_coordinate:
        raise ValueError(f"{path}: no field rows")
    width = max(x for x, _ in by_coordinate) + 1
    height = max(y for _, y in by_coordinate) + 1
    expected = {(x, y) for y in range(height) for x in range(width)}
    missing = expected.difference(by_coordinate)
    if missing or len(by_coordinate) != width * height:
        preview = ", ".join(map(str, sorted(missing)[:8]))
        raise ValueError(
            f"{path}: coordinates do not form a complete 0-based {width}x{height} "
            f"rectangle; missing {preview or 'unknown cells'}"
        )
    cells = tuple(by_coordinate[(x, y)] for y in range(height) for x in range(width))
    return Field(path.resolve(), width, height, cells)


def svg_document(width: int, height: int, title: str, description: str,
                 body: Iterable[str]) -> str:
    return "\n".join([
        '<?xml version="1.0" encoding="UTF-8"?>',
        f'<svg xmlns="http://www.w3.org/2000/svg" width="{width}" height="{height}" '
        f'viewBox="0 0 {width} {height}" role="img" aria-labelledby="title desc">',
        f'<title id="title">{escape(title)}</title>',
        f'<desc id="desc">{escape(description)}</desc>',
        '<rect width="100%" height="100%" fill="white"/>',
        '<style>text{font-family:Segoe UI,Arial,sans-serif;fill:#17212b}'
        '.axis{stroke:#52606d;stroke-width:1}.grid{stroke:#dfe4e8;stroke-width:1}'
        '.title{font-size:20px;font-weight:600}.label{font-size:12px}'
        '.small{font-size:10px}</style>',
        *body,
        '</svg>',
    ])


def difference_colour(value: float, maximum: float) -> str:
    amount = 0.0 if maximum == 0.0 else min(1.0, abs(value) / maximum)
    neutral = (247, 247, 247)
    target = (180, 24, 45) if value >= 0.0 else (33, 102, 172)
    rgb = tuple(round(a + (b - a) * amount) for a, b in zip(neutral, target))
    return f"rgb({rgb[0]},{rgb[1]},{rgb[2]})"


def write_heatmap(path: Path, field: Field) -> None:
    canvas_width, canvas_height = 1000, 760
    available_width, available_height = 780.0, 570.0
    scale = min(available_width / field.width, available_height / field.height)
    plot_width, plot_height = scale * field.width, scale * field.height
    left, top = (canvas_width - plot_width) / 2.0, 75.0
    maximum = max(abs(cell.difference) for cell in field.cells)
    body = [
        '<defs><linearGradient id="difference" x1="0%" x2="100%">'
        '<stop offset="0%" stop-color="#2166ac"/><stop offset="50%" stop-color="#f7f7f7"/>'
        '<stop offset="100%" stop-color="#b2182b"/></linearGradient></defs>',
        '<text class="title" x="500" y="34" text-anchor="middle">GPU minus CPU height difference</text>',
        f'<g shape-rendering="crispEdges" aria-label="{field.width} by {field.height} difference grid">',
    ]
    for cell in field.cells:
        body.append(
            f'<rect x="{left + cell.x * scale:.3f}" y="{top + cell.y * scale:.3f}" '
            f'width="{scale + 0.02:.3f}" height="{scale + 0.02:.3f}" '
            f'fill="{difference_colour(cell.difference, maximum)}"/>'
        )
    body.extend([
        '</g>',
        f'<rect x="{left:.2f}" y="{top:.2f}" width="{plot_width:.2f}" height="{plot_height:.2f}" fill="none" class="axis"/>',
        f'<text class="label" x="500" y="{top + plot_height + 28:.2f}" text-anchor="middle">x cell</text>',
        f'<text class="label" transform="translate({left - 32:.2f},{top + plot_height / 2:.2f}) rotate(-90)" text-anchor="middle">y cell (0 at top)</text>',
        '<rect x="310" y="700" width="380" height="18" fill="url(#difference)" stroke="#52606d"/>',
        f'<text class="small" x="310" y="738" text-anchor="middle">{-maximum:.4g}</text>',
        '<text class="small" x="500" y="738" text-anchor="middle">0</text>',
        f'<text class="small" x="690" y="738" text-anchor="middle">{maximum:.4g}</text>',
    ])
    path.write_text(svg_document(canvas_width, canvas_height, "GPU minus CPU height difference",
                                 "Diverging per-cell heatmap; blue is negative and red is positive.", body),
                    encoding="utf-8")


def polyline(values: Sequence[float], left: float, top: float, width: float,
             height: float, lower: float, upper: float) -> str:
    denominator = max(1, len(values) - 1)
    span = upper - lower
    return " ".join(
        f"{left + width * i / denominator:.2f},{top + height * (upper - value) / span:.2f}"
        for i, value in enumerate(values)
    )


def padded_bounds(values: Sequence[float]) -> tuple[float, float]:
    lower, upper = min(values), max(values)
    if lower == upper:
        padding = max(1.0e-6, abs(lower) * 0.01)
    else:
        padding = (upper - lower) * 0.08
    return lower - padding, upper + padding


def write_cross_section(path: Path, field: Field) -> int:
    central_y = field.height // 2
    row = [field.at(x, central_y) for x in range(field.width)]
    initial = [cell.initial for cell in row]
    cpu = [cell.cpu for cell in row]
    gpu = [cell.gpu for cell in row]
    differences = [cell.difference for cell in row]
    lower, upper = padded_bounds(initial + cpu + gpu)
    difference_max = max(abs(value) for value in differences)
    difference_limit = max(difference_max * 1.08, 1.0e-12)
    left, plot_width = 92.0, 1038.0
    top_height, top_y = 80.0, 300.0
    diff_height, diff_y = 505.0, 190.0
    body = [
        f'<text class="title" x="590" y="34" text-anchor="middle">Central row comparison (y={central_y})</text>',
    ]
    for y, height in ((top_height, 300.0), (diff_height, 190.0)):
        body.extend([
            f'<line class="axis" x1="{left}" y1="{y}" x2="{left}" y2="{y + height}"/>',
            f'<line class="axis" x1="{left}" y1="{y + height}" x2="{left + plot_width}" y2="{y + height}"/>',
        ])
    body.extend([
        f'<polyline points="{polyline(initial, left, top_height, plot_width, top_y, lower, upper)}" fill="none" stroke="#777" stroke-width="2" stroke-dasharray="6 4"/>',
        f'<polyline points="{polyline(cpu, left, top_height, plot_width, top_y, lower, upper)}" fill="none" stroke="#286ca8" stroke-width="2"/>',
        f'<polyline points="{polyline(gpu, left, top_height, plot_width, top_y, lower, upper)}" fill="none" stroke="#e38124" stroke-width="2"/>',
        f'<line x1="{left}" y1="{diff_height + diff_y / 2:.2f}" x2="{left + plot_width}" y2="{diff_height + diff_y / 2:.2f}" stroke="#888" stroke-dasharray="5 4"/>',
        f'<polyline points="{polyline(differences, left, diff_height, plot_width, diff_y, -difference_limit, difference_limit)}" fill="none" stroke="#783ca7" stroke-width="2"/>',
        '<text class="label" x="590" y="415" text-anchor="middle">Height profiles</text>',
        '<text class="label" x="590" y="730" text-anchor="middle">x cell</text>',
        f'<text class="small" x="{left}" y="750">0</text>',
        f'<text class="small" x="{left + plot_width}" y="750" text-anchor="end">{field.width - 1}</text>',
        f'<text class="small" x="{left - 8}" y="{top_height + 5}" text-anchor="end">{upper:.5g}</text>',
        f'<text class="small" x="{left - 8}" y="{top_height + top_y}" text-anchor="end">{lower:.5g}</text>',
        f'<text class="small" x="{left - 8}" y="{diff_height + 5}" text-anchor="end">+{difference_limit:.4g}</text>',
        f'<text class="small" x="{left - 8}" y="{diff_height + diff_y}" text-anchor="end">{-difference_limit:.4g}</text>',
        '<line x1="390" y1="780" x2="420" y2="780" stroke="#777" stroke-dasharray="6 4"/><text class="label" x="427" y="784">Initial</text>',
        '<line x1="510" y1="780" x2="540" y2="780" stroke="#286ca8" stroke-width="2"/><text class="label" x="547" y="784">CPU</text>',
        '<line x1="610" y1="780" x2="640" y2="780" stroke="#e38124" stroke-width="2"/><text class="label" x="647" y="784">GPU</text>',
        '<line x1="710" y1="780" x2="740" y2="780" stroke="#783ca7" stroke-width="2"/><text class="label" x="747" y="784">GPU−CPU</text>',
    ])
    path.write_text(svg_document(1180, 810, f"Central row comparison y={central_y}",
                                 "Initial, CPU, GPU, and signed GPU-minus-CPU central-row profiles.", body),
                    encoding="utf-8")
    return central_y


def number(value: float) -> str:
    return f"{value:.8g}"


def write_summary(path: Path, field: Field, central_y: int) -> None:
    differences = [cell.difference for cell in field.cells]
    absolute = [abs(value) for value in differences]
    squared = [value * value for value in differences]
    maximum = max(absolute)
    maximum_cell = next(cell for cell in field.cells if abs(cell.difference) == maximum)
    initial_mass = math.fsum(cell.initial for cell in field.cells)
    cpu_mass = math.fsum(cell.cpu for cell in field.cells)
    gpu_mass = math.fsum(cell.gpu for cell in field.cells)
    lines = [
        "# Field comparison summary", "",
        "> Generated from the validated `--field-csv` input by "
        "`tools/analyze_field_comparison.py`.", "",
        f"- Source: `{field.source.as_posix()}`",
        f"- Validated rectangle: {field.width}×{field.height} ({len(field.cells)} unique cells)",
        f"- Difference identity tolerance: abs={DIFFERENCE_ABS_TOLERANCE:g}, rel={DIFFERENCE_REL_TOLERANCE:g}",
        f"- Central cross-section: y={central_y}", "",
        "| Metric | Value |", "|---|---:|",
        f"| Height RMSE | {number(math.sqrt(math.fsum(squared) / len(squared)))} |",
        f"| Height MAE | {number(math.fsum(absolute) / len(absolute))} |",
        f"| Mean signed GPU−CPU | {number(statistics.fmean(differences))} |",
        f"| Maximum absolute difference | {number(maximum)} at ({maximum_cell.x}, {maximum_cell.y}) |",
        f"| Cells with non-zero bit-level value difference | {sum(value != 0.0 for value in differences)} |",
        f"| Initial height sum | {number(initial_mass)} |",
        f"| CPU height sum | {number(cpu_mass)} |",
        f"| GPU height sum | {number(gpu_mass)} |",
        f"| GPU−CPU height-sum difference | {number(gpu_mass - cpu_mass)} |", "",
        "## Figures", "",
        "- [Signed difference heatmap](field_difference_heatmap.svg)",
        "- [Central row comparison](field_central_cross_section.svg)", "",
        "## Interpretation boundary", "",
        "The heatmap scale is normalized to the largest absolute difference and can make "
        "small errors visually prominent. These plots test paired numerical agreement; "
        "they are not terrain ground truth and do not establish physical realism.", "",
    ]
    path.write_text("\n".join(lines), encoding="utf-8")


def main() -> int:
    arguments = parse_arguments()
    field = read_field(arguments.input)
    arguments.output_dir.mkdir(parents=True, exist_ok=True)
    write_heatmap(arguments.output_dir / "field_difference_heatmap.svg", field)
    central_y = write_cross_section(
        arguments.output_dir / "field_central_cross_section.svg", field
    )
    write_summary(arguments.output_dir / "FIELD_COMPARISON_SUMMARY.md", field, central_y)
    print(f"Validated {field.width}x{field.height} field ({len(field.cells)} cells)")
    print(f"Output: {arguments.output_dir.resolve()}")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (OSError, ValueError) as error:
        print(f"Field comparison analysis failed: {error}", file=sys.stderr)
        raise SystemExit(1)
