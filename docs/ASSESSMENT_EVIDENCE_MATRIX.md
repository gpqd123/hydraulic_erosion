# COMP5200M assessment evidence matrix

## Purpose and interpretation

This document maps the supplied COMP5200M marking guidance to evidence that is
actually present in this repository. It is an evidence-readiness audit, not a
prediction of the examiner's mark. The numerical estimates below answer a narrower
question: *how complete and defensible is the present evidence package for each
major rubric category?* They must not be added together or quoted as marks.

The audit distinguishes four states:

- **Demonstrated** — source, documentation and an automated or inspectable check
  exist in the repository.
- **Substantial** — good evidence exists, but a bounded verification or final
  integration step is still missing.
- **Planned** — the method or tool exists, but the required results have not been
  collected and retained.
- **Absent** — no defensible evidence is currently available.

Confidence describes confidence in this audit finding, not confidence that an
examiner will award a particular grade. Line references identify the audited
working copy and may move as the project is edited.

### Evidence boundary

The repository now contains a retained formal experiment package at
`results/formal_20260811_r1`. It includes exact commands and contemporaneous
environment capture, SHA-256 hashes for the raw evidence inputs, 30 Release rows
for the interactive CPU solver, 70 Release rows for seven matched CPU/GPU
configurations, generated summary CSV/Markdown, and visually checked SVG/PNG
figures. Every configuration used two discarded warm-ups and ten measured
repetitions. The retained Debug and Release CTest logs each show all three
registered tests passing.

The first retained renderer validation run exposed illegal presentation-semaphore
reuse. Its log is preserved as an audit trail. After the semaphore was indexed by
the acquired swapchain image, a reproducible 240-frame Debug run exited normally
with zero validation-error matches in
`results/formal_20260811_r1/logs/renderer_validation_final/`. This log validates
the interactive renderer run. The headless compute benchmark is supported by
successful Vulkan API execution, timestamp/readback and numerical gates; no
separate retained validation-layer log for that compute executable is claimed.

The evidence remains bounded. The paired matrix uses one work-stream seed and one
machine, the raw hashes do not identify a durable source revision or final height
field, and power/thermal/background-load state is not retained. No claim in this
matrix relies on invented search counts, retrospective project history or human
evaluation.

## Executive readiness estimate

| Rubric category | Weight in guidance | Evidence readiness | Confidence | Principal reason for the estimate |
|---|---:|---:|---|---|
| Background research | 30% | **82/100** | Medium-high | A focused search protocol, critical literature matrix and substantial related-work draft exist. A university-library rerun, exported result set, real screening counts and final reference-list integration remain outstanding. |
| Methodology | 20% | **86/100** | Medium-high | Aim, RQs, requirements, architecture, predeclared metrics and a retained experiment package are explicit. Historical version-control evidence and a durable source revision for the captured run remain unavailable. |
| Implementation and validation | 20% | **92/100** | High | CPU, renderer and deterministic Vulkan compute are implemented; Debug/Release CTest, seven paired configurations and a clean 240-frame renderer validation run are retained. Compute validation-layer capture and broader parameter/seed coverage remain. |
| Results, evaluation and discussion | 20% | **87/100** | High | Immutable raw rows, environment/commands, grouped statistics, plots and an RQ-linked results/discussion chapter now exist. External validity, isolated-factor sensitivity and source/output hashes remain limited. |
| Presentation | 10% | **82/100** | Medium-high | Background, methodology and results/discussion drafts, technical diagrams, tables and generated figures exist. The final assembled dissertation, checked cross-references, word count and module-template compliance remain student work. |
| Competency in English | Pass/fail | **84/100 evidence readiness** | Medium-high | Existing English chapters are coherent and appropriately academic, but the pass/fail judgement applies to the final submitted dissertation. |

For calibration, `80–89` means that the repository offers strong, traceable
evidence with bounded remaining actions; it does not mean that an 80–89 mark is
likely. All major categories now exceed 80 evidence readiness, but final search,
provenance, dissertation assembly and student understanding still affect the
actual assessment.

## 1. Background research (30%)

| Rubric subcriterion | Concrete repository evidence | State and confidence | Evidence still required | Action that only the student can complete |
|---|---|---|---|---|
| Aim and problem context are suitable for a non-specialist reader. | The visual-synthesis, interactive-modelling and physical-prediction distinction is introduced in `docs/report/BACKGROUND_AND_RELATED_WORK.md:5-32`. The bounded aim and RQ1–RQ4 are stated in `docs/methodology/REQUIREMENTS_AND_RISKS.md:6-15`. | **Demonstrated; high.** The scope avoids equating visual plausibility with geomorphological prediction. | Integrate the material into the dissertation introduction; define height field, droplet model and Vulkan briefly before detailed terminology. | Confirm that the final aim matches the approved project proposal and explain any scope change from an optimized GPU solver to a deterministic GPU correctness baseline. |
| A systematic body of relevant scholarly background research or literature review is present. | `docs/research/SEARCH_PROTOCOL.md:1-81` records research questions, sources, query families, inclusion/exclusion rules, screening fields, bias controls and an update rule. `docs/research/LITERATURE_MATRIX.md:1-31` records fifteen primary or authoritative sources across foundational erosion, representation, GPU methods, evaluation, Vulkan and reproducibility. | **Substantial; medium-high.** The method is reproducible, but the document truthfully calls itself a working protocol rather than a completed systematic review. | Retain the final export and de-duplicated bibliography under `docs/research/search_exports/`; add a real flow/count table and final references. | Re-run the queries through the University of Leeds library and citation indexes, record actual identification/screening/eligibility/inclusion counts, and verify every bibliographic field. |
| Existing solutions and techniques are critically analysed rather than merely listed. | `docs/report/BACKGROUND_AND_RELATED_WORK.md` compares height fields, layered/voxel representations, grid/shallow-water, droplet and SPH methods; explains the shared-write ordering problem; and distinguishes reported visual evidence from physical validation. The synthesis in `docs/research/LITERATURE_MATRIX.md:23-31` explicitly limits transferable claims. | **Demonstrated; high.** Limitations are connected to this project's representation, ordering and evaluation choices. | In the final chapter, preserve comparison by theme and explicitly connect each design choice to alternatives and evidence; avoid a paper-by-paper catalogue. | Check that claims are supported by the original paper or normative specification, not only by the matrix summary. |
| Relevant legal, social, ethical and professional issues are addressed. | `docs/report/METHODOLOGY_AND_DESIGN.md` discusses data provenance, third-party licensing, misleading physical claims, GPU accessibility/energy and AI-assisted work. `docs/THIRD_PARTY.md:1-24` inventories dependencies and unresolved provenance. `docs/methodology/REQUIREMENTS_AND_RISKS.md:69-71` controls overclaiming, licensing and AI-policy risks. | **Substantial; high.** The important project-specific issues are identified honestly. | Resolve missing upstream versions/licence files; add final data/image provenance; retain an environmental/energy discussion proportional to measured outcomes. | Check current module/university AI rules and make the required declaration; decide the licence for original work; obtain permission and record provenance for any external height map or image. |
| Optional empirical context study, stakeholder input, requirements and risk analysis are used where appropriate. | Explicit FR-01–FR-07, NFR-01–NFR-09, claim gates and a risk register appear in `docs/methodology/REQUIREMENTS_AND_RISKS.md:17-74`. The project is framed as a technical artifact study rather than a stakeholder-led deployment. | **Demonstrated for requirements/risk; high.** No stakeholder study is claimed. | If usability or artist preference becomes a research claim, a prospective user-study method and ethics route would be required. A purely technical evaluation is valid under the rubric and current RQs. | Do not invent stakeholder consultation. Either disclose that requirements were technically derived, or conduct an approved prospective study with consent if the final scope genuinely requires one. |

### Background ceiling and route upward

The repository-side background work is already strong enough to support a good
chapter. The principal ceiling is evidential: the search has not been completed
through the university systems and no real screening counts/export are retained.
Completing that process, integrating citations consistently and tightening the
non-specialist opening would raise readiness above 90 without changing the code.

## 2. Methodology (20%)

| Rubric subcriterion | Concrete repository evidence | State and confidence | Evidence still required | Action that only the student can complete |
|---|---|---|---|---|
| Design is supported by clear justification. | `docs/report/METHODOLOGY_AND_DESIGN.md` justifies the artifact-centred method, single-layer height field, fixed ticks, explicit random work, mass ledger, per-frame graphics ownership and deterministic GPU baseline. `docs/technical/ALGORITHM_AND_ARCHITECTURE.md:9-449` supplies path/data-flow diagrams, equations, lifecycle sequence, timing boundaries and requirements-to-code-to-test traceability. Source evidence includes bilinear gradients (`src/terrain_erosion.cpp:194-207`), the CPU droplet transition (`src/terrain_erosion.cpp:334-389`), per-frame buffers (`src/vk_engine.h:124-131`) and the ordered compute shader (`shaders/erosion_deterministic.comp:1-270`). | **Demonstrated; high.** The important choices are justified by dependencies, validity and measurement boundaries. | Retain the equation/state-transition-to-code trace and sequence diagram in a concise final form so the report remains auditable without reproducing large source listings. | Verify that every design explanation matches the final submitted revision and be prepared to defend why the GPU baseline is ordered rather than parallel. |
| Proper software management uses version control and standard good practice. | CMake presets define reproducible Debug/Release workflows (`CMakePresets.json`); targets are separated into CPU core, GPU backend, renderer and benchmarks (`src/CMakeLists.txt`, `benchmarks/CMakeLists.txt`); tests are registered with labels/timeouts; shader dependencies and runtime copying are explicit. `results/formal_20260811_r1/logs/ctest_debug.txt` and `ctest_release.txt` retain passing frozen-run checks, while `docs/methodology/PROJECT_MANAGEMENT.md:1-42` truthfully begins a prospective recovery log. | **Substantial; medium-high.** Standard engineering practice and retained verification are visible, but the available Git metadata does not provide defensible historical development evidence or a durable source identifier for r1. | Bind the final submitted results to a genuine source revision/archive checksum and continue recording decisions in legitimate commits. | Use real version-control commits from now on. Do not backfill invented dates, sprint activity or commit messages; disclose the missing earlier history if relevant. |
| Data collection and preparation are appropriate where applicable. | The default terrain is generated from a fixed seed; strict P2/P5 input validation is implemented at `src/terrain_erosion.cpp:116-147` and tested at `src/terrain_erosion_tests.cpp:163-225`. `results/formal_20260811_r1/COMMANDS.txt`, `ENVIRONMENT.txt`, `HARDWARE_SUPPLEMENT.txt` and `RAW_SHA256.txt` retain inputs, execution context and raw-evidence integrity for 100 measured rows. | **Demonstrated for the declared experiment; high.** | Add a durable source/binary/shader identifier and final-field hash; repeat the paired matrix across additional seeds if making a domain-wide claim. | Record the source and licence of any non-generated height map and do not substitute an undocumented image during final capture. |
| Architecture is described schematically and textually where useful. | `docs/report/METHODOLOGY_AND_DESIGN.md` contains a CPU-interactive / paired-CPU-GPU / renderer / evidence data-flow diagram. `docs/technical/ALGORITHM_AND_ARCHITECTURE.md:9-449` distinguishes both CPU contracts and includes data-flow and fixed-tick lifecycle sequences. Module separation is visible in the CMake targets. | **Demonstrated; high.** | Number and cite the selected architecture/sequence figures from the final main text without overloading the chapter with implementation detail. | Inspect the rendered dissertation to ensure figures are legible and accessible in the required format. |
| A project-management approach is explained where useful. | The supplied Gantt is compared against repository evidence in `docs/methodology/PROJECT_MANAGEMENT.md:5-15`; prospective increments I1–I7 have explicit exit gates at lines 17–27. | **Substantial; medium-high.** The recovery approach is candid, but it is not historical proof that the original plan was followed. | Maintain a real plan-versus-actual table from this point, recording scope decisions, risks, verification and remaining work. | Add genuine reflection on variance from the Gantt, including why evaluation and writing were delayed and how scope was controlled. |

### Methodology ceiling and route upward

The experiment method has now been executed and retained, so the remaining
methodological weakness is not lack of design or data: it is the absence of
historical software-management evidence and a durable source identifier for the
captured run. Honest prospective commits and a source/archive checksum in the
final manifest would improve reproducibility. Inventing earlier process evidence
would reduce credibility rather than repair the gap.

## 3. Implementation and validation (20%)

| Rubric subcriterion | Concrete repository evidence | State and confidence | Evidence still required | Action that only the student can complete |
|---|---|---|---|---|
| The artifact is implemented and validated with appropriate testing. | The CPU solver implements validated input, gradient motion, speed/gravity, capacity, erosion, deposition, evaporation, termination and outflow (`src/terrain_erosion.cpp:116-147`, `194-207`, `263-411`). The renderer loads/falls back to terrain, renders terrain/droplets and exposes presets/parameters (`src/vk_engine.cpp:506-574`, `1010-1142`). A genuine Vulkan-compute path uploads state, dispatches, timestamps and reads back (`src/gpu_erosion.cpp:940-1201`; `shaders/erosion_deterministic.comp`). Debug/Release tests, 100 formal rows and the repaired 240-frame renderer smoke are retained under `results/formal_20260811_r1`. | **Demonstrated; high.** It is a substantial end-to-end artifact. The GPU implementation is a correctness baseline, not an optimized parallel solver. | Add a retained compute validation-layer run, broader seed/parameter/lifecycle coverage and a clean installed-tree log tied to the final source. | Capture representative application screenshots/video on the final supported machine and confirm that the submitted package starts without a developer working directory. |
| Detailed implementation choices and their justifications are explained. | The model equations and ordering problem are explained in `docs/report/BACKGROUND_AND_RELATED_WORK.md`; the mass ledger, fixed-tick rationale, graphics ownership and timing boundaries are explained in `docs/report/METHODOLOGY_AND_DESIGN.md`. `docs/technical/ALGORITHM_AND_ARCHITECTURE.md:9-449` provides the detailed equation-to-code and CPU-reference-to-shader mapping, including termination, mass, timing and synchronization. `docs/technical/GPU_PARALLELISATION_ROADMAP.md:22-340` compares race-handling designs and gives staged acceptance gates. | **Demonstrated; high.** | Explain the two different CPU workload contracts in the final narrative rather than implying the interactive CPU path is the paired reference; keep the detailed mapping as an appendix/source for auditability. | Check every code excerpt and line link against the frozen revision and keep only technically significant excerpts in the dissertation. |
| Unit tests, reproduction of known results, or equivalent validation are appropriate. | `src/terrain_erosion_tests.cpp:142-410` covers analytic sampling/procedural determinism, P2/P5 8/16-bit/CRLF and malformed input, parameter boundaries, frame partition, reset, dynamic-cap conservation, minimum terrain, outflow, finite/non-negative invariants and regression. The paired verifier enforces activity, lifecycle agreement, RMSE, maximum error, mass bounds and valid timestamp (`src/gpu_erosion_benchmark.cpp:313-341`). Retained Debug and Release CTest logs both pass 3/3; all 70 formal paired rows passed `--verify`. | **Demonstrated over the declared cases; high.** | Add explicit remaining lifecycle cases, executable-level final-field hashes, parameter extremes and multiple paired seeds. A benchmark smoke remains distinct from performance evidence. | Re-run and retain the final suite if the submitted source changes; investigate and disclose any excluded or failed configuration. |
| Theoretical derivations or reproduction are used where appropriate. | Bilinear sampling, the droplet transition, lifecycle and mass-ledger equations are specified and mapped to code in `docs/technical/ALGORITHM_AND_ARCHITECTURE.md:59-295`; analytic plane/slope sampling is checked in `src/terrain_erosion_tests.cpp:142-160`. CPU/GPU bounded equivalence reproduces the same specified transition rather than a paper's result. | **Substantial; high.** This validates the software specification, not real geomorphology. | Consider one tiny hand-computable erosion/deposition transition. Do not claim reproduction of a published physical model unless it is actually performed. | Decide whether an external known-result reproduction is feasible and valuable; otherwise state clearly why software-invariant and cross-backend validation fit the bounded aim. |
| The implementation demonstrates appropriate technical challenge and complexity (band-descriptor evidence). | The project combines Vulkan 1.3 rendering, synchronization, dynamic per-frame data, compute descriptors/buffers, timestamps/readback, a deterministic matched CPU reference, numerical comparison, strict I/O and reproducible benchmark tooling. | **Demonstrated; high.** | The final report should focus on ordering, synchronization, mass accounting and experimental comparability rather than treating boilerplate Vulkan initialization as the contribution. | Be able to explain and defend the full path, including limitations and any AI-assisted changes, in the demonstration or assessment. |

### Implementation ceiling and route upward

The repository supports an evidence-based claim that both a CPU interactive
solver and a genuine deterministic Vulkan-compute reference exist, with retained
cross-configuration numerical evidence and a clean renderer validation smoke. It
does not support the stronger claim that the GPU algorithm is parallel or
accelerated. Compute validation-layer capture, clean-package evidence, more seeds
and explicit output/source hashes are the remaining implementation-side controls.

## 4. Results, evaluation and discussion (20%)

| Rubric subcriterion | Concrete repository evidence | State and confidence | Evidence still required | Action that only the student can complete |
|---|---|---|---|---|
| An appropriate technical and/or user evaluation is conducted. | `results/formal_20260811_r1` retains 30 interactive CPU rows and 70 matched CPU/GPU rows in Release, all with two warm-ups and `n=10`; exact commands, environment, raw hashes, summaries and plots are present. Debug/Release CTest and the final renderer validation smoke are retained. `docs/report/RESULTS_AND_DISCUSSION.md` interprets the evidence. | **Demonstrated for a bounded technical study; high.** A user study is not required by the current RQs. | Extend paired evaluation to multiple seeds/parameters and add final-field/difference artifacts if claiming broad numerical equivalence or terrain character. | Preserve the negative result, disclose the single-machine/single-seed boundary, and do not add retrospective user responses. |
| Results are related directly to the aim, motivation and goals. | RQ1–RQ4 are defined at `docs/methodology/REQUIREMENTS_AND_RISKS.md:10-15`. `docs/report/RESULTS_AND_DISCUSSION.md` answers each RQ from named raw/summary/log artifacts and separates the interactive CPU scaling contract from the paired CPU/GPU contract. | **Demonstrated; high.** | Carry the same RQ labels, sample counts and source-artifact references into the assembled dissertation and Conclusion. | Review and defend each interpretation in the student's own words; retain null and negative outcomes. |
| Quantified outcomes, conclusions and future work are presented. | Across seven paired configurations, grouped median CPU/GPU kernel ratios are `0.1610x–0.1755x`; none exceeds parity. Largest RMSE is `1.15516e-4`, maximum height difference `0.00315666`, and paired maximum absolute mass error `0.00127359` (`results/formal_20260811_r1/analysis/SUMMARY.md`). Interactive CPU median time rises from `7.037` to `239.984 ms` across the combined workload matrix, with maximum relative mass error `8.98e-9` (`analysis/CPU_SUMMARY.md`). Future work is prioritized in the results chapter and GPU roadmap. | **Demonstrated; high.** The GPU result is a measured slowdown for the ordered baseline, not acceleration. | Add multi-seed/parameter sensitivity, field/difference hashes and any superseding run tied to the final source revision. | Ensure the final text never generalizes this laptop result to optimized parallel GPU erosion or other hardware. |
| Optional performance, complexity and accuracy analysis is appropriate to the artifact. | `analysis/summary.csv` reports mean/median/sample SD/min/max for CPU and GPU kernel/end-to-end timings, ratios and numerical errors. `analysis/cpu_summary.csv` reports CPU scaling, throughput, variability and mass error. Generated `cpu_scaling`, `kernel_times` and `kernel_speedup` SVG/PNG figures are retained. | **Demonstrated for the declared matrix; high.** | Isolate resolution from droplet workload in a future factorial/sensitivity study; retain power/thermal/background-load state; add a second device only if available. | Report `CPU/GPU < 1` as slowdown and keep timing-boundary definitions beside every table/figure. |
| Optional user questionnaires or other human evaluation are handled appropriately. | No questionnaire, participant data or user-evaluation claim exists. This is consistent with an artifact-centred technical evaluation. | **Not applicable under current RQs; high.** | None unless the final dissertation makes claims about usability, artist preference or perceived realism. | If such claims are added, obtain the required ethics approval/consent and define sampling/analysis prospectively. Do not create retrospective responses. |
| Optional model-versus-theory or known-result comparison is appropriately scoped. | The project compares matched CPU/GPU implementations of its own declared transition and explicitly excludes predictive geomorphology. Literature is used to justify scope and alternatives, not as incompatible timing ground truth. | **Substantial; high.** | Discuss why cross-paper speed numbers and visual examples are not directly comparable; include a tiny analytic/local test if space permits. | Do not claim physical accuracy or terrain realism without an independently designed perceptual or geomorphological validation study. |

### Results ceiling and route upward

Formal runs, immutable raw data, reproducible summaries/plots and RQ-linked
interpretation now exist. The remaining ceiling is external and construct
validity: one paired seed and machine, combined rather than isolated CPU scaling
factors, no retained final fields/difference maps, no source revision identifier,
and no evidence of physical realism or usability. These boundaries must remain in
the final Discussion.

## 5. Presentation (10%)

| Rubric subcriterion | Concrete repository evidence | State and confidence | Evidence still required | Action that only the student can complete |
|---|---|---|---|---|
| Writing is clear, concise and precise. | `docs/report/BACKGROUND_AND_RELATED_WORK.md`, `METHODOLOGY_AND_DESIGN.md` and `RESULTS_AND_DISCUSSION.md` use explicit scope, equations, quantitative evidence and controlled terminology. `REPORT_ASSEMBLY_GUIDE.md` provides writing controls. | **Substantial; high.** Repository chapters are polished, but the assembled dissertation cannot yet be assessed. | Remove repetition during assembly; give every paragraph one clear function; define all notation and acronyms. | Perform a final read-through of the complete document and ensure the prose accurately reflects the student's understanding. |
| Suitable technical and academic language is used. | The drafts distinguish “represented solid-mass conservation”, “visual heuristic”, “deterministic GPU correctness baseline”, kernel time and end-to-end time. | **Demonstrated in drafts; high.** | Apply the same terminology consistently to Results, Discussion, captions and Conclusion. | Ensure required first-person/voice conventions and reference style match the module guidance. |
| Figures, tables and appendices are effective and cited from the main text. | Architecture/sequence diagrams and evidence tables exist. The retained formal package contains visually checked CPU scaling, kernel-time and kernel-ratio SVG/PNG figures, which are cited and interpreted in `docs/report/RESULTS_AND_DISCUSSION.md`. | **Substantial; high.** | Add final numbering/cross-references during assembly and, if field export is added, a before/final/difference figure. Put exact commands/full parameters in an appendix. | Check all rendered figures at final size for legibility, units, colour accessibility and accurate captions. |
| The required structure and length are satisfied. | `docs/report/REPORT_ASSEMBLY_GUIDE.md` maps Introduction through Appendices to repository evidence. | **Planned; high.** The final dissertation, cover/declaration pages and word count are absent. | Assemble the report, resolve every placeholder/link, generate the bibliography, and run a cross-reference/word-count check. | Confirm the current official template, word limit, required declarations, submission/archive format and deadline with the module materials. |

## 6. Competency in English (pass/fail)

| Guidance indicator | Present evidence | Remaining check |
|---|---|---|
| Paragraph construction | Draft sections use topic-led paragraphs with coherent development. | Check the complete assembled dissertation rather than isolated chapters. |
| Links within and between paragraphs | Related-work and methodology drafts use transitions and section-level synthesis. | Ensure chapter transitions explain why the next evidence is needed. |
| Referencing attempts | Primary sources are linked consistently in the research and background drafts. | Convert all links to the required reference style; verify metadata and in-text/reference-list consistency. |
| Word choice and grammar do not undermine meaning | Existing English prose is precise and intelligible. | Proofread the complete submitted version; inspect equations, captions and tables as well as prose. |
| Generally academic style | Claims are qualified and limitations are explicit. | Remove conversational notes and repository-oriented instructions from the dissertation body. |

The current drafts provide positive evidence, but only the final submitted
dissertation can receive the pass/fail English judgement.

## 7. Traceability to the supplied Gantt chart

| Planned phase/task | Current evidence | Current status | Completion evidence still needed |
|---|---|---|---|
| Theory / reading | Search protocol, critical literature matrix and related-work draft. | **Substantial.** | Final library rerun, exports/counts, verified bibliography and integrated chapter. |
| Vulkan environment / base render pipeline | Vulkan 1.3 initialization, swapchain, rendering, ImGui and shader-build dependency in root/source CMake and `src/vk_engine.cpp`; final 240-frame Debug validation log exits 0 with zero error matches. | **Demonstrated for the retained renderer run.** | Clean installed-tree log and, separately, compute validation-layer capture. |
| Height-map loader and rendering | Strict P2/P5 loader plus deterministic procedural fallback; fixture tests; terrain mesh generation. | **Demonstrated.** | Final input/hash metadata and representative screenshot. |
| Droplet structure and random spawn | `DropletState`, fixed-seed generator, initial-seed reset and spawning inside the 60 Hz tick. | **Demonstrated.** | Retained repeatability hashes across independent process runs. |
| Gradient, gravity and velocity | Bilinear gradient at `src/terrain_erosion.cpp:194-207`; direction/speed update at lines 334-382. | **Demonstrated.** | Compact equation-to-code table and, optionally, one hand-computable transition test. |
| Visual debugging of droplets | Active droplets are converted to geometry at `src/terrain_visualization.cpp:39-59`; UI shows active count, steps and mass diagnostics at `src/vk_engine.cpp:506-513`; retained 240-frame validation smoke is clean. | **Demonstrated technically.** | Purposeful screenshot/video and manual control checklist. |
| Capacity, erosion and deposition | CPU transition at `src/terrain_erosion.cpp:368-379`; matched CPU/GPU transition in `src/gpu_erosion.cpp` and `shaders/erosion_deterministic.comp`. | **Demonstrated for the declared specification.** | Parameter sweep, difference images and explicit semantic comparison between interactive and paired paths. |
| Lifecycle management and physical-model confirmation | Deposit/outflow termination, lifetime/water cutoff, cap conservation, reset, finite state and mass checks are implemented/tested. | **Substantial.** | Explicit tests for every termination reason and clearer wording that this confirms software invariants, not physical truth. |
| GUI integration and parameter exposure | Three labelled presets, time/rain controls, erosion parameters and reproducible reset at `src/vk_engine.cpp:512-570`. | **Implemented.** | Documented screenshots and a short manual acceptance checklist. |
| Parameter presets and CPU profiling baseline | Presets are labelled illustrative; 30 Release CPU rows across three combined workloads, grouped statistics and a scaling figure are retained. | **Formal baseline complete for the declared matrix.** | Isolated-factor sensitivity and additional seeds only if broader scaling claims are made. |
| CPU versus GPU benchmark | Seven paired configurations produce 70 retained Release rows with timestamps, readback, `--verify`, environment, statistics and plots. Grouped median CPU/GPU kernel ratios are `0.1610x–0.1755x`, so every configuration is a slowdown. | **Formal deterministic-baseline study complete.** | Additional seeds/parameters/devices for broader generalization; no optimized parallel-GPU claim. |
| Writing and finalisation | Background, methodology, results/discussion and technical chapters plus an assembly guide exist; generated result figures are retained. | **Substantial.** | Final Conclusion, integrated references/numbering, proofreading, word count, declarations and submission package. |

## 8. Claim gates

### Claims supported by current repository evidence

- A deterministic droplet-based CPU terrain-erosion simulator is implemented.
- Validated P2/P5 8-bit and 16-bit height-map input and deterministic procedural
  input are available.
- Fixed-tick spawning, reproducible reset, finite/non-negative state checks and a
  represented solid-mass ledger are tested in selected cases.
- The application uses Vulkan to render terrain and active droplets and exposes
  documented interactive controls.
- A genuine Vulkan-compute erosion correctness baseline exists; it modifies and
  reads back terrain state and is compared with a matched deterministic CPU
  reference.
- Retained Debug and Release CTest logs pass all three registered tests.
- All 70 paired Release rows satisfy the predeclared numerical, lifecycle, mass
  and timestamp gates for the seven declared configurations.
- On the declared RTX 5060 Laptop GPU system, the globally ordered GPU baseline is
  slower than its matched CPU reference: grouped median kernel ratios are
  `0.1610x–0.1755x` (`CPU/GPU`), with no configuration above parity.
- The repaired renderer completes a retained 240-frame Debug validation smoke with
  exit code 0 and zero validation-error matches.

### Claims that require retained formal evidence

- The retained r1 results correspond exactly to the final submitted source; a
  durable source/archive identifier is still required, and any later code change
  requires a superseding run.
- CPU and GPU outputs agree beyond the tested seed-77, seven-configuration domain.
- The headless compute executable is clean under Vulkan validation layers; its
  present evidence is successful API execution plus numerical/readback gates.
- The packaged artifact is reproducible on a clean supported environment.

### Claims that must not be made from present evidence

- The GPU path is optimized, parallel or accelerated merely because it uses
  Vulkan compute.
- The terrain is physically realistic or predictive.
- The literature search is exhaustive or systematic in its completed form.
- Users prefer the interface or perceive the output as realistic.
- Missing project history, benchmark rows, search counts or human responses exist.
- The project supports platforms other than the declared Windows/VS2022/Vulkan
  boundary without a real build and test.

## 9. Priority route to at least 80 evidence readiness

| Priority | Closure action | Category impact | Completion gate | Owner |
|---|---|---|---|---|
| P0 | Complete the university-library literature update. | Background | Export, de-duplication record, actual screening counts, final matrix and bibliography. | Student with library access |
| P0 | Bind or rerun formal evidence against the final source. | Methodology; implementation; results | Genuine commit/archive/binary/shader identifier; rerun only if code affecting results changed; retained r1 is not silently relabelled. | Student plus repository verification |
| P1 | Close remaining validation/export gaps. | Implementation; results | Compute validation-layer log, clean installed-tree log, final field/hash, complete GPU parameter/source manifest and any superseding integrity hashes. | Repository coding plus student verification |
| P1 | Extend only claims that need broader evidence. | Results | Multiple paired seeds/parameters or isolated-factor CPU study; otherwise keep conclusions explicitly bounded to r1. | Student/final hardware |
| P1 | Freeze honest software-management evidence. | Methodology | Real commit/tag identifier in each manifest; prospective decision/risk log; no invented history. | Student |
| P1 | Resolve provenance and policy. | Background; methodology | Exact dependency releases/commits where recoverable, required licence notices, external input provenance, and AI declaration decision. | Student |
| P2 | Assemble and proof the dissertation. | Presentation; English | Required structure, word limit, references, numbered/cited figures/tables, appendices, declarations and final PDF all checked. | Student |

Every major category now has at least 80 evidence readiness. This is still not a
promise of an 80 mark: the examiner will judge originality, depth, accuracy,
independence and the final argument, and the remaining source/search/provenance
gaps must be disclosed rather than inferred away.

## 10. Evidence index

| Evidence area | Primary locations |
|---|---|
| Aim, RQs, requirements, claim gates and risks | `docs/methodology/REQUIREMENTS_AND_RISKS.md` |
| Literature method and source comparison | `docs/research/SEARCH_PROTOCOL.md`; `docs/research/LITERATURE_MATRIX.md`; `docs/report/BACKGROUND_AND_RELATED_WORK.md` |
| Architecture, design rationale and experiment method | `docs/report/METHODOLOGY_AND_DESIGN.md`; `docs/BENCHMARK_PROTOCOL.md` |
| Algorithm equations, lifecycle, synchronization and traceability | `docs/technical/ALGORITHM_AND_ARCHITECTURE.md` |
| Parallel GPU design alternatives and staged future work | `docs/technical/GPU_PARALLELISATION_ROADMAP.md` |
| CPU input and solver | `src/terrain_erosion.h`; `src/terrain_erosion.cpp` |
| CPU validation | `src/terrain_erosion_tests.cpp`; `src/CMakeLists.txt:50-60` |
| Vulkan compute and matched reference | `src/gpu_erosion.h`; `src/gpu_erosion.cpp`; `shaders/erosion_deterministic.comp` |
| Paired verification and performance harness | `src/gpu_erosion_benchmark.cpp`; `benchmarks/CMakeLists.txt:10-73` |
| Interactive renderer and GUI | `src/vk_engine.h`; `src/vk_engine.cpp`; `src/terrain_visualization.cpp` |
| CPU performance harness and analysis | `benchmarks/cpu_benchmark.cpp`; `tools/summarize_benchmark.py` |
| Formal raw results, environment, commands, hashes and test logs | `results/formal_20260811_r1/` |
| Formal summaries and generated figures | `results/formal_20260811_r1/analysis/` |
| RQ-linked interpretation | `docs/report/RESULTS_AND_DISCUSSION.md` |
| Build, test, install and reproducibility instructions | `CMakeLists.txt`; `CMakePresets.json`; `README.md` |
| Project management and provenance | `docs/methodology/PROJECT_MANAGEMENT.md`; `docs/THIRD_PARTY.md` |
| Dissertation assembly | `docs/report/REPORT_ASSEMBLY_GUIDE.md` |
