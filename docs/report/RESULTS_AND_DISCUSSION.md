# Results and discussion

## 1. Evidence scope and experiment design

The results in this chapter are derived from the retained artifact
[`results/formal_20260811_r1`](../../results/formal_20260811_r1/README.md). The
artifact contains two experiments that must remain separate:

1. an **interactive CPU workload-scaling study** using
   `RealtimeErosionSimulator`; and
2. a **matched deterministic CPU/GPU study** in which both implementations consume
   the same pre-generated work stream and ordered state transition.

Both studies used Release executables, two discarded warm-up repetitions and ten
measured repetitions per configuration. The first study contains three
configurations and 30 measured rows; the paired study contains seven
configurations and 70 measured rows. Exact invocations are retained in
[`COMMANDS.txt`](../../results/formal_20260811_r1/COMMANDS.txt). Hardware and
software context are retained in
[`ENVIRONMENT.txt`](../../results/formal_20260811_r1/ENVIRONMENT.txt) and
[`HARDWARE_SUPPLEMENT.txt`](../../results/formal_20260811_r1/HARDWARE_SUPPLEMENT.txt).
The machine used an AMD Ryzen 9 9955HX (16 physical and 32 logical cores), an
NVIDIA GeForce RTX 5060 Laptop GPU with driver 596.49, Windows build 26200, and
MSVC 1944.

The twelve entries in
[`RAW_SHA256.txt`](../../results/formal_20260811_r1/RAW_SHA256.txt) were rechecked
during the evidence audit and matched the current raw CSV, commands and
environment files. These hashes protect the listed evidence but do **not** identify
the source revision, executable, SPIR-V shader, analysis output or final height
field. Any result-affecting source change therefore requires a clearly named
successor package rather than retrospective alteration of r1.

The CPU/GPU ratio is defined throughout as

\[
R = \frac{t_{CPU}}{t_{GPU}}.
\]

Consequently, `R < 1` means that the GPU is slower. Kernel-only and end-to-end
ratios are reported separately. The renderer and user interface are outside both
benchmark timing intervals.

## 2. RQ1 — software correctness and represented solid mass

RQ1 asks whether the implementations remain finite, repeatable and conservative
with respect to the represented solid-mass ledger. The evidence supports a
positive answer **within the tested domain**, rather than a universal correctness
or physical-validity claim.

### 2.1 Automated and Vulkan checks

The retained Debug and Release CTest logs each show all three registered tests
passing:

| Evidence | Retained result | Interpretation |
|---|---|---|
| [`ctest_debug.txt`](../../results/formal_20260811_r1/logs/ctest_debug.txt) | 3/3 tests passed | CPU unit/invariant, CPU harness smoke and selected GPU integration checks pass in Debug. |
| [`ctest_release.txt`](../../results/formal_20260811_r1/logs/ctest_release.txt) | 3/3 tests passed | The same gates pass in the optimized build used for measurement. |
| All seven paired raw CSV files | 70/70 measured rows completed with `--verify`; all GPU timestamps are valid | Every declared paired invocation is non-inert and meets the lifecycle, numerical and mass gates. |

The renderer validation trail is also informative. The first retained run
([`renderer_debug_stdout.txt`](../../results/formal_20260811_r1/logs/renderer_debug_stdout.txt))
reported repeated validation errors because a render-finished semaphore could be
reused before presentation released it. The error was repaired by indexing that
semaphore by the acquired swapchain image. The final
[`240`-frame summary](../../results/formal_20260811_r1/logs/renderer_validation_final/SUMMARY.txt)
records exit code `0` and zero validation-error matches. Preserving the failing and
passing logs is stronger evidence than presenting only the final state: it shows
that the diagnostic procedure found a real synchronization defect and that the
specific repair changed the outcome.

This renderer log must not be generalized to the separate headless compute
executable. The compute evidence presently establishes successful Vulkan API
execution, timestamp collection, readback and numerical verification. A retained
compute-specific validation-layer log would be an additional control.

### 2.2 Mass accounting and finite state

The interactive CPU ledger is terrain height plus sediment carried by live
droplets plus boundary outflow. Across the formal CPU matrix, all invocations
completed with finite metrics. The maximum errors by configuration were:

| Terrain | Maximum active droplets | Maximum absolute mass error | Maximum relative mass error |
|---:|---:|---:|---:|
| 64 x 64 | 256 | `5.8877e-5` | `2.937e-9` |
| 128 x 128 | 1,024 | `3.1587e-4` | `3.940e-9` |
| 256 x 256 | 4,096 | `2.8798e-3` | `8.980e-9` |

Source: [`CPU_SUMMARY.md`](../../results/formal_20260811_r1/analysis/CPU_SUMMARY.md).

The largest absolute represented solid-mass error across either backend in the
paired study was `0.00127359`. Every paired row remained inside the predeclared
bound `max(0.01, |initial mass| x 2e-7)`. The absolute error grows with the amount
of represented material and work, while the interactive CPU relative errors
remain below `9e-9`. These observations support internal accounting under the
project's unit-cell model. They do not show conservation of water, energy or a
calibrated real material.

The unit suite provides complementary path coverage: strict input, analytic
height/gradient sampling, finite/non-negative state, fixed-tick partitioning,
reproducible reset, dynamic-cap preservation, minimum terrain and boundary
outflow. Remaining uncertainty concerns untested combinations and explicit final
field hashes across independent processes, not a failure observed in the formal
rows.

## 3. RQ2 — relationship between matched CPU and GPU outputs

RQ2 asks how closely the deterministic CPU reference and Vulkan compute baseline
agree when initial terrain, work items, parameters and update order are matched.
Table 1 reproduces the retained grouped numerical results.

| Terrain | Droplets | Steps | n | Height RMSE | Maximum absolute height difference |
|---:|---:|---:|---:|---:|---:|
| 32 x 32 | 64 | 120 | 10 | `1.15516e-4` | `0.00315666` |
| 64 x 64 | 64 | 120 | 10 | `1.62498e-6` | `2.19345e-5` |
| 128 x 128 | 16 | 120 | 10 | `2.77378e-7` | `7.62939e-6` |
| 128 x 128 | 64 | 120 | 10 | `6.18398e-7` | `1.14441e-5` |
| 128 x 128 | 256 | 120 | 10 | `1.89579e-6` | `8.67844e-5` |
| 128 x 128 | 1,024 | 120 | 10 | `7.05450e-6` | `4.57764e-4` |
| 256 x 256 | 64 | 120 | 10 | `2.95381e-7` | `1.33514e-5` |

**Table 1.** Matched CPU/GPU numerical differences, generated from
[`analysis/summary.csv`](../../results/formal_20260811_r1/analysis/summary.csv).

The largest RMSE, `1.15516e-4`, is below the predeclared `1e-3` gate. The largest
cell difference, `0.00315666`, is below the `1e-2` gate. Exact lifecycle-count
agreement and the mass gate were also required by `--verify`; every measured run
passed. Accuracy columns have zero within-configuration standard deviation in the
summary because the same fixed input and ordered transition reproduced the same
numeric outcome while timing varied.

The 32 x 32 case has the largest error despite being the smallest terrain. This
shows why resolution should not be used as a simple proxy for numerical agreement.
Boundary interactions and the relative influence of each update are plausible
contributors, but the retained aggregate metrics do not isolate a cause. A final
height-difference field would be required to locate and explain the discrepancy
spatially.

The defensible answer to RQ2 is therefore: the two implementations agree within
the predeclared bounds for the seven seed-77 configurations. The study does not
establish the same bound for every seed, erosion parameter, GPU or compiler, and
it does not compare complete droplet-state vectors or preserve final-field hashes.

## 4. RQ3 — performance and workload scaling

### 4.1 Interactive CPU workload scaling

The standalone CPU configurations increase terrain dimension, spawn rate and live
droplet cap together. They measure combined workload scaling, not the independent
complexity of terrain resolution.

| Terrain | Cap | Spawn/s | Updates | n | Median elapsed (ms) | Sample SD (ms) | Median droplet steps/s |
|---:|---:|---:|---:|---:|---:|---:|---:|
| 64 x 64 | 256 | 64 | 600 | 10 | `7.037` | `0.030` | `5.361e6` |
| 128 x 128 | 1,024 | 256 | 600 | 10 | `44.997` | `0.369` | `6.341e6` |
| 256 x 256 | 4,096 | 1,024 | 600 | 10 | `239.984` | `0.646` | `7.264e6` |

**Table 2.** Interactive CPU Release workload scaling. Source:
[`CPU_SUMMARY.md`](../../results/formal_20260811_r1/analysis/CPU_SUMMARY.md).

![Figure 1. Interactive CPU workload scaling. Bars show median elapsed time for 600 updates; the line shows median droplet-step throughput.](../../results/formal_20260811_r1/analysis/cpu_scaling.svg)

From the smallest to largest combined configuration, median elapsed time increases
by `34.10x`, while executed droplet steps increase by `46.21x`. Median
droplet-step throughput also increases from `5.361e6` to `7.264e6` steps/s. The
throughput change may reflect fixed overhead or different live-droplet occupancy,
but the factorial causes are confounded by construction. The result supports the
narrow statement that the current serial interactive solver completes these
declared workloads with low timing variation; it does not isolate an asymptotic
resolution law.

### 4.2 Matched CPU/GPU performance

| Terrain | Droplets | CPU kernel median (ms) | GPU kernel median (ms) | CPU/GPU kernel ratio | CPU/GPU end-to-end ratio |
|---:|---:|---:|---:|---:|---:|
| 32 x 32 | 64 | `2.6083` | `15.0896` | `0.1711x` | `0.1514x` |
| 64 x 64 | 64 | `2.7868` | `16.1300` | `0.1728x` | `0.1560x` |
| 128 x 128 | 16 | `0.5988` | `3.6648` | `0.1635x` | `0.1133x` |
| 128 x 128 | 64 | `2.3551` | `13.9365` | `0.1690x` | `0.1483x` |
| 128 x 128 | 256 | `9.5454` | `55.6698` | `0.1697x` | `0.1636x` |
| 128 x 128 | 1,024 | `39.9038` | `227.3739` | `0.1755x` | `0.1735x` |
| 256 x 256 | 64 | `2.3838` | `14.8068` | `0.1610x` | `0.1459x` |

**Table 3.** Median matched timings and ratios; `n=10` per configuration. Source:
[`SUMMARY.md`](../../results/formal_20260811_r1/analysis/SUMMARY.md).

![Figure 2. Mean deterministic CPU and GPU kernel times. Error bars show sample standard deviation.](../../results/formal_20260811_r1/analysis/kernel_times.svg)

![Figure 3. Median CPU/GPU kernel-time ratio. The dashed line is parity; every measured configuration is below it.](../../results/formal_20260811_r1/analysis/kernel_speedup.svg)

Grouped median kernel ratios range from `0.1610x` to `0.1755x`; zero of seven
configurations reach parity. End-to-end ratios range from `0.1133x` to `0.1735x`.
The formal result is therefore a consistent slowdown for the deterministic GPU
baseline on this laptop. It would be incorrect to call this GPU acceleration or
to invert the ratio only when presenting a favourable number.

The ratio remains in a relatively narrow range as the 128 x 128 droplet workload
increases from 16 to 1,024. This is consistent with both implementations doing
similar serial per-droplet work while the GPU pays a larger constant and
synchronization cost. It is an interpretation of this design and matrix, not a
general GPU-performance law.

## 5. RQ4 — cost of determinism and the route to parallelism

The negative performance result answers RQ4 more usefully than an unsupported
speedup claim. The current shader deliberately launches one effective invocation
per tick, processes work items in stable order, and separates ticks with memory
dependencies. This preserves the in-place observation order and removes concurrent
height scatter, giving a stable CPU/GPU correctness oracle. It also leaves the
GPU's parallel execution resources largely unused and incurs repeated dispatch,
barrier and synchronization overhead.

The data quantify that trade-off on the declared system: bounded numerical
agreement is obtained, but the grouped median GPU kernel takes approximately
`1 / 0.1755 = 5.70` to `1 / 0.1610 = 6.21` times the paired CPU kernel time. The
end-to-end penalty is larger in the smallest-work case because allocation,
submission, waiting and readback are less amortized. This result concerns the
globally ordered baseline only. It is not evidence that a batched parallel
erosion formulation, a different GPU, or GPU erosion in general is slower.

Parallelisation requires a declared semantic change. A synchronous
plan–reduce–apply–finalize formulation would let droplets plan from a frozen
height field and resolve shared-cell contributions in a deterministic reduction.
That model needs its own matched CPU oracle; its difference from the serial
in-place model is a research result, not an implementation error. The staged
design and acceptance gates are detailed in
[`GPU_PARALLELISATION_ROADMAP.md`](../technical/GPU_PARALLELISATION_ROADMAP.md).

## 6. Threats to validity and limitations

| Threat or limitation | Effect on interpretation | Required treatment |
|---|---|---|
| One laptop, GPU and driver | Timing cannot be generalized to other hardware. | Restrict performance statements to the recorded Ryzen 9 / RTX 5060 Laptop system. |
| One paired work-stream seed (`77`) and fixed model parameters | Numerical bounds may not cover other trajectories or material controls. | State the tested domain; add predeclared seeds/parameters before widening the claim. |
| Interactive CPU factors change together | Resolution, spawn rate and cap effects cannot be separated. | Call Table 2 combined workload scaling; use a factorial study for causal attribution. |
| The GPU baseline is globally ordered | It is a correctness oracle, not representative parallel GPU code. | Interpret slowdown as the cost of this design; retain the serial oracle when adding a new backend. |
| No final fields, hashes or difference maps | Aggregate errors cannot show where discrepancies occur or prove process-level field identity. | Export stable field hashes and representative difference images in a successor. |
| No durable source/binary/SPIR-V identifier in r1 | The exact measured code state cannot be reconstructed solely from the result directory. | Bind the final submission to a real revision/archive and rerun if result-affecting code changed. |
| Power, temperature and background-load state are not recorded | Timing variability and reproducibility controls are incomplete. | Disclose the omission; record these controls in a successor rather than inferring them. |
| Renderer validation and compute verification are separate | A clean renderer log does not prove the compute executable is validation-layer clean. | Claim numerical/API execution for compute until a compute-specific validation log is retained. |
| Ten repetitions per configuration | Descriptive variability is available, but no population-level hardware inference follows. | Report `n`, raw rows and descriptive statistics; avoid unsupported significance claims. |
| No calibrated ground truth or participant study | Results do not establish physical realism, predictive accuracy, usability or perceived quality. | Keep claims to software invariants, bounded cross-backend agreement and measured performance. |

The initial renderer failure is not omitted from this table of evidence. It is a
resolved internal-validity risk whose before/final logs demonstrate the value of
the validation procedure.

## 7. Answers to the research questions

- **RQ1:** Within the automated and formal test domain, the implementations remain
  finite, repeatable under their fixed inputs, and conservative to very small
  represented solid-mass error. Debug/Release tests pass and the repaired renderer
  has a clean 240-frame validation smoke. This is software correctness, not
  physical validation.
- **RQ2:** For seven 120-step, seed-77 configurations, the deterministic CPU and
  GPU height fields agree within the predeclared bounds. The largest RMSE is
  `1.15516e-4` and the largest cell difference is `0.00315666`.
- **RQ3:** Interactive CPU median time rises from `7.037` to `239.984 ms` across
  the combined workload matrix. The ordered GPU baseline is slower than its paired
  CPU reference in every configuration: median kernel ratios are
  `0.1610x–0.1755x` and median end-to-end ratios are `0.1133x–0.1735x`.
- **RQ4:** Stable serial ordering provides a race-free numerical oracle but defeats
  GPU parallelism and incurs dispatch/synchronization cost. A scalable successor
  must declare a batched semantic model and validate it against a matching CPU
  oracle rather than silently changing update order.

## 8. Prioritized future work

1. **Bind evidence to the final source.** Record a real source/archive checksum and
   executable/SPIR-V hashes. If result-affecting code changes after r1, create and
   retain a successor matrix.
2. **Close validation/export gaps.** Capture compute-specific validation-layer
   output, export final height fields or stable hashes, and generate a difference
   map for the largest-error case.
3. **Expand validity deliberately.** Add predeclared seeds and model-parameter
   levels; isolate terrain resolution from droplet count; record power/thermal
   controls. A second device is useful only if conclusions remain explicitly
   hardware-bounded.
4. **Specify a batched CPU oracle.** Implement and analytically test the
   plan–reduce–apply–finalize semantics before parallel GPU work.
5. **Parallelize in gated stages.** Introduce private contribution generation,
   deterministic grouping/reduction and one-writer-per-cell application, rejecting
   any speed improvement that violates lifecycle, finite-state or mass gates.
6. **Integrate with the interactive renderer last.** Preserve the headless serial
   oracle, then add persistent resources and asynchronous ownership only after the
   new backend passes numerical and Vulkan validation.
7. **Do not add realism or usability claims without a new study.** Terrain
   descriptors, field data or participant evaluation would need their own
   prospective method, ethics/provenance controls and evidence.

The principal finding is deliberately negative but technically useful: this
project demonstrates a correct, measurable Vulkan compute path, while its formal
data show that preserving global serial droplet order on the GPU is substantially
slower than the matched CPU reference. That evidence establishes a defensible
baseline and motivates a clearly different parallel design without overstating
the current implementation.

