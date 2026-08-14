# Validation and evaluation plan

## 1. Purpose and status

This document maps the project requirements and research questions to automated
checks, formal experiments, retained artifacts and explicit acceptance criteria.
It consolidates `docs/methodology/REQUIREMENTS_AND_RISKS.md` and
`docs/BENCHMARK_PROTOCOL.md`.

The accepted final evidence package is `results/formal_20260811_r2`, bound to Git
revision `e8f27b5e250083988700985d7c61493869bcc9f1`. The earlier r1 directory is a
superseded pilot retained only as an audit trail; its timings must not be combined
with r2.

The plan supports four research questions:

- **RQ1 — correctness:** finite state, represented solid-mass accounting and
  repeatability;
- **RQ2 — numerical relationship:** bounded CPU/GPU agreement under matched
  semantics;
- **RQ3 — performance:** interactive CPU workload scaling and matched CPU/GPU
  timing on a declared machine; and
- **RQ4 — design trade-off:** the measured cost of global deterministic ordering
  and the semantic changes required for future GPU parallelism.

## 2. Evidence rules

1. Bind every formal run to its source, binaries, shader, commands and environment.
2. Predeclare configurations, metrics, tolerances and exclusions before examining
   the desired result.
3. Preserve raw output. Summaries and figures are derived artifacts and identify
   their inputs and analysis code.
4. Use Debug with validation for diagnostic cleanliness; use Release with
   validation disabled for timing.
5. Treat CTest benchmark cases as execution/verification smokes, not performance
   measurements.
6. Calculate CPU/GPU ratios only inside the matched benchmark. The interactive CPU
   simulator uses a different workload contract.
7. Report the tested domain. A passing matrix is not proof for every parameter,
   terrain, compiler, driver or device.
8. Treat screenshots as presentation evidence, not numerical or physical
   validation.
9. Retain negative and failed results with explanations. Never silently remove an
   inconvenient configuration.

## 3. Final retained evidence snapshot

| Evidence | Retained result | What it establishes | Boundary |
|---|---|---|---|
| CPU unit/invariant suite | Debug and Release pass | Analytic sampling, deterministic procedural terrain, P2/P5 input, parameter validation, fixed-tick partitioning, reset, dynamic cap, minimum terrain, outflow, finite/non-negative state and mass accounting pass selected cases. | Not exhaustive over every legal parameter combination. |
| Debug CTest | 4/4 | CPU unit, CPU harness, paired GPU verification and explicit compute validation all pass. | Diagnostic build; not timing evidence. |
| Release CTest | 3/3 | CPU unit, CPU harness and paired GPU verification pass in the timing configuration. | Smoke workloads; not the formal timing matrix. |
| Compute validation | 0 errors, 0 warnings; verification passed | Headless Vulkan compute executes with the Khronos validation layer and passes numerical/readback/hash gates. | One Debug smoke configuration. |
| Interactive CPU scaling | 3 configurations, 30 rows | Combined workload timings, throughput, finite output, mass error and stable terrain hashes. | Terrain size, spawn rate and cap change together. |
| CPU sensitivity | 11 configurations, 110 rows | One-factor responses for capacity, erosion, deposition, evaporation and radius; stable hash per case. | One synthetic terrain; no interactions or calibration. |
| Paired CPU/GPU matrix | 9 configurations, 90 rows | Complete 40-column parameter schema, valid timestamps, numerical/mass/lifecycle gates and stable per-backend height/droplet hashes. | One laptop; three seeds only at one workload; globally ordered GPU baseline. |
| Representative full field | 128 x 128, 16,384 cells | Per-cell initial/CPU/GPU values, difference heatmap and central cross-section. | One representative case, not the largest-error case. |
| Renderer post-cleanup validation | 240 frames, exit 0, zero validation-error matches | Final interactive graphics path passes the finite validation smoke. | Resize/minimize stress is not included. |
| Installed GPU benchmark | Two verified repetitions without explicit shader path | Packaged benchmark and shader discovery work outside the build-tree invocation. | One installed environment. |
| Installed renderer | 60 frames, exit 0 | Packaged interactive executable launches and completes a finite run. | No separate installed-path validation-layer count is claimed. |

Exact retained locations include:

- `results/formal_20260811_r2/logs/ctest_debug.txt`;
- `results/formal_20260811_r2/logs/ctest_release.txt`;
- `results/formal_20260811_r2/logs/gpu_compute_validation_verbose.txt`;
- `results/formal_20260811_r2/logs/renderer_validation_post_cleanup/SUMMARY.txt`;
- `results/formal_20260811_r2/logs/installed_gpu_smoke.csv`; and
- `results/formal_20260811_r2/logs/installed_renderer_summary.txt`.

## 4. Logical automated-test inventory

| ID | Implementation/evidence | Primary acceptance condition | RQ / requirement |
|---|---|---|---|
| T-CPU-01 | Sampling and deterministic terrain in `src/terrain_erosion_tests.cpp` | Analytic height/gradient values match; equal seeds reproduce terrain. | RQ1; FR-01; NFR-04 |
| T-CPU-02 | PGM input tests | P2/P5, 8/16-bit and CRLF decode; truncation, range and header errors fail clearly. | FR-01; NFR-09 |
| T-CPU-03 | Parameter/time validation | Legal finite inputs are normalized as documented; non-finite and invalid values are rejected. | NFR-02; NFR-09 |
| T-CPU-04 | Fixed-tick partition and reset | Equal simulated duration under selected frame partitions gives equal state; reset reproduces state/RNG. | RQ1; FR-07; NFR-03/04 |
| T-CPU-05 | Dynamic-cap ledger | Reducing future live capacity does not discard active sediment or break the ledger. | RQ1; NFR-01 |
| T-CPU-06 | Minimum terrain and outflow | Minimum supported terrain remains finite; boundary sediment enters outflow and the ledger closes. | RQ1; FR-02; NFR-01/02 |
| T-CPU-07 | Realtime regression | Simulation is non-inert, finite/non-negative and mass-accounted. | RQ1; FR-02; NFR-01/02 |
| T-CPU-08 | CPU benchmark smoke | Small fixed workload terminates and writes the expected CSV. | FR-04/06; NFR-06 |
| T-GPU-01 | Paired compute verification | Non-inert dispatch; positive timestamp; lifecycle match; bounded RMSE/max error/mass; stable hashes. | RQ1/02; FR-03/04/06; NFR-01/02/04/05 |
| T-GPU-02 | Debug compute validation | `--verify --validation` exits 0 with zero errors and warnings. | NFR-05/09 |
| T-RENDER-01 | Finite renderer validation | 240 frames exit 0 with zero validation-error matches. | FR-05; NFR-05/09 |
| T-PACKAGE-01 | Installed benchmark/renderer smokes | Installed benchmark finds shader and verifies; renderer completes 60 frames. | NFR-07/08/09 |

## 5. Requirements-to-validation matrix

### 5.1 Functional requirements

| Requirement | Final r2 evidence | Status | Extension needed only for a broader claim |
|---|---|---|---|
| **FR-01** — validated P2/P5 or deterministic synthetic terrain | Strict loader, procedural generator, P2/P5 8/16-bit/CRLF/malformed fixtures and stable CPU hashes. | **Demonstrated.** | Record licence/hash for any external submission height map. |
| **FR-02** — CPU gradient motion, capacity, erosion, deposition, evaporation, termination and outflow | Source transition, equation-to-code mapping, outflow/cap/regression tests and 140 CPU formal rows. | **Demonstrated for the declared specification.** | Add a tiny hand-computable transition and explicit test for every termination reason. |
| **FR-03** — genuine Vulkan compute modifies terrain | Pipeline/buffers/dispatch/readback, deterministic shader, Debug/Release verification, compute validation and 90 paired rows. | **Demonstrated.** | A parallel backend would be a new requirement and requires new semantics/evidence. |
| **FR-04** — explicit seed, size, workload and parameter profile | CPU CLI/CSV and exact 40-column GPU schema retain seed, dimensions, work and all solver parameters. | **Demonstrated.** | Add paired parameter levels only for wider equivalence claims. |
| **FR-05** — interactive terrain/droplet rendering and controls | Renderer source, 240-frame clean validation smoke and 60-frame installed renderer smoke. | **Technically demonstrated.** | Student captures purposeful screenshots and checks presets/reset if used in the report. |
| **FR-06** — machine-readable results and final field or hashes | 230 raw rows; stable CPU and four paired hash classes; one 16,384-cell field; summary CSV/Markdown and figures. | **Demonstrated.** | Export additional full fields only for broader spatial analysis. |
| **FR-07** — reset restores state and RNG | Reset reseeds initial generator; exact reset test passes Debug and Release. | **Demonstrated for the selected case.** | Optional application-level manual reset capture. |

### 5.2 Non-functional requirements

| Requirement | Final r2 evidence | Status | Remaining boundary |
|---|---|---|---|
| **NFR-01** — represented solid-mass accounting | Cap/outflow/regression tests; paired max absolute error `0.00127359`; CPU max relative error `8.980e-9`. | **Demonstrated in the tested domain.** | This is the stated ledger, not water/energy/real-soil conservation. |
| **NFR-02** — finite and non-negative state | Unit checks and formal verification pass every retained invocation. | **Demonstrated in tested ranges.** | Full legal parameter Cartesian product is not tested. |
| **NFR-03** — frame independence | Fixed-tick spawning and selected `1 x 1.0 s` versus `100 x 0.01 s` equality test. | **Automated selected case.** | Additional partitions around tick boundaries would extend coverage. |
| **NFR-04** — repeatability | Reset exactness; stable CPU terrain hashes; all four CPU/GPU output hash types stable in 9/9 paired files across ten repetitions. | **Demonstrated within the retained executable/configuration.** | Cross-build/device repeatability is not established. |
| **NFR-05** — Vulkan correctness | Explicit compute validation `0/0`; post-cleanup renderer 240 frames `0` errors; barriers and per-frame ownership documented. | **Demonstrated for retained smokes.** | Resize/minimize/restore stress is optional extension. |
| **NFR-06** — fair timing | Release, validation off, two warm-ups, ten repetitions, steady-clock CPU, GPU timestamps and separate kernel/end-to-end boundaries. | **Demonstrated.** | Temperature/background-load traces are not retained. |
| **NFR-07** — reproducibility | Exact commands/environment; Git/source/raw/binary/SPIR-V/analysis/artifact manifests; runner and analysis tools; installed smokes. | **Demonstrated for the retained package.** | Dependency notice/version audit remains incomplete. |
| **NFR-08** — portability boundary | Windows/VS2022/Vulkan boundary is explicit; installed benchmark and renderer run on the declared system. | **Demonstrated as a bounded support claim.** | Other platforms/devices are not claimed. |
| **NFR-09** — actionable failure behaviour | Input/parameter exceptions, benchmark CLI diagnostics, shader installation and procedural fallback are exercised. | **Substantial.** | Add retained negative tests for missing DLL/shader, unwritable output and unavailable Vulkan if required. |

## 6. Formal experiment programme and completed status

### E-BUILD — frozen build and checks

| Item | Pass gate | r2 result |
|---|---|---|
| Debug suite | All registered diagnostic tests pass. | **4/4 passed.** |
| Release suite | All registered non-validation tests pass. | **3/3 passed.** |
| Compute validation | Validation enabled; zero errors/warnings; numerical verification and repeatability pass. | **Passed, 0 errors / 0 warnings.** |
| Renderer validation | Finite run exits 0 with zero validation-error matches. | **Passed, 240 frames.** |
| Installation | Benchmark finds installed shader and verifies; renderer launches from installed tree. | **Passed: benchmark two repetitions; renderer 60 frames.** |

### E-CPU-PERF — interactive workload scaling

Three configurations run 600 fixed updates with two warm-ups and ten measured
repetitions:

| Terrain | Cap | Spawn/s | Median elapsed | Median droplet steps/s |
|---:|---:|---:|---:|---:|
| 64 x 64 | 256 | 64 | `2.947 ms` | `1.280e7` |
| 128 x 128 | 1,024 | 256 | `21.540 ms` | `1.325e7` |
| 256 x 256 | 4,096 | 1,024 | `106.531 ms` | `1.636e7` |

This is combined workload scaling. It must not be described as an isolated effect
of terrain resolution.

### E-SENS — one-factor CPU sensitivity

The baseline and low/high capacity, erosion, deposition, evaporation and radius
levels yield 11 configurations and 110 rows. Each non-baseline case changes one
parameter while holding terrain, seeds, work, timestep and all other parameters
constant. Report eroded, deposited and outflow ratios plus height standard
deviation. The experiment demonstrates parameter responsiveness, not calibration
or interaction effects.

### E-GPU-EQUIV / E-PAIR-PERF — matched CPU/GPU study

Nine configurations use 120 steps, two warm-ups and ten repetitions. They cover
32, 64, 128 and 256 terrain dimensions; 16, 64, 256 and 1,024 droplets; and seeds
`1`, `77` and `2026` at the 64 x 64 / 64-droplet workload.

All 90 rows pass `--verify` and report valid GPU timestamps. Grouped median
CPU/GPU kernel ratios are `0.050x–0.065x`; end-to-end ratios are
`0.044x–0.062x`; zero of nine configurations reaches parity. The deterministic
GPU is therefore approximately 15.5–20.2 times slower by grouped median kernel
time on this machine. This is a negative result for the globally ordered
correctness baseline, not evidence about a future parallel solver.

### E-FIELD — representative spatial comparison

`heightfield_128_256_seed77.csv` contains 128 x 128 unique cells and six columns:
coordinates, initial height, CPU height, GPU height and signed difference. The
retained analysis reports RMSE `1.8957885e-6`, MAE `4.8999209e-7`, maximum
absolute difference `8.6784363e-5` at `(70, 49)` and 3,219 bit-different cells.
It supports a worked spatial comparison, not a claim about every configuration.

## 7. Metrics and acceptance criteria

| Metric/invariant | Definition and gate | Final evidence |
|---|---|---|
| Accounted solid mass | `sum(height) + carried sediment + boundary outflow`; report absolute and relative error. | CPU max relative `8.980e-9`; paired max absolute `0.00127359`. |
| Paired mass gate | `max(0.01, |initial mass| x 2e-7)`. | All 90 rows pass. |
| Finite/non-negative state | No NaN/Inf; declared non-negative quantities remain non-negative. | Unit and formal verification pass. |
| Frame partition | Equal total simulated duration gives equal selected final state. | Selected exact-equality test passes. |
| Repeatability | Stable FNV-1a-64 output hashes within file/backend. | CPU 3/3 and sensitivity 11/11 terrain hashes stable; four paired hash classes stable in 9/9 files. |
| Height RMSE | Paired CPU versus GPU; gate `<= 1e-3`. | Largest `1.15516e-4`. |
| Maximum height difference | Gate `<= 1e-2`. | Largest `0.00315666`. |
| Lifecycle agreement | Activated droplets and lifecycle steps equal for matched semantics. | Exact agreement required by every passing `--verify`. |
| Non-inert work | Droplets activate, lifecycle work occurs and output changes. | Required by every passing `--verify`. |
| GPU timing | Positive Vulkan timestamp; kernel and end-to-end reported separately. | 90/90 valid. |
| Vulkan diagnostic cleanliness | Validation error count is zero for accepted smoke. | Compute `0/0`; renderer 240 frames, zero error matches. |

Passing these gates supports correctness relative to the declared software
specification and tested domain. It does not establish physical realism.

## 8. Evidence package and provenance

The final package contains:

- `README.md`, `COMMANDS.txt`, `ENVIRONMENT.txt` and `PROVENANCE.md`;
- 3 CPU workload, 11 sensitivity and 9 paired raw CSV files;
- one representative per-cell field CSV;
- generated CSV/Markdown summaries and six SVG/PNG figure pairs;
- Debug/Release, compute-validation, renderer and installed-tree logs;
- `SOURCE_SHA256.txt` for the measurement source at Git `e8f27b5…`;
- `RAW_SHA256.txt` for the raw measurement freeze;
- `BINARY_SHA256.txt` for Release/Debug/installed executables and SPIR-V;
- `ANALYSIS_SOURCE_SHA256.txt` for the four final analysis scripts; and
- `ARTIFACT_SHA256.txt` for the final retained directory.

The two-phase freeze is deliberate. Presentation-layer sensitivity parsing was
corrected after measurement to use an appropriate float32 tolerance and clear
radius label; no raw CSV, command, executable, shader or measured value changed.
The separation prevents retrospective rewriting of the measurement manifest.

## 9. Analysis and figure rules

- Group only rows with identical backend contract, source, build, hardware,
  terrain/workload, seeds and model parameters.
- Report `n`, mean, median, sample standard deviation, minimum and maximum.
- Define every ratio in the table/caption; here `CPU/GPU < 1` means slowdown.
- Show correctness beside speed; a failed mass/finite-state row is not an accepted
  optimization.
- Generate difference images from retained field data, not from an unrelated UI
  capture.
- Give figures units, sample count, configuration and source artifact.
- Do not compare raw timings with literature as if hardware/workloads were equal.
- Keep negative/null results, especially the ordered GPU slowdown.

## 10. Threats to validity and controls

| Threat | Consequence | Control/disclosure |
|---|---|---|
| Ordered GPU exposes no droplet parallelism | Timing is not representative of an optimized GPU solver. | Call it a deterministic correctness baseline and interpret slowdown as an ordering/design result. |
| Interactive and paired CPU paths differ | Cross-harness division gives invalid speed ratios. | Use only matched rows for CPU/GPU ratios. |
| One laptop/driver | Performance may not generalize. | Restrict claims to the recorded machine. |
| Three seeds are crossed at one workload only | Broader trajectory diversity is uncertain. | State the exact matrix; cross seeds and workloads prospectively before widening claims. |
| Paired parameters remain fixed | Equivalence across material controls is unknown. | Do not generalize beyond the profile; add a paired sweep if required. |
| One-factor sensitivity and one terrain | Interactions and terrain dependence are unknown. | Treat effects as responsiveness evidence, not calibration or causal laws. |
| Interactive workload factors are confounded | Resolution complexity is not isolated. | Report combined workload scaling only. |
| Temperature/background traces are absent | Residual timing variation is not fully controlled. | Report raw variability and recorded power scheme; disclose the missing traces. |
| Ten repetitions | Descriptive variability does not support population inference. | Report raw rows and descriptive statistics; avoid unsupported significance claims. |
| No empirical ground truth or participant study | Physical realism, prediction and usability are untested. | Keep claims to software invariants, bounded agreement, sensitivity and measured performance. |

## 11. Exit gates by research question

| RQ | Minimum evidence | Final status |
|---|---|---|
| **RQ1** | Unit/build checks, finite state, mass ledger, repeatability and Vulkan diagnostic evidence. | **Met for the tested domain.** Debug 4/4, Release 3/3, stable hashes, bounded mass and both validation paths pass. |
| **RQ2** | Matched cases with RMSE, maximum difference, lifecycle/mass gates and retained output evidence. | **Met for nine configurations.** All pass; three seeds are included at one workload; one full field is retained. |
| **RQ3** | Repeated Release timings with declared boundaries, warm-ups, raw rows, environment and variability. | **Met for the declared laptop/matrices.** 30 interactive and 90 paired rows are retained. |
| **RQ4** | Ordered-design interpretation, negative results retained and future semantic/synchronization changes identified. | **Met for the serial-baseline trade-off.** No parallel or acceleration claim is made. |

## 12. Remaining actions

### Repository-side extensions, not blockers for the bounded claims

- Add explicit tests for every termination reason and more tick-boundary frame
  partitions if claiming exhaustive lifecycle coverage.
- Add missing-resource/unwritable-output/GPU-unavailable negative package tests if
  deployment robustness is a report focus.
- Cross paired seeds, parameters, terrains and devices only if broadening
  numerical or performance claims.
- Implement a new matched CPU oracle before any batched parallel GPU backend.

### Actions only the student can complete

- Complete the university-library search, retain the real export and screening
  counts, and verify the final bibliography.
- Write a truthful personal plan-versus-actual reflection; never fabricate earlier
  Git history or retrospective dates.
- Verify dependency/input/figure licences and provenance.
- Check current module rules and make the required AI-assistance declaration.
- Assemble the official template, check word limit, captions, references,
  cross-references and declarations, then proofread the final PDF.
- Understand and defend the implementation, negative GPU result, validity limits
  and personal contribution in the final demonstration or viva.
