# Formal experiment artifact — 2026-08-11

> **Superseded pilot.** Retained as an honest audit trail, including the renderer
> validation failure that led to the image-indexed semaphore fix. The final
> submission evidence is [`../formal_20260811_r2/`](../formal_20260811_r2/),
> whose schema records complete parameters and stable output hashes. Do not mix
> r1 and r2 timing rows in one analysis.

Status: completed Release experiment; all benchmark invocations returned success
and every deterministic CPU/GPU run passed `--verify`.

## Scope

The directory contains two deliberately separate experiments:

1. `cpu_*.csv` measures the interactive CPU erosion core at three increasing
   terrain/workload configurations for 600 fixed updates.
2. `gpu_*.csv` compares the matched deterministic CPU reference and Vulkan-compute
   correctness baseline. It is a serial, race-free GPU baseline, not an optimized
   parallel solver.

Every configuration used two discarded warm-up repetitions and ten measured
repetitions. Seeds, parameters, exact commands, timestamps, compiler/OS/CPU
metadata, GPU/driver/Vulkan information, and timer boundaries are retained.

## Files

- `COMMANDS.txt`: exact executable and argument sequence.
- `ENVIRONMENT.txt`: contemporaneous environment and `vulkaninfo --summary`.
- `HARDWARE_SUPPLEMENT.txt`: exact CPU/system model captured immediately after the
  run on the same machine.
- `RAW_SHA256.txt`: hashes for the immutable raw CSV and contemporaneous text
  inputs. Generated analysis files are intentionally not included.
- `analysis/summary.csv`: grouped deterministic CPU/GPU statistics.
- `analysis/SUMMARY.md`: table and interpretation boundary generated from raw CSV.
- `analysis/cpu_summary.csv`: grouped interactive CPU statistics.
- `analysis/kernel_times.svg` and `analysis/kernel_speedup.svg`: generated figures.

## Reproduce the raw matrix

From the repository root after a successful Release build:

```powershell
.\tools\run_experiment_matrix.ps1 `
  -Configuration Release `
  -Repetitions 10 `
  -Warmup 2
```

The runner creates a new timestamped directory and refuses to overwrite a non-empty
one. To regenerate the deterministic CPU/GPU summaries and figures:

```powershell
python .\tools\analyze_gpu_results.py `
  .\results\experiment_TIMESTAMP `
  --output-dir .\results\experiment_TIMESTAMP\analysis
```

## Interpretation boundary

These files support claims about this source state on the declared laptop only.
The matched GPU path preserves serial droplet order to provide a correctness
oracle. Its slowdown is an expected empirical design result, not evidence that
parallel GPU erosion is generally slower than CPU erosion. The 32x32 case has the
largest CPU/GPU height difference; it remains inside the predeclared verification
tolerance and is reported rather than omitted.
