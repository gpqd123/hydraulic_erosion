# Project-management evidence and recovery log

This file is a truthful prospective record created on 2026-08-11. It does not reconstruct or fabricate missing historical commits, sprint notes, or decisions.

## Plan-versus-evidence review

| Planned phase from the supplied Gantt chart | Evidence visible on 2026-08-11 | Recovery decision |
|---|---|---|
| Theory and environment | Vulkan environment exists; no literature artifact was present. | Create a documented search protocol and critical literature matrix immediately. |
| Input and mesh | PGM loader and procedural terrain exist; no input fixture or I/O tests. | Add strict fixtures/tests and record the selected input in every run. |
| Particle physics and core algorithm | CPU droplet loop exists and is demonstrable. | Preserve as interactive serial baseline; repair invariants and document equations. |
| Validation and debug | One smoke/invariant executable passes. | Expand into analytic, boundary, repeatability, frame-partition, and mass-ledger tests. |
| Tuning and GUI | Main parameters are exposed; presets and experiment export are absent. | Add named presets and keep formal experiments headless. |
| Data and benchmark | CPU/GPU comparison is absent; current UI timings are not valid benchmark measures. | Implement real compute work, matched semantics, timestamp queries, CSV, repeated Release runs. |
| Writing and finalisation | No dissertation source was present. | Build report sections alongside implementation and retain a claim-evidence matrix. |

## Working increments from 2026-08-11

| Increment | Exit gate |
|---|---|
| I1: trustworthy CPU baseline | All CPU correctness tests pass in Debug and Release; no known mass-loss or frame-partition defect. |
| I2: Vulkan correctness | Validation smoke run is clean; present handling, barriers, and per-frame dynamic buffers are correct. |
| I3: GPU compute minimum | Compute pipeline modifies/readbacks a terrain and passes deterministic finite-state/mass tests. |
| I4: matched comparison | CPU reference and GPU path implement the documented batch transition and report numerical differences. |
| I5: experiment artifact | One command produces raw CSV and plots from a frozen configuration; another command verifies expected outputs. |
| I6: report evidence | Literature, design rationale, implementation, validation, results, limitations, professional issues, and appendices are internally cross-referenced. |
| I7: release candidate | Clean build/test/package on the supported environment; rubric audit has no unsupported claim. |

## Change-log format

For each future work session or legitimate commit, record:

```text
Date/time:
Goal/RQ:
Files or modules changed:
Verification run:
Observed result:
Decision or next risk:
```

The student should use real version-control commits from this point onward. Missing earlier history must be disclosed, not backfilled with invented dates or messages.
