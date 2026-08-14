# GPU Parallelisation Roadmap

**Document status:** prospective design and validation plan, 2026-08-11.  
**Baseline:** the globally ordered compute shader documented in [`ALGORITHM_AND_ARCHITECTURE.md`](ALGORITHM_AND_ARCHITECTURE.md).  
**Performance status:** the accepted artifact [`results/formal_20260811_r2`](../../results/formal_20260811_r2), Git `e8f27b5`, contains 9 paired configurations and 90 rows. Median `CPU/GPU` kernel ratios were **0.050x–0.065x**; 0/9 configurations accelerated, so the serial GPU baseline was approximately 15.5–20.2 times slower on the recorded laptop. This retained negative result characterizes the ordered correctness baseline only, not a future parallel implementation.

## 1. Objective and non-negotiable correctness contract

The purpose of parallelisation is to increase droplet-step throughput without hiding a change in numerical semantics. A candidate backend is acceptable only when it has:

- a named update model: serial in-place, synchronous batched, or another explicitly specified model;
- a matching CPU reference for that model;
- finite, non-negative state for all validated inputs;
- the solid ledger `terrain + carried sediment + outflow` within a predeclared tolerance;
- explicit lifecycle, boundary, and erosion-clamp behavior;
- repeated-run determinism measured rather than assumed;
- zero Vulkan validation errors in a retained correctness run; and
- separately reported kernel-only and end-to-end timing.

The current shader is intentionally one invocation per tick and advances work items in ascending index order ([`erosion_deterministic.comp:L3-L6`](../../shaders/erosion_deterministic.comp#L3-L6), [`erosion_deterministic.comp:L254-L269`](../../shaders/erosion_deterministic.comp#L254-L269)). It is the semantic oracle for the present serial in-place model. Simply changing the dispatch to one invocation per droplet would be incorrect.

## 2. Why naive one-thread-per-droplet execution races

For droplet \(d\) at tick \(t\), the transition reads the shared height field to obtain both \(h(\mathbf p_d)\) and \(\nabla h(\mathbf p_d)\). It may then scatter a deposit to four cells or erosion to as many as

\[
K_e=(2\lceil r_e\rceil+1)^2
\]

candidate cells. With the supported maximum \(r_e=4\), the search footprint contains up to 81 candidates. Two droplets can read or write overlapping footprints even if their centres are in different cells.

| Hazard | Failure mode in a naive parallel shader | Scientific consequence |
|---|---|---|
| Deposit/write overlap | Lost read-modify-write updates to a height cell | Solid material disappears; output depends on invocation timing |
| Erosion/write overlap | Multiple droplets each believe the same pre-write height is available | Terrain can become negative or droplets can receive more sediment than terrain lost |
| Read-after-write overlap | A droplet samples a height while another is changing it | Undefined effective update order; CPU/GPU semantics no longer match |
| Diagnostics overlap | Non-atomic increments to totals and lifecycle counts are lost | Validation data becomes untrustworthy even if terrain appears plausible |
| Lifecycle compaction | Multiple invocations append/remove active states without a defined allocator | Duplicated, dropped, or reordered droplets |
| Floating-point reduction order | Atomic or tree reductions sum in schedule-dependent order | Repeatability and error bounds change across runs/devices |
| Cross-tile brush/step | A tile-local droplet reads or writes a neighbour tile or leaves its halo | Seams, missed updates, or hidden synchronization dependencies |

There is a deeper semantic constraint: the serial model is in-place. Work item \(i+1\) observes mutations made by item \(i\) in the same tick. Parallel droplets cannot all preserve that total order unless conflicts are detected and serialized. A synchronous batched solver instead lets every droplet plan from one frozen terrain \(H_t\) and applies a combined update to produce \(H_{t+1}\). That is a legitimate model, but it is a **new** model and requires a matching batched CPU reference.

## 3. Candidate race-handling strategies

### 3.1 Native floating-point atomics

**Design.** Dispatch one invocation per droplet and use floating-point atomic add for deposits and negative erosion updates.

**Advantages.** Minimal intermediate storage, direct implementation of scatter operations, and potentially high throughput when contention is low.

**Problems.** Vulkan floating-point atomics are optional features rather than a portable assumption. Feature and format support must be queried before pipeline creation, with a non-atomic fallback. More importantly, a negative atomic add does not atomically enforce `height >= 0`, and it does not tell each droplet how much material it actually removed. A compare-and-swap loop can clamp a cell, but the winning order determines per-droplet sediment allocation. Floating additions are non-associative, so the result can vary with scheduling even if no updates are lost.

**Use.** Suitable only as an explicitly nondeterministic performance variant or for deposit-only accumulation. It must not replace the deterministic baseline silently.

### 3.2 Integer or fixed-point atomics

**Design.** Quantize height contributions to signed integers, accumulate with core integer atomics, then convert to floating point.

**Advantages.** Integer addition is order-independent if overflow is excluded, and core integer atomic support is much more portable. It can provide deterministic per-cell sums.

**Problems.** Quantization changes the model and introduces a precision/range trade-off. The chosen scale must be documented and checked for overflow from worst-case terrain height, contribution count, and tick count. Direct negative updates still do not solve fair clamped allocation of limited terrain to competing droplets. A separate apply/allocation pass remains necessary for erosion.

**Use.** Promising for deterministic accumulation buffers, especially diagnostics and planned cell totals, but not sufficient as a one-pass erosion solution.

### 3.3 Cell gather / two-pass update

**Design.** In pass A, each droplet reads frozen \(H_t\), updates a planned next state, and writes its requested contributions to private slots. In pass B, each terrain cell gathers relevant requests and writes exactly one \(H_{t+1}\) value. A final pass credits each droplet with the actual erosion allocated to its requests.

**Advantages.** Each pass has a single writer per output element. It needs no optional float atomic extension, supports explicit erosion clamping, and can be deterministic with a fixed gather order.

**Problems.** A cell scanning every droplet is \(O(N_{cells}N_{drops})\). Spatial bins or a sorted contribution list are needed for scale. There are additional buffers, dispatches, and global-memory traffic. The batched/frozen-terrain semantics differ from the serial in-place baseline.

**Use.** Best correctness-first bridge. A deliberately slow gather implementation can establish the batched CPU/GPU contract before optimization.

### 3.4 Spatial tiles with halos

**Design.** Bin droplets by terrain tile. A workgroup loads a tile plus a halo into shared memory, processes local droplets, and writes the tile interior. Cross-boundary droplets are deferred or migrated to a later phase; tile colors can prevent simultaneous writes to neighboring regions.

**Advantages.** Good height-field locality, fewer global accesses, and an opportunity to amortize sampling and brush work. Shared memory can make small-radius kernels efficient.

**Problems.** The halo must cover both sampling and the maximum erosion footprint. Droplets move, so ownership changes. Deferring boundary work can bias trajectories; overlapping halos reintroduce races; serializing droplets inside a busy tile limits occupancy. Coloring requires multiple phases and a proof that the chosen conflict footprint is sufficient. Skewed rainfall can overload a few tiles.

**Use.** An optimization after a correct batched representation exists, not the first parallel implementation.

### 3.5 Sort and segmented reduction

**Design.** Each droplet emits records such as `(cellKey, dropletId, kind, requestedAmount)` into private slots. A deterministic radix sort orders records by `cellKey`, with `dropletId` as a tie-breaker. Segmented reduction computes each cell's total deposit and erosion request. One invocation per cell applies the bounded result. A finalize pass updates each droplet from the per-cell allocation factors.

For a cell with current height \(H_i\), total erosion request \(R_i\), and deposit \(D_i\), one explicit proportional allocation rule is

\[
\alpha_i=\begin{cases}
1,&R_i=0,\\
\min(1,H_i/R_i),&R_i>0,
\end{cases}
\qquad
H'_i=H_i-\alpha_iR_i+D_i.
\]

Droplet \(d\) receives \(\alpha_iR_{di}\) sediment for its request to cell \(i\). Deposits are fully debited from the emitting droplet. This preserves the solid ledger and keeps heights non-negative, but it defines synchronous proportional sharing rather than serial priority.

**Advantages.** Handles arbitrary overlap, has one final writer per cell, can use only Vulkan 1.3/core integer operations, and can define a stable reduction order. It scales with emitted contributions rather than every cell–droplet pair.

**Problems.** Highest implementation complexity; requires prefix sums, radix passes, segmented reduction, temporary storage, and careful record-count management. Float reduction must follow a specified order if repeatability is required. Sorting every tick can dominate small workloads.

**Use.** Recommended general solution after a simpler two-pass oracle is working.

### 3.6 Conflict detection and independent batches

**Design.** Build a conflict graph from each droplet's read/write footprint, color it, and execute non-conflicting colors in parallel while preserving an order between colors.

**Advantages.** Can stay closer to serial in-place semantics and avoid full contribution sorting when conflicts are sparse.

**Problems.** Footprints depend on movement and therefore on height reads. Graph construction/coloring costs recur every tick, dense rain produces many colors, and defining “non-conflicting” must include sampling cells as well as write cells. It is difficult to preserve the exact original item order while extracting enough parallelism.

**Use.** Research alternative for sparse workloads, not the default route.

## 4. Trade-off summary

| Strategy | Optional GPU feature | Height non-negativity | Mass-credit correctness | Repeatability potential | Memory cost | Semantic change | Recommended role |
|---|---|---|---|---|---|---|---|
| Native float atomics | Usually yes | Needs CAS or later clamp | Difficult in one pass | Low | Low | Schedule-dependent in-place approximation | Optional nondeterministic variant |
| Fixed-point atomics | No unusual float feature | Needs separate bounded apply | Good with separate allocation | High if overflow excluded | Low–medium | Quantized batched accumulation | Accumulator option |
| Direct cell gather | No | Explicit | Explicit | High | Medium | Synchronous batch | Correctness prototype |
| Tiled/halo processing | No | Possible, design-dependent | Possible, design-dependent | Medium | Medium | Usually micro-batched | Locality optimization |
| Sort + segmented reduction | No unusual float feature | Explicit | Explicit | High with stable sort/order | High | Synchronous batch | Recommended scalable design |
| Conflict graph/coloring | No | Serial rule can be retained | Serial rule can be retained | Medium–high | Medium–high | Closest to in-place if exact ordering is enforced | Sparse-workload experiment |

“Repeatability potential” is not evidence. Every implementation still needs a repeated-output experiment on recorded hardware and software.

## 5. Recommended parallel semantic model

The recommended first production parallel model is a **synchronous batched, plan–reduce–apply–finalize** transition:

```mermaid
flowchart LR
    HT["H_t and state_t"] --> PLAN["Plan: one invocation per droplet"]
    PLAN --> PS["Planned next state"]
    PLAN --> REC["Private contribution records"]
    REC --> BIN["Compact / bin or stable radix sort"]
    BIN --> REDUCE["Per-cell deterministic reduction"]
    HT --> APPLY["Apply one bounded update per cell"]
    REDUCE --> APPLY
    APPLY --> HN["H_(t+1) and erosion scale per cell"]
    PS --> FINAL["Finalize one invocation per droplet"]
    HN --> FINAL
    FINAL --> SN["state_(t+1), outflow, diagnostics"]
```

### Plan

Each active droplet samples only \(H_t\), computes its proposed movement and capacity decision, and writes to a fixed private region. It never writes the terrain or global counters. Deposit records contain positive material; erosion records contain non-negative requests and their target cells. Early termination writes a lifecycle event and, for an interior finish, deposit records for remaining sediment.

### Reduce

Contributions are grouped by cell. Reduction order is specified, for example ascending `(cellKey, dropletId, recordSlot)`. Deposits and erosion requests are accumulated separately. Empty records carry a sentinel key and are excluded.

### Apply

Exactly one invocation writes each cell. It computes a documented allocation rule such as proportional erosion scaling, writes \(H_{t+1}\), and stores the cell's erosion allocation factor. This pass is the only terrain writer.

### Finalize

Each droplet revisits its own contribution records, multiplies erosion requests by the target cells' allocation factors, and sums the actual material received. It updates sediment, position, speed, water, age, termination state, and per-droplet diagnostics. Global totals are produced in a later deterministic reduction or derived on the host; they are not contended scatter counters.

This transition is race-free by ownership: plan owns per-droplet slots, apply owns per-cell output, and finalize owns per-droplet state. The stable reduction defines how overlapping requests combine. A new CPU reference must implement the same frozen-height and proportional-allocation rules before the GPU version is considered valid.

## 6. Storage and dispatch budget

Let \(N\) be the number of work items, \(R=\lceil r_e\rceil\), and let a contribution record occupy \(B\) bytes. A simple fixed-slot design reserves at most

\[
K=(2R+1)^2+4
\]

records per droplet: the erosion search square plus four bilinear deposit cells. Its raw record storage is

\[
NKB\text{ bytes},
\]

before sort ping-pong buffers, prefix-sum scratch, planned next state, and per-cell totals. For the current maximum radius, \(K=85\). This formula—not an assumed memory figure—must be evaluated against the target device's storage-buffer limits for every benchmark configuration.

Compaction can reduce sorting work by emitting only positive-weight records, but it adds a count/scan/scatter sequence. The fixed-slot representation is preferable for the first correct version because record ownership and bounds are simpler to verify.

## 7. Staged implementation and acceptance gates

### Stage 0 — Freeze and retain the serial baseline

**Status: complete for the current serial baseline.** r2 retains the Release matrix, exact 40-column parameters, four stable FNV hashes per row, a representative `--field-csv`, commands/environment/source manifests, compute validation `0 error(s), 0 warning(s)`, a zero-error 240-frame renderer validation run, Debug 4/4, Release 3/3, and installed-tree execution.

Deliverables:

- retain Release build/test logs and source revision;
- run the current paired benchmark with raw CSV, device/driver/compiler/OS/power metadata, and exact command;
- export final height bytes or a stable hash for every repetition;
- run a separate Debug validation-layer smoke test and retain its log;
- predeclare all correctness thresholds before examining optimization results.

Gate: the serial CPU/GPU baseline passes lifecycle, finite-state, height-error, and mass checks across the minimum correctness matrix in Section 8. The existing `--verify` gate ([`gpu_erosion_benchmark.cpp:L313-L341`](../../src/gpu_erosion_benchmark.cpp#L313-L341)) is necessary but not sufficient.

### Stage 1 — Specify a batched CPU oracle

Deliverables:

- a written `plan–reduce–apply–finalize` state transition;
- a scalar CPU implementation using stable `(cell, droplet, slot)` order;
- unit tests for two droplets targeting the same deposit cell, the same nearly empty erosion cell, and mixed deposit/erosion;
- trace output for one tick showing requested and actual material per cell and droplet.

Gate: analytic cases conserve mass, never produce negative height, and repeat bit-for-bit in the same executable. Differences from the serial in-place baseline are quantified and described as semantic differences, not CPU/GPU error.

### Stage 2 — Parallel plan with a deliberately serial apply

Deliverables:

- one GPU invocation per droplet for read-only planning;
- private fixed-slot contribution buffers;
- one serial GPU invocation that applies contributions in the CPU oracle's exact order;
- a per-droplet finalize pass, initially serial if needed.

Gate: batched CPU/GPU lifecycle and contribution counts match exactly; height RMSE/max error and mass error satisfy predeclared tolerances; Vulkan validation is clean. Performance is recorded for diagnosis but is not yet an optimization claim.

### Stage 3 — Deterministic parallel grouping and cell apply

Deliverables:

- GPU compaction or fixed-slot filtering;
- stable radix sort or deterministic spatial bin construction;
- segmented per-cell reduction;
- one-writer-per-cell bounded apply;
- per-droplet actual-erosion credit and deterministic diagnostics reduction.

Gate: all Stage 2 correctness cases pass, repeated GPU output hashes are identical on the recorded device, buffer bounds hold at maximum configured workload, and no optional float-atomic feature is required. If bitwise repeatability is not achieved, the exact source of variation and measured bound must be recorded before proceeding.

### Stage 4 — Locality and contention optimization

Candidate work:

- replace or precede global sort with spatial bins;
- tile hot cells into shared memory with a proved halo;
- compact inactive/unstarted work items;
- choose workgroup sizes from measured occupancy and subgroup support;
- specialize small radii without changing weights;
- reuse persistent scratch buffers.

Gate: each optimization is changed in isolation, compared with the Stage 3 output, and benchmarked with raw paired data. A faster run with changed mass, lifecycle, or error statistics is rejected until explained.

### Stage 5 — Realtime integration

Deliverables:

- persistent GPU height/state/contribution buffers rather than per-run allocation;
- asynchronous compute submission with explicit ownership and semaphore dependencies;
- direct graphics consumption of the resulting height data where practical;
- per-frame resources or other protection against CPU/GPU write-after-read hazards;
- an explicit policy for reset, parameter changes, and swapchain recreation.

Gate: the headless backend remains available as an independent regression oracle; interactive rendering introduces no validation errors; simulation-only and frame timings are reported separately; visual smoothness is not substituted for numerical correctness.

```mermaid
flowchart LR
    S0["Stage 0: retained serial baseline"] --> S1["Stage 1: batched CPU oracle"]
    S1 --> S2["Stage 2: parallel plan, serial apply"]
    S2 --> S3["Stage 3: deterministic sort/reduce/apply"]
    S3 --> S4["Stage 4: locality and occupancy"]
    S4 --> S5["Stage 5: asynchronous realtime integration"]
    S2 -. "correctness failure" .-> S1
    S3 -. "correctness failure" .-> S2
    S4 -. "regression" .-> S3
```

## 8. Minimum validation experiment matrix

The matrix below is the minimum set before claiming a parallel solver is correct. It should be applied both to the new batched CPU oracle and its GPU implementation. Seeds are controlled inputs, not statistical replication by themselves.

| ID | Terrain/workload | Purpose | Required observations |
|---|---|---|---|
| V-01 | Analytic plane, 16×16, one droplet, 1 tick | Sampling, direction, movement, one-step capacity | Full state trace and cell-by-cell contribution match |
| V-02 | Flat field, 16×16, one droplet | Zero-gradient termination | No terrain change, zero carried sediment after interior finish |
| V-03 | Boundary-facing slope, 8×8, one droplet until exit | Boundary/outflow path | Positive outflow when sediment is carried; mass ledger closes |
| V-04 | Low-height field, two droplets with identical erosion footprint | Contended clamp/allocation | No negative cell; credited sediment equals actual removal |
| V-05 | Two droplets with identical deposit footprint | Deposit collision | Cell sum and droplet debits close the mass ledger |
| V-06 | Mixed depositing and eroding droplets on the same cell | Signed contribution rule | Result follows the declared apply ordering/rule exactly |
| V-07 | Default plane, 64×64, 64 droplets, 120 ticks, seeds 1 and 77 | Direct extension of current smoke case | Lifecycle counts, RMSE/max error, mass, repeat hashes |
| V-08 | Radius endpoints `0.1` and `4.0`, default and aggressive rates | Footprint and loop bounds | No out-of-bounds access; reference contribution set matches |
| V-09 | 4×4 minimum benchmark terrain, early and late spawn ticks | Dimension and activation bounds | Correct activation count; all accesses valid |
| V-10 | 128×128, 1,024 droplets, 600 ticks | Sustained contention and lifecycle stress | Finite state, mass, determinism, validation log, timings |

For each case retain:

- complete parameters, initial field hash, work-stream hash, and source revision;
- final CPU and GPU height hashes plus raw height output for difference analysis;
- height RMSE, mean absolute error, maximum absolute difference, and a difference image for representative cases;
- terrain mass, carried sediment, outflow, and absolute/relative mass error;
- eroded/deposited totals, activation/step/termination counts, and minimum height;
- ten repeated GPU hashes on the same device for repeatability;
- a Debug validation-layer result; and
- Release kernel-only and end-to-end measurements only after correctness passes.

The current `--verify` thresholds are height RMSE `<= 1e-3`, maximum absolute difference `<= 1e-2`, and absolute mass error `<= max(0.01, abs(initialMass) * 2e-7)` ([`gpu_erosion_benchmark.cpp:L319-L340`](../../src/gpu_erosion_benchmark.cpp#L319-L340)). Retain them as the current baseline gate unless a new tolerance is justified **before** running the experiment. A changed batched semantic model should first be compared to its matched batched CPU oracle; its difference from the serial baseline is a separate research measurement.

## 9. Performance experiment matrix

After all correctness gates pass, use the existing controlled scaling matrix:

| Terrain | Workload | Fixed ticks | Warm-up | Measured repetitions |
|---:|---:|---:|---:|---:|
| 64×64 | 256 droplets | 600 | at least 1 | at least 10 |
| 128×128 | 1,024 droplets | 600 | at least 1 | at least 10 |
| 256×256 | 4,096 droplets | 600 | at least 1 | at least 10 |

For every configuration report:

- median, mean, sample standard deviation, minimum, and maximum;
- droplet steps per second and terrain-cell contributions per second;
- CPU/GPU ratio for matched **kernel** boundaries;
- CPU/GPU ratio for matched **end-to-end** boundaries;
- allocation, sort/bin, reduction, apply, and finalize timestamps where available;
- correctness metrics beside performance, not in a separate unlinked table;
- all failed/excluded repetitions and the predeclared reason; and
- device, driver, Vulkan version, compiler, build flags, OS, power mode, and source revision.

The GPU timestamp must bracket only the selected GPU passes; CPU wall time must include any transfers and synchronization required to obtain the reported result. Pipeline construction is either amortized and explicitly excluded or measured separately. Rendering, VSync, and validation layers are excluded from Release performance runs. The complete procedure is in [`BENCHMARK_PROTOCOL.md`](../BENCHMARK_PROTOCOL.md).

A speedup below `1.0` is reported as a slowdown. The retained serial-baseline range of `0.050x–0.065x` establishes neither a lower bound nor an expected speedup for a future parallel design; it measures the cost of globally ordered GPU execution on one machine.

## 10. Decision record and traceability

| Decision / requirement | Present evidence | Planned artifact | Acceptance test |
|---|---|---|---|
| Preserve current serial semantics as an oracle | Ascending CPU loop and one-invocation shader loop | Retained Stage 0 hashes/CSV | Current CPU/GPU bounded-equivalence gate across V-01–V-10 |
| Do not require optional float atomics | Current shader needs no atomics; Vulkan 1.3 / SPIR-V 1.6 context | Plan–reduce–apply shaders using integer indexing/reduction | Run on a Vulkan 1.3 device without float-atomic features |
| Prevent scatter races | Current serial dispatch has one writer | Per-droplet records and one-writer-per-cell apply | Contention cases V-04–V-06 under validation layers |
| Preserve mass when erosion is clamped | Current CPU/GPU credit actual removal | Per-cell erosion scale and per-droplet finalize | Actual terrain loss equals summed sediment credit in V-04 |
| Define semantic change explicitly | Current model is serial in-place | Batched CPU oracle specification | Serial-vs-batched difference reported separately from CPU-vs-GPU error |
| Establish repeatability | Explicit work stream and stable serial order | Final-field/work hashes and ten-repeat capture | Identical fixed-device hashes or a disclosed measured bound |
| Keep timing fair | Existing kernel/end-to-end fields and timestamp query | Per-pass queries and environment manifest | Raw paired Release CSV with warm-up and repetitions |
| Make realtime integration safe | Current runner is synchronous and queue use is externally synchronized | Persistent resources, semaphore/ownership design | Zero validation errors plus headless regression pass |

No optimization stage should remove the serial runner. Its low performance is useful: it gives later backends a stable, inspectable reference for lifecycle, mass, and ordered in-place behavior.
