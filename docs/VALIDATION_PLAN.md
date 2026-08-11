# Validation and evaluation plan

## 1. Purpose

This plan turns the project requirements and research questions into reproducible
tests and experiments. It consolidates the acceptance criteria in
`docs/methodology/REQUIREMENTS_AND_RISKS.md` and the measurement rules in
`docs/BENCHMARK_PROTOCOL.md`. It is prospective: a row marked “implemented” means
that a check or harness exists, not that a final submission result has already
been collected.

The plan supports four research questions:

- **RQ1 — correctness:** finite state, represented solid-mass accounting and
  repeatability;
- **RQ2 — numerical relationship:** bounded CPU/GPU agreement under matched
  semantics;
- **RQ3 — performance:** scaling of simulation-only and end-to-end time on a
  declared system; and
- **RQ4 — design trade-off:** the cost of deterministic ordering and the semantic
  changes needed for future GPU parallelism.

## 2. Evidence rules

1. Freeze the source revision and environment before a formal run. If usable
   historical Git evidence is unavailable, create a real prospective baseline;
   never invent earlier commits.
2. Predeclare configurations, metrics, tolerances and exclusions before inspecting
   the desired result.
3. Preserve raw output. Summaries and figures are derived artifacts and must name
   their source files.
4. A Debug smoke check establishes diagnostic cleanliness; performance claims use
   Release with renderer validation disabled.
5. A CTest benchmark smoke establishes that the executable and CSV path work. It
   is not a performance measurement.
6. The paired CPU/GPU benchmark is the only valid source of CPU/GPU speed ratios,
   because its two backends consume the same pre-generated work stream and state
   transition. Do not divide timings from the standalone interactive CPU benchmark
   by timings from the paired GPU benchmark.
7. A passing selected case does not prove correctness over every parameter,
   terrain, driver or resolution. Report the tested domain.
8. Screenshots demonstrate presentation and non-inert output; they do not prove
   numerical correctness or physical realism.
9. Record failed and excluded runs with reasons. Do not silently remove inconvenient
   data.

## 3. Current retained evidence snapshot

The formal package `results/formal_20260811_r1` now retains the following evidence:

| Test | Role | What it establishes | What it does not establish |
|---|---|---|---|
| `terrain_erosion_tests` | CPU unit/invariant suite | Retained Debug and Release logs pass; selected input, mathematical, lifecycle, timing-partition, repeatability, mass and finite-state cases pass. | Full parameter/seed/resolution coverage or physical validity. |
| `erosion_cpu_benchmark_smoke` | CPU harness smoke | Retained Debug and Release logs pass; the executable completes a small deterministic workload and writes CSV. | Representative performance by itself; the separate 30-row Release matrix supplies performance evidence. |
| `erosion_gpu_benchmark_verify` | Headless Vulkan integration | Retained Debug and Release logs pass; the selected check dispatches genuine compute, produces non-inert readback/timestamp and satisfies lifecycle/numerical/mass bounds. | GPU acceleration, droplet-level parallelism, all-device portability or a compute validation-layer log. |
| Formal interactive CPU matrix | Release performance/correctness evidence | Three combined workloads, two warm-ups and ten measured repetitions each produce 30 immutable rows, CPU summaries and a scaling figure. | Isolated resolution complexity, multiple seeds or power/thermal controls. |
| Formal paired CPU/GPU matrix | Release numerical/performance evidence | Seven configurations, two warm-ups and ten measured repetitions each produce 70 rows; all pass `--verify`; summaries and figures are retained. | More than one work-stream seed, varied model parameters, optimized parallel GPU execution or cross-device generalization. |
| Renderer validation smoke | Interactive Vulkan diagnostic check | The first log exposed presentation-semaphore reuse; after repair, a 240-frame Debug run exits 0 with zero validation-error matches. | A validation-layer log for the separate headless compute executable, resize/minimize coverage and a clean installed-tree log. |

Raw CSV, exact commands, environment/hardware capture and SHA-256 integrity hashes
are retained beside the summaries. They do not provide a durable source revision,
binary/shader hash or final-field hash. If the source changes, the affected tests
and experiments must be repeated into a new result package rather than rewriting
r1. The renderer smoke is retained but is not registered with CTest.

## 4. Logical automated-test inventory

The CPU unit executable contains several logical tests. Giving them stable IDs in
the report makes traceability possible even though they currently share one test
process.

| ID | Current implementation | Primary acceptance condition | RQ / requirements |
|---|---|---|---|
| T-CPU-01 Sampling and deterministic terrain | `src/terrain_erosion_tests.cpp:142-160` | Bilinear height/gradient sampling matches analytic expectations; equal procedural seed produces equal terrain. | RQ1; FR-01; NFR-04 |
| T-CPU-02 PGM input | `src/terrain_erosion_tests.cpp:163-225` | P2 and P5, 8/16-bit and CRLF fixtures decode; truncation, invalid ranges/headers and invalid scale fail clearly. | FR-01; NFR-09 |
| T-CPU-03 Parameter and time validation | `src/terrain_erosion_tests.cpp:229-277` | Finite inputs are normalized to documented ranges; non-finite values, zero capacity and invalid update intervals are rejected. | NFR-02; NFR-09 |
| T-CPU-04 Fixed-tick partition and reset | `src/terrain_erosion_tests.cpp:280-305` | One `1.0 s` call equals one hundred `0.01 s` calls for the selected case; reset reproduces the original state/random sequence exactly. | RQ1; FR-07; NFR-03; NFR-04 |
| T-CPU-05 Dynamic-cap mass ledger | `src/terrain_erosion_tests.cpp:308-331` | Lowering the future live-droplet cap does not delete active droplets or their carried sediment; accounted mass remains within the declared test tolerance. | RQ1; NFR-01 |
| T-CPU-06 Minimum terrain and boundary outflow | `src/terrain_erosion_tests.cpp:335-363` | A minimum supported terrain remains finite; boundary-carried sediment enters outflow and the ledger closes within tolerance. | RQ1; FR-02; NFR-01; NFR-02 |
| T-CPU-07 Realtime regression | `src/terrain_erosion_tests.cpp:366-399` | A controlled simulation is non-inert, finite/non-negative and mass-accounted. | RQ1; FR-02; NFR-01; NFR-02 |
| T-CPU-08 Benchmark smoke | `benchmarks/CMakeLists.txt:39-53` | Small fixed workload terminates and writes the configured CSV. | FR-04; FR-06; NFR-06 |
| T-GPU-01 Paired compute verification | `benchmarks/CMakeLists.txt:55-73`; `src/gpu_erosion_benchmark.cpp:313-341` | Compute is non-inert; timestamp is positive; lifecycle counts match; RMSE/max difference and both mass errors are bounded. | RQ1; RQ2; FR-03; NFR-01; NFR-02; NFR-05 |
| T-RENDER-01 Finite-frame validation smoke | Environment hook in `VulkanEngine::run`; not registered with CTest; retained under `results/formal_20260811_r1/logs/renderer_validation_final/` | Repaired Debug application ran 240 frames, exited 0 and produced zero validation-error matches; the before-fix failure is retained. | FR-05; NFR-05; NFR-09 |
| T-PACKAGE-01 Installed-tree smoke | Not automated | Installed application and both benchmark executables find DLLs, shaders and optional assets outside the build tree. | NFR-07; NFR-08; NFR-09 |

## 5. Requirements-to-validation matrix

### 5.1 Functional requirements

| Requirement | Current evidence | Status | Required validation or experiment | Required retained artifact |
|---|---|---|---|---|
| **FR-01** — validated P2/P5 height field or deterministic synthetic terrain | Loader at `src/terrain_erosion.cpp:116-147`; deterministic generator at lines 149-192; T-CPU-01/02; retained Debug/Release CTest logs. | **Automated for selected fixtures in both builds.** | Add an optional real submission input only if its provenance is known; record input type, dimensions, scale, seed and file/hash. | Fixture provenance and input/hash metadata in the final manifest. |
| **FR-02** — CPU gradient motion, capacity, erosion, deposition, evaporation, termination and outflow | `src/terrain_erosion.cpp:194-411`; T-CPU-05/06/07; equation/lifecycle/code mapping in `docs/technical/ALGORITHM_AND_ARCHITECTURE.md:88-295`. | **Implemented; substantial automated coverage.** | Add explicit tests for uphill deposition, low-water/lifetime termination and a tiny hand-computable transition; retain a parameter-boundary sweep. | Test log, frozen technical traceability document and sweep CSV. |
| **FR-03** — real Vulkan compute modifies terrain | GPU buffers/pipeline/dispatch/readback at `src/gpu_erosion.cpp:940-1201`; ordered shader; T-GPU-01; 70 successful formal paired rows across seven configurations. | **Demonstrated over the declared r1 matrix.** | Retain an exact shader/binary/source identifier and a compute validation-layer log; add seeds/parameters only for broader claims. | Raw CSV/logs/environment exist; shader/source hash and validation log remain. |
| **FR-04** — CPU/GPU experiments accept explicit seed, size, workload and parameter set | CPU CLI exposes seeds, size, workload and model parameters. GPU CLI exposes seed, size, droplets and steps; r1 retains every exact command, but GPU model parameters are fixed in code and not all appear in its CSV/manifest. | **Substantial for reproducing r1; requirement remains partial.** | Expose or record every paired model parameter and bind them to a source/binary revision; add final output hashes. | Complete final manifest/CSV schema, source/shader identifier and output hashes. |
| **FR-05** — interactive terrain/droplet rendering and documented presets | Terrain/droplet rendering and controls exist; the final retained 240-frame Debug renderer run exits 0 with zero validation-error matches. | **Technically demonstrated; manual control evidence incomplete.** | Exercise each preset/reset and capture consistent before/after and active-droplet views. | Existing validation log plus manual checklist/screenshots and configuration. |
| **FR-06** — machine-readable raw results and final fields or hashes | r1 retains 100 raw CSV rows, CPU/GPU summary CSV/Markdown, analysis scripts/figures and SHA-256 hashes for raw evidence. Final height fields/hashes are not exported. | **Substantial; raw-results half demonstrated.** | Add a stable final-height field/hash per configuration and bind r1 or a successor to the final source revision. | Existing immutable raw/summary/figure hashes plus final-state and source hashes. |
| **FR-07** — reset restores state and random sequence | Reset reseeds the initial generator (`src/terrain_erosion.cpp:250-260`); T-CPU-04 checks exact repeatability; Debug/Release logs retain the pass. | **Automated for the selected case in both builds.** | Add an application-level manual reset check only if it is shown in the report. | Existing CTest logs and optional UI checklist/screenshot. |

### 5.2 Non-functional requirements

| Requirement | Current evidence | Status | Required validation or experiment | Required retained artifact |
|---|---|---|---|---|
| **NFR-01** — solid-mass accounting | CPU ledger includes terrain, carried sediment and outflow; tests cover dynamic cap/outflow/regression. Across r1, standalone CPU maximum absolute/relative mass errors are `0.00287979`/`8.98e-9`; paired maximum absolute error is `0.00127359`, inside the predeclared gate. | **Demonstrated for tests and r1 configurations.** | Add explicit remaining termination cases and report both absolute/relative values in the final text; retain tolerance rationale. | Existing raw/summary data plus any expanded lifecycle sweep. |
| **NFR-02** — finite, non-negative state | CPU/GPU validation rejects non-finite state; Debug/Release tests pass and every formal invocation completed with its verification gate. | **Demonstrated for tested/r1 ranges.** | Sweep additional legal parameter boundaries/seeds only if claiming the full supported range. | Existing logs/CSV plus any expanded sweep/failure log. |
| **NFR-03** — frame independence | T-CPU-04 checks equal total time under two caller partitions; benchmarks use explicit fixed ticks. | **Automated selected case.** | Add several supported partitions around tick boundaries and a longer duration. Report exact equality or the chosen numeric tolerance. | Partition test log and configuration. |
| **NFR-04** — repeatability | Fixed seeds, exact reset test and pre-generated paired work exist. The ten repetitions per paired configuration reproduce identical numerical outputs, although no final-field/process hash is emitted. | **Substantial.** | Compare final field hashes across independent processes and additional seeds; disclose any GPU variation. | Final-field/hash table tied to the executable/source. |
| **NFR-05** — Vulkan correctness | Compute barriers, timestamps and readback execute in Debug/Release tests. The initial renderer log exposed semaphore reuse; image-indexed presentation semaphores were added, and the final 240-frame Debug run exits 0 with zero validation-error matches. | **Demonstrated for renderer; partial for compute validation.** | Retain a validation-layer run of the headless compute executable; optionally add resize/minimize cases. | Renderer before/final audit logs exist; compute validation log remains. |
| **NFR-06** — fair timing | r1 uses Release, two warm-ups, `n=10`, CPU steady-clock timing, GPU timestamps and separate kernel/end-to-end boundaries. Raw rows, environment, summaries and figures are retained. | **Demonstrated for the declared machine/matrix.** | Record power/thermal/background-load state in any successor and do not mix workload contracts. | Existing raw CSV/environment/commands/summaries; successor control notes if rerun. |
| **NFR-07** — reproducibility | README/protocols plus r1 exact commands, environment/hardware capture, raw hashes, analysis scripts and test logs form a strong artifact. A durable source/binary/shader identifier and exact dependency provenance are absent. | **Substantial.** | Bind results to a genuine source/archive checksum; reproduce from a clean archive/install; resolve dependency versions where possible. | Existing artifact plus source/binary/shader hashes, clean-package log and provenance. |
| **NFR-08** — explicit portability boundary | README states Windows/VS2022/Vulkan requirements and does not claim other platforms. | **Demonstrated as a boundary.** | Test the declared minimum Vulkan/device requirements on the final system; document GPU-unavailable behaviour. | Supported-environment manifest and any fallback diagnostic. |
| **NFR-09** — actionable failure behaviour | PGM/parameter tests check exceptions; renderer falls back to procedural terrain after height-map load failure; benchmark parsers report invalid options/resources. | **Substantial.** | Test missing shader, malformed PGM, unwritable output, unsupported/missing Vulkan and missing runtime DLL/resource cases. Check that the process exits non-zero with an actionable message where recovery is impossible. | Negative-test log with command, expected/actual exit and message. |

## 6. Formal verification and experiment programme

The formal r1 package completes the core build, CPU scaling, paired CPU/GPU and
renderer checks below. The uncompleted extensions remain useful limits on the
claims. If the source changes, create a successor package; do not overwrite r1.

### E-BUILD — frozen build and automated checks

| Item | Configuration | Pass gate | r1 status |
|---|---|---|---|
| E-BUILD-D | Configure/build/test in Debug | All registered tests pass; complete log retained; no stale shader/resource path. | **Passed 3/3; log retained.** Configure/build log and durable source identifier are not in r1. |
| E-BUILD-R | Configure/build/test in Release | All registered tests pass; complete log retained; executables report/manifest the frozen revision and environment. | **Passed 3/3; log retained.** Environment is retained; durable source identifier is not. |
| E-INSTALL | Install then launch from the installed tree | Application and both benchmarks locate DLLs/shaders; no dependency on the source/build working directory. | **Not retained in r1.** |

### E-CPU-CORRECT — CPU robustness sweep

**r1 status:** the Debug/Release unit suite covers the selected analytic, I/O,
parameter, partition, reset, cap, minimum-terrain, outflow and regression cases.
The broader multi-seed/parameter/termination sweep below remains prospective.

Use deterministic procedural inputs and fixed ticks. At minimum cover:

- terrain dimensions `2`, `8`, `32`, `64`, `128` where appropriate;
- at least three declared terrain/simulation seed pairs;
- zero and maximum documented spawn rate, minimum and maximum live-droplet cap;
- lower/default/upper valid capacity, erosion, deposition, evaporation and radius;
- flat, planar slope and seeded rough terrain; and
- termination through boundary exit, water depletion, lifetime/stall and dynamic
  cap reduction.

For every case record finite/non-negative status, terrain mass, carried sediment,
outflow, absolute/relative mass error, lifecycle counts and final field/hash.
This sweep is a correctness experiment; runtime is secondary.

### E-GPU-EQUIV — paired CPU/GPU robustness sweep

**r1 status:** a reduced formal domain was completed at 120 steps and seed 77:
terrain sizes `32`, `64`, `128` and `256` at 64 droplets, plus 128-sized runs at
16, 256 and 1,024 droplets. All 70 measured rows passed `--verify`. This covers
resolution and workload variation but not multiple seeds or model parameters.

A future broader study could include:

| Factor | Predeclared levels |
|---|---|
| Terrain dimensions | `32 x 32`, `64 x 64`, `128 x 128` |
| Droplet workload | `16`, `64`, `256` |
| Fixed steps | `60`, `120` |
| Work-stream seeds | at least three fixed seeds chosen before execution |

Run `--verify` for every selected combination. If the Cartesian product is too
large, publish the exact reduced design (for example, matched small/medium/large
configurations crossed with all seeds). Record activity, lifecycle counts,
height-field RMSE and maximum absolute difference, CPU/GPU mass errors, timestamp
validity and output hashes. The current shader is globally ordered; this study
tests numerical agreement, not parallel scaling.

### E-CPU-PERF — standalone CPU scaling

**r1 status:** completed exactly as the three configurations below, using two
warm-ups and ten measured repetitions. Raw and grouped results are retained.

| Terrain | Maximum active droplets | Updates | Warm-up | Measured repetitions |
|---:|---:|---:|---:|---:|
| `64 x 64` | 256 | 600 | 2 | 10 |
| `128 x 128` | 1,024 | 600 | 2 | 10 |
| `256 x 256` | 4,096 | 600 | 2 | 10 |

Report mean, median, sample standard deviation, minimum, maximum, updates/second,
droplet-steps/second and correctness metrics. Record thermal/power/background-load
controls. These timings characterize `RealtimeErosionSimulator`; they must not be
used to calculate paired CPU/GPU speedup.

### E-PAIR-PERF — matched CPU/GPU timing

**r1 status:** completed for all seven E-GPU-EQUIV configurations with two
discarded warm-ups and ten measured repetitions. Grouped median kernel ratios are
`0.1610x–0.1755x` and grouped median end-to-end ratios are
`0.1133x–0.1735x`; all are CPU/GPU ratios below parity. For each repetition r1
retains:

- paired CPU compute milliseconds;
- GPU timestamp kernel milliseconds;
- CPU and GPU end-to-end milliseconds;
- kernel and end-to-end ratios defined as `CPU/GPU`;
- RMSE, maximum absolute difference and both mass errors; and
- the complete controlled configuration and environment.

A ratio below `1.0` is a slowdown and must be reported as such. The deterministic
single-invocation shader is expected to expose ordering overhead; the experiment
must not presuppose a speedup.

### E-RENDER — interactive/renderer acceptance

**r1 status:** the first Debug run found illegal presentation-semaphore reuse and
is preserved. After repair, a reproducible `240`-frame run exited 0 with zero
validation-error matches. This satisfies the finite-frame renderer gate and
demonstrates that validation was capable of finding a real defect. It does not
validate the separate headless compute executable.

In a short manual run, still verify:

1. procedural fallback and, if used, a documented PGM input;
2. visible terrain and active droplets;
3. all three presets, parameter controls, pause/time scaling and reproducible
   reset;
4. mass/lifecycle diagnostics remain finite; and
5. resize/minimise/restore and shutdown complete without an error.

Record the exact configuration and capture a small, purposeful figure set. Manual
inspection is presentation evidence and complements, but does not replace, the
validation log.

### E-SENS — sensitivity and terrain-character evaluation

**r1 status:** not performed. The formal matrices vary combined interactive CPU
workload and paired terrain/droplet workload, but they do not vary erosion model
parameters or evaluate terrain character.

To answer limitations rather than only display attractive output, predeclare a
small one-factor-at-a-time or factorial study over capacity, erosion, deposition,
evaporation and radius. Hold seed, terrain and ticks fixed. Retain before/final and
difference fields, represented mass error and available height statistics. If
slope, roughness or drainage descriptors are added, define the equations and
interpret them as selected structural measures, not as complete realism metrics.

No participant study is required for the current technical RQs. If the project is
later claimed to improve usability, artist control or perceived realism, design a
separate prospective human study with the required ethics and consent; do not
retrofit anecdotal comments as evaluation.

## 7. Metrics and predeclared acceptance criteria

| Metric / invariant | Definition | Gate and retained r1 evidence | Formal reporting rule |
|---|---|---|---|
| Accounted solid mass | `sum(height) + carried sediment + boundary outflow` | CPU tests pass. r1 interactive CPU maximum absolute/relative error is `0.00287979`/`8.98e-9`; paired maximum absolute error is `0.00127359`. | Report initial mass, every final component, signed/absolute error and `absolute error / |initial mass|`. Justify any CPU bound before the sweep. |
| Paired mass bound | Maximum absolute CPU or GPU error | `max(0.01, |initial mass| x 2e-7)`; all 70 r1 paired rows pass. | Keep fixed unless a documented precision analysis justifies a prospective change. Never tune after viewing results. |
| Finite/non-negative state | No NaN/Inf; height, water, sediment and diagnostics obey declared non-negativity | Enforced in CPU/GPU validation; all retained invocations completed their gate. | Any violation fails correctness and invalidates the associated performance row. |
| Frame-partition equality | Equal total simulated time under supported caller partitions | Exact state equality for the selected `1 x 1.0 s` versus `100 x 0.01 s` case | Extend partitions; report exact equality or a predeclared tolerance. |
| Repeatability | Same frozen executable/configuration/seed gives same final field/hash | CPU reset comparison is exact; repeated paired numerical metrics are identical. r1 does not export a final-field/process hash. | Add explicit final-field hashes across independent processes and disclose the algorithm/GPU variation. |
| Height RMSE | Square root of mean squared cell difference, paired CPU versus GPU | Gate `<= 1e-3`; largest r1 value `1.15516e-4`. | Report RMSE per configuration and distribution/maximum across the tested domain. |
| Maximum height difference | Maximum absolute cell difference | Gate `<= 1e-2`; largest r1 value `0.00315666`. | Report with the location or a difference image for anomalous cases. |
| Lifecycle agreement | Activated droplets and lifecycle-step counts | Exact equality required; all r1 paired rows pass `--verify`. | Require exact agreement for deterministic paired semantics. |
| Non-inert output | Droplets activate, lifecycle work executes, erosion/terrain change occurs | Enforced by `--verify`; all r1 paired invocations pass. | Report the corresponding activity values; a zero-work timing is invalid. |
| CPU timing | `steady_clock` around the declared transition | Implemented | Report boundary, repetitions and descriptive statistics. |
| GPU kernel timing | Vulkan timestamps around compute dispatches, converted by timestamp period | Positive valid timestamp required; all 70 r1 rows report valid timing. | Report availability, timestamp period/bits and kernel statistics. |
| GPU end-to-end timing | CPU-observed preparation/upload/submit/wait/readback interval | Implemented | Report separately from kernel time; do not compare an asymmetric boundary. |
| Vulkan diagnostic cleanliness | Count of validation errors/messages classified as errors | Initial renderer run failed and is retained; repaired 240-frame run exits 0 with zero error matches. No retained compute validation-layer log. | Preserve both renderer logs; add a separate compute validation-layer capture before claiming full Vulkan diagnostic cleanliness. |

Passing these gates supports correctness *with respect to the declared software
specification and tested domain*. It does not establish calibrated physical
accuracy.

## 8. Evidence package layout

The current immutable package is `results/formal_20260811_r1`. It contains
`README.md`, exact `COMMANDS.txt`, environment/hardware captures, SHA-256 hashes,
raw CPU/GPU CSV, generated summaries/figures and Debug/Release/renderer logs. Its
main omissions are a durable source/binary/shader identifier, final-field hashes,
configure/build/install logs and recorded power/thermal/background-load state.

Use the following target layout for any successor, with an honest run identifier
and without overwriting r1:

```text
results/<run-id>/
├── README.md                 # exact commands, purpose and exclusions
├── manifest.json             # source revision, build, hardware, driver, SDK,
│                             # compiler, OS, power mode, seeds and parameters
├── logs/
│   ├── configure.txt
│   ├── build_debug.txt
│   ├── ctest_debug.txt
│   ├── renderer_validation.txt
│   ├── build_release.txt
│   └── ctest_release.txt
├── cpu/raw/                  # immutable standalone CPU CSV
├── gpu/raw/                  # immutable paired CPU/GPU CSV
├── fields-or-hashes/         # final state evidence and algorithm identifier
├── summaries/                # generated tables, never hand-copied
├── figures/                  # generated plots and selected visual captures
├── scripts/                  # exact analysis/plot versions used
└── checksums.txt             # integrity hashes for retained evidence
```

The manifest should record missing values explicitly as `unknown`; it must not
guess a dependency commit, experiment date or hardware property. r1's
`RAW_SHA256.txt` protects the listed raw CSV/text evidence, but it is not a source
revision or final-state hash.

## 9. Analysis and figure rules

- Group only rows with identical backend contract, source revision, build,
  hardware, terrain/workload, seeds and model parameters.
- Report `n`, mean, median, sample standard deviation, minimum and maximum. Use a
  paired analysis for CPU/GPU rows produced in the same benchmark repetition.
- State whether a speed ratio is kernel-only or end-to-end and define the ratio in
  every table or caption.
- Show correctness beside speed. A faster configuration with failed mass/finite
  checks is not an accepted optimization.
- Produce before/final/difference images from the retained field, not from an
  unrelated interactive run.
- Give every figure units, configuration, sample count and source artifact; cite
  it from the main text and explain which RQ it answers.
- Do not compare raw timing values with historical papers as if hardware and
  workload were equivalent. Use those papers to discuss method and context.
- Keep negative and null results. They are particularly informative for RQ4.

## 10. Threats to validity and controls

| Threat | Consequence | Control / disclosure |
|---|---|---|
| The ordered GPU reference exposes no droplet parallelism. | Its timing is not representative of an optimized GPU algorithm. | Call it a deterministic correctness baseline; use the outcome to discuss ordering cost and future semantics. |
| Interactive and paired CPU paths have different workload contracts. | Dividing unrelated timings produces an invalid speed ratio. | Use only paired benchmark rows for CPU/GPU ratios; characterize the interactive CPU path separately. |
| One RTX 5060 Laptop GPU/driver and one CPU system limit external validity. | Performance may not generalize. | r1 declares the environment; restrict conclusions to that machine and optionally repeat on a second available GPU without implying a representative sample. |
| Resolution changes implicit cell scale. | Quality or mass differences may reflect changed effective physical scale. | Treat resolution as a sensitivity factor; state parameters in normalized grid units and discuss the limitation. |
| The paired matrix uses only seed 77; terrain/seed selection can favour a conclusion. | Numerical agreement may not generalize to other paths. | Bound the r1 conclusion to seed 77 and add predeclared seeds before making a wider-domain claim. |
| Warm-up, thermals or background work distort timing. | Biased or noisy performance data. | r1 uses headless Release, two warm-ups, repetitions and raw retention, but does not record power/thermal/background state; disclose this and capture it in a successor. |
| Floating-point order creates small differences. | Exact CPU/GPU equality may be unreasonable. | Use predeclared RMSE/max/mass bounds and inspect difference fields; do not relax thresholds retrospectively. |
| Screenshots invite realism overclaims. | Visual plausibility may be confused with predictive validity. | Pair images with defined metrics and explicit scope; do not use “physically accurate” without external validation. |
| Missing historical Git/dependency provenance and no r1 source/binary/shader hash weaken reproducibility. | The measured code state may be difficult to identify exactly. | Freeze a real prospective revision/archive, hash the binary/shader, record dependency releases where recoverable and disclose unresolved provenance. |
| Renderer validation does not automatically validate the headless compute executable. | A clean renderer log could be overgeneralized to a separate Vulkan path. | Claim only successful compute API execution plus numerical/timestamp gates until a compute-specific validation-layer log is retained. |

## 11. Exit gates by research question

| Research question | Minimum evidence before answering it in the dissertation | Current status |
|---|---|---|
| **RQ1** | Build/unit checks, finite state, mass ledger and repeatability evidence for a declared domain. | **Met for the tested/r1 domain.** Debug/Release pass; formal errors are bounded. Broader lifecycle/seed and final-field hashes remain. |
| **RQ2** | Declared paired cases retain RMSE, maximum difference, lifecycle agreement and mass errors; failures remain visible. | **Met for seven seed-77 configurations.** All pass; maximum RMSE/difference are reported. Difference fields/hashes are absent, so spatial analysis is limited. |
| **RQ3** | Release timing uses declared boundaries, warm-ups and repeated raw rows; summaries report variability and environment. | **Met for the declared laptop/matrix.** Thirty standalone CPU and seventy paired rows are retained; power/thermal state is not. |
| **RQ4** | Interpret results alongside ordered shader/CPU design and threats; future parallel options identify semantic/synchronization changes. | **Met for the serial-baseline trade-off.** The negative GPU result is mapped to the ordered design; no parallel implementation is claimed. |

The final Conclusion may answer all four RQs within these explicit boundaries. A
wider seed, hardware, parameter, physical-realism or parallel-performance claim
still requires new evidence.

## 12. Outstanding repository-side and student-only actions

### Repository-side gaps

- Export a stable final height field/hash and record every paired GPU model
  parameter plus build/source/binary/shader identifiers.
- Add a compute-specific validation-layer capture; keep the renderer's before/final
  logs as an audit trail.
- Automate or script T-RENDER-01 and T-PACKAGE-01 without making display/GPU tests
  mandatory on unsupported machines.
- Add targeted tests for remaining lifecycle terminations and a broader
  partition/seed/parameter sweep if claims are expanded.
- Retain exact third-party releases/commits and missing notices where recoverable.

### Actions requiring the student

- Freeze a genuine source revision and keep real version-control history from that
  point onward. If result-affecting source changes after r1, run and retain a
  clearly named successor rather than relabelling r1.
- Complete the university-library search, export and real screening counts.
- Verify licences/provenance for dependencies, inputs and figures.
- Check module rules, ethics implications and the required AI-assistance
  declaration.
- Review the retained RQ interpretation, assemble the dissertation and verify its
  template, word limit, references, figure cross-references and English.
