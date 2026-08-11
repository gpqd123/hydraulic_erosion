# Deterministic CPU/GPU benchmark summary

> Generated directly from the listed immutable CSV inputs by `tools/analyze_gpu_results.py`. The GPU implementation is a serial, race-free correctness baseline, not an optimized parallel solver.

- Device(s): NVIDIA GeForce RTX 5060 Laptop GPU
- Configurations: 7
- Raw CSV files: 7
- Largest observed height RMSE: 0.000115516
- Largest observed maximum height difference: 0.00315666
- Largest absolute represented solid-mass error: 0.00127359

| Terrain | Droplets | Steps | n | CPU kernel median (ms) | GPU kernel median (ms) | CPU/GPU kernel ratio | CPU/GPU end-to-end ratio | RMSE | Max abs diff |
|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 32x32 | 64 | 120 | 10 | 2.6083 | 15.0896 | 0.1711x | 0.1514x | 1.155e-04 | 0.0032 |
| 64x64 | 64 | 120 | 10 | 2.7868 | 16.1300 | 0.1728x | 0.1560x | 1.625e-06 | 2.193e-05 |
| 128x128 | 16 | 120 | 10 | 0.5988 | 3.6648 | 0.1635x | 0.1133x | 2.774e-07 | 7.629e-06 |
| 128x128 | 64 | 120 | 10 | 2.3551 | 13.9365 | 0.1690x | 0.1483x | 6.184e-07 | 1.144e-05 |
| 128x128 | 256 | 120 | 10 | 9.5454 | 55.6698 | 0.1697x | 0.1636x | 1.896e-06 | 8.678e-05 |
| 128x128 | 1024 | 120 | 10 | 39.9038 | 227.3739 | 0.1755x | 0.1735x | 7.054e-06 | 4.578e-04 |
| 256x256 | 64 | 120 | 10 | 2.3838 | 14.8068 | 0.1610x | 0.1459x | 2.954e-07 | 1.335e-05 |

## Interpretation boundary

The median kernel ratio ranged from 0.161x to 0.176x; 0 of 7 configurations had a ratio above 1.0. A value below 1.0 means that the deterministic GPU kernel was slower than its matched CPU reference. The end-to-end ratio ranged from 0.113x to 0.174x.

These ratios answer the cost-of-determinism question for this implementation and machine only. They are not evidence about a future parallel kernel or other hardware. Numerical agreement and mass accounting are reported independently from speed.

## Raw sources

- `D:/code/vulkan/hydraulic_erosion/results/formal_20260811_r1/gpu_128_1024_120.csv`
- `D:/code/vulkan/hydraulic_erosion/results/formal_20260811_r1/gpu_128_16_120.csv`
- `D:/code/vulkan/hydraulic_erosion/results/formal_20260811_r1/gpu_128_256_120.csv`
- `D:/code/vulkan/hydraulic_erosion/results/formal_20260811_r1/gpu_128_64_120.csv`
- `D:/code/vulkan/hydraulic_erosion/results/formal_20260811_r1/gpu_256_64_120.csv`
- `D:/code/vulkan/hydraulic_erosion/results/formal_20260811_r1/gpu_32_64_120.csv`
- `D:/code/vulkan/hydraulic_erosion/results/formal_20260811_r1/gpu_64_64_120.csv`
