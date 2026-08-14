# Deterministic CPU/GPU benchmark summary

> Generated directly from the listed immutable CSV inputs by `tools/analyze_gpu_results.py`. The GPU implementation is a serial, race-free correctness baseline, not an optimized parallel solver.

- Device(s): NVIDIA GeForce RTX 5060 Laptop GPU
- Configurations: 9
- Raw CSV files: 9
- Schema: `gpu_erosion_benchmark_v2_40_columns` (40 exact columns)
- Complete parameter profiles: 4
- Files with at least two repetitions and stable per-backend hashes: 9/9
- Largest observed height RMSE: 0.000115516
- Largest observed maximum height difference: 0.00315666
- Largest absolute represented solid-mass error: 0.00127359

| Terrain | Droplets | Steps | n | CPU kernel median (ms) | GPU kernel median (ms) | CPU/GPU kernel ratio | CPU/GPU end-to-end ratio | RMSE | Max abs diff |
|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 32x32 | 64 | 120 | 10 | 1.0200 | 17.5032 | 0.0598x | 0.0547x | 1.155e-04 | 0.0032 |
| 64x64 | 64 | 120 | 10 | 1.1732 | 22.3398 | 0.0518x | 0.0451x | 1.646e-06 | 2.003e-05 |
| 64x64 | 64 | 120 | 10 | 1.0991 | 21.2840 | 0.0557x | 0.0508x | 1.625e-06 | 2.193e-05 |
| 64x64 | 64 | 120 | 10 | 1.1751 | 20.2458 | 0.0635x | 0.0604x | 1.446e-06 | 2.670e-05 |
| 128x128 | 16 | 120 | 10 | 0.2438 | 3.6941 | 0.0645x | 0.0481x | 2.774e-07 | 7.629e-06 |
| 128x128 | 64 | 120 | 10 | 1.0042 | 19.9427 | 0.0496x | 0.0444x | 6.184e-07 | 1.144e-05 |
| 128x128 | 256 | 120 | 10 | 4.0250 | 59.0630 | 0.0631x | 0.0616x | 1.896e-06 | 8.678e-05 |
| 128x128 | 1024 | 120 | 10 | 15.8741 | 295.9103 | 0.0579x | 0.0577x | 7.054e-06 | 4.578e-04 |
| 256x256 | 64 | 120 | 10 | 0.9611 | 15.7622 | 0.0613x | 0.0580x | 2.954e-07 | 1.335e-05 |

## Interpretation boundary

The median kernel ratio ranged from 0.050x to 0.065x; 0 of 9 configurations had a ratio above 1.0. A value below 1.0 means that the deterministic GPU kernel was slower than its matched CPU reference. The end-to-end ratio ranged from 0.044x to 0.062x.

These ratios answer the cost-of-determinism question for this implementation and machine only. They are not evidence about a future parallel kernel or other hardware. Numerical agreement and mass accounting are reported independently from speed.

## Schema, hash, and validation audit

Every accepted input matched the exact 40-column schema, supplied all solver parameters, and used the declared FNV-1a-64 field-order hash. CPU height/state hashes and GPU height/state hashes were required to remain stable across repetitions within each file. CPU hashes are deliberately not required to equal GPU hashes because bounded floating-point differences are expected.

| Raw source | Rows | Repetitions | Repeatability exercised |
|---|---:|---:|:---:|
| `D:/code/vulkan/hydraulic_erosion/results/formal_20260811_r2/gpu_128_1024_120_seed77.csv` | 10 | 0–9 | yes |
| `D:/code/vulkan/hydraulic_erosion/results/formal_20260811_r2/gpu_128_16_120_seed77.csv` | 10 | 0–9 | yes |
| `D:/code/vulkan/hydraulic_erosion/results/formal_20260811_r2/gpu_128_256_120_seed77.csv` | 10 | 0–9 | yes |
| `D:/code/vulkan/hydraulic_erosion/results/formal_20260811_r2/gpu_128_64_120_seed77.csv` | 10 | 0–9 | yes |
| `D:/code/vulkan/hydraulic_erosion/results/formal_20260811_r2/gpu_256_64_120_seed77.csv` | 10 | 0–9 | yes |
| `D:/code/vulkan/hydraulic_erosion/results/formal_20260811_r2/gpu_32_64_120_seed77.csv` | 10 | 0–9 | yes |
| `D:/code/vulkan/hydraulic_erosion/results/formal_20260811_r2/gpu_64_64_120_seed1.csv` | 10 | 0–9 | yes |
| `D:/code/vulkan/hydraulic_erosion/results/formal_20260811_r2/gpu_64_64_120_seed2026.csv` | 10 | 0–9 | yes |
| `D:/code/vulkan/hydraulic_erosion/results/formal_20260811_r2/gpu_64_64_120_seed77.csv` | 10 | 0–9 | yes |

### GPU validation and schema caveats

- The CSV does not record whether Vulkan validation was enabled or the validation warning/error counts. Performance runs should remain validation-off; a separate retained Debug validation log is required evidence.
- Warm-up count, build configuration, source revision, OS/compiler, driver version, and power state are not encoded in this CSV and must come from the companion commands/environment manifest.
- Final hashes establish within-file repeatability only. Cross-process, cross-build, and cross-device repeatability require explicit comparison of separately retained files.
- The schema stores final height/state hashes, not the initial-field/work-stream hashes or per-cell differences. Use the optional field CSV for a difference map.
- Numerical agreement is not ground-truth or physical validation.

## Raw sources

- `D:/code/vulkan/hydraulic_erosion/results/formal_20260811_r2/gpu_128_1024_120_seed77.csv`
- `D:/code/vulkan/hydraulic_erosion/results/formal_20260811_r2/gpu_128_16_120_seed77.csv`
- `D:/code/vulkan/hydraulic_erosion/results/formal_20260811_r2/gpu_128_256_120_seed77.csv`
- `D:/code/vulkan/hydraulic_erosion/results/formal_20260811_r2/gpu_128_64_120_seed77.csv`
- `D:/code/vulkan/hydraulic_erosion/results/formal_20260811_r2/gpu_256_64_120_seed77.csv`
- `D:/code/vulkan/hydraulic_erosion/results/formal_20260811_r2/gpu_32_64_120_seed77.csv`
- `D:/code/vulkan/hydraulic_erosion/results/formal_20260811_r2/gpu_64_64_120_seed1.csv`
- `D:/code/vulkan/hydraulic_erosion/results/formal_20260811_r2/gpu_64_64_120_seed2026.csv`
- `D:/code/vulkan/hydraulic_erosion/results/formal_20260811_r2/gpu_64_64_120_seed77.csv`
