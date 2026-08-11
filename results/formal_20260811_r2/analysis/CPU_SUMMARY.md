# Interactive CPU scaling summary

> Generated from immutable Release CSV by `tools/analyze_cpu_results.py`. The configurations increase terrain size, spawn rate, and droplet cap together; this is workload scaling, not an isolated resolution experiment.

- Portable CPU description: AMD64 Family 26 Model 68 Stepping 0, AuthenticAMD
- Compiler: MSVC 1944
- Hardware threads reported: 32
- Exact CPU model: see `../HARDWARE_SUPPLEMENT.txt`

| Terrain | Max droplets | Spawn/s | Updates | n | Elapsed median (ms) | Sample SD (ms) | Median droplet steps/s | Max abs mass error | Max relative mass error | Terrain hash |
|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| 64x64 | 256 | 64.000 | 600 | 10 | 2.947 | 0.150 | 1.280e+07 | 5.888e-05 | 2.937e-09 | `cd41e8907ef7ec9a` |
| 128x128 | 1024 | 256.000 | 600 | 10 | 21.540 | 1.866 | 1.325e+07 | 3.159e-04 | 3.940e-09 | `8a7cccc1707f826f` |
| 256x256 | 4096 | 1024.000 | 600 | 10 | 106.531 | 3.943 | 1.636e+07 | 0.003 | 8.980e-09 | `f188c0a0b509bef8` |

## Interpretation

From the smallest to largest combined workload, the median elapsed time increased by 36.14x while executed droplet steps increased by 46.21x. Droplet-step throughput is reported alongside time because the number of live trajectories changes with the workload. All runs retained finite outputs and a very small represented solid-mass error.

The measurements describe the current single-threaded interactive solver. They do not isolate terrain resolution from droplet count, and they do not share the deterministic transition used by the CPU/GPU comparison.

## Raw sources

- `D:/code/vulkan/hydraulic_erosion/results/formal_20260811_r2/cpu_128_1024.csv`
- `D:/code/vulkan/hydraulic_erosion/results/formal_20260811_r2/cpu_256_4096.csv`
- `D:/code/vulkan/hydraulic_erosion/results/formal_20260811_r2/cpu_64_256.csv`
