# Dissertation assembly guide

This guide turns the repository evidence into a coherent COMP5200M submission. It
is not a substitute for the student's own final narrative, module template, or
required AI-use declaration.

## Proposed structure and evidence

| Chapter | Purpose | Primary repository evidence |
|---|---|---|
| Introduction | Define the visual-synthesis problem, aim, scope, contribution, and RQs. | `docs/methodology/REQUIREMENTS_AND_RISKS.md` |
| Background and related work | Critically compare representations, solver families, GPU mappings, and validation practice. | `docs/report/BACKGROUND_AND_RELATED_WORK.md`, `docs/research/` |
| Methodology | Justify artifact-centred design, requirements, experiments, metrics, risks, and validity controls. | `docs/report/METHODOLOGY_AND_DESIGN.md`, `docs/methodology/` |
| System design | Explain modules, state, lifecycle, synchronization, and CPU/GPU semantic boundary. | `docs/technical/ALGORITHM_AND_ARCHITECTURE.md` |
| Implementation and validation | Discuss the difficult implementation decisions and trace each to tests. | source, CTest, `docs/VALIDATION_PLAN.md` |
| Results | Present immutable CSV-derived tables/plots and correctness results by RQ. | `results/`, plotting script, experiment manifest |
| Discussion | Interpret negative and positive findings, threats, limitations, and parallelisation choices. | results plus `docs/technical/GPU_PARALLELISATION_ROADMAP.md` |
| Conclusion | Answer each RQ without introducing new evidence. | claim/evidence matrix and final results |
| Appendices | Reproduction commands, full parameters, extra results, third-party inventory. | README, benchmark protocol, `docs/THIRD_PARTY.md` |

## Recommended figure set

Every figure needs a question and a sentence interpreting it; decorative figures
alone do not demonstrate evaluation.

1. System architecture and data-flow diagram — explains artifact boundaries.
2. One fixed-tick CPU/GPU state-transition sequence — explains comparability.
3. Input and final terrain plus a height-difference map — demonstrates non-inert
   behaviour and spatial outcome.
4. CPU/GPU kernel time by workload with variability — answers RQ3.
5. Kernel and end-to-end speed ratio — separates compute from transfer overhead.
6. RMSE, maximum difference, and relative mass error — answers RQ1/RQ2.
7. Optional resolution/parameter sensitivity plot — shows validity boundary rather
   than cherry-picked appearance.

## Writing controls

- Use “represented solid-mass conservation,” not unqualified “physical
  conservation”.
- Use “visual hydraulic-erosion heuristic,” not “physically accurate simulation”.
- Call the first compute implementation the “deterministic GPU correctness
  baseline,” not the “parallel accelerated solver”.
- State a speed ratio below one as a slowdown; never invert the ratio selectively.
- Distinguish a Debug validation smoke run from Release performance data.
- Give every table/figure a unit, configuration, sample count, and source CSV.
- Cross-reference each conclusion to an RQ and the supporting result.
- Keep failed hypotheses and negative results; explain what they reveal about the
  design.

## Submission-time checks requiring the student

- Repeat/finalize the literature search through the University of Leeds library,
  retain the export, and record real screening counts.
- Confirm the official word limit, required cover/declaration pages, reference
  style, repository/archive rules, and AI-assistance policy.
- Replace all prospective wording with the actual frozen source revision and
  experiment date only after those exist.
- Verify every technical statement against the submitted executable and explain it
  in the student's own words.
- Obtain permission and record provenance for any non-generated height map or image.
- Perform a complete English-language and cross-reference review of the assembled
  dissertation.

