# Benchmark and Validation Protocol

## Purpose

This protocol separates three questions that must not be conflated:

1. Is the erosion result numerically valid and repeatable?
2. How fast is the CPU implementation for a controlled workload?
3. How does the deterministic GPU correctness baseline compare with its paired CPU reference under equivalent workload and timing boundaries?

The Vulkan renderer is outside the erosion timing intervals. Rendering a CPU-generated terrain does not constitute GPU erosion; the separate `erosion_gpu_benchmark` executable dispatches the deterministic compute shader.

The accepted execution environment is Vulkan 1.3 or newer; the erosion compute shader is compiled for Vulkan 1.3 / SPIR-V 1.6. The final retained application of this protocol is [`../results/formal_20260811_r2`](../results/formal_20260811_r2), bound to Git revision `e8f27b5`.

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
  --csv .\build\results\gpu_64.csv `
  --field-csv .\build\results\gpu_64_field.csv
```

The benchmark generates one shared droplet work stream, then runs the deterministic CPU reference and GPU implementation against identical initial height data. `--verify` rejects the run unless:

- a valid positive Vulkan timestamp is available;
- droplets activate, lifecycle steps execute, erosion is positive, and GPU output is non-inert;
- activated-droplet and lifecycle-step counts match exactly;
- height RMSE is at most `1e-3` and maximum absolute difference is at most `1e-2`;
- absolute CPU and GPU solid-mass errors are at most `max(0.01, |initial mass| × 2e-7)`; and
- CPU and GPU height/state FNV-1a-64 hashes remain stable across measured repetitions within each backend. CPU and GPU hashes need not equal each other.

The main output uses an exact 40-column schema containing both timing boundaries, complete solver parameters, fixed step, computed spawn policy/rate, accuracy/mass metrics, the named hash algorithm, and four final output hashes. `--field-csv` writes the last measured field after timing for spatial difference analysis.

The renderer enables validation layers in Debug and disables them in Release through `NDEBUG`. The benchmark separately supports opt-in `--validation`, which checks availability of `VK_LAYER_KHRONOS_validation` and `VK_EXT_debug_utils`, reports messages, and makes `--verify --validation` fail on any validation error. Use Debug validation separately and Release without validation for all reported performance measurements.

The retained r2 evidence records compute validation `0 error(s), 0 warning(s)`, a 240-frame renderer validation smoke with zero errors, Debug CTest 4/4, Release CTest 3/3, and a successful installed-tree GPU verification run.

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

The speedup fields emitted by `erosion_gpu_benchmark` are defined as `CPU/GPU`. A value below `1.0` means the GPU is slower. In the retained r2 matrix, all 9 configurations (90 rows) had median kernel ratios below parity: `0.050x–0.065x`, equivalent to the serial GPU baseline being approximately 15.5–20.2 times slower than its matched CPU reference on the declared laptop. Zero of nine configurations accelerated. This is a final negative result for the globally ordered correctness baseline, not a claim about a future parallel kernel or other hardware.

Across that matrix, the largest height RMSE was `1.15516e-4`, largest maximum absolute height difference `0.00315666`, and largest absolute represented solid-mass error `0.00127359`. The representative field export had RMSE `1.8957885e-6` and maximum difference `8.6784363e-5`. The separate retained datasets contain 30 interactive CPU rows and 110 one-factor sensitivity rows; sensitivity demonstrates response to parameters, not calibration to physical terrain.

## Statistical reporting

For each controlled configuration report:

- number of measured repetitions;
- arithmetic mean and median elapsed time;
- sample standard deviation, minimum, and maximum;
- updates per second and droplet steps per second;
- speedup computed from paired, equivalent CPU and GPU timing boundaries, with values below `1.0` explicitly reported as slowdowns;
- correctness metrics and any excluded run with the exclusion reason.

Regenerate the retained analyses from the repository root with:

```powershell
python tools\analyze_gpu_results.py results\formal_20260811_r2 --output-dir results\formal_20260811_r2\analysis
python tools\analyze_cpu_results.py results\formal_20260811_r2 --output-dir results\formal_20260811_r2\analysis
python tools\analyze_sensitivity_results.py results\formal_20260811_r2 --output-dir results\formal_20260811_r2\analysis
python tools\analyze_field_comparison.py results\formal_20260811_r2\heightfield_128_256_seed77.csv --output-dir results\formal_20260811_r2\analysis
```

The GPU analyzer requires the exact 40-column schema and stable per-backend hashes. Preserve the environment, commands, source revision, validation logs, and raw manifests beside the CSVs because validation mode, warm-up count, compiler/OS/driver, and power state are not all encoded in each row.

## Evidence retention

Keep the following together under a dated results directory:

- raw CSV files (immutable after capture);
- summary CSV and plotting script/output;
- configure, build, and test logs;
- hardware/driver metadata and source revision;
- screenshots or captured output used in the report;
- a short README stating the exact commands used.
