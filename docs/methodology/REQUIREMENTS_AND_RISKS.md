# Requirements, success criteria, and risk register

Baseline date: 2026-08-11  
Document status: prospective acceptance criteria. Historical claims are limited to evidence available in the repository.

## Aim

To design and evaluate a reproducible, interactive terrain-erosion artifact that compares a serial CPU droplet formulation with an explicitly defined Vulkan compute formulation, while distinguishing software correctness and visual plausibility from predictive geomorphology.

## Research questions

- **RQ1 - correctness:** Does each implementation preserve the represented solid mass, remain finite, and produce repeatable results under a fixed workload?
- **RQ2 - numerical relationship:** Under matched initial conditions and update semantics, how closely do CPU and GPU height fields and aggregate sediment statistics agree?
- **RQ3 - performance:** How do simulation-only time and throughput scale with terrain resolution and droplet workload on the declared test system?
- **RQ4 - design trade-off:** Which representation and synchronization decisions enable GPU parallelism, and what changes in semantics, memory use, determinism, or output quality do they require?

## Functional requirements

| ID | Requirement | Verification evidence |
|---|---|---|
| FR-01 | Load a validated P2/P5 PGM height field or generate a deterministic synthetic terrain. | Automated loader tests; input metadata in run output. |
| FR-02 | CPU simulation implements gradient-driven motion, capacity, erosion, deposition, evaporation, termination, and boundary outflow. | Unit/invariant tests and equation-to-code table. |
| FR-03 | A real Vulkan compute pipeline modifies a height field; rendering alone does not satisfy this requirement. | Compute shaders, dispatch code, readback test. |
| FR-04 | CPU and GPU experiments accept an explicit seed, terrain size, workload, and parameter set. | CLI help, CSV configuration columns, repeatability test. |
| FR-05 | The interactive application renders terrain and active droplets and exposes documented parameter presets. | GUI inspection and screenshot evidence. |
| FR-06 | Experiments export machine-readable raw results and final height fields or hashes. | CSV schema, result directory and analysis script. |
| FR-07 | Reset restores both state and random-number sequence when requested. | Automated reset-repeatability test. |

## Non-functional requirements

| ID | Requirement | Acceptance criterion |
|---|---|---|
| NFR-01 | Solid-mass accounting | Absolute and relative error are reported; regression tests use a documented tolerance and cover every termination/control path. |
| NFR-02 | Finite state | No NaN/Inf; water and sediment remain non-negative for validated parameter ranges. |
| NFR-03 | Frame independence | Equal simulated time split into supported caller time partitions produces equal state or a documented tolerance. Formal benchmarks use fixed ticks, not render-frame time. |
| NFR-04 | Repeatability | Same executable, seed, configuration, and hardware produces identical hashes for deterministic paths. Any unavoidable GPU variation is measured and disclosed. |
| NFR-05 | Vulkan correctness | Zero validation errors in the recorded smoke run; per-frame dynamic buffers are not written while in use; compute/graphics dependencies are explicit. |
| NFR-06 | Fair timing | Release build, validation disabled, warm-up separated, simulation-only timing boundary, CPU steady clock, GPU timestamp queries, repeated samples. |
| NFR-07 | Reproducibility | README identifies dependencies, exact commands, inputs, outputs, hardware/software environment, and interpretation of results. |
| NFR-08 | Portability boundary | Supported Windows/VS2022/Vulkan configuration is explicit; unsupported platforms are not implied. |
| NFR-09 | Failure behaviour | Invalid inputs and missing resources produce actionable errors rather than silent corruption or process abort where recovery is possible. |

## Success criteria by claim

| Claim | Required evidence before it may appear in the dissertation |
|---|---|
| “The CPU implementation is correct with respect to its specification.” | Analytic sampling tests, lifecycle/edge tests, mass ledger, repeatability, parameter validation, and fixed-tick tests all pass. |
| “GPU erosion is implemented.” | A compute dispatch changes a read-back height field and passes mass/finite-state checks; a background-clear shader is insufficient. |
| “GPU is faster than CPU.” | Matched workload and semantics, timestamp methodology, repeated Release measurements and uncertainty; the claim is omitted if results do not support it. |
| “The outputs are similar.” | Predeclared height-field RMSE/max error plus aggregate descriptors, with representative difference maps. |
| “The terrain is realistic.” | This strong claim is not made without a perceptual or geomorphological validation study. The supported phrase is “visually plausible for interactive terrain authoring”. |

## Risk register

Probability and impact use Low/Medium/High. Residual status must be updated after verification.

| Risk | Probability | Impact | Mitigation and evidence | Residual status |
|---|---|---|---|---|
| Parallel droplets race while writing shared height cells. | High | High | Define synchronous batch semantics; generate bounded contributions then apply in a separate pass, or use another explicitly justified conflict strategy. Compare against matching CPU reference. | Controlled for the current one-invocation serial GPU baseline, including 90 verified r2 rows; open for any parallel successor. |
| CPU and GPU are labelled “same algorithm” despite different update ordering. | High | High | Specify state transition and timing boundary; compare only matched semantics; discuss serial in-place path separately. | Controlled in documentation and the paired formal harness; the interactive CPU path remains a separate workload contract. |
| GUI control silently violates mass conservation. | High | High | Regression test dynamic cap changes; do not discard live sediment. | Remediated in code and covered by the dynamic-cap mass test; retain in every frozen suite. |
| CPU writes a mapped vertex buffer still read by an in-flight frame. | High | High | Per-frame dynamic vertex buffers updated only after the owning fence signals. | Controlled by per-frame ownership and the final post-cleanup 240-frame Debug renderer validation smoke; resize/minimize stress remains optional. |
| A presentation semaphore is reused before presentation releases it. | High | High | Index render-finished semaphores by acquired swapchain image and validate a finite-frame run. | The superseded pilot caught the defect; the final r2 post-cleanup 240-frame run exits 0 with zero validation-error matches after repair. |
| Benchmark includes rendering, VSync, validation, or transfer asymmetrically. | High | High | Headless/fixed-workload runner; report kernel-only and end-to-end separately. | Controlled for r2: 30 CPU and 90 paired Release timing rows use separate boundaries, exact commands, two warm-ups and ten repetitions; validation is measured separately. |
| Random reset or render frame rate changes output. | High | Medium | Explicit seed; reset RNG; spawn inside fixed ticks; benchmark by fixed tick count. | Remediated and retained in Debug/Release reset/frame-partition tests; broader partitions/seeds would extend coverage. |
| Height-field resolution changes implicit physical scale. | High | Medium | Describe units as normalized grid units; either scale parameters with cell spacing or present resolution sensitivity as a limitation. | Open and explicitly disclosed; r2 varies resolution but the interactive matrix does not isolate or physically rescale it. |
| PGM parsing accepts malformed/truncated input or CRLF shifts binary data. | Medium | Medium | Strict parsing and fixture-based tests. | Remediated for P2/P5, 8/16-bit, CRLF, range and truncation fixtures. |
| Shader source and executed SPIR-V diverge. | Medium | High | Build shader dependencies, copy installed resources and retain exact executable/SPIR-V hashes. | Controlled for r2 by `BINARY_SHA256.txt`, matching Debug/Release/installed SPIR-V hashes, passing compute validation and installed benchmark smoke. |
| The retained experiment is not bound to an identifiable source/binary revision. | High | High | Record a genuine revision, measurement-time source hashes and executable/SPIR-V hashes; rerun after result-affecting changes. | Controlled for r2 by Git `e8f27b5…`, `SOURCE_SHA256.txt`, `BINARY_SHA256.txt`, `RAW_SHA256.txt` and the two-phase `PROVENANCE.md`. |
| Post-measurement analysis changes are confused with changes to raw measurements. | Medium | High | Freeze raw rows first; hash final analysis tools separately; document any parser-only correction. | Controlled: r2 retains immutable raw hashes plus `ANALYSIS_SOURCE_SHA256.txt`; the float32 tolerance/radius-label correction is documented and did not change measurements. |
| GPU/driver unavailable on examiner machine. | Medium | High | CPU fallback, explicit requirements, actionable diagnostics, pre-generated raw results, and a short recorded demonstration if regulations allow. | Partly mitigated by retained raw/summary evidence, CPU path, installed GPU verification and a 60-frame installed renderer smoke; live reproduction remains hardware-dependent. |
| Overclaiming physical validity. | Medium | High | Scope statement, literature comparison, limitations, and claim-to-evidence table. | Controlled by documentation review. |
| Third-party or heightmap licensing is unclear. | Medium | Medium | Synthetic default input; dependency/version/licence inventory; retain upstream notices; document user-supplied data responsibility. | Open until notice audit. |
| AI-assisted work conflicts with course rules. | Unknown | High | Student checks module/university policy, declares assistance where required, reviews every change, and remains able to explain and defend the work. No fabricated personal process or results. | Requires student action. |
| Schedule leaves insufficient time for evaluation and writing. | High | High | Freeze scope early; run correctness gates before performance; write background/method concurrently; preserve raw data. | Formal evaluation, provenance binding and main chapter drafts are complete; final library search, student reflection, assembly and proofreading remain active. |

## Traceability rule

Every final figure, table, and conclusion must name the RQ and requirement it supports. Every failed requirement remains visible in the limitations section; it is not removed from this document to make the project appear complete.
