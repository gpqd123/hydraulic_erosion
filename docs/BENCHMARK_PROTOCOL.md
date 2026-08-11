# Benchmark and Validation Protocol

## Purpose

This protocol separates three questions that must not be conflated:

1. Is the erosion result numerically valid and repeatable?
2. How fast is the CPU implementation for a controlled workload?
3. How does the deterministic GPU correctness baseline compare with its paired CPU reference under equivalent workload and timing boundaries?

The Vulkan renderer is outside the erosion timing intervals. Rendering a CPU-generated terrain does not constitute GPU erosion; the separate `erosion_gpu_benchmark` executable dispatches the deterministic compute shader.

## Controlled inputs

Record and hold constant:

- source revision and Release build configuration;
- terrain source, width, height, and terrain seed;
- simulator seed and fixed timestep;
- update count, spawn rate, and maximum active droplets;
- sediment capacity, erosion, deposition, evaporation, and radius parameters;
- CPU/GPU model, GPU driver, Vulkan SDK, compiler, OS build, and power mode.

Do not compare runs that differ in any controlled input unless that input is the independent variable being studied.

## CPU baseline procedure

1. Configure and build Release:

   ```powershell
   cmake --preset vs2022
   cmake --build --preset vs2022-release
   ctest --preset vs2022-release-tests
   ```

2. Close GPU debuggers and other sustained CPU workloads. Use a stable power mode and allow temperatures to settle.
3. Run at least one untimed warm-up and ten measured repetitions.
4. Preserve the raw CSV. Do not copy values manually into the report.
5. Repeat the full set after changing code, compiler, or hardware.

Suggested scaling matrix:

| Terrain | Maximum droplets | Updates | Warm-up | Repetitions |
|---:|---:|---:|---:|---:|
| 64×64 | 256 | 600 | 1 | 10 |
| 128×128 | 1,024 | 600 | 1 | 10 |
| 256×256 | 4,096 | 600 | 1 | 10 |

Example command from `build/vs2022/runtime/bin/Release`:

```powershell
.\erosion_cpu_benchmark.exe --size 128 --steps 600 `
  --max-droplets 1024 --spawn-rate 200 `
  --terrain-seed 2026 --simulation-seed 7391 `
  --warmup 1 --repetitions 10 --output cpu_128.csv
```

The timed interval contains only repeated calls to `RealtimeErosionSimulator::update`; procedural terrain construction, simulator construction, CSV output, and summary calculation are excluded.

## Required correctness checks

For every configuration, retain at least:

- final terrain mass;
- carried sediment and outflow;
- absolute mass error;
- total eroded and deposited material;
- minimum, maximum, mean, and standard deviation of terrain height;
- deterministic seeds and complete parameter set.

Performance rows containing non-finite output are invalid. Investigate any mass-error change before accepting a speed improvement. A fixed tolerance must be justified relative to terrain mass and numerical precision; do not choose it after seeing the desired result.

## Deterministic GPU verification

Build Release and run the registered integration check before recording timings:

```powershell
cmake --build --preset vs2022-release
ctest --preset vs2022-release-tests -L gpu --output-on-failure
```

CTest passes an absolute path to the generated `erosion_deterministic.comp.spv`, so the verification result does not depend on the caller's working directory. For a reusable CLI run, pass the shader explicitly:

```powershell
$gpuBench = Resolve-Path .\build\vs2022\runtime\bin\Release
& "$gpuBench\erosion_gpu_benchmark.exe" `
  --size 64 --droplets 64 --steps 120 --seed 1 `
  --warmup 1 --repetitions 10 --verify `
  --shader "$gpuBench\shaders\erosion_deterministic.comp.spv" `
  --csv .\build\results\gpu_64.csv
```

The benchmark generates one shared droplet work stream, then runs the deterministic CPU reference and GPU implementation against identical initial height data. `--verify` rejects the run unless:

- a valid positive Vulkan timestamp is available;
- droplets activate, lifecycle steps execute, erosion is positive, and GPU output is non-inert;
- activated-droplet and lifecycle-step counts match exactly;
- height RMSE is at most `1e-3` and maximum absolute difference is at most `1e-2`;
- absolute CPU and GPU solid-mass errors are at most `max(0.01, |initial mass| × 2e-7)`.

This check establishes bounded equivalence for the selected case; it is not a complete parameter sweep and its timing is not a final benchmark result.

The renderer enables Vulkan validation layers in Debug and disables them in Release through `NDEBUG`. Use Debug for development diagnostics and Release for all reported performance measurements.

## CPU/GPU comparison requirements

Both paired backends must use equivalent:

- initial heightfield and seeds or pre-generated droplet inputs;
- physical parameters, timestep, update count, and boundary behaviour;
- erosion/deposition kernel semantics and termination rules;
- output resolution and precision, with any precision difference disclosed.

Report two GPU timing boundaries separately:

1. **Kernel time:** Vulkan timestamp queries around erosion dispatches, converted with the device timestamp period.
2. **End-to-end time:** command preparation, submission, synchronisation, and required transfers, measured from the CPU with `steady_clock`.

Use warm-up dispatches before measurement. Read timestamp queries only after the corresponding fence signals. Never label CPU command-recording duration as GPU time.

Validate CPU/GPU output with quantitative metrics such as heightfield RMSE/MAE, maximum absolute difference, mass error, and aggregate eroded/deposited material. Include representative difference images in the report.

The speedup fields emitted by `erosion_gpu_benchmark` are defined as `CPU/GPU`. A value below `1.0` means the GPU is slower. One exploratory run produced approximately `0.58x` kernel speedup, so the present globally ordered GPU implementation is a negative correctness baseline rather than optimized acceleration. Do not generalize that observation until the full controlled matrix and raw CSV are available. The scientifically useful result at this stage is that a deterministic GPU path can be timed and checked against its paired CPU semantics; optimization remains future work.

## Statistical reporting

For each controlled configuration report:

- number of measured repetitions;
- arithmetic mean and median elapsed time;
- sample standard deviation, minimum, and maximum;
- updates per second and droplet steps per second;
- speedup computed from paired, equivalent CPU and GPU timing boundaries, with values below `1.0` explicitly reported as slowdowns;
- correctness metrics and any excluded run with the exclusion reason.

Use `tools/summarize_benchmark.py` for the standalone CPU benchmark CSV. The paired GPU CSV has a different schema; retain it raw and use an analysis script that groups by device, dimensions, droplets, steps, seed, and build configuration. Verify all grouping columns before reporting an aggregate.

## Evidence retention

Keep the following together under a dated results directory:

- raw CSV files (immutable after capture);
- summary CSV and plotting script/output;
- configure, build, and test logs;
- hardware/driver metadata and source revision;
- screenshots or captured output used in the report;
- a short README stating the exact commands used.
