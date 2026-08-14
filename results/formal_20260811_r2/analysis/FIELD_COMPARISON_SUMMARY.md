# Field comparison summary

> Generated from the validated `--field-csv` input by `tools/analyze_field_comparison.py`.

- Source: `D:/code/vulkan/hydraulic_erosion/results/formal_20260811_r2/heightfield_128_256_seed77.csv`
- Validated rectangle: 128×128 (16384 unique cells)
- Difference identity tolerance: abs=1e-12, rel=1e-12
- Central cross-section: y=64

| Metric | Value |
|---|---:|
| Height RMSE | 1.8957885e-06 |
| Height MAE | 4.8999209e-07 |
| Mean signed GPU−CPU | 2.910383e-09 |
| Maximum absolute difference | 8.6784363e-05 at (70, 49) |
| Cells with non-zero bit-level value difference | 3219 |
| Initial height sum | 237568 |
| CPU height sum | 237553.88 |
| GPU height sum | 237553.88 |
| GPU−CPU height-sum difference | 4.7683716e-05 |

## Figures

- [Signed difference heatmap](field_difference_heatmap.svg)
- [Central row comparison](field_central_cross_section.svg)

## Interpretation boundary

The heatmap scale is normalized to the largest absolute difference and can make small errors visually prominent. These plots test paired numerical agreement; they are not terrain ground truth and do not establish physical realism.
