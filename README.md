# Droplet-Based Terrain Erosion Simulator

A deterministic droplet-based hydraulic erosion project with a CPU simulator, Vulkan 1.3 renderer, ImGui controls, a deterministic Vulkan compute correctness baseline, and reusable CPU/GPU benchmark executables.

`erosion_gpu_benchmark` performs a paired deterministic CPU-reference/GPU comparison and `--verify` enforces numerical, lifecycle, mass, timestamp, non-inert-output, and within-backend hash-repeatability checks. It is intentionally a globally ordered correctness baseline, not an optimized parallel algorithm. The accepted formal evidence is [`results/formal_20260811_r2`](results/formal_20260811_r2) at Git revision `e8f27b5`: across 9 configurations and 90 rows, median `CPU/GPU` kernel ratios were `0.050x–0.065x` (0/9 accelerated), so this serial GPU baseline was approximately 15.5–20.2 times slower than its matched CPU reference. This negative result must not be generalized to a future parallel solver.

## Requirements

- Windows 10 or 11 with a Vulkan 1.3-capable GPU and driver.
- Visual Studio 2022 with the **Desktop development with C++** workload.
- CMake 3.25 or newer.
- Vulkan SDK with `glslangValidator` available through `VULKAN_SDK` or `PATH`.

The C++ libraries used by the project are vendored under `third_party`; configuration does not download packages. See [docs/THIRD_PARTY.md](docs/THIRD_PARTY.md) for attribution and provenance notes.

## Configure, build, and test

Run these commands from the repository root in PowerShell:

```powershell
cmake --preset vs2022
cmake --build --preset vs2022-debug
ctest --preset vs2022-debug-tests
```

For the configuration used for performance measurements:

```powershell
cmake --build --preset vs2022-release
ctest --preset vs2022-release-tests
```

The equivalent one-command workflows are:

```powershell
cmake --workflow --preset vs2022-debug-ci
cmake --workflow --preset vs2022-release-ci
```

Configuration fails immediately if Vulkan or `glslangValidator` is unavailable. Building `hydraulic_erosion` always builds the `Shaders` target first. Every `.glsl` include is tracked as a shader dependency, so changing shared uniforms regenerates the affected runtime SPIR-V set.

## Run the simulator

The generated runtime tree is deliberately kept inside the build directory:

```text
build/vs2022/runtime/
├── shaders/                canonical generated SPIR-V used by CTest
└── bin/
    ├── Debug/
    │   ├── shaders/        executable-relative staged SPIR-V
    │   └── assets/         optional executable-relative heightmaps
    └── Release/            same layout, optimized binaries
```

The renderer resolves `shaders/` and `assets/` from the executable directory first, with working-directory fallbacks for development. It can therefore be launched directly from the repository root:

```powershell
.\build\vs2022\runtime\bin\Debug\hydraulic_erosion.exe
```

Controls exposed by the ImGui panel include pause/resume, simulation speed, rain rate, active-droplet limit, terrain reset, sediment capacity, erosion/deposition/evaporation rates, and erosion radius. Right-click toggles the orbit camera; the mouse wheel zooms.

If `assets/heightmap.pgm` is present at configure time, it is staged into the runtime tree. Without it, the application uses the fixed-seed procedural terrain. The loader currently supports P2 and P5 PGM files.

## Headless CPU benchmark

`erosion_cpu_benchmark` links only the erosion core; it does not create a window or Vulkan device. It recreates the terrain and simulator for each run, uses fixed seeds and a fixed timestep, excludes terrain construction from the timed interval, and writes one CSV row per measured repetition.

Example Release baseline:

```powershell
Push-Location .\build\vs2022\runtime\bin\Release
.\erosion_cpu_benchmark.exe `
  --size 128 `
  --steps 600 `
  --max-droplets 1024 `
  --spawn-rate 200 `
  --terrain-seed 2026 `
  --simulation-seed 7391 `
  --warmup 1 `
  --repetitions 10 `
  --output ..\..\..\..\results\cpu_128.csv
Pop-Location
```

Use `--help` for all parameters. Use `--append` only when intentionally adding compatible rows to an existing dataset; otherwise the output is replaced. The CSV records:

- build type, compiler, operating system, CPU description, and hardware thread count;
- terrain size, seeds, timestep, update count, droplet limit, and all erosion parameters;
- wall-clock time, update and droplet-step throughput;
- spawned droplets, erosion/deposition/outflow, terrain statistics, and mass error.

Summarise repeated runs with the standard-library-only helper:

```powershell
python .\tools\summarize_benchmark.py `
  .\results\cpu_128.csv `
  --output .\results\cpu_128_summary.csv
```

The smoke benchmark registered with CTest checks that the executable runs and emits valid CSV; it is not a performance result. Follow [docs/BENCHMARK_PROTOCOL.md](docs/BENCHMARK_PROTOCOL.md) before using numbers in a report.

## Deterministic GPU verification baseline

`erosion_gpu_benchmark` creates one Vulkan compute context and runs the same pre-generated droplet stream through the deterministic CPU reference and GPU backend. The paired CPU implementation belongs to `gpu_erosion.*`; it is intentionally separate from `RealtimeErosionSimulator` so both comparison sides consume identical spawn positions and ticks.

Run the small registered correctness check with:

```powershell
ctest --preset vs2022-release-tests -L gpu --output-on-failure
```

Run a measured Release comparison explicitly from the repository root:

```powershell
$gpuBench = Resolve-Path .\build\vs2022\runtime\bin\Release
& "$gpuBench\erosion_gpu_benchmark.exe" `
  --size 64 `
  --droplets 64 `
  --steps 120 `
  --seed 1 `
  --warmup 1 `
  --repetitions 10 `
  --verify `
  --shader "$gpuBench\shaders\erosion_deterministic.comp.spv" `
  --csv .\build\results\gpu_64.csv `
  --field-csv .\build\results\gpu_64_field.csv
```

The executable also finds `shaders/erosion_deterministic.comp.spv` when launched with its executable directory as the working directory. Passing `--shader` is preferred for automated evidence because it makes the exact binary unambiguous.

`--verify` requires all of the following:

- a valid, positive Vulkan timestamp duration;
- activated droplets, executed droplet steps, erosion, and a changed heightfield;
- identical CPU/GPU activated-droplet and lifecycle-step counts;
- heightfield RMSE no greater than `1e-3` and maximum absolute difference no greater than `1e-2`;
- CPU and GPU solid-mass error within `max(0.01, |initial mass| × 2e-7)`; and
- stable CPU and GPU height/state FNV-1a-64 hashes across measured repetitions within each backend.

The exact 40-column CSV separates CPU compute time, GPU timestamp kernel time, and both end-to-end times; it also records the fixed step, computed spawn policy/rate, every solver parameter, hash algorithm, and four final height/state hashes. Its `kernel_speedup` and `end_to_end_speedup` fields are `CPU/GPU`; values below `1.0` mean the GPU path is slower. `--field-csv` optionally exports the final measured repetition as `x,y,initial_height,cpu_height,gpu_height,gpu_minus_cpu` after all timed intervals. `--validation` explicitly enables `VK_LAYER_KHRONOS_validation` and `VK_EXT_debug_utils`; use it for Debug correctness checks, never Release timing.

## Accepted formal evidence and analysis

[`results/formal_20260811_r2/README.md`](results/formal_20260811_r2/README.md) is the accepted final retained run and supersedes r1. It contains 30 interactive CPU scaling rows, 110 one-factor sensitivity rows, 90 paired GPU rows, raw hashes, environment/command manifests, a representative field export, and generated figures. The paired matrix observed maximum height RMSE `1.15516e-4`, maximum absolute height difference `0.00315666`, and maximum absolute represented solid-mass error `0.00127359`. The representative 128×128/256-droplet field had RMSE `1.8957885e-6` and maximum absolute difference `8.6784363e-5`.

The retained correctness evidence records Debug CTest 4/4, Release CTest 3/3, compute validation `0 error(s), 0 warning(s)`, a 240-frame renderer run with zero validation errors, and successful execution from the installed runtime tree. Regenerate the four analyses with:

```powershell
python tools\analyze_gpu_results.py results\formal_20260811_r2 --output-dir results\formal_20260811_r2\analysis
python tools\analyze_cpu_results.py results\formal_20260811_r2 --output-dir results\formal_20260811_r2\analysis
python tools\analyze_sensitivity_results.py results\formal_20260811_r2 --output-dir results\formal_20260811_r2\analysis
python tools\analyze_field_comparison.py results\formal_20260811_r2\heightfield_128_256_seed77.csv --output-dir results\formal_20260811_r2\analysis
```

## Install a runnable tree

Build before installing so generated shaders exist:

```powershell
cmake --build --preset vs2022-release
cmake --install .\build\vs2022 --config Release
```

The preset installs under `build/install` with this layout:

```text
build/install/
├── shaders/                 optional installed GLSL development sources
└── bin/Release/
    ├── hydraulic_erosion.exe
    ├── erosion_cpu_benchmark.exe
    ├── erosion_gpu_benchmark.exe
    ├── SDL2.dll
    ├── shaders/             runtime SPIR-V
    └── assets/              optional heightmaps
```

Runtime resources are installed beside the executables, so the application uses executable-relative lookup. The GPU benchmark accepts an explicit installed shader path when used in automation.

## Repository layout

- `src/`: erosion core tests, renderer, GUI, and application entry point.
- `shared/`: Vulkan buffer, image, descriptor, pipeline, and camera support.
- `shaders/`: GLSL shader sources; SPIR-V is generated into the runtime tree.
- `benchmarks/`: reusable CPU/GPU benchmark targets, CPU CLI source, and CTest registration.
- `tools/`: experiment post-processing helpers.
- `docs/`: benchmark protocol, third-party attribution, and assessment material.
- `third_party/`: vendored dependencies.

## Reproducibility checklist

Before recording results:

1. Record the source revision. If this copy has no valid Git history, initialise version control and tag the exact measured revision; do not reconstruct fictitious history.
2. Use a Release build and retain the complete CMake configure/build log.
3. Record CPU, GPU, driver, Vulkan SDK, compiler, OS, and power-mode details.
4. Keep seeds, timestep, terrain, parameters, warm-up count, and repetition count fixed.
5. Preserve raw CSV files unchanged and generate tables/plots from copies.
6. Report correctness metrics alongside speed, especially mass error and result similarity.

## Known scope and limitations

- The CPU benchmark and paired GPU benchmark exercise different CPU implementations/workload contracts; CPU/GPU speedup must come from the paired measurements inside `erosion_gpu_benchmark`, not by dividing unrelated CSV rows.
- The GPU implementation is a deterministic, globally ordered correctness baseline. The retained `0.050x–0.065x` kernel ratios are an honest slowdown for this serial design on one laptop, not evidence against parallel GPU erosion generally.
- The r2 result is final for the declared revision, machine, workload matrix, and timing boundaries only; it is not a cross-device or physical-validity claim.
- The supplied CMake preset targets Windows/Visual Studio 2022 only, although much of the CMake and benchmark code is portable.
- Renderer shader/heightmap lookup is executable-relative first; the GPU CLI additionally supports explicit `--shader` for automation.
- Renderer validation layers and the benchmark's opt-in `--validation` mode are correctness tools. Performance evidence uses Release with validation disabled.
- Benchmark CSV is evidence infrastructure, not an automatic scientific conclusion; control thermals, background load, and hardware configuration.
- The project does not yet declare a repository-level redistribution license. Third-party licences still apply independently.

The current Chinese rubric-oriented evaluation is
[docs/COMP5200M_FINAL_EVALUATION_ZH.md](docs/COMP5200M_FINAL_EVALUATION_ZH.md).
The earlier [baseline assessment](docs/COMP5200M_PROJECT_ASSESSMENT_ZH.md) is
retained only to show what changed.
