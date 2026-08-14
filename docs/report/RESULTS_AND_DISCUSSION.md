# Results and discussion

## 1. Evidence scope and experiment design

This chapter reports the accepted formal evidence package
[`formal_20260811_r2`](../../results/formal_20260811_r2/README.md). It supersedes
`formal_20260811_r1`, which is retained only as a pilot and synchronization-defect
audit trail; r1 timings are not pooled with or quoted as final results.

The final study contains three complementary Release datasets:

- three interactive CPU workload configurations, with 30 measured rows;
- a one-factor CPU sensitivity study containing 11 configurations and 110 rows;
  and
- nine matched deterministic CPU/GPU configurations, with 90 measured rows.

Every formal configuration used two discarded warm-ups and ten measured
repetitions. The matched matrix varies terrain size and droplet count and also
includes seeds `1`, `77` and `2026` for the 64 x 64 / 64-droplet case. Exact
invocations are retained in
[`COMMANDS.txt`](../../results/formal_20260811_r2/COMMANDS.txt). The declared test
system is an AMD Ryzen 9 9955HX CPU and NVIDIA GeForce RTX 5060 Laptop GPU (driver
596.49), running Windows build 26200 with MSVC 1944 and the `Turbo` power scheme;
the full capture is in
[`ENVIRONMENT.txt`](../../results/formal_20260811_r2/ENVIRONMENT.txt).

The package uses a two-phase provenance freeze described in
[`PROVENANCE.md`](../../results/formal_20260811_r2/PROVENANCE.md). Git revision
`e8f27b5e250083988700985d7c61493869bcc9f1`, `SOURCE_SHA256.txt`,
`BINARY_SHA256.txt` and `RAW_SHA256.txt` bind the measurement source,
executables/SPIR-V and raw rows. `ANALYSIS_SOURCE_SHA256.txt` separately binds the
four final analysis scripts because two presentation-layer parsing fixes were
made after measurement without changing a CSV, command, executable, shader or
measured value. `ARTIFACT_SHA256.txt` protects the frozen retained package.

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
positive answer within the tested domain. It does not establish universal
correctness, calibrated hydrology or geomorphological validity.

### 2.1 Automated, Vulkan and packaging checks

| Evidence | Retained result | Interpretation |
|---|---|---|
| [`ctest_debug.txt`](../../results/formal_20260811_r2/logs/ctest_debug.txt) | 4/4 tests passed | CPU unit/invariant, CPU harness smoke, GPU verification and the Debug compute-validation test pass. |
| [`ctest_release.txt`](../../results/formal_20260811_r2/logs/ctest_release.txt) | 3/3 tests passed | The non-validation gates pass in the optimized build used for timing. |
| [`gpu_compute_validation_verbose.txt`](../../results/formal_20260811_r2/logs/gpu_compute_validation_verbose.txt) | 0 errors, 0 warnings; verification passed | The headless compute executable is clean in the retained Khronos validation-layer run. |
| Nine paired CSV files | 90/90 measured rows completed; all GPU timestamps valid | Every declared paired invocation is non-inert and satisfies the lifecycle, numerical and mass gates. |
| [`post-cleanup renderer validation`](../../results/formal_20260811_r2/logs/renderer_validation_post_cleanup/SUMMARY.txt) | 240 frames, exit code 0, zero validation-error matches | The final interactive graphics path completes the finite validation smoke after normal/abnormal cleanup changes. |
| [`installed_gpu_smoke.csv`](../../results/formal_20260811_r2/logs/installed_gpu_smoke.csv) | Two repetitions verified from the installed executable without an explicit shader path | The installed benchmark locates its packaged deterministic shader and runs outside the build-tree invocation. |
| [`installed_renderer_summary.txt`](../../results/formal_20260811_r2/logs/installed_renderer_summary.txt) | 60 frames, exit code 0 | The packaged interactive executable launches and completes a finite installed-tree run. |

The earlier r1 renderer run found illegal presentation-semaphore reuse. That
failure remains preserved under the superseded pilot directory. The repair
indexed render-finished semaphores by acquired swapchain image; the final r2
renderer run then completed without a validation error. This before/after trail
is useful engineering evidence, but only the clean r2 run represents the final
artifact state.

### 2.2 Mass accounting, finite state and repeatability

The interactive CPU ledger is terrain height plus sediment carried by live
droplets plus boundary outflow. Across the formal CPU workload matrix, all runs
completed with finite metrics. The maximum errors by configuration were:

| Terrain | Maximum active droplets | Maximum absolute mass error | Maximum relative mass error |
|---:|---:|---:|---:|
| 64 x 64 | 256 | `5.8877e-5` | `2.937e-9` |
| 128 x 128 | 1,024 | `3.1587e-4` | `3.940e-9` |
| 256 x 256 | 4,096 | `2.8798e-3` | `8.980e-9` |

Source: [`CPU_SUMMARY.md`](../../results/formal_20260811_r2/analysis/CPU_SUMMARY.md).

The largest absolute represented solid-mass error across either backend in the
paired study was `0.00127359`. Every paired row remained inside the predeclared
bound `max(0.01, |initial mass| x 2e-7)`. These observations support internal
accounting under the project's unit-cell model. They do not establish conservation
of water or energy, nor calibration to a real material.

Repeatability is supported at three levels. The CPU reset test restores both state
and random sequence. Every CPU workload and sensitivity file retains one stable
final-terrain FNV-1a-64 hash across its ten repetitions. Each of the nine paired
files independently retains stable CPU height, CPU droplet, GPU height and GPU
droplet hashes across ten repetitions. CPU and GPU hashes are not expected to be
equal because the accepted comparison allows bounded floating-point differences.

The unit suite complements the formal data with strict P2/P5 input checks,
analytic sampling, finite/non-negative invariants, fixed-tick frame partitioning,
reset reproducibility, dynamic-cap mass preservation, minimum-terrain handling
and boundary outflow. Uncertainty remains for untested parameter combinations and
cross-device/build repeatability, not for an observed failure in r2.

## 3. RQ2 — relationship between matched CPU and GPU outputs

RQ2 asks how closely the deterministic CPU reference and Vulkan compute baseline
agree when initial terrain, work stream, parameters and update order are matched.

| Terrain | Droplets | Seed | Steps | n | Height RMSE | Maximum absolute height difference |
|---:|---:|---:|---:|---:|---:|---:|
| 32 x 32 | 64 | 77 | 120 | 10 | `1.15516e-4` | `0.00315666` |
| 64 x 64 | 64 | 1 | 120 | 10 | `1.64562e-6` | `2.00272e-5` |
| 64 x 64 | 64 | 77 | 120 | 10 | `1.62498e-6` | `2.19345e-5` |
| 64 x 64 | 64 | 2026 | 120 | 10 | `1.44580e-6` | `2.67029e-5` |
| 128 x 128 | 16 | 77 | 120 | 10 | `2.77378e-7` | `7.62939e-6` |
| 128 x 128 | 64 | 77 | 120 | 10 | `6.18398e-7` | `1.14441e-5` |
| 128 x 128 | 256 | 77 | 120 | 10 | `1.89579e-6` | `8.67844e-5` |
| 128 x 128 | 1,024 | 77 | 120 | 10 | `7.05450e-6` | `4.57764e-4` |
| 256 x 256 | 64 | 77 | 120 | 10 | `2.95381e-7` | `1.33514e-5` |

**Table 1.** Matched CPU/GPU numerical differences, generated from
[`analysis/summary.csv`](../../results/formal_20260811_r2/analysis/summary.csv).

The largest RMSE, `1.15516e-4`, is below the predeclared `1e-3` gate. The largest
cell difference, `0.00315666`, is below the `1e-2` gate. Exact lifecycle-count
agreement and the mass gate were also required by `--verify`; every measured run
passed. Accuracy columns have zero within-configuration standard deviation because
the fixed input and ordered transition reproduced the same output while timing
varied.

The 32 x 32 case has the largest aggregate error despite being the smallest
terrain. Resolution is therefore not a reliable proxy for numerical agreement.
Boundary interactions and the relative influence of each update are plausible
contributors, but the retained experiment does not isolate a cause.

The optional field export gives spatial evidence for the representative 128 x 128
/ 256-droplet / seed-77 case. It contains all 16,384 unique cells. Its RMSE is
`1.8957885e-6`, maximum absolute difference is `8.6784363e-5` at cell `(70, 49)`,
and 3,219 cells differ at bit level. The CPU and GPU height sums differ by only
`4.7683716e-5`.

![Figure 1. Signed GPU-minus-CPU height difference for the representative paired field. The colour scale is normalized to the maximum absolute difference and therefore makes small errors visually prominent.](../../results/formal_20260811_r2/analysis/field_difference_heatmap.svg)

![Figure 2. CPU, GPU and signed-difference profiles along the central row of the representative field.](../../results/formal_20260811_r2/analysis/field_central_cross_section.svg)

The defensible answer to RQ2 is that the two ordered implementations agree within
the declared bounds for nine configurations, including three seeds at one
workload. This does not establish the same bounds for every parameter, terrain,
compiler, driver or device.

## 4. RQ3 — performance and workload scaling

### 4.1 Interactive CPU workload scaling

The standalone CPU configurations increase terrain dimension, spawn rate and live
droplet cap together. They measure combined workload scaling, not an isolated
resolution-complexity law.

| Terrain | Cap | Spawn/s | Updates | n | Median elapsed (ms) | Sample SD (ms) | Median droplet steps/s |
|---:|---:|---:|---:|---:|---:|---:|---:|
| 64 x 64 | 256 | 64 | 600 | 10 | `2.947` | `0.150` | `1.280e7` |
| 128 x 128 | 1,024 | 256 | 600 | 10 | `21.540` | `1.866` | `1.325e7` |
| 256 x 256 | 4,096 | 1,024 | 600 | 10 | `106.531` | `3.943` | `1.636e7` |

**Table 2.** Interactive CPU Release workload scaling. Source:
[`CPU_SUMMARY.md`](../../results/formal_20260811_r2/analysis/CPU_SUMMARY.md).

![Figure 3. Interactive CPU workload scaling. Bars show median elapsed time for 600 updates; the line shows median droplet-step throughput.](../../results/formal_20260811_r2/analysis/cpu_scaling.svg)

From the smallest to largest combined configuration, median elapsed time increases
by `36.14x`, while executed droplet steps increase by `46.21x`. Median throughput
increases from `1.280e7` to `1.636e7` droplet steps/s. Fixed overhead and different
live-droplet occupancy may contribute, but terrain size, spawn rate and cap are
confounded by design. The correct conclusion is that the current single-threaded
interactive solver completes the three declared workloads with the reported
timings; an asymptotic resolution law is not identified.

### 4.2 Matched CPU/GPU performance

| Terrain | Droplets | Seed | CPU kernel median (ms) | GPU kernel median (ms) | CPU/GPU kernel ratio | CPU/GPU end-to-end ratio |
|---:|---:|---:|---:|---:|---:|---:|
| 32 x 32 | 64 | 77 | `1.0200` | `17.5032` | `0.0598x` | `0.0547x` |
| 64 x 64 | 64 | 1 | `1.1732` | `22.3398` | `0.0518x` | `0.0451x` |
| 64 x 64 | 64 | 77 | `1.0991` | `21.2840` | `0.0557x` | `0.0508x` |
| 64 x 64 | 64 | 2026 | `1.1751` | `20.2458` | `0.0635x` | `0.0604x` |
| 128 x 128 | 16 | 77 | `0.2438` | `3.6941` | `0.0645x` | `0.0481x` |
| 128 x 128 | 64 | 77 | `1.0042` | `19.9427` | `0.0496x` | `0.0444x` |
| 128 x 128 | 256 | 77 | `4.0250` | `59.0630` | `0.0631x` | `0.0616x` |
| 128 x 128 | 1,024 | 77 | `15.8741` | `295.9103` | `0.0579x` | `0.0577x` |
| 256 x 256 | 64 | 77 | `0.9611` | `15.7622` | `0.0613x` | `0.0580x` |

**Table 3.** Median matched timings and ratios; `n=10` per configuration. Source:
[`SUMMARY.md`](../../results/formal_20260811_r2/analysis/SUMMARY.md).

![Figure 4. Mean deterministic CPU and GPU kernel times. Error bars show sample standard deviation.](../../results/formal_20260811_r2/analysis/kernel_times.svg)

![Figure 5. Median CPU/GPU kernel-time ratio. The dashed line is parity; every measured configuration is below it.](../../results/formal_20260811_r2/analysis/kernel_speedup.svg)

Grouped median kernel ratios range from `0.050x` to `0.065x`; zero of nine
configurations reach parity. End-to-end ratios range from `0.044x` to `0.062x`.
Equivalently, the serial deterministic GPU kernel takes approximately `15.5` to
`20.2` times the paired CPU kernel time on this machine. The formal result is a
consistent slowdown, not GPU acceleration.

The ratio remains in a narrow low range as the 128 x 128 droplet workload grows
from 16 to 1,024. This is consistent with both references doing ordered
per-droplet work while the GPU pays dispatch, barrier and synchronization costs.
That is an interpretation of this implementation and matrix, not a general law
about GPU erosion.

## 5. Parameter sensitivity as supporting evaluation

The one-factor CPU study holds the procedural input, seeds, workload, fixed step
and all non-varied parameters constant. It changes capacity, erosion, deposition,
evaporation and erosion radius independently at low and high levels.

![Figure 6. Eroded material, deposited material and outflow relative to the baseline for the one-factor sensitivity study.](../../results/formal_20260811_r2/analysis/sensitivity_outcomes.svg)

The results demonstrate that controls are not inert. Relative to baseline, the
low-capacity case reduces eroded material to `0.496x`, while the high-capacity
case increases it to `1.343x`. Low evaporation increases erosion, deposition and
outflow to `1.509x`, `1.563x` and `1.741x`; high evaporation reduces those values
to `0.451x`, `0.555x` and `0.171x`. Deposition and radius settings also change the
material-flow outcomes, although not always in the direction suggested by a
single parameter name because droplet lifetime, carrying and boundary loss
interact.

Height standard deviation changes only between approximately `0.999x` and
`1.003x` of baseline. This coarse global descriptor is therefore insensitive to
many localized changes visible in the mass-flow metrics. The study supports
parameter sensitivity and repeatability for one synthetic terrain; it does not
calibrate the controls to soil, rainfall or physical time.

## 6. RQ4 — cost of determinism and route to parallelism

The negative performance result answers RQ4 more usefully than an unsupported
speedup claim. The current shader launches one effective invocation per tick,
processes work items in stable order and separates ticks with memory dependencies.
This removes concurrent height scatter and gives a repeatable CPU/GPU numerical
oracle, but it leaves GPU parallel resources largely unused.

Parallelisation therefore requires an explicit semantic change. A synchronous
plan–reduce–apply–finalize formulation could let droplets plan from a frozen
height field and resolve shared-cell contributions through deterministic
reduction. That formulation needs a matched CPU oracle of its own. Its difference
from the current serial in-place model would be an experimental result, not
automatically an implementation error. The staged design and gates are detailed
in [`GPU_PARALLELISATION_ROADMAP.md`](../technical/GPU_PARALLELISATION_ROADMAP.md).

## 7. Threats to validity and limitations

| Threat or limitation | Effect on interpretation | Required treatment |
|---|---|---|
| One laptop, GPU and driver | Timings cannot be generalized to other hardware. | Restrict performance statements to the recorded Ryzen 9 / RTX 5060 Laptop system. |
| Three seeds are tested at only one paired workload; most cases use seed 77 | Wider trajectory and input diversity remains uncertain. | State the tested matrix; cross more seeds with sizes and workloads before broadening the numerical claim. |
| Paired model parameters are fixed | Agreement is not established across the full legal material-control range. | Add a paired parameter sweep prospectively if that broader claim is needed. |
| Interactive CPU factors change together | Resolution, spawn rate and cap effects cannot be separated. | Call Table 2 combined workload scaling; use a factorial study for causal attribution. |
| One-factor sensitivity uses one synthetic terrain | Effects may depend on terrain and interactions; it cannot show parameter interactions. | Interpret it as responsiveness evidence and use factorial/multi-terrain work for causal or domain claims. |
| The GPU baseline is globally ordered | It is a correctness oracle, not representative parallel GPU code. | Interpret slowdown as the cost of this design; retain the serial oracle when adding a parallel backend. |
| Ten repetitions per configuration | Descriptive variability is available, but no population-level hardware inference follows. | Report `n`, raw rows and descriptive statistics; avoid unsupported significance claims. |
| Power scheme is recorded, but temperature and background-load traces are not | Residual timing variation may reflect uncontrolled system state. | Disclose the omission and record these controls in a successor study. |
| FNV output hashes are stable only within each retained file | Cross-build and cross-device determinism is not established. | Compare independently retained packages before making a portability claim. |
| Representative field export covers one case | Spatial error structure of the largest-error 32 x 32 case is not retained. | Treat the field plots as a worked example, not a complete spatial survey. |
| No calibrated ground truth or participant study | Results do not establish physical realism, predictive accuracy, usability or perceived quality. | Keep claims to software invariants, bounded cross-backend agreement, control sensitivity and measured performance. |

## 8. Answers to the research questions

- **RQ1:** Within the automated and formal domain, the implementations remain
  finite and repeatable and retain very small represented solid-mass error.
  Debug 4/4 and Release 3/3 tests pass; compute validation reports zero errors and
  warnings; the renderer completes 240 frames with zero validation-error matches;
  the installed compute benchmark verifies successfully; and the installed
  renderer completes its 60-frame smoke with exit code 0. This is software
  correctness relative to the declared specification, not physical validation.
- **RQ2:** Across nine 120-step paired configurations, including three seeds at
  64 x 64 / 64 droplets, CPU and GPU results remain inside the declared bounds.
  The largest RMSE is `1.15516e-4`, and the largest cell difference is
  `0.00315666`. A representative full field independently confirms small,
  spatially localized differences.
- **RQ3:** Interactive CPU median time rises from `2.947` to `106.531 ms` across
  the combined workload matrix. The ordered GPU baseline is slower than the
  paired CPU reference in every configuration: grouped median kernel ratios are
  `0.050x–0.065x`, and end-to-end ratios are `0.044x–0.062x`.
- **RQ4:** Stable serial ordering supplies a race-free, repeatable correctness
  oracle but defeats GPU parallelism and incurs dispatch/synchronization cost. A
  scalable successor must declare and validate a batched semantic model rather
  than silently changing update order.

## 9. Prioritized future work

1. **Expand external validity deliberately.** Cross several predeclared seeds,
   terrains and paired model-parameter levels; isolate resolution from droplet
   count and repeat on another available device only with hardware-bounded claims.
2. **Add physical or perceptual validation only if the claim changes.** A claim
   about realism, predictive accuracy or usability requires calibrated field data
   or a prospective participant study with provenance/ethics controls.
3. **Specify a batched CPU oracle.** Implement and analytically test
   plan–reduce–apply–finalize semantics before parallel GPU work.
4. **Parallelize in gated stages.** Add private contribution generation,
   deterministic grouping/reduction and one-writer-per-cell application, rejecting
   speed improvements that violate lifecycle, finite-state or mass gates.
5. **Extend deployment validation.** Add clean-machine packaging evidence,
   representative UI screenshots, missing-resource and unwritable-output checks,
   plus resize/minimize/restore lifecycle coverage beyond the retained installed
   60-frame smoke.
6. **Preserve provenance.** Keep the measurement/analysis freeze split, retain all
   failed or excluded runs and regenerate a new run identifier after any
   result-affecting source change.

The principal finding is deliberately negative but technically useful: this
project demonstrates a validated, measurable Vulkan compute path, while its final
formal data show that preserving global serial droplet order on this GPU is
substantially slower than the matched CPU reference. The result establishes a
defensible correctness baseline and motivates a clearly different parallel design
without overstating the current implementation.
