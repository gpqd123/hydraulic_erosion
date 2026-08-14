# Background and related work

## 1. Problem context and scope

Hydraulic erosion is used in computer graphics to add drainage channels, ridges,
deposits, and multiscale structure to synthetic terrain. The phrase covers at
least three different objectives: producing visually plausible landforms,
providing an interactive modelling tool, and predicting a physical landscape.
Those objectives require different evidence. A visually useful erosion heuristic
can be repeatable, conservative with respect to its own state variables, and fast
without being calibrated to rainfall, soil, or geological time. Conversely, a
predictive model needs physical units, material data, boundary conditions, and
validation against observations.

This project addresses visual synthesis and interactive modelling. It implements
a height-field, droplet-based CPU simulator for live exploration and a matched
Vulkan-compute formulation for controlled numerical and performance experiments.
The supported claims concern implementation correctness, repeatability, represented
solid-mass accounting, CPU/GPU numerical agreement, and performance on a declared
machine. The project does **not** claim geomorphological prediction.

This distinction follows the trajectory of the graphics literature. Early work
showed that process-inspired erosion could replace the undifferentiated appearance
of purely fractal terrain with drainage structure [Kelley, Malin and Nielson
(1988)](https://doi.org/10.1145/54852.378519) and visually eroded landforms
[Musgrave, Kolb and Mace (1989)](https://doi.org/10.1145/74334.74337). Later work
added material layers, fluid state, and GPU execution. Increased model detail,
however, does not make visual evaluation equivalent to physical validation.

## 2. Terrain representations

### 2.1 Height fields

A height field stores one elevation value, \(h(x,y)\), for each horizontal grid
location. It gives compact storage, direct bilinear sampling, regular GPU memory
access, and straightforward mesh generation. Those properties make it a strong
choice for an interactive prototype and for controlled CPU/GPU comparison.

The restriction is structural: one vertical value cannot represent caves,
overhangs, or detached material. Grid resolution also acts as an implicit spatial
scale. If a brush radius remains fixed in cells while resolution changes, the
physical area affected by one droplet changes. Resolution scaling therefore needs
to be treated as a sensitivity experiment, not as a neutral increase in detail.

Layered height fields retain much of the regular structure while representing
several materials. Beneš and Forsbach's layered representation sits between a
single height field and a voxel volume, trading memory for geological expressivity
[(2001)](https://doi.org/10.1109/SCCG.2001.945341). More recent multi-layered
height-map work supports horizontal erosion and structural checks, but introduces
additional state and algorithms outside this project's scope [Nilles et al.
(2024)](https://doi.org/10.2312/vmv.20241211). A single height field is consequently
a deliberate scope decision, not a claim that layering is unimportant.

### 2.2 Volumes and particles

Voxel or fully three-dimensional representations can model undercutting and
topological change, but require substantially more memory and more complex surface
extraction. Particle-fluid methods such as smoothed particle hydrodynamics (SPH)
represent continuous water using interacting particles; Krištof et al. coupled SPH
water particles to terrain and boundary particles [(2009)](https://doi.org/10.1111/j.1467-8659.2009.01361.x).
The droplets in this project are not SPH particles. Each is an independent
trajectory sample carrying scalar water and sediment, with no pressure or
particle-neighbour force calculation. Calling the implementation “SPH” would
therefore be inaccurate.

## 3. Hydraulic-erosion model families

### 3.1 Grid and shallow-water methods

Grid methods maintain water, flux or velocity, sediment, and terrain state per
cell. Neidhold, Wacker and Deussen used a two-dimensional water field with velocity
and acceleration for interactive simulation [(2005)](https://doi.org/10.2312/NPH/NPH05/025-032).
Mei, Decaudin and Hu decomposed shallow-water flow and sediment transport into GPU
passes [(2007)](https://doi.org/10.1109/PG.2007.15). These methods naturally model
continuous water and pooling, and their regular cell-wise stages map well to GPUs.
Their costs include several full-grid buffers and update passes even where little
water is present.

### 3.2 Trajectory or droplet methods

A droplet method samples the height gradient at a continuous horizontal position,
moves a small parcel downhill, estimates how much sediment it can carry, and erodes
or deposits material. Work is concentrated along trajectories, which is convenient
for interactive exploration. The model is nevertheless a heuristic: droplets do
not form a continuous water surface, interact, conserve liquid momentum between
cells, or reproduce lake hydrodynamics.

The project's CPU transition for one live droplet is specified as follows. With
current direction \(\mathbf d_t\), inertia \(I\), and bilinearly sampled height
gradient \(\nabla h\), the candidate direction is

\[
\tilde{\mathbf d}_{t+1}=I\mathbf d_t-(1-I)\nabla h,
\qquad
\mathbf d_{t+1}=\frac{\tilde{\mathbf d}_{t+1}}
{\lVert\tilde{\mathbf d}_{t+1}\rVert}.
\]

The new position is one grid unit along that direction. If \(\Delta h\) is the
new sampled height minus the previous height, a simplified speed update is

\[
v_{t+1}=\sqrt{\max(0, v_t^2-g\Delta h)}.
\]

Capacity is a visual transport rule,

\[
C=K_c\max(-\Delta h,s_{min})v_tw_t,
\]

where \(K_c\) is the capacity coefficient, \(s_{min}\) prevents an exactly zero
capacity on shallow downhill motion, and \(w_t\) is the remaining water. When the
carried sediment \(s_t\) exceeds capacity or movement is uphill, material is
deposited. Otherwise erosion is bounded by the local downhill height change and
the capacity deficit. The water update is \(w_{t+1}=w_t(1-K_e)\), where \(K_e\)
is evaporation per fixed tick.

These equations make the implementation inspectable, but they do not supply
physical units. Beneš and Forsbach separate water, dissolution, transport,
deposition, and evaporation in a controllable visual model
[(2002)](https://dspace.zcu.cz/items/df0c6939-e81c-4cd8-9bd6-ee1ed43d9aad).
That work supports the conceptual decomposition; the exact equations and parameter
normalisation used here remain this project's software specification and must be
validated as such.

## 4. GPU erosion and the ordering problem

GPU implementations in the literature often reformulate erosion into grid-wide
passes. Mei et al. used a multi-pass GPU pipeline, while Anh, Sourin and Aswani
also demonstrated graphics-hardware hydraulic erosion
[(2007)](https://doi.org/10.1145/1321261.1321308). Št'ava et al. combined layered
materials, hydraulic processes, and tiled execution for interactive terrain
modelling [(2008)](https://doi.org/10.2312/SCA/SCA08/201-210). These works show that
GPU erosion is viable; they do not prove that an in-place serial droplet loop can
be parallelised without changing its semantics.

The dependency is fundamental. Droplet \(i\) changes height cells that droplet
\(i+1\) may immediately sample. If both droplets run concurrently, their brush
writes may collide and the later samples may observe an implementation-dependent
subset of updates. Floating-point atomic addition can prevent lost writes but does
not restore the serial observation order, and different addition orders can still
change low bits.

The project's first GPU backend is therefore a **deterministic correctness
baseline**. One compute invocation processes droplets in stable identifier order
for each fixed tick, with an explicit barrier between ticks. It is genuine Vulkan
compute—the shader reads and modifies the erosion state and the result is read
back—but it deliberately exposes no droplet-level parallelism. Its purpose is to:

1. prove end-to-end compute, synchronization, timestamp, and readback correctness;
2. provide a matched CPU reference with the same update order;
3. establish numerical tolerances and a regression oracle for future parallel
   formulations; and
4. reveal, rather than conceal, the cost of determinism.

An optimized GPU version will require an explicit semantic change, for example
gathering per-droplet contributions and reducing them in a second pass, spatial
tiling, or atomic updates. It must be compared both numerically and operationally
with this baseline. GPU execution alone is not evidence of acceleration.

## 5. Validation and evaluation in prior work

Graphics papers frequently rely on representative images, frame rates, and artist
control. Those are relevant to a visual tool but leave gaps in numerical
validation. The project therefore separates four evidence types:

- **software invariants:** finite and non-negative state, valid lifecycle counts,
  represented solid-mass accounting, and deterministic reset;
- **numerical relationship:** CPU/GPU height-field RMSE and maximum absolute
  difference under matched semantics;
- **performance:** repeated Release measurements with CPU steady-clock intervals
  and Vulkan timestamp queries, separating kernel and end-to-end time; and
- **terrain character:** before/after images and quantitative descriptors where
  appropriate, without treating any descriptor as physical ground truth.

Argudo et al. show that terrain descriptors can support landscape synthesis and
analysis [(2025)](https://doi.org/10.1111/cgf.70080), but descriptors such as slope
or roughness measure selected structure rather than realism as a whole. Likewise,
timings reported by older GPU papers cannot be compared directly with this project
because hardware, resolution, workload, and timing boundaries differ.

The Vulkan memory model and timestamp requirements are taken from the normative
[Vulkan specification](https://registry.khronos.org/vulkan/specs/latest/html/vkspec.html).
Reproducibility is treated as part of the research result: source, inputs, raw CSV,
environment metadata, and commands are retained following the principles behind
[ACM artifact review](https://www.acm.org/publications/policies/artifact-review-and-badging-current).

## 6. Research gap and project contribution

The literature provides sophisticated erosion models and fast GPU implementations,
but it also illustrates a recurring comparability problem: different
representations, update orders, hardware, and timing intervals are often placed
under the single label “hydraulic erosion”. This project makes those boundaries
explicit for a compact droplet simulator.

Its contribution is not a new physical erosion law. It is an evidence-oriented
artifact that combines:

- an inspectable interactive CPU droplet implementation;
- deterministic input, reset, and frame-partition semantics;
- strict height-map validation and mass-accounted lifecycle paths;
- a real Vulkan-compute correctness baseline with a matched CPU transition;
- quantitative CPU/GPU agreement and two timing boundaries; and
- an honest route from a race-free serial baseline to explicitly different
  parallel formulations.

The resulting research questions concern correctness, numerical agreement,
scaling, and design trade-offs. Claims about realistic landscapes, environmental
forecasting, or hardware-independent acceleration remain outside the supported
scope.

