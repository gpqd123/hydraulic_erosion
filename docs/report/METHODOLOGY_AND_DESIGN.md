# Methodology and system design

## 1. Research strategy

The project uses an artifact-centred, quantitative methodology. A software artifact
is designed from explicit requirements, instrumented, tested against its own
specified invariants, and evaluated with controlled experiments. The approach is
appropriate because the research questions concern numerical behaviour,
repeatability, execution architecture, and performance rather than human
preference or geoscientific prediction.

The four research questions are:

- **RQ1 — correctness:** Do the implementations remain finite, repeatable, and
  conservative with respect to the represented solid-mass ledger?
- **RQ2 — numerical relationship:** Under matched inputs and update order, how
  closely do the deterministic CPU and Vulkan-compute height fields agree?
- **RQ3 — performance:** How do kernel-only and end-to-end times change with
  terrain and droplet workload on the declared system?
- **RQ4 — design trade-off:** What does deterministic serial ordering cost, and
  what semantic or synchronization changes are required for GPU parallelism?

The method deliberately avoids the stronger question “is the terrain physically
realistic?” because the artifact has no calibrated material model or field-data
ground truth. Representative images are useful demonstrations but are not treated
as validation by themselves.

## 2. System boundary and architecture

```mermaid
flowchart LR
    A["Validated PGM or fixed-seed procedural terrain"] --> B["CPU interactive droplet solver"]
    A --> C["Pre-generated matched droplet work stream"]
    C --> D["Deterministic CPU reference"]
    C --> E["Vulkan compute correctness baseline"]
    B --> F["Per-frame terrain and droplet buffers"]
    F --> G["Vulkan terrain/droplet renderer"]
    D --> H["CPU/GPU comparison metrics"]
    E --> H
    H --> I["Raw CSV, summaries, plots, and report claims"]
```

The interactive application and the controlled comparison serve different
purposes. The former exposes live parameters and renders active droplets. The
latter is headless, excludes presentation, and feeds exactly the same generated
work items to the deterministic CPU reference and GPU backend. This separation
prevents window-system timing, vertical synchronization, and UI activity from
being mistaken for erosion cost.

## 3. Design decisions

### 3.1 Single-layer height field

The regular height field supports bilinear height/gradient sampling, bounded brush
updates, simple mesh generation, and contiguous transfer to the GPU. It cannot
represent overhangs or material layers. This limitation is accepted because the
research focuses on execution semantics and measurable software behaviour.

### 3.2 Fixed simulation ticks

The interactive solver accumulates elapsed time and advances at 60 fixed ticks per
simulated second. Droplet spawning occurs inside those ticks. Consequently, equal
simulated duration split into supported caller partitions produces equal state.
Formal benchmarks bypass display time entirely and specify the exact tick count.

### 3.3 Explicit random work

The interactive CPU path stores an initial seed and restores it on reset. The
matched CPU/GPU experiment goes further: it pre-generates each droplet's identifier,
spawn tick, and initial position using a stable mapping. Both backends therefore
consume the same work rather than relying on potentially different CPU and shader
random-number generators.

### 3.4 Mass accounting

The represented solid ledger is

\[
M = \sum_{x,y}h(x,y)+\sum_i s_i+S_{out},
\]

where \(s_i\) is sediment carried by active droplets and \(S_{out}\) is material
carried beyond the terrain boundary. Erosion moves material from terrain to a
droplet; deposition moves it back; boundary exit transfers it to outflow. Lowering
the live-droplet cap stops future spawns rather than deleting sediment-bearing
droplets. The recorded error is \(M_{final}-M_{initial}\), reported both absolutely
and relative to initial terrain mass.

Floating-point arithmetic means exact zero is not expected. Tolerances are declared
before a result is accepted and scale with initial mass where appropriate.

### 3.5 Per-frame graphics ownership

The renderer uses two frames in flight. Dynamic terrain and particle buffers are
therefore duplicated per frame and are updated only after the fence for the owning
frame has signalled. Shader writes and later attachment use are connected by
explicit image barriers. Swapchain acquire and present statuses are handled
separately. These decisions follow Vulkan's explicit ownership and memory-dependency
model and prevent host writes from racing a previous GPU read.

### 3.6 Deterministic GPU baseline

The compute shader runs one invocation per fixed tick and visits droplets in stable
identifier order. This retains the in-place observation order of the matched CPU
reference and eliminates scatter races. It is intentionally not an optimized
parallel kernel. Treating a slower result as valid evidence is important: the
experiment evaluates the design trade-off rather than presupposing acceleration.

## 4. Validation strategy

Validation is layered so that a late end-to-end comparison does not hide a basic
defect.

| Layer | Question | Evidence |
|---|---|---|
| Input | Are valid P2/P5, 8/16-bit height maps decoded, and malformed inputs rejected? | Fixture-based parser tests including comments, CRLF, range, overflow, and truncation. |
| Local mathematics | Are height and gradient samples correct for analytic surfaces? | Plane/slope interpolation tests. |
| State invariants | Are water/sediment non-negative and all values finite? | Assertions over live droplets and terrain after controlled runs. |
| Lifecycle | Is carried material deposited or assigned to outflow on every termination/control path? | Flat, slope, boundary, dynamic-cap, and reset tests. |
| Temporal semantics | Does caller frame partition preserve state? | One long update versus many short updates for equal simulated time. |
| GPU execution | Does a compute dispatch modify terrain and produce a valid timestamp? | Headless Vulkan `--verify` integration test and readback. |
| CPU/GPU relationship | Do matched transitions agree within declared tolerance? | RMSE, maximum difference, lifecycle counts, and mass-error checks. |
| Renderer | Are resource lifetime and synchronization valid? | Automated finite-frame smoke run with validation layers in Debug. |

A passing smoke test is necessary but not a performance result. A visual screenshot
is useful for presentation but cannot replace quantitative invariant or difference
checks.

## 5. Experimental design

### 5.1 Variables

The controlled variables are source revision, build configuration, compiler,
terrain construction, seed, physical parameters, tick count, workload, GPU driver,
operating-system power mode, and timing boundary. Independent variables are terrain
dimension and droplet workload. Dependent variables are:

- CPU kernel and end-to-end milliseconds;
- GPU timestamp kernel and CPU-observed end-to-end milliseconds;
- CPU/GPU speed ratios;
- height-field RMSE and maximum absolute difference;
- CPU and GPU solid-mass errors; and
- aggregate lifecycle counts and terrain change.

### 5.2 Timing boundaries

CPU time uses `std::chrono::steady_clock` around the deterministic transition. GPU
kernel time uses timestamp queries around compute work and the physical device's
timestamp period. GPU end-to-end time includes allocation/preparation, upload,
submission, waiting, and readback. Kernel and end-to-end ratios are reported
separately because excluding transfer from only one backend would be misleading.

The interactive renderer, UI, presentation, and CSV serialization are not inside
the kernel interval. Release builds disable validation layers. Each configuration
uses discarded warm-up repetitions followed by repeated measured runs. Raw rows,
not copied summary values, are the source of plots and tables.

### 5.3 Analysis

For each configuration the analysis reports sample count, mean, median, sample
standard deviation, minimum, and maximum. Median is the primary central estimate
because occasional operating-system scheduling can produce high outliers. Both raw
times and speed ratios are retained; a ratio below one is reported as a slowdown.

Numerical acceptance is evaluated independently of speed. A run that is fast but
non-finite, inert, outside mass tolerance, or beyond the declared CPU/GPU error
tolerance is invalid. No configuration is removed merely because it contradicts
the expected performance narrative.

## 6. Threats to validity

### Internal validity

- CPU and GPU timer scopes may differ. Separate kernel and end-to-end boundaries,
  source inspection, and timestamp validation reduce this risk.
- Thermal or background-load variation can change timings. Warm-up, repeated runs,
  a stable power mode, and retained raw samples make variation visible.
- Compiler optimization differs between Debug and Release. Only Release results are
  used for performance; both configurations remain part of correctness testing.
- Floating-point update order can change output. The baseline fixes ordering; future
  parallel methods must disclose their altered semantics.

### Construct validity

- Mass conservation validates the software ledger, not physical correctness.
- RMSE measures CPU/GPU agreement, not landscape realism.
- A GPU timestamp measures executed device work, not user-perceived interactivity.
- Procedural slopes make controlled comparisons possible but do not span all
  terrain forms.

### External validity

- Results from one Windows laptop GPU and driver do not generalize to all GPUs.
- The single-layer height field and heuristic droplet model do not generalize to
  layered geology, caves, continuous flood flow, or predictive catchment models.
- The deterministic serial GPU kernel is a reference design, not representative of
  an optimized parallel erosion implementation.

### Reproducibility limitations

The available project copy did not contain usable historical version-control
evidence before the recovery work began. The project-management record therefore
starts prospectively and does not invent earlier commits. A final source revision,
environment manifest, raw data directory, and exact commands must be frozen before
submission.

## 7. Professional, legal, social, and ethical method

The default terrain is generated, avoiding an undocumented external dataset.
User-supplied height maps remain the user's responsibility and their source and
licence must be recorded if they appear in the dissertation. Vendored dependencies
retain their upstream licences and are inventoried separately. The repository does
not silently assign a licence to the student's original work; that decision remains
with the author.

The strongest misuse risk is epistemic rather than personal-data related: visually
convincing output could be presented as environmental prediction. Scope statements,
metric definitions, and limitations explicitly prevent that interpretation. GPU
hardware requirements may also reduce accessibility and increase energy use; the
CPU fallback, headless artifact, and reporting of unsuccessful acceleration make
the trade-off visible.

Any AI-assisted development must comply with the module and university rules. The
student must review, understand, test, and be able to defend every submitted part,
and disclose assistance where required. The artifact does not fabricate human
evaluation, search counts, development history, or personal reflection.

