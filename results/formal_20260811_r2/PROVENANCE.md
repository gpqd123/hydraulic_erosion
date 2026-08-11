# Provenance and two-phase freeze

This artifact deliberately separates the code that produced measurements from
the code that rendered the final analysis. It avoids rewriting a contemporaneous
manifest after the fact.

## Phase 1 — measurement freeze

- The Release matrix ran from Git revision
  `e8f27b5e250083988700985d7c61493869bcc9f1`.
- `ENVIRONMENT.txt` records that revision and the machine, driver, Vulkan, power,
  repetition, and warm-up context at run time.
- `SOURCE_SHA256.txt` was generated before the first benchmark invocation and is
  intentionally unchanged. It identifies the project source and runner present
  when the raw rows were produced.
- A final independent check exported the recorded Git revision and matched all
  41/41 `SOURCE_SHA256.txt` entries against that archive.
- `RAW_SHA256.txt` was generated when the matrix completed. It binds all formal
  CSV files plus the command, environment, and source manifests.
- `BINARY_SHA256.txt` records the executable and SPIR-V hashes used by the Release
  measurements and Debug validation, plus the installed smoke-test copies.

## Phase 2 — analysis freeze

The first sensitivity-analysis attempt correctly rejected the data because its
decimal-default comparison used an overly strict absolute tolerance for emitted
float32 values. The presentation layer was then corrected to use a 1e-6 tolerance;
an ambiguous `erosion_radius` display label was also changed to `radius`. Neither
change touched a CSV, executable, shader, benchmark command, or measured value.

`ANALYSIS_SOURCE_SHA256.txt` binds the four final analysis scripts used for the
retained Markdown, CSV, SVG, and visual-QA PNG outputs. The raw measurement
manifest remains the original phase-1 record rather than being silently updated.

An independent final QA pass subsequently hardened exception-only cleanup in the
renderer pipeline builders. This did not alter either benchmark target, shader,
raw CSV, or analysis result. Debug and Release tests were rerun, and
`logs/renderer_validation_post_cleanup/` binds a fresh 240-frame pass to the final
renderer binary. `BINARY_SHA256.txt` was refreshed after that build.

## Final artifact freeze

`ARTIFACT_SHA256.txt` covers every retained file under this directory except the
manifest itself. It is generated only after documentation, logs, analysis, and
visual QA are complete. Consequently:

- verify raw measurements against `RAW_SHA256.txt`;
- retrieve the measurement source from the recorded Git revision and compare it
  with `SOURCE_SHA256.txt`;
- verify analysis code with `ANALYSIS_SOURCE_SHA256.txt`;
- verify the complete retained package with `ARTIFACT_SHA256.txt`.

The superseded r1 directory is retained separately as an audit trail and must not
be pooled with r2 timings.
