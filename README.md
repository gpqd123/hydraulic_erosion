# Droplet-Based Terrain Erosion Simulator

A deterministic droplet-based hydraulic erosion project with a CPU simulator, Vulkan 1.3 renderer, ImGui controls, a deterministic Vulkan compute correctness baseline, and reusable CPU/GPU benchmark executables.

`erosion_gpu_benchmark` now performs a paired deterministic CPU-reference/GPU comparison and `--verify` enforces numerical, lifecycle, mass, timestamp, and non-inert-output checks. It is intentionally a globally ordered correctness baseline, not an optimized parallel algorithm. An exploratory run reported roughly `0.58x` kernel speedup (CPU time divided by GPU time), which means the GPU baseline was slower, not accelerated. Do not turn that observation into a final performance claim until the raw experiment matrix in [docs/BENCHMARK_PROTOCOL.md](docs/BENCHMARK_PROTOCOL.md) has been run and retained.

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
  --csv .\build\results\gpu_64.csv
```

The executable also finds `shaders/erosion_deterministic.comp.spv` when launched with its executable directory as the working directory. Passing `--shader` is preferred for automated evidence because it makes the exact binary unambiguous.

`--verify` requires all of the following:

- a valid, positive Vulkan timestamp duration;
- activated droplets, executed droplet steps, erosion, and a changed heightfield;
- identical CPU/GPU activated-droplet and lifecycle-step counts;
- heightfield RMSE no greater than `1e-3` and maximum absolute difference no greater than `1e-2`;
- CPU and GPU solid-mass error within `max(0.01, |initial mass| × 2e-7)`.

The CSV separates CPU compute time, GPU timestamp kernel time, and both end-to-end times. Its `kernel_speedup` and `end_to_end_speedup` fields are `CPU/GPU`; values below `1.0` mean the GPU path is slower. The currently observed approximately `0.58x` kernel result is therefore a useful negative baseline demonstrating correctness and profiling discipline, not optimized GPU acceleration.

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
- The GPU implementation is a deterministic, globally ordered correctness baseline. Its exploratory approximately `0.58x` kernel speedup is negative and must not be described as acceleration.
- No final performance conclusion is supported until the full controlled matrix, repetitions, raw CSV, hardware metadata, and statistical summary are retained.
- The supplied CMake preset targets Windows/Visual Studio 2022 only, although much of the CMake and benchmark code is portable.
- Renderer shader/heightmap lookup is executable-relative first; the GPU CLI additionally supports explicit `--shader` for automation.
- Renderer validation layers are enabled in Debug and disabled in Release through `NDEBUG`. Performance evidence must use Release.
- Benchmark CSV is evidence infrastructure, not an automatic scientific conclusion; control thermals, background load, and hardware configuration.
- The project does not yet declare a repository-level redistribution license. Third-party licences still apply independently.

The Chinese rubric-oriented gap analysis is in [docs/COMP5200M_PROJECT_ASSESSMENT_ZH.md](docs/COMP5200M_PROJECT_ASSESSMENT_ZH.md).
