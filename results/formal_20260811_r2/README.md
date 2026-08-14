# Final formal experiment artifact — 2026-08-11 (r2)

Status: **accepted final retained run**. All benchmark invocations returned zero,
all deterministic comparisons passed `--verify`, all measured repetitions retained
stable per-backend output hashes, and both Vulkan validation paths reported zero
errors. This directory supersedes `formal_20260811_r1`.

## Bound source and environment

- Git revision: `e8f27b5e250083988700985d7c61493869bcc9f1`
- Build: MSVC 19.44, C++20, Release timings; Debug validation separately retained
- CPU: AMD Ryzen 9 9955HX, 16 cores / 32 logical processors
- GPU: NVIDIA GeForce RTX 5060 Laptop GPU, driver 596.49
- OS: Windows 11 build 26200; active power scheme `Turbo`
- Vulkan: instance 1.4.321; device API 1.4.329; benchmark requires Vulkan 1.3
- Protocol: 2 discarded warm-ups and 10 measured repetitions per formal case

`ENVIRONMENT.txt` contains the contemporaneous system and `vulkaninfo --summary`;
`SOURCE_SHA256.txt` binds every project source used by the run even if the Git
working tree later changes. `COMMANDS.txt` records every benchmark invocation.
`PROVENANCE.md` explains the immutable measurement freeze and the separate
post-measurement analysis freeze.

## Experiments and principal results

1. **Interactive CPU workload scaling** — 3 configurations, 30 measured rows,
   600 fixed updates. Median elapsed time increased from 2.947 ms at 64x64 / cap
   256 to 106.531 ms at 256x256 / cap 4096; maximum relative represented
   solid-mass error was 8.980e-9. This is combined workload scaling, not an
   isolated resolution test.
2. **One-factor CPU sensitivity** — baseline plus low/high capacity, erosion,
   deposition, evaporation, and radius: 11 configurations and 110 measured rows.
   Every case retained an identical terrain hash across repetitions. These runs
   show model sensitivity, not calibration to real soil or rainfall.
3. **Matched deterministic CPU/GPU comparison** — 9 configurations and 90
   measured rows. Median CPU/GPU kernel-time ratios were 0.050x–0.065x, so the
   serial, race-free GPU correctness baseline was about 15.5–20.2 times slower
   than the matched CPU reference on this machine. This is an honest negative
   result, not a claim about a future parallel GPU solver.
4. **Numerical agreement** — largest observed height RMSE was 1.15516e-4,
   largest maximum absolute height difference was 0.00315666, and largest
   absolute represented solid-mass error was 0.00127359. The representative
   128x128 / 256-droplet paired field had RMSE 1.89579e-6 and maximum absolute
   difference 8.67844e-5.

## Evidence map

- `cpu_*.csv`: interactive CPU workload rows with stable final-terrain hashes.
- `sensitivity_*.csv`: one-factor model outcomes.
- `gpu_*.csv`: exact 40-column matched-comparison schema, complete solver
  parameters, timing boundaries, accuracy metrics, and CPU/GPU height/state
  FNV-1a-64 hashes.
- `heightfield_128_256_seed77.csv`: 16,384 paired per-cell values exported after
  timing, used for the spatial error figures.
- `analysis/CPU_SUMMARY.md`, `SENSITIVITY_SUMMARY.md`, `SUMMARY.md`, and
  `FIELD_COMPARISON_SUMMARY.md`: generated tables and interpretation boundaries.
- `analysis/*.svg`: publication-ready vector figures; matching PNG files are
  retained visual-QA renders, not independent measurements.
- `logs/ctest_debug.txt`: Debug 4/4, including compute validation.
- `logs/ctest_release.txt`: Release 3/3.
- `logs/gpu_compute_validation_verbose.txt`: explicit `0 error(s), 0 warning(s)`
  compute validation output.
- `logs/renderer_validation_post_cleanup/SUMMARY.txt`: final 240-frame renderer
  smoke after the exception-cleanup hardening, exit 0 and zero validation-error
  matches. `logs/renderer_validation/` retains the immediately preceding pass.
- `logs/installed_gpu_smoke.csv`: installed executable launched without an
  explicit shader path and passed two-repetition verification.
- `logs/installed_renderer_summary.txt`: installed Release application completed
  a 60-frame hidden smoke with executable-relative SDL/shader resources.
- `RAW_SHA256.txt`: raw-input hashes created immediately after the matrix.
- `ANALYSIS_SOURCE_SHA256.txt`: hashes of the four scripts used to create the
  retained tables and figures. This is separate because two presentation-layer
  parser fixes were made after the raw matrix without changing any measurement.
- `BINARY_SHA256.txt`: hashes of the Release timing executables, Debug validation
  executables, installed benchmark, and the exact deterministic SPIR-V copies.
- `ARTIFACT_SHA256.txt`: hashes for all retained files except the manifest itself.

## Reproduce

From the repository root with the Vulkan SDK available:

```powershell
cmake --preset vs2022
cmake --build --preset vs2022-release --parallel
.\tools\run_experiment_matrix.ps1 `
  -Configuration Release `
  -Repetitions 10 `
  -Warmup 2 `
  -OutputDirectory results\new_formal_run

python tools\analyze_gpu_results.py results\new_formal_run --output-dir results\new_formal_run\analysis
python tools\analyze_cpu_results.py results\new_formal_run --output-dir results\new_formal_run\analysis
python tools\analyze_sensitivity_results.py results\new_formal_run --output-dir results\new_formal_run\analysis
python tools\analyze_field_comparison.py results\new_formal_run\heightfield_128_256_seed77.csv --output-dir results\new_formal_run\analysis
```

The runner refuses to overwrite a non-empty directory. Timing runs deliberately
leave validation disabled; correctness validation is performed separately in
Debug so its overhead cannot contaminate the Release measurements.

## Interpretation limits

The deterministic GPU shader executes one invocation and preserves droplet-ID
order. It exists to establish a validated Vulkan baseline and matched numerical
oracle, not GPU parallel speedup. The procedural terrain is not empirical ground
truth, the experiment covers one laptop, and no user study or cross-device study
is claimed. Those limits are carried into the report rather than hidden.
