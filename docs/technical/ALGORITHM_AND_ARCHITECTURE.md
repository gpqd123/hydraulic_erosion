# Algorithm and Architecture

**Document status:** implementation-matched technical specification aligned to final evidence `results/formal_20260811_r2`, Git `e8f27b5`, 2026-08-11.

**Scope:** the interactive serial CPU solver and the separate, matched CPU/GPU deterministic benchmark path.

**Claim boundary:** the equations below specify what the software computes. They do not establish predictive geomorphology or physical calibration. The supported claim is a numerically testable droplet-based terrain-authoring model.

Line references are a snapshot of the implementation at the document date. If code moves, use the named symbol as the authoritative locator.

## 1. Two deliberately separate execution paths

| Path | Purpose | Workload source | Update order | Output consumer |
|---|---|---|---|---|
| Interactive CPU (`RealtimeErosionSimulator`) | Live terrain editing and droplet visualization | Rate-based spawning from a seeded CPU generator | Fixed ticks; active droplets in stable vector order | CPU-built, per-frame terrain and droplet vertex buffers |
| Deterministic CPU reference (`runDeterministicCpuReference`) | Semantic oracle for the compute shader | Pre-generated `DropletWork` positions and activation ticks | Fixed tick, then ascending work-item index | Numerical comparison and timing |
| Deterministic Vulkan compute (`DeterministicGpuErosionRunner`) | Real GPU execution with an unambiguous correctness baseline | The exact same `DropletWork` array as the paired CPU reference | One invocation per tick; ascending work-item index inside that invocation | Readback, verification, and timing |

The paired CPU/GPU path is independent of the interactive solver because the latter does not accept a pre-generated work stream ([`gpu_erosion.h:L87-L96`](../../src/gpu_erosion.h#L87-L96)). A shared seed alone does **not** make those two workload generators identical: the interactive path uses `std::uniform_real_distribution`, whereas the benchmark path uses an explicit 24-bit integer-to-float mapping.

```mermaid
flowchart TB
    H0["Initial height field"]
    P["Validated erosion parameters"]

    subgraph Interactive["Interactive application"]
        F["Render-frame delta and UI state"] --> S["Fixed-tick scheduler"]
        S --> RC["Realtime CPU droplet solver"]
        RC <--> HC["CPU HeightField"]
        HC --> TV["Build terrain vertices"]
        RC --> DV["Build active-droplet vertices"]
        TV --> FB["Per-frame mapped Vulkan buffers"]
        DV --> FB
        FB --> GFX["Graphics pipeline"]
    end

    subgraph Verification["Headless paired verification"]
        W["Pre-generated DropletWork"]
        CR["Deterministic CPU reference"]
        GR["Deterministic GPU runner"]
        HCPU["CPU result"]
        HGPU["GPU readback"]
        CMP["RMSE, max difference, lifecycle and mass checks"]
        CSV["Per-repetition CSV"]
        W --> CR
        W --> GR
        CR --> HCPU --> CMP
        GR --> HGPU --> CMP --> CSV
    end

    H0 --> HC
    H0 --> CR
    H0 --> GR
    P --> RC
    P --> CR
    P --> GR
```

The interactive integration calls the simulator, marks both dynamic streams dirty, rebuilds only the current frame's mapped buffers, and flushes those allocations ([`vk_engine.cpp:L1116-L1156`](../../src/vk_engine.cpp#L1116-L1156)). This is a CPU simulation followed by Vulkan rendering. It is not the GPU erosion benchmark.

## 2. State and notation

The height field is a row-major array `H[y * width + x]`. In the mass ledger, one height unit in one cell is treated as one unit of solid material; cell area and material density are therefore implicitly one.

| Symbol | Implementation field | Meaning |
|---|---|---|
| \(\mathbf p=(x,y)\) | `x`, `y` / `position` | Droplet position in grid coordinates |
| \(\mathbf d=(d_x,d_y)\) | `directionX`, `directionY` / `direction` | Unit horizontal travel direction after normalization |
| \(v\) | `speed` | Scalar speed used by movement and capacity |
| \(w\) | `water` | Remaining droplet water |
| \(s\) | `sediment` | Solid material carried by the droplet |
| \(a\) | `age` | Number of successful downhill movement steps |
| \(h(\mathbf p)\) | sampled height | Bilinearly interpolated terrain height |
| \(\nabla h=(g_x,g_y)\) | sampled gradients | Bilinearly blended forward cell differences |
| \(\Delta h\) | `nextHeight - oldHeight` | Height change along the proposed step; downhill is negative |
| \(K_c\) | `capacityFactor` | Capacity scale |
| \(k_e\) | `erosionRate` | Fraction of unmet capacity requested from terrain |
| \(k_d\) | `depositionRate` | Fraction of excess sediment deposited per tick |
| \(k_v\) | `evaporationRate` | Fractional water loss per fixed tick |
| \(r_e\) | `erosionRadius` | Radius of the weighted erosion brush, in cells |
| \(\iota\) | `directionInertia` | Previous-direction weight |
| \(g\) | `gravity` | Speed-update coefficient |
| \(m\) | `movementScale` | Speed-to-grid-displacement scale |
| \(\ell_{max}\) | `maximumStep` | Maximum movement in one tick |
| \(\delta_{min}\) | `minimumDownhillDrop` | Minimum accepted downhill height change |
| \(C_{min}\) | `minimumSedimentCapacity` | Capacity floor |

Interactive defaults and constants are defined in [`terrain_erosion.h:L38-L45`](../../src/terrain_erosion.h#L38-L45) and [`terrain_erosion.cpp:L13-L24`](../../src/terrain_erosion.cpp#L13-L24). The paired baseline exposes the same constants in [`gpu_erosion.h:L18-L34`](../../src/gpu_erosion.h#L18-L34). The interactive setter clamps unsafe finite values; the paired baseline rejects values outside its supported range, including an erosion radius above four cells ([`terrain_erosion.cpp:L79-L99`](../../src/terrain_erosion.cpp#L79-L99), [`gpu_erosion.cpp:L104-L141`](../../src/gpu_erosion.cpp#L104-L141)).

## 3. Height sampling

For a sample position inside or clamped to the terrain, let

\[
x_0=\min(\lfloor x\rfloor,W-2),\quad
y_0=\min(\lfloor y\rfloor,H-2),\quad
t_x=x-x_0,\quad t_y=y-y_0.
\]

With the four surrounding samples \(h_{00},h_{10},h_{01},h_{11}\), the solver computes

\[
h(\mathbf p)=h_{00}(1-t_x)(1-t_y)+h_{10}t_x(1-t_y)
             +h_{01}(1-t_x)t_y+h_{11}t_xt_y,
\]

\[
g_x=(h_{10}-h_{00})(1-t_y)+(h_{11}-h_{01})t_y,
\]

\[
g_y=(h_{01}-h_{00})(1-t_x)+(h_{11}-h_{10})t_x.
\]

The CPU implementation is [`terrain_erosion.cpp:L194-L209`](../../src/terrain_erosion.cpp#L194-L209); the shader counterpart is [`erosion_deterministic.comp:L82-L103`](../../shaders/erosion_deterministic.comp#L82-L103). The analytic plane test checks both height and gradient components ([`terrain_erosion_tests.cpp:L142-L151`](../../src/terrain_erosion_tests.cpp#L142-L151)).

## 4. One droplet transition

Each active droplet performs the following transition. The interactive solver passes `timeScale = 1` for each internal fixed tick, so its equations reduce to the paired baseline equations.

### 4.1 Direction and movement

The unnormalized direction is

\[
\widetilde{\mathbf d}=\iota\mathbf d-(1-\iota)\nabla h(\mathbf p).
\]

If \(\lVert\widetilde{\mathbf d}\rVert<10^{-6}\), the droplet terminates at its current position and deposits all carried sediment. Otherwise,

\[
\mathbf d'=\frac{\widetilde{\mathbf d}}{\lVert\widetilde{\mathbf d}\rVert},\qquad
\ell=\min(vm,\ell_{max}),\qquad
\mathbf p'=\mathbf p+\ell\mathbf d'.
\]

The proposed position must satisfy \(0\le x'<W-1\) and \(0\le y'<H-1\). Crossing that boundary terminates the droplet as outflow. See [`terrain_erosion.cpp:L334-L356`](../../src/terrain_erosion.cpp#L334-L356) and [`erosion_deterministic.comp:L201-L220`](../../shaders/erosion_deterministic.comp#L201-L220).

### 4.2 Downhill condition and sediment capacity

After sampling \(\mathbf p'\),

\[
\Delta h=h(\mathbf p')-h(\mathbf p).
\]

If \(\Delta h\ge-\delta_{min}\), the droplet stops and deposits all sediment at \(\mathbf p\). Thus flat, uphill, and only marginally downhill proposals terminate; this implementation does not use a separate uphill-deposition branch.

For an accepted downhill step, capacity is

\[
C=\max(-\Delta h\,v\,w\,K_c,C_{min}).
\]

If \(s>C\), the requested deposit is

\[
D=(s-C)k_d,qquad s' = s-D.
\]

If \(s\le C\), the requested erosion is

\[
E=\min((C-s)k_e,-\Delta h).
\]

Only the material actually removed from non-negative terrain is added to the droplet, so \(s'=s+R\), where \(0\le R\le E\). The governing code is [`terrain_erosion.cpp:L358-L379`](../../src/terrain_erosion.cpp#L358-L379), [`gpu_erosion.cpp:L404-L425`](../../src/gpu_erosion.cpp#L404-L425), and [`erosion_deterministic.comp:L222-L241`](../../shaders/erosion_deterministic.comp#L222-L241).

### 4.3 Deposition and erosion footprints

A deposit uses the same four bilinear weights as interpolation:

\[
(1-t_x)(1-t_y),\quad t_x(1-t_y),\quad(1-t_x)t_y,\quad t_xt_y.
\]

They sum to one in exact arithmetic, so the requested deposit is redistributed rather than created or destroyed ([`terrain_erosion.cpp:L281-L290`](../../src/terrain_erosion.cpp#L281-L290), [`erosion_deterministic.comp:L105-L117`](../../shaders/erosion_deterministic.comp#L105-L117)).

For erosion, each in-bounds integer cell \(i\) inside the search square receives raw weight

\[
q_i=\max(0,r_e-\lVert\mathbf c_i-\mathbf p\rVert),\qquad
\widehat R_i=E\frac{q_i}{\sum_j q_j}.
\]

The actual removal is independently clamped:

\[
R_i=\min(\widehat R_i,\max(H_i,0)),\qquad R=\sum_iR_i.
\]

If no positive brush weight exists, the nearest cell is used. The interactive CPU brush sizes its search from `ceil(radius)` ([`terrain_erosion.cpp:L304-L332`](../../src/terrain_erosion.cpp#L304-L332)). The matched CPU/GPU baseline uses a fixed \([-4,4]^2\) search and therefore validates \(0.1\le r_e\le4\) ([`gpu_erosion.cpp:L295-L353`](../../src/gpu_erosion.cpp#L295-L353), [`erosion_deterministic.comp:L119-L172`](../../shaders/erosion_deterministic.comp#L119-L172)).

### 4.4 Speed, evaporation, and age

After a successful downhill erosion/deposition decision,

\[
v'=\sqrt{\max(0,v^2-g\Delta h)},
\]

\[
w'=w(1-k_v)^{\tau}.
\]

Here \(\tau=1\) for every internal fixed tick, so the paired implementation uses \(w'=w(1-k_v)\). Position becomes \(\mathbf p'\), and age is incremented. The droplet then terminates internally if \(a\ge480\) by default or \(w<0.01\) ([`terrain_erosion.cpp:L380-L390`](../../src/terrain_erosion.cpp#L380-L390), [`erosion_deterministic.comp:L243-L251`](../../shaders/erosion_deterministic.comp#L243-L251)).

## 5. Lifecycle, boundaries, and fixed-tick scheduling

```mermaid
sequenceDiagram
    participant Caller
    participant Scheduler as Fixed-tick scheduler
    participant Drop as Droplets in stable order
    participant Terrain as Height field

    Caller->>Scheduler: update(deltaSeconds)
    Scheduler->>Scheduler: accumulate finite, non-negative time
    loop while at least 1/60 s is available
        Scheduler->>Scheduler: accumulate rate and schedule spawns
        Scheduler->>Drop: append new seeded droplets up to active cap
        loop each active droplet
            Drop->>Terrain: sample current height and gradient
            Drop->>Drop: direction and proposed movement
            alt leaves sampleable interior
                Drop->>Drop: sediment -> outflow; terminate
            else zero direction or not sufficiently downhill
                Drop->>Terrain: deposit all sediment; terminate
            else valid downhill step
                Drop->>Terrain: deposit excess or erode requested brush
                Terrain-->>Drop: actual removed amount
                Drop->>Drop: update speed, water, position, and age
                opt lifetime or water threshold reached
                    Drop->>Terrain: deposit all sediment; terminate
                end
            end
        end
        Scheduler->>Scheduler: erase terminated droplets, retain survivor order
    end
```

The interactive scheduler uses a `double` step accumulator and \(\Delta t_f=1/60\) s. At fixed tick \(n\), its rate accumulator follows

\[
A_{n+1}=A_n+r\Delta t_f,\quad
q_n=\lfloor A_{n+1}+\epsilon\rfloor,\quad
A_{n+1}\leftarrow A_{n+1}-q_n.
\]

It appends `min(q_n, availableSlots)` droplets, advances all active droplets, and erases terminated states ([`terrain_erosion.cpp:L393-L413`](../../src/terrain_erosion.cpp#L393-L413)). Scheduled arrivals that exceed the active cap are discarded, not deferred. Lowering the cap affects only future spawning; existing droplets are retained until their sediment is deposited or counted as outflow ([`terrain_erosion.cpp:L231-L236`](../../src/terrain_erosion.cpp#L231-L236)).

| Termination event | Terrain action | Ledger action |
|---|---|---|
| Proposed position crosses `x < 0`, `y < 0`, `x >= W-1`, or `y >= H-1` | No terminal deposit | Add all carried sediment to outflow |
| Direction magnitude below `1e-6` | Deposit all carried sediment at current position | Clear carried sediment |
| `deltaHeight >= -minimumDownhillDrop` | Deposit all carried sediment at current position | Clear carried sediment |
| Maximum lifetime reached | Deposit all carried sediment at the accepted position | Clear carried sediment |
| Water falls below `0.01` | Deposit all carried sediment at the accepted position | Clear carried sediment |

The common finish behavior is implemented at [`terrain_erosion.cpp:L292-L302`](../../src/terrain_erosion.cpp#L292-L302), [`gpu_erosion.cpp:L355-L371`](../../src/gpu_erosion.cpp#L355-L371), and [`erosion_deterministic.comp:L174-L185`](../../shaders/erosion_deterministic.comp#L174-L185).

The application bounds the raw render-frame delta before passing simulation time to the fixed-step solver and exposes a bounded time scale ([`vk_engine.cpp:L1116-L1128`](../../src/vk_engine.cpp#L1116-L1128)). The solver's frame-partition regression compares one one-second call with one hundred 0.01-second calls and requires exact equivalent state ([`terrain_erosion_tests.cpp:L280-L292`](../../src/terrain_erosion_tests.cpp#L280-L292)).

## 6. Solid-mass accounting invariant

Water is a transport/control variable, not part of the represented solid-material ledger. Define

\[
M_0=\sum_iH_i(0)
\]

and, at time \(t\),

\[
M(t)=\sum_iH_i(t)+\sum_{d\in\text{all droplet states}}s_d(t)+\sum_do_d(t).
\]

For the interactive path, the final term is the simulator's cumulative outflow. For the paired baseline, every droplet retains its own cumulative `outflow`, including terminated droplets. The reported error is

\[
e_M=M(t)-M_0.
\]

The implementation computes this directly in [`gpu_erosion.cpp:L201-L212`](../../src/gpu_erosion.cpp#L201-L212); the realtime tests use `terrain.totalHeight() + carriedSediment() + totalOutflow()` ([`terrain_erosion_tests.cpp:L79-L82`](../../src/terrain_erosion_tests.cpp#L79-L82)).

This invariant is maintained by four design choices:

1. Deposits distribute the entire requested amount with weights summing to one.
2. Erosion adds only the **actual** clamped removal to droplet sediment.
3. Interior termination deposits all remaining sediment.
4. Boundary termination transfers all remaining sediment to the outflow ledger.

`totalEroded` and `totalDeposited` are cumulative flux diagnostics. They must not be added to the state ledger, and equality between those counters is not required while sediment is being carried or has left as outflow. Non-zero \(e_M\) is expected at floating-point round-off scale; a tolerance is an experimental acceptance rule, not a change to the invariant.

The present height sum assumes unit cell area and unit solid density. If grid spacing or physical density is introduced, both terrain and sediment terms must use the same conversion.

## 7. Reproducibility semantics

### 7.1 Interactive solver

The simulator stores its construction seed and seeds `std::mt19937` both at construction and on `reset()` ([`terrain_erosion.cpp:L213-L221`](../../src/terrain_erosion.cpp#L213-L221), [`terrain_erosion.cpp:L250-L261`](../../src/terrain_erosion.cpp#L250-L261)). The fixed-tick spawning decision is independent of render-frame partitioning. On the same executable and standard-library implementation, reset plus the same input terrain and deltas reproduces the state; this is tested at [`terrain_erosion_tests.cpp:L294-L305`](../../src/terrain_erosion_tests.cpp#L294-L305).

The procedural terrain and realtime spawn locations use `std::uniform_real_distribution` ([`terrain_erosion.cpp:L149-L188`](../../src/terrain_erosion.cpp#L149-L188), [`terrain_erosion.cpp:L263-L279`](../../src/terrain_erosion.cpp#L263-L279)). The C++ standard does not require every standard-library implementation to map engine outputs to floating-point samples identically. Therefore the supported reproducibility boundary is the recorded executable/toolchain, not bitwise identity across all toolchains.

### 7.2 Paired deterministic workload

The benchmark creates each position from the upper 24 bits of a specified `std::mt19937` output:

\[
u=\frac{\operatorname{MT19937}()\gg8}{2^{24}}.
\]

This avoids `uniform_real_distribution` mapping differences. For droplet index \(i\), rate \(r\), and fixed step \(\Delta t_f\), activation is

\[
\operatorname{spawnStep}_i=max\left(\left\lceil\frac{i+1}{r\Delta t_f}\right\rceil-1,0\right).
\]

Generation is implemented at [`gpu_erosion.cpp:L622-L663`](../../src/gpu_erosion.cpp#L622-L663). The resulting array is generated once and shared by both backends in the benchmark ([`gpu_erosion_benchmark.cpp:L437-L465`](../../src/gpu_erosion_benchmark.cpp#L437-L465)).

CPU/GPU equivalence is bounded rather than bitwise. GLSL and C++ may differ in contraction, transcendental implementation, and intermediate precision. Those differences can alter later in-place reads. The current verification therefore checks lifecycle counts exactly and height output with declared RMSE and maximum-error thresholds ([`gpu_erosion_benchmark.cpp:L313-L341`](../../src/gpu_erosion_benchmark.cpp#L313-L341)). Repeatability on a fixed GPU still needs a retained repeated-run hash experiment before `NFR-04` can be marked complete.

## 8. Why the current GPU shader is serial and race-free

The shader declares `local_size_x = local_size_y = local_size_z = 1` and the runner dispatches exactly one workgroup for every tick ([`erosion_deterministic.comp:L3-L6`](../../shaders/erosion_deterministic.comp#L3-L6), [`gpu_erosion.cpp:L1093-L1105`](../../src/gpu_erosion.cpp#L1093-L1105)). Therefore exactly one invocation executes the droplet loop. That invocation:

1. visits work items in ascending index order;
2. activates an item when `tick >= spawnStep`;
3. reads and writes the shared height buffer in program order; and
4. stores the updated droplet state before moving to the next tick.

The shader loop is [`erosion_deterministic.comp:L254-L269`](../../shaders/erosion_deterministic.comp#L254-L269), and the paired CPU loop is [`gpu_erosion.cpp:L681-L698`](../../src/gpu_erosion.cpp#L681-L698).

No two invocations can concurrently scatter to the same height cell, state, or diagnostic counter. Atomic floating-point operations are consequently unnecessary. This is a correctness proof for the current dispatch shape, not a claim that the shader is parallel. Increasing the dispatch count or local size without redesigning height updates and diagnostics would introduce data races and would invalidate the defined in-place ordering.

Each tick is a distinct dispatch. A compute-to-compute memory barrier makes shader writes from tick \(n\) visible to shader reads and writes in tick \(n+1\) ([`gpu_erosion.cpp:L1090-L1105`](../../src/gpu_erosion.cpp#L1090-L1105)).

## 9. Vulkan resources, data flow, and synchronization

`DeterministicGpuErosionRunner` borrows a physical device, logical device, compute queue, and queue-family index. The caller must keep them alive, destroy the runner before the device, and externally synchronize any other use of the queue ([`gpu_erosion.h:L98-L107`](../../src/gpu_erosion.h#L98-L107)). The runner rejects overlapping calls on the same object ([`gpu_erosion.cpp:L940-L958`](../../src/gpu_erosion.cpp#L940-L958)).

The benchmark requires Vulkan 1.3 or newer because the project compiles the compute shader for Vulkan 1.3 / SPIR-V 1.6. Its optional `--validation` path explicitly checks and enables the Khronos validation layer and debug-utils extension; Release timing leaves validation disabled.

The descriptor set has four storage buffers:

| Binding | Buffer | Initial contents | Final use |
|---:|---|---|---|
| 0 | Height | Input height field | Read/write terrain, then readback |
| 1 | Work | Pre-generated position and activation tick | Read-only in shader |
| 2 | State | Zero-initialized droplet states | Read/write states, then readback |
| 3 | Diagnostics | Zero-initialized counters | Read/write counters, then readback |

Descriptor and pipeline construction is at [`gpu_erosion.cpp:L753-L828`](../../src/gpu_erosion.cpp#L753-L828). Device-local and staging buffers are created per `run()` at [`gpu_erosion.cpp:L960-L1017`](../../src/gpu_erosion.cpp#L960-L1017); the pipeline, command pool, fence, and optional query pool persist for the runner lifetime ([`gpu_erosion.cpp:L710-L751`](../../src/gpu_erosion.cpp#L710-L751), [`gpu_erosion.cpp:L830-L865`](../../src/gpu_erosion.cpp#L830-L865)).

```mermaid
flowchart LR
    HI["Host initial heights"] --> US["Mapped upload staging"]
    WI["Host DropletWork"] --> US
    Z["Zero state and diagnostics"] --> US
    US -->|"vkCmdCopyBuffer"| DH["Device-local height SSBO"]
    US -->|"vkCmdCopyBuffer"| DW["Device-local work SSBO"]
    US -->|"vkCmdCopyBuffer"| DS["Device-local state SSBO"]
    US -->|"vkCmdCopyBuffer"| DD["Device-local diagnostics SSBO"]
    B1["TRANSFER write -> COMPUTE read/write"] --> K["Ordered compute tick dispatches"]
    DH --> K
    DW --> K
    DS --> K
    DD --> K
    K --> B2["COMPUTE write -> TRANSFER read"]
    B2 --> RS["Mapped readback staging"]
    RS --> HO["Heights, states, diagnostics, mass error"]
```

The command-buffer order and visibility contract is:

| Boundary | Source access/stage | Destination access/stage | Purpose | Evidence |
|---|---|---|---|---|
| Upload to first tick | transfer write / transfer | shader read and write / compute | Make all copied inputs and zeroed state visible | [`gpu_erosion.cpp:L1043-L1075`](../../src/gpu_erosion.cpp#L1043-L1075) |
| Tick \(n\) to tick \(n+1\) | shader write / compute | shader read and write / compute | Preserve serial in-place tick semantics | [`gpu_erosion.cpp:L1090-L1105`](../../src/gpu_erosion.cpp#L1090-L1105) |
| Last tick to readback | shader write / compute | transfer read / transfer | Make height, state, and diagnostics visible to copies | [`gpu_erosion.cpp:L1113-L1145`](../../src/gpu_erosion.cpp#L1113-L1145) |
| Submission to host | queue submission / fence | host reads after signalled fence | Ensure copies have completed before query/readback | [`gpu_erosion.cpp:L1146-L1178`](../../src/gpu_erosion.cpp#L1146-L1178) |

Non-coherent host memory is explicitly flushed before device reads and invalidated before host reads. All Vulkan handles owned by the runner are destroyed in reverse-safe lifetime order ([`gpu_erosion.cpp:L867-L903`](../../src/gpu_erosion.cpp#L867-L903)).

## 10. Timing boundaries

The following intervals answer different questions and must not be mixed in a speedup calculation.

| Metric | Starts | Ends | Includes | Excludes |
|---|---|---|---|---|
| Standalone realtime CPU benchmark | Immediately before repeated `simulator.update` calls | Immediately after the last call | Fixed-step scheduling, spawning, droplet simulation, terrain mutation | Terrain/simulator construction, CSV, summary, rendering | [`cpu_benchmark.cpp:L256-L276`](../../benchmarks/cpu_benchmark.cpp#L256-L276) |
| Paired CPU kernel | Before deterministic tick/index loops | After the loops | Droplet activation, state transition, terrain writes | Input validation, output allocation/copy, mass calculation, output validation | [`gpu_erosion.cpp:L665-L706`](../../src/gpu_erosion.cpp#L665-L706) |
| Paired CPU end-to-end | After input validation | After result construction and mass calculation | Result allocation/copy, kernel, diagnostics, mass calculation | Work generation, terrain generation, input/output validation | [`gpu_erosion.cpp:L673-L707`](../../src/gpu_erosion.cpp#L673-L707) |
| GPU kernel timestamp | First compute-stage timestamp before tick dispatches | Second compute-stage timestamp after the final dispatch | Ordered compute dispatches and their inter-tick serialization | Per-run buffer allocation, upload/readback copies, submit/fence wait on the CPU, pipeline creation | [`gpu_erosion.cpp:L1077-L1111`](../../src/gpu_erosion.cpp#L1077-L1111) |
| GPU end-to-end wall | After input validation, before per-run allocation | After fence, query retrieval, readback, result copies, and mass calculation | Per-run allocation, staging, descriptor update, command recording, transfers, submission, wait, readback, result construction | Runner construction and pipeline creation, workload/terrain generation, input/output validation | [`gpu_erosion.cpp:L940-L961`](../../src/gpu_erosion.cpp#L940-L961), [`gpu_erosion.cpp:L1178-L1201`](../../src/gpu_erosion.cpp#L1178-L1201) |

The headless benchmark performs discarded CPU and GPU warm-ups, then paired measured repetitions against identical immutable inputs. Its exact 40-column CSV records both timing boundaries, complete solver parameters, fixed-step/spawn metadata, correctness metrics, and four stable FNV-1a-64 height/state hashes. `--field-csv` optionally exports the final measured field after all timed intervals. A timestamp is reported only if the selected queue family has valid timestamp bits and the query succeeds ([`gpu_erosion.cpp:L851-L865`](../../src/gpu_erosion.cpp#L851-L865), [`gpu_erosion.cpp:L1159-L1175`](../../src/gpu_erosion.cpp#L1159-L1175)).

The accepted formal artifact is [`results/formal_20260811_r2`](../../results/formal_20260811_r2). Its 9 paired configurations and 90 Release rows produced median `CPU/GPU` kernel ratios of `0.050x–0.065x`; zero configurations exceeded parity, so the serial GPU baseline was approximately 15.5–20.2 times slower on the recorded RTX 5060 Laptop GPU. Largest observed height RMSE was `1.15516e-4`, maximum absolute height difference `0.00315666`, and maximum absolute represented solid-mass error `0.00127359`. This is a retained negative result for this ordered baseline and machine, not evidence about a future parallel kernel.

## 11. Current verification gates

`erosion_gpu_benchmark --verify` rejects a run unless:

- a valid, positive GPU timestamp is returned;
- droplets activate, lifecycle steps execute, erosion is positive, and the terrain changes;
- CPU and GPU activated-droplet and lifecycle-step counts match exactly;
- height RMSE is at most `1e-3` and maximum absolute height difference is at most `1e-2`; and
- both absolute solid-mass errors are at most `max(0.01, abs(initialMass) * 2e-7)`; and
- CPU and GPU height/state hashes remain stable across repetitions within each backend.

The retained r2 evidence comprises Debug CTest 4/4, Release CTest 3/3, compute validation `0 error(s), 0 warning(s)`, a 240-frame renderer validation run with zero errors, and successful installed-tree execution. The representative 128×128/256-droplet field comparison produced RMSE `1.8957885e-6` and maximum difference `8.6784363e-5`. These establish bounded software equivalence, not physical ground truth. The CPU regression suite separately covers sampling, parameter normalization, frame partitioning, RNG reset, dynamic-cap mass preservation, minimum terrain, boundary outflow, finite state, and realtime terrain change ([`terrain_erosion_tests.cpp:L142-L400`](../../src/terrain_erosion_tests.cpp#L142-L400)).

## 12. Known limitations and interpretation rules

1. **The GPU baseline is serial.** It proves that Vulkan compute execution, synchronization, readback, timing, and CPU/GPU comparison are operational. It does not demonstrate parallel acceleration.
2. **The realtime and paired CPU paths are not workload-identical.** Only `runDeterministicCpuReference` and the compute shader consume the same pre-generated work.
3. **The model is heuristic.** There is no shallow-water solver, infiltration model, calibrated sediment law, or real-world ground-truth validation. “Physically accurate” and “realistic erosion” are unsupported claims without further study.
4. **Grid units are implicit.** Movement, brush radius, gradient, and height have no declared SI conversion. Changing resolution changes the effective physical scale unless parameters are rescaled.
5. **Flat and uphill motion terminates immediately.** This favors stable downhill channels but is a modeling simplification.
6. **In-place order is observable.** A droplet sees mutations made by earlier work items in the same tick. Floating-point non-associativity and small CPU/GPU differences can therefore propagate.
7. **Radius support differs.** The interactive CPU accepts radii above four; the paired CPU/GPU API intentionally rejects them because the shader brush has fixed bounds.
8. **The GPU runner is synchronous and allocation-heavy.** It allocates storage and staging buffers per run and waits for a fence before returning. This is appropriate for a headless baseline, not an integrated realtime backend.
9. **The formal matrix remains bounded.** It covers 9 paired configurations, three seeds for one workload, a representative spatial difference field, and one laptop. It is not a cross-device study or exhaustive parameter-space proof.
10. **CSV and companion metadata remain separate.** The 40-column paired CSV now records complete solver parameters and four hashes, but driver/compiler/build/power/source information and validation logs remain in the r2 environment, commands, and log files.
11. **A mass tolerance is not physical validation.** It checks internal solid accounting under the unit-cell model only.
12. **Large direct time deltas can require many catch-up ticks.** The interactive engine limits incoming frame time, but the simulator API itself has no maximum number of fixed steps per call.

## 13. Requirements-to-design-to-code-to-test traceability

Status meanings: **covered** = implementation and an automated check exist; **partial** = implementation or evidence is incomplete; **pending evidence** = mechanism exists but a retained, controlled result is still required.

| Requirement | Design decision | Code evidence | Verification evidence | Status |
|---|---|---|---|---|
| FR-01: validated P2/P5 or deterministic synthetic terrain | Strict token/raster parsing; seeded procedural generator | [`terrain_erosion.cpp:L26-L188`](../../src/terrain_erosion.cpp#L26-L188) | [`terrain_erosion_tests.cpp:L142-L227`](../../src/terrain_erosion_tests.cpp#L142-L227) | Covered |
| FR-02: CPU gradient, capacity, erosion, deposition, evaporation, termination, outflow | Fixed-tick droplet transition specified in Sections 3–5 | [`terrain_erosion.cpp:L281-L413`](../../src/terrain_erosion.cpp#L281-L413) | [`terrain_erosion_tests.cpp:L335-L400`](../../src/terrain_erosion_tests.cpp#L335-L400) | Covered against software specification |
| FR-03: real Vulkan compute changes a height field | Four SSBOs, compute pipeline, dispatch, readback | [`gpu_erosion.cpp:L753-L865`](../../src/gpu_erosion.cpp#L753-L865), [`gpu_erosion.cpp:L940-L1201`](../../src/gpu_erosion.cpp#L940-L1201) | r2 paired CSV, compute validation log, and installed smoke | Covered |
| FR-04: explicit seed, size, workload, and parameters | CLI controls workload; shared work stream; parameter structure shared by CPU/GPU APIs | [`gpu_erosion_benchmark.cpp:L23-L164`](../../src/gpu_erosion_benchmark.cpp#L23-L164), [`gpu_erosion.h:L18-L34`](../../src/gpu_erosion.h#L18-L34) | CSV records size/count/steps/seed at [`gpu_erosion_benchmark.cpp:L372-L387`](../../src/gpu_erosion_benchmark.cpp#L372-L387) | Partial: paired CLI does not expose every parameter |
| FR-05: interactive terrain, droplets, documented controls | CPU state is converted to per-frame terrain/droplet buffers; GUI exposes presets and controls | [`vk_engine.cpp:L517-L585`](../../src/vk_engine.cpp#L517-L585), [`vk_engine.cpp:L1116-L1132`](../../src/vk_engine.cpp#L1116-L1132) | Manual screenshot/usability evidence required | Partial |
| FR-06: machine-readable raw results and final field/hash | Per-repetition CSV, four stable hashes, optional field CSV | [`cpu_benchmark.cpp:L295-L335`](../../benchmarks/cpu_benchmark.cpp#L295-L335), [`gpu_erosion_benchmark.cpp`](../../src/gpu_erosion_benchmark.cpp) | r2 40-column inputs and 16,384-cell representative field | Covered |
| FR-07: reset restores state and RNG sequence | Store original seed and reseed MT19937 | [`terrain_erosion.cpp:L250-L261`](../../src/terrain_erosion.cpp#L250-L261) | [`terrain_erosion_tests.cpp:L294-L305`](../../src/terrain_erosion_tests.cpp#L294-L305) | Covered |
| NFR-01: solid-mass accounting | Terrain + carried sediment + outflow invariant; actual removal credited | [`terrain_erosion.cpp:L292-L332`](../../src/terrain_erosion.cpp#L292-L332), [`gpu_erosion.cpp:L201-L212`](../../src/gpu_erosion.cpp#L201-L212) | Unit paths plus r2 maximum absolute error `0.00127359` | Covered for declared matrix |
| NFR-02: finite, non-negative state | Parameter validation, non-negative erosion clamp, output validation | [`terrain_erosion.cpp:L79-L99`](../../src/terrain_erosion.cpp#L79-L99), [`gpu_erosion.cpp:L155-L237`](../../src/gpu_erosion.cpp#L155-L237) | [`terrain_erosion_tests.cpp:L84-L113`](../../src/terrain_erosion_tests.cpp#L84-L113), [`terrain_erosion_tests.cpp:L229-L278`](../../src/terrain_erosion_tests.cpp#L229-L278) | Covered for tested ranges |
| NFR-03: frame independence | Spawn and physics occur only inside 1/60-second ticks | [`terrain_erosion.cpp:L393-L413`](../../src/terrain_erosion.cpp#L393-L413) | [`terrain_erosion_tests.cpp:L280-L292`](../../src/terrain_erosion_tests.cpp#L280-L292) | Covered for the tested partitions |
| NFR-04: repeatability | Reseeded interactive generator; explicit benchmark work mapping and stable order | [`terrain_erosion.cpp:L250-L279`](../../src/terrain_erosion.cpp#L250-L279), [`gpu_erosion.cpp:L622-L698`](../../src/gpu_erosion.cpp#L622-L698) | Stable CPU/GPU height/state hashes across all 90 r2 paired rows | Covered within recorded executable/device |
| NFR-05: Vulkan correctness | Explicit barriers/fence plus opt-in validation callback | [`gpu_erosion.h:L100-L107`](../../src/gpu_erosion.h#L100-L107), [`gpu_erosion.cpp:L1037-L1178`](../../src/gpu_erosion.cpp#L1037-L1178) | Compute validation 0/0; renderer 240 frames, zero errors | Covered for retained runs |
| NFR-06: fair timing | Separate CPU kernel, GPU timestamp, and end-to-end boundaries; warm-ups and repetitions | [`gpu_erosion.h:L119-L129`](../../src/gpu_erosion.h#L119-L129), [`gpu_erosion_benchmark.cpp`](../../src/gpu_erosion_benchmark.cpp) | r2 Release matrix, 2 warm-ups and 10 repetitions/configuration | Covered |
| NFR-07: reproducible experiment package | Controlled-input and evidence-retention protocol | [`BENCHMARK_PROTOCOL.md`](../BENCHMARK_PROTOCOL.md) | r2 commands, environment, source/raw/artifact hashes, CSVs, logs, analyses | Covered for Git `e8f27b5` |
| NFR-08: explicit portability boundary | Headless benchmark requires Vulkan 1.3 and a compute queue; errors otherwise | [`gpu_erosion_benchmark.cpp`](../../src/gpu_erosion_benchmark.cpp) | Installed-tree execution retained; unsupported platforms not claimed | Covered for declared Windows configuration |
| NFR-09: actionable failures | Validate dimensions, finite values, ranges, handles, storage limits, and Vulkan results | [`gpu_erosion.cpp:L65-L188`](../../src/gpu_erosion.cpp#L65-L188), [`gpu_erosion.cpp:L940-L973`](../../src/gpu_erosion.cpp#L940-L973) | CPU invalid-input tests at [`terrain_erosion_tests.cpp:L229-L278`](../../src/terrain_erosion_tests.cpp#L229-L278); GPU negative tests absent | Partial |
| RQ2: bounded CPU/GPU relationship | Same terrain, work, parameters, tick/index order, and lifecycle semantics | [`gpu_erosion.cpp:L665-L708`](../../src/gpu_erosion.cpp#L665-L708), [`erosion_deterministic.comp:L201-L269`](../../shaders/erosion_deterministic.comp#L201-L269) | 9 configurations/90 rows plus representative field map | Covered for declared matrix |
| RQ4: synchronization trade-off | Serial one-invocation baseline removes scatter races without optional atomic-float features | [`erosion_deterministic.comp:L3-L6`](../../shaders/erosion_deterministic.comp#L3-L6), [`erosion_deterministic.comp:L254-L269`](../../shaders/erosion_deterministic.comp#L254-L269) | Architectural proof in Section 8; optimization experiments defined in [`GPU_PARALLELISATION_ROADMAP.md`](GPU_PARALLELISATION_ROADMAP.md) | Baseline covered; parallel design pending |

The source requirements and claim gates are maintained in [`REQUIREMENTS_AND_RISKS.md`](../methodology/REQUIREMENTS_AND_RISKS.md). A failed or partial row must remain visible in the dissertation limitations and must not be converted into a positive claim without its stated evidence.
