# Literature-search protocol

Status: reproducible working protocol  
Search date: 2026-08-11  
Scope: interactive hydraulic-erosion simulation for synthetic terrains, with emphasis on height fields, particle/droplet methods, GPU parallelisation, numerical validation, terrain evaluation, and reproducible performance measurement.

## Research questions

1. Which terrain representations and hydraulic-erosion model families are established in computer graphics?
2. Which assumptions distinguish visually plausible erosion from predictive physical simulation?
3. How have hydraulic-erosion algorithms been mapped to GPUs, and which data dependencies constrain parallel execution?
4. Which correctness, terrain-quality, and performance measures can support a defensible comparison?
5. Which reproducibility and professional-practice requirements should the software artifact satisfy?

## Sources searched

- ACM Digital Library and DOI metadata for foundational SIGGRAPH/GRAPHITE work.
- IEEE Xplore DOI metadata for GPU and terrain-representation papers.
- Eurographics Digital Library for author manuscripts, abstracts, BibTeX, and persistent DOIs.
- Wiley/Computer Graphics Forum pages for journal metadata.
- Khronos Vulkan Registry for normative API and synchronization requirements.
- ACM Artifact Review and Badging policy for reproducibility requirements.

The final dissertation search should be repeated through the University of Leeds library portal and its citation-index subscriptions. The repository deliberately records this limitation instead of claiming that an unrestricted web search is exhaustive.

## Search strings

The following query families were used, with spelling variants and Boolean combinations:

```text
(hydraulic erosion OR fluvial erosion) AND (terrain OR height field) AND simulation
(particle OR droplet OR Lagrangian OR SPH) AND hydraulic erosion AND terrain
(GPU OR GPGPU OR compute shader OR CUDA) AND hydraulic erosion
terrain erosion AND (validation OR evaluation OR metric OR descriptor)
Vulkan AND (compute shader OR timestamp query OR synchronization)
reproducible performance benchmark AND software artifact
```

Backward chaining was performed from Musgrave et al. (1989), Beneš and Forsbach (2002), Mei et al. (2007), Št'ava et al. (2008), and the 2025 terrain-descriptor review. Forward/contextual chaining was used to identify recent multi-layer and evaluation work.

## Inclusion criteria

- Primary peer-reviewed papers, authoritative specifications, or publisher policies.
- Work that defines an erosion model, terrain representation, GPU mapping, evaluation metric, or reproducibility requirement relevant to this project.
- English-language sources with stable bibliographic metadata or a persistent publisher/DOI link.
- Foundational work is retained even when old because later papers explicitly build upon it.

## Exclusion criteria

- Material-wear literature about droplets striking turbine blades or other solid components; this is a different meaning of “water droplet erosion”.
- Tutorials, blogs, forum posts, and unattributed code as evidence for scientific claims. They may be useful implementation context but are not part of the scholarly evidence base.
- Papers concerned only with rendering static terrain, with no erosion, evaluation, or relevant representation contribution.
- Pure watershed forecasting models whose physical scale and intended use make them incomparable with an interactive visual terrain tool, except when used to delimit the project’s claims.

## Screening and evidence recording

Every included work is entered in `LITERATURE_MATRIX.md` with: model family, representation, execution architecture, reported evaluation, direct relevance, limitations, and DOI/persistent URL. Inclusion is based on relevance to a research question, not whether a paper reports favourable results.

Claims in the dissertation must cite the original paper or normative specification. Secondary reviews are used to find and organise primary sources, not to replace them. Direct quotations are avoided unless wording itself is being analysed.

## Quality and bias controls

- Separate visual plausibility from physical predictive validity.
- Record hardware, resolution, workload, and timing boundary before comparing performance claims across papers.
- Treat historical “real-time” claims relative to their hardware and workload rather than as directly comparable speed baselines.
- Record whether a GPU method changes numerical semantics, update ordering, or terrain representation relative to its CPU comparator.
- Include negative or non-speedup outcomes from this project if observed.
- Predefine metrics and experiment matrices before collecting final benchmark data.
- Keep generated height maps, raw CSV, analysis scripts, and exact commands with the artifact.

## Search-update rule

Before final submission:

1. Re-run the query families through the university library.
2. Export the result set and de-duplicate by DOI.
3. Record counts at identification, screening, eligibility, and inclusion stages.
4. Add any newly included sources to the matrix and references.
5. Freeze the search date and archive the export in `docs/research/search_exports/`.

This update rule prevents the present working search from being misrepresented as a completed systematic review.
