# DualJ Physics Structural Layer
## Lattice / Domain / Field / Hilbert Structure Research Constitution

**Status:** Long-term research constitution / architecture baseline  
**Scope:** DualJ scientific platform, primarily for theoretical physics  
**Relationship to compiler roadmap:** Parallel research track; does **not** interrupt the current compiler/source-semantics path  
**Implementation status:** Research only. No surface syntax, public API, runtime representation, or compiler primitive in this document is automatically frozen unless explicitly marked as an invariant.  
**Primary design goal:** Preserve the physical and mathematical meaning of a theoretical-physics computation while allowing AUTO / policy / backend layers to choose machine realization without rewriting or silently changing the science.

---

# 1. Why this document exists

DualJ is primarily intended for theoretical physicists.

That means its long-term differentiation should not be limited to:

- Julia-like scientific ergonomics;
- Rust-like safety;
- high-performance CPU/GPU execution;
- policy-controlled execution;
- convenient mathematical symbols;
- a large collection of physics libraries.

A stronger direction is possible:

> DualJ should preserve structured information about what a theoretical-physics calculation *is*, long enough for the compiler and scientific platform to reason about legal execution choices without changing the physics.

A lattice is an unusually strong first test of this philosophy because a serious lattice problem simultaneously touches:

- geometry;
- translation structure;
- basis sites;
- real-space coordinates;
- reciprocal-space coordinates;
- Brillouin zones;
- boundary topology;
- local degrees of freedom;
- Hilbert spaces;
- interactions;
- operators;
- graph structure;
- symmetry;
- Fourier transforms;
- discretization;
- tensor-network ordering;
- memory layout;
- GPU mapping;
- distributed partitioning;
- ghost/halo data;
- approximation boundaries.

If these concepts are collapsed into one `Lattice<T>` container or one flattened array, the scientific structure is lost too early.

If they are kept distinct, DualJ can potentially write the scientific semantics once and legally transform only the execution realization.

---

# 2. Product-positioning consequence

DualJ should not be described merely as:

> a general-purpose systems language with scientific syntax.

A more accurate long-term direction is:

> **A semantics-first scientific systems language and computing platform for theoretical physics.**

The desired user experience is:

1. express the scientific object and calculation once;
2. retain explicit scientific identity and structure;
3. allow REFERENCE mode to execute a simple authoritative implementation;
4. allow AUTO to optimize within frozen semantic limits;
5. allow `.policy` to choose execution strategy without owning application physics;
6. lower to CPU, GPU, NUMA, distributed machines, or simulated hardware without rewriting the scientific model.

The key sentence remains:

> **Write scientific semantics once. Take them all the way down to the machine without rewriting the science.**

---

# 3. Core boundary: physics-aware does not mean physics-hardcoded

The DualJ **core language** should remain physics-neutral.

The DualJ **scientific platform** may be physics-aware.

The DualJ **domain packages** may be physics-specific.

Conceptually:

```text
DualJ Core Language
    numbers
    arrays
    functions
    ownership
    control flow
    contracts
    quantity-symbol identifiers
    AUTO / policy
    machine abstraction
            |
            v
Physics Structural Layer
    domain
    lattice geometry
    reciprocal structure
    entity identity
    local state spaces
    relations
    fields
    symmetry evidence
            |
            v
Physics Models / Algorithms
    tight binding
    Hubbard
    Heisenberg
    BdG
    Floquet
    lattice gauge models
    tensor networks
    many-body algorithms
            |
            v
Execution Layer
    layout
    ordering
    tiling
    SIMD
    GPU mapping
    kernel fusion
    partitioning
    halo exchange
    device placement
```

This document rejects designs in which the compiler hardcodes special behavior merely because an object or variable is named:

- `psi`;
- `rho`;
- `Sigma`;
- `hbar`;
- `Hubbard`;
- `Honeycomb`;
- `Chern`;
- `Floquet`.

Names do not supply physical semantics.

Types, structural objects, declared relations, contracts, and explicit scientific assumptions do.

---

# 4. Relationship to mathematical quantity identifiers

DualJ now has a quantity-symbol source direction in which approved mathematical/physical symbols such as:

```duj
\\psi
\\rho
\\Gamma
\\Sigma
\\omega
\\lambda
\\pi
\\hbar
```

are valid source identifiers.

This document establishes a strict firewall:

> **Quantity-symbol spelling never infers physical meaning.**

Therefore:

```duj
\\psi
```

does not automatically mean “wavefunction”.

```duj
\\rho
```

does not automatically mean “density matrix”.

```duj
\\Sigma
```

does not automatically mean “self-energy”.

```duj
\\hbar
```

does not automatically mean a predefined physical constant or unit.

Future scientific meaning must come from type/context, conceptually for example:

```duj
\\psi : Field<L, Complex<Float64>>
```

This syntax is **illustrative only**. `Field<L, T>` is not frozen by this document.

The architectural principle is frozen:

```text
identifier spelling
    != physical meaning

type / domain / structural context
    -> physical meaning
```

---

# 5. Two different meanings of “lattice” must remain distinct

DualJ will encounter the word **lattice** in at least two unrelated technical contexts.

## 5.1 Compiler / abstract interpretation lattice

Compiler analysis may use:

- partial orders;
- join-semilattices;
- lattices;
- abstract states;
- `join`;
- `meet`;
- bottom/top states.

Examples include:

- initialization-state analysis;
- ownership-state joins;
- effect analysis;
- control-flow abstract interpretation.

This is an **order-theoretic compiler concept**.

## 5.2 Condensed-matter / spatial lattice

Physics may use:

- Bravais lattices;
- unit cells;
- basis sites;
- reciprocal lattices;
- finite lattice realizations;
- Brillouin zones;
- site/bond structures.

This is a **spatial / physical / geometric concept**.

## 5.3 Naming rule

Do not create a universal conceptual type such as:

```text
Lattice<T>
```

that attempts to cover both.

Prefer explicit terminology, such as:

```text
Compiler:
    AbstractStateJoin
    AbstractStateOrder
    JoinSemilattice

Physics:
    BravaisLattice
    ReciprocalLattice
    SpatialLattice
```

Exact public type names remain future research.

---

# 6. First major invariant: physical identity is not storage identity

One of the most important long-term DualJ scientific invariants is:

> **Physical/logical entity identity must not be defined by its current storage index.**

Conceptually:

```text
SiteId != StorageIndex
BondId != StorageIndex
CellId != ArrayOffset
KPointId != BufferOffset
```

The same physical lattice may be stored using:

- row-major ordering;
- column-major ordering;
- sublattice-interleaved ordering;
- sublattice-grouped ordering;
- blocked tiles;
- Morton/Z-order;
- checkerboard ordering;
- cache-aware permutations;
- GPU tiles;
- warp-friendly ordering;
- MPI partitions;
- distributed local numbering.

All of these are possible execution realizations.

They must not change the physical identity of a site, bond, cell, orbital, or k-point.

This mirrors existing DualJ principles:

```text
BindingId != ValueInstanceId != StorageObjectId
```

and the many-body principle:

```text
entity identity != storage index
```

---

# 7. Bravais lattice is not the same thing as physical sites

A serious lattice ontology must not assume:

```text
one Bravais lattice point == one physical site
```

A Bravais lattice is generated by primitive translations:

\[
\mathbf R = \sum_i n_i \mathbf a_i .
\]

A physical crystal/lattice may additionally contain a basis:

\[
\mathbf r = \mathbf R + \boldsymbol{\tau}_s
\]

where `s` labels a basis site.

Conceptually, a physical site may therefore carry:

```text
cell coordinate:
    (n1, n2, ...)

basis-site identity:
    s

logical site:
    (cell coordinate, basis-site identity)

Cartesian position:
    r
```

These are different representations.

They must not be collapsed merely because a simple square lattice can hide the distinction.

---

# 8. Honeycomb is a mandatory architecture stress test

Square lattices are insufficient as the only design test because they encourage accidental assumptions such as:

```text
cell == site
site index == coordinate
one unit cell == one physical degree of freedom
```

Honeycomb forces the architecture to represent:

- a Bravais translation structure;
- a two-site basis;
- A/B sublattice identity;
- multiple nearest-neighbor relations;
- real-space embedding;
- reciprocal structure.

Therefore:

> **Any proposed first-generation lattice ontology that cannot represent honeycomb cleanly is not ready.**

Kagome should be an additional stress case because it further tests multi-site bases and connectivity.

---

# 9. A lattice is not merely a graph

A finite lattice may induce one or more graphs:

```text
site graph
bond graph
interaction graph
plaquette adjacency graph
```

But:

> **Spatial lattice geometry is not identical to a graph.**

A graph usually answers:

```text
what is connected to what?
```

A spatial lattice may additionally own or derive:

- primitive vectors;
- basis positions;
- embedding;
- coordinates;
- translation structure;
- reciprocal lattice;
- periodicity;
- metric information;
- boundary identifications;
- symmetry structure.

Therefore the desired relationship is conceptually:

```text
SpatialLattice
    -> may derive topology/connectivity relations

InteractionGraph / RelationGraph
    != SpatialLattice
```

The platform must also support arbitrary graph-like many-body systems that are not spatial lattices.

---

# 10. A site is not the same thing as its local Hilbert space

Do not design a universal object like:

```text
Site {
    position
    spin
    orbital
    hopping
    interaction
    state
}
```

This collapses too many authorities.

A geometric site may support different local state spaces:

- spin-1/2;
- spin-1;
- fermionic occupation;
- spinful fermions;
- multiple orbitals;
- bosonic occupation;
- Nambu spaces;
- constrained local spaces;
- custom finite-dimensional local Hilbert spaces.

The preferred conceptual separation is:

```text
geometric entity
        +
local degree-of-freedom / local Hilbert-space attachment
```

A single geometric site may host multiple orbitals or other internal labels.

Geometry therefore must not hardcode local quantum-state semantics.

---

# 11. Local state space and geometry need an explicit attachment relation

Long-term, DualJ may need to express something conceptually like:

```text
Geometry:
    SiteId

Local state space:
    HilbertSpace / DOF description

Attachment:
    SiteId -> LocalSpace
```

This attachment may be:

- uniform over all sites;
- dependent on basis site;
- dependent on defects;
- heterogeneous;
- generated from a model specification.

The exact API is deferred.

The invariant is:

> **Local Hilbert-space identity must not be inferred from site coordinates or storage positions.**

---

# 12. Relation is distinct from interaction strength or operator

A powerful reusable concept is a **logical relation** between entities.

A relation may describe:

```text
source basis site
cell displacement
target basis site
orientation / direction if relevant
```

For example, a nearest-neighbor relation can exist independently of any Hamiltonian coefficient.

Then model terms can attach physics to the relation:

```text
relation
    + hopping amplitude

relation
    + exchange term

relation
    + pairing term

relation
    + density-density interaction

relation
    + measurement coupling
```

Therefore:

> **Connectivity/relation and interaction/operator must remain separate authorities.**

This directly extends the previously established DualJ many-body concept:

> **Logical Interaction Relation**

---

# 13. Relations must not silently imply Hermiticity

Convenient tight-binding libraries often automatically add Hermitian-conjugate hoppings.

DualJ should be more conservative at the structural layer.

A relation may be:

- directed;
- undirected;
- oriented;
- paired by explicit construction;
- constrained by a higher-level operator/model contract.

The spatial lattice itself must not silently impose:

\[
t_{ji}=t_{ij}^{\dagger}.
\]

Why?

DualJ theoretical-physics workloads may include:

- non-Hermitian Hamiltonians;
- effective operators;
- open-system descriptions;
- directional couplings;
- driven/Floquet systems;
- explicitly asymmetric models.

Hermiticity, when required, should be owned by:

- an operator/model type;
- an explicit constructor;
- a contract;
- a verification layer.

Not by lattice geometry.

---

# 14. Domain topology and field transport are distinct

A periodic spatial domain may identify:

```text
x + L ~ x
```

This is a geometric/topological boundary identification.

A twisted field condition may instead require:

\[
\psi(x+L)=e^{i\theta}\psi(x).
\]

The latter includes field transport/phase structure.

Therefore avoid one giant boundary object that silently mixes:

- spatial identification;
- field phase;
- gauge transport;
- fermionic twist;
- flux insertion.

Conceptually:

```text
Domain topology:
    periodic identification

Field / operator structure:
    twist
    phase
    holonomy
    gauge transport
```

The exact API remains open.

The invariant is that geometry alone must not silently inject field phases.

---

# 15. Real-space and reciprocal-space structures should be first-class and linked

For a Bravais lattice with primitive vectors \(\mathbf a_i\), DualJ should eventually support a well-defined reciprocal structure.

A candidate internal convention is:

\[
\mathbf b_i\cdot\mathbf a_j = 2\pi\delta_{ij}.
\]

The exact convention must be explicitly frozen before implementation.

The architectural relationship should be:

```text
real-space Bravais lattice
        |
        | deterministic scientific derivation
        v
reciprocal lattice
        |
        v
Brillouin zone
        |
        v
k-space discretization / mesh / sampling
```

Important:

```text
BrillouinZone != KMesh
```

The Brillouin zone is a reciprocal-space domain.

A k-mesh is a discretization/sampling of that domain.

---

# 16. Coordinate representations must not be silently conflated

Theoretical-physics codes commonly mix:

- lattice coordinates;
- cell coordinates;
- basis labels;
- Cartesian real-space vectors;
- reciprocal-basis coordinates;
- fractional coordinates;
- Cartesian momentum;
- normalized coordinates;
- `2π/a` conventions.

This produces extremely subtle bugs.

Long-term, DualJ should investigate explicit distinctions such as:

```text
RealCartesianVector
LatticeCoordinate
FractionalCoordinate
ReciprocalCoordinate
MomentumVector
```

These exact type names are **not frozen**.

The deeper invariant is:

> **Coordinate convention must be explicit enough that a plain numerical vector cannot silently switch physical interpretation.**

A vector in reciprocal-basis coordinates and a Cartesian momentum vector must not be assumed identical merely because both contain `Float64` components.

---

# 17. Reciprocal derivation should preserve provenance

A derived reciprocal structure should retain enough provenance to answer:

```text
which real-space lattice generated this?
which reciprocal convention was used?
which basis transformation was applied?
```

Similarly, a k-space mesh should know which reciprocal domain it samples.

This is important for:

- band structures;
- Berry curvature;
- Chern numbers;
- Floquet bands;
- Fourier transforms;
- momentum-space observables;
- comparison across standardized cells.

---

# 18. Primitive cell, conventional cell, and supercell are not mere formatting choices

Crystal-structure workflows may transform between:

- user-provided cells;
- primitive cells;
- standardized primitive cells;
- conventional cells;
- supercells.

These transformations can change:

- lattice vectors;
- origin;
- atom/site ordering;
- basis representation;
- reciprocal coordinates;
- k-point coordinates.

Therefore DualJ must reject silent canonicalization.

A future operation conceptually like:

```text
standardize(cell)
```

should not return only:

```text
new_cell
```

It should retain or return a transformation certificate containing enough information to relate old and new representations.

Conceptually:

```text
StandardizationResult
    standardized structure
    transformation
    origin shift
    entity mapping
    basis mapping
    reciprocal-coordinate mapping
    provenance
```

Exact fields are future research.

---

# 19. Symmetry should be evidence, not a Boolean flag

Avoid:

```text
translation_symmetric = true
```

or:

```text
has_inversion = true
```

as the only authority.

A serious symmetry result may need:

- operations;
- transformations;
- tolerances;
- entity orbits;
- equivalent-site mappings;
- provenance;
- exact vs numerical status.

Conceptually:

```text
SymmetryCertificate
    operations
    tolerance / exactness
    mappings
    provenance
```

This matters because numerical crystal-symmetry detection often depends on tolerances.

AUTO may exploit a valid symmetry certificate.

AUTO may not invent a symmetry simply because it would make execution faster.

---

# 20. Exact symmetry vs approximate symmetry is an application-semantics boundary

If using a symmetry changes the physical model or numerical approximation, it is not merely HOW.

Therefore:

```text
exact / declared symmetry
    may authorize semantics-preserving optimization

approximate symmetry
    may require explicit application-level approximation authorization
```

This extends the broader DualJ principle:

> Policy may select execution strategy, but policy may not widen application semantics.

A policy cannot decide on its own:

> “These sites are approximately equivalent, so I will identify them.”

That would alter the physical problem.

---

# 21. Physical domain vs discretization

Another important separation:

```text
physical/continuous domain
    != discretization
```

For reciprocal space:

```text
Brillouin zone
    != k mesh
```

For continuum numerics:

```text
geometric domain
    != finite-element mesh
```

For time:

```text
time interval / dynamics
    != time-step grid
```

This suggests that DualJ may eventually benefit from a general notion of:

```text
Domain
    -> Discretization
```

but **no universal `Domain` abstraction is frozen here**.

The principle is more important than the type name.

---

# 22. Field may become a major cross-domain abstraction

A long-term research candidate is a field/state abstraction conceptually like:

```text
Field<Domain, ValueSpace>
```

Examples might include:

```text
field over finite lattice sites
field over reciprocal-space mesh
field over continuum mesh
field over time grid
```

This could provide a bridge between:

- condensed matter;
- AMO;
- cold atoms;
- PDE-based theory;
- continuum fields;
- reciprocal-space calculations.

However:

> **Do not freeze `Field<Domain,T>` yet.**

This needs a dedicated research gate because it could become a central scientific abstraction and therefore has a high cost if designed incorrectly.

Open questions include:

- whether the domain is a type parameter, runtime value, or both;
- how entity identity is represented;
- whether fields live on sites, bonds, cells, plaquettes, or arbitrary entity sets;
- how views/subdomains behave;
- how distributed ownership works;
- how value type and local Hilbert space interact;
- how Fourier transforms change domains;
- how units/dimensions are represented, if at all.

---

# 23. Algorithmic ordering belongs to execution/algorithm realization, not physical identity

Tensor-network algorithms make this especially clear.

A two-dimensional lattice may be mapped into a one-dimensional MPS ordering using:

- row-major order;
- snake order;
- optimized graph ordering;
- cylinder-specific ordering;
- entanglement-aware heuristics.

These choices can dramatically change algorithmic performance.

They do **not** change the underlying Hamiltonian or physical lattice.

Therefore:

```text
PhysicalSiteId
    != MPSPosition
```

and:

```text
physical lattice
    -> algorithm-specific ordering map
```

The ordering map belongs to:

- algorithm configuration;
- AUTO strategy;
- policy where semantically legal.

It must not become the physical definition of the lattice.

---

# 24. Memory layout belongs to HOW

The same logical field/site data may be represented as:

```text
AoS
SoA
blocked
tiled
interleaved
sublattice-separated
GPU device buffers
NUMA partitioned
```

These are execution choices.

Conceptually:

```text
physical/logical structure
        |
        v
execution mapping
        |
        +-- storage layout
        +-- ordering
        +-- tiling
        +-- vectorization
        +-- device placement
```

The execution mapping may change without changing the scientific object.

---

# 25. Distributed partitioning belongs to HOW

A distributed run may introduce:

- owner partitions;
- local numbering;
- halo/ghost entities;
- duplicated read-only boundary data;
- communication schedules.

These must not become new physical sites.

Conceptually:

```text
Physical SiteId
        |
        +-- owner rank
        +-- local storage index
        +-- zero or more ghost replicas
```

Ghosting is an execution representation.

This preserves the previous DualJ many-body principle:

> **distributed ghosting = HOW**

---

# 26. Ghost entities must never gain independent physical identity

A particularly important distributed invariant:

```text
ghost copy != new physical entity
```

If SiteId `s` is mirrored into multiple device/rank-local buffers, all replicas still refer to the same logical entity.

This affects:

- observables;
- interaction counting;
- conservation laws;
- reductions;
- checkpointing;
- deterministic replay;
- diagnostics.

---

# 27. Interaction counting must be logical, not storage-driven

For a relation such as a bond:

```text
BondId / RelationId
```

the model must know whether the interaction is logically counted:

- once;
- once per orientation;
- once per ordered pair;
- with explicit Hermitian partner;
- per plaquette;
- per hyperedge.

Storage duplication, halo copies, or GPU tiling must not accidentally double count.

This should connect to the existing many-body reduction/contribution semantics work.

---

# 28. Disorder must not destroy basic geometric identity

A disordered lattice may break:

- translation symmetry;
- point-group symmetry;
- uniform couplings.

But the underlying site/domain identity may remain well defined.

Therefore avoid defining lattice validity by translation symmetry alone.

Potentially distinct concepts:

```text
Bravais template / construction
finite site realization
realized geometry
symmetry certificate
model parameters / disorder
```

A lattice system can remain a valid finite spatial structure even after translational symmetry is broken by disorder.

---

# 29. Defects and vacancies stress physical identity

Vacancies, substitutions, defects, edges, and irregular boundaries raise important questions:

- Is a removed site still addressable historically?
- Is it absent from the current entity set?
- Does a defect carry provenance from an ideal parent lattice?
- How are basis labels preserved?
- How are relations regenerated?

No answer is frozen here.

But future lattice design must not assume every finite realization is a perfect rectangular repetition of a primitive cell.

---

# 30. Supercells require explicit identity mapping

Supercell construction should eventually preserve a mapping such as:

```text
new site
    -> parent cell / parent basis identity
```

and potentially the reverse relation.

This matters for:

- band folding;
- disorder;
- defects;
- magnetic unit cells;
- moiré-like constructions;
- comparison between primitive and enlarged representations.

No silent reindexing should erase provenance.

---

# 31. Real-space to reciprocal-space transforms must distinguish physics from discretization

A Fourier transform may conceptually act between:

```text
field on periodic real-space lattice
    ->
field on reciprocal-space mesh
```

But the transform also depends on:

- normalization convention;
- coordinate convention;
- phase convention;
- finite-size sampling;
- ordering.

DualJ must eventually make these conventions explicit enough for reproducibility.

AUTO may optimize the FFT implementation.

AUTO may not silently change the mathematical transform convention.

---

# 32. Numerical convention is application semantics when it changes interpretation

Examples:

- whether reciprocal vectors include \(2\pi\);
- FFT normalization;
- site origin convention;
- ordering of basis orbitals in a Bloch Hamiltonian;
- phase convention for basis positions;
- whether k is fractional or Cartesian.

These are not mere backend details.

They belong to the scientific semantics or explicit representation convention.

Policy cannot alter them.

---

# 33. Physics capabilities are preferable to physics keywords

The compiler should not need hardcoded knowledge of names like:

```text
HubbardModel
HoneycombLattice
FloquetHamiltonian
ChernModel
```

A more scalable long-term direction is for scientific structures to expose capabilities/facts such as:

```text
finite entity set
stable entity identity
translation structure
periodic domain
local relation
regular neighborhood
reciprocal structure
tensor-product local space
exact symmetry certificate
```

AUTO may exploit those facts.

This prevents compiler logic from becoming a list of physics-model special cases.

Exact capability APIs remain future research.

---

# 34. AUTO may exploit structure but may not invent physics

Examples of potentially legal AUTO transformations:

```text
same physical site set
    -> new storage ordering

same relation set
    -> vectorized traversal

same periodic field
    -> FFT backend choice

same domain
    -> GPU tiling

same exact symmetry certificate
    -> symmetry-reduced execution
```

Examples requiring application authority:

```text
drop weak bonds
truncate interaction range
identify approximately equivalent sites
replace exact geometry by continuum approximation
enforce symmetry not present in the declared model
change finite-size boundary condition
```

The latter change the science.

---

# 35. REFERENCE mode remains crucial

Every high-level scientific structure should eventually have a simple, authoritative execution path whenever feasible.

For a lattice model this may mean:

```text
REFERENCE:
    explicit entity traversal
    explicit relation traversal
    deterministic straightforward indexing
```

AUTO may then optimize:

```text
tiling
SIMD
GPU mapping
distributed partitioning
kernel fusion
```

but must be checked against REFERENCE-level scientific invariants.

This gives DualJ a path toward trustworthy performance.

---

# 36. Lattice should not become a required worldview

DualJ targets theoretical physics broadly, not only condensed matter.

Important non-lattice workloads include:

- continuum quantum mechanics;
- few-body scattering;
- PDEs;
- AMO;
- cold-atom continuum models;
- quantum information;
- field theory;
- continuous-space many-body systems;
- stochastic field models;
- general tensor networks;
- differential geometry.

Therefore:

> **A lattice must be one scientific structural domain, not the root of the entire scientific type hierarchy.**

Do not force continuum problems through fake lattice abstractions.

---

# 37. Proposed long-term three-layer science architecture

A useful research model is:

## Layer A — Core language

Owns:

- functions;
- values;
- ownership;
- control flow;
- contracts;
- numeric semantics;
- quantity names;
- compilation;
- execution modes.

## Layer B — Physics structural layer

Candidate concepts:

- spatial domain;
- Bravais lattice;
- basis;
- finite realization;
- entity identity;
- reciprocal structure;
- local state space;
- relation;
- field/state attachment;
- symmetry certificate.

## Layer C — Domain/model packages

Examples:

- tight-binding;
- Hubbard;
- Heisenberg;
- BdG;
- Haldane;
- QWZ;
- Floquet;
- lattice gauge theories;
- many-body solvers;
- tensor-network algorithms.

Layer C should normally be constructible from Layer B, rather than requiring compiler special cases.

---

# 38. Proposed minimal lattice ontology for research

Do **not** implement this directly.

It is a candidate decomposition for the future research gate.

```text
BravaisTranslationStructure
    primitive vectors
    dimension

Basis
    basis-site identities
    offsets / embedding information

FiniteRealization
    cell extents / region
    domain boundary identification
    entity set

SpatialEntityIdentity
    cell identity
    basis identity
    site identity

RelationFamily
    logical source/target relation
    displacement / orientation metadata

ReciprocalStructure
    reciprocal basis
    convention provenance

BrillouinDomain
    reciprocal fundamental domain

Discretization
    finite real/k-space sampling

LocalStateSpace
    local physical degrees of freedom

Attachment
    entity -> local space

Field / State
    quantity attached to domain/entity set

SymmetryCertificate
    operations
    tolerance/exactness
    mappings
```

Many names above are placeholders.

The separation is more important than the names.

---

# 39. Things that should NOT live in the lattice geometry object

Avoid placing all of these directly inside one lattice object:

```text
Hamiltonian
hopping amplitude
exchange coefficient
wavefunction
density matrix
local Hilbert-space state
CUDA layout
MPI rank
MPS ordering
FFT normalization
solver
time step
temperature
chemical potential
symmetry assumed by model
```

Some may reference or attach to the lattice.

They are not the lattice itself.

---

# 40. Candidate derived relations

Future APIs may derive relations such as:

```text
nearest-neighbor shell
next-nearest-neighbor shell
basis-pair relation
oriented bond family
plaquette family
cell adjacency
```

However, derived neighbor structure must be explicit about:

- distance convention;
- tolerance;
- periodic images;
- orientation;
- duplicate handling.

For numerical geometry, “nearest” may depend on tolerance.

This must not become a hidden renderer/library convention.

---

# 41. Metric and embedding should be distinguished from topology

Two lattices may share connectivity but differ geometrically.

Conversely, geometry may determine a relation only after a rule is applied.

Thus:

```text
topological relation
    != metric/embedding
```

A model may use only connectivity.

Another may need real-space distances for long-range interactions.

The architecture should support both without forcing one to impersonate the other.

---

# 42. Long-range interactions require more than neighbor lists

The lattice layer must not assume all physical models are nearest-neighbor.

Potential workloads include:

- dipolar interactions;
- Coulomb tails;
- power-law spin models;
- Ewald-type sums;
- cavity-mediated interactions;
- long-range hopping.

Therefore a relation system may need to support:

- generated relation families;
- distance-dependent kernels;
- cutoff semantics;
- exact vs approximate truncation.

Approximation/cutoff choices may be application semantics, not policy, unless explicitly authorized.

---

# 43. Multi-orbital models require basis and local DOF separation

In a multi-orbital model, one physical geometric site may host several orbitals.

Alternatively, orbitals may be treated as basis sites within a cell depending on model convention.

DualJ should not force one representation prematurely.

The future research gate must examine the consequences for:

- SiteId;
- OrbitalId;
- local Hilbert spaces;
- Bloch Hamiltonians;
- basis ordering;
- gauge conventions.

---

# 44. Internal basis ordering must be explicit

A Bloch Hamiltonian matrix depends on an ordered basis.

For example:

```text
(A↑, A↓, B↑, B↓)
```

and:

```text
(A↑, B↑, A↓, B↓)
```

represent the same physical degrees of freedom but different matrix coordinate conventions.

Therefore matrix basis ordering is scientific representation metadata.

It cannot be silently changed without an accompanying transformation.

AUTO may rearrange storage internally only if it maintains the declared mathematical basis semantics at interfaces.

---

# 45. Basis changes need provenance

Future operations that change:

- orbital basis;
- spin basis;
- sublattice basis;
- momentum gauge;
- unit-cell convention;

should ideally return or retain transformation provenance.

This is consistent with DualJ’s broader auditability philosophy.

---

# 46. Gauge conventions require caution

Lattice models involving:

- Peierls phases;
- magnetic flux;
- Berry connections;
- Bloch states;
- Wannier functions;

may depend on gauge conventions.

Do not let a lattice geometry object silently choose or change a gauge.

Gauge-dependent representations should be separated from gauge-invariant physical structures where practical.

This area requires its own later research.

---

# 47. Brillouin-zone paths are not the Brillouin zone

High-symmetry k-point paths used for band plotting are a sampling convention.

They are not the reciprocal domain itself.

Conceptually:

```text
ReciprocalLattice
    -> BrillouinZone
        -> HighSymmetryPath
```

The path may depend on:

- standardized cell choice;
- symmetry convention;
- path convention.

Therefore it requires provenance.

---

# 48. Standardization may alter high-symmetry labels

When a structure is standardized, names like:

```text
Γ
K
M
X
L
```

may depend on the chosen reciprocal convention and cell.

DualJ must not treat such labels as universal identities without context.

A future k-point label should therefore be associated with a specific reciprocal structure/path convention.

---

# 49. Topology and discretization must not be confused

A finite periodic lattice has a domain topology.

A particular array representation merely stores one fundamental realization.

Similarly, a torus-like periodic identification is a scientific fact.

An MPI partition is not.

This distinction should remain visible in the scientific representation.

---

# 50. Potential future identity hierarchy

This is only a research sketch:

```text
DomainId
CellId
BasisSiteId
SiteId
BondId
PlaquetteId
KPointId
LocalSpaceId
```

Do not implement these simply because they appear here.

The point is to ask which logical identities need stability across:

- reordering;
- partitioning;
- serialization;
- transformation;
- debugging;
- observables;
- provenance.

A future gate should minimize the identity vocabulary rather than maximize it.

---

# 51. Stable identity vs reconstructible coordinate

Not every object necessarily needs a persistent opaque ID.

Some entities may be canonically reconstructible from structured coordinates.

For example:

```text
(cell coordinate, basis label)
```

may itself serve as a stable logical identity in some lattice families.

The research gate must compare:

- structured identity;
- opaque stable ID;
- hybrid models.

Do not introduce IDs without a clear authority function.

---

# 52. Serialization must preserve scientific structure

Long-term project serialization/checkpointing should preserve:

- scientific identity;
- domain definitions;
- basis;
- relation definitions;
- conventions;
- transformation provenance.

A binary storage layout is not sufficient authority.

If a checkpoint is moved from CPU layout to GPU layout, the scientific object should still mean the same thing.

---

# 53. Checkpoints must not depend on transient storage ordering

A robust lattice checkpoint should not require the same:

- MPI rank count;
- GPU tile size;
- local storage permutation;
- NUMA placement.

Execution metadata may be stored separately for optional fast restart.

The authoritative scientific state should be recoverable independently.

This aligns with DualJ’s broader data-reliability and auditability philosophy.

---

# 54. Debugging should expose logical identity and physical coordinate

A theoretical physicist debugging a site-related error should ideally be able to see:

```text
logical SiteId
cell coordinate
basis label
real-space position
current storage location
current device/rank
```

without confusing these layers.

This would make compiler/runtime diagnostics much more scientifically meaningful.

---

# 55. Visualization should consume scientific facts, not invent them

A future lattice visualizer may display:

- primitive vectors;
- sites;
- basis labels;
- bonds;
- unit cells;
- BZ;
- k points;
- symmetry operations.

But rendering is a view.

The visualizer must not become the authority deciding:

- which sites exist;
- which bonds are physical;
- which symmetry is valid;
- what the reciprocal convention is.

This repeats the same successful firewall used for DualJ mathematical-symbol rendering:

```text
semantics first
presentation last
```

---

# 56. Relationship to simulated hardware

DualJ intends to support real and simulated CPU/GPU targets.

The same physical lattice model should therefore be able to run on:

```text
REFERENCE interpreter/reference backend
real CPU
real GPU
simulated CPU
simulated GPU
distributed environment
```

The target changes execution realization.

It must not change the physical lattice semantics.

Simulated backends may expose detailed execution traces:

- memory access;
- cache behavior;
- warp behavior;
- partitioning.

These traces must still map back to stable scientific entities.

---

# 57. Physics-aware profiling opportunity

A powerful long-term DualJ feature could profile both machine and scientific structure:

```text
machine view:
    cache misses
    bandwidth
    occupancy
    communication

physics view:
    site relation family
    lattice region
    k-space region
    operator term
```

This could let a theoretical physicist ask:

> Which physical interaction family dominates memory traffic?

or:

> Which k-space region dominates runtime?

This is a long-term product opportunity, not a current implementation requirement.

---

# 58. Physics-aware compiler diagnostics opportunity

Because scientific structure remains available, future compiler diagnostics could explain:

```text
AUTO cannot reorder this relation because observable ordering is exposed.

This symmetry reduction is unavailable because no exact symmetry certificate exists.

This field transform crosses a real-space / reciprocal-space convention boundary.

This distributed decomposition requires ghost replicas but preserves SiteId.
```

This is much more useful to physicists than generic pointer/layout diagnostics.

---

# 59. Approximation authority must remain explicit

Many theoretical-physics methods rely on approximations:

- finite-size truncation;
- interaction cutoff;
- Trotterization;
- basis truncation;
- low-rank approximation;
- tensor-network truncation;
- symmetry projection;
- mean-field approximation.

These are not automatically policy-level HOW.

Whenever they change the scientific problem or numerical guarantee, they need explicit application-level authorization/contract.

This principle must apply to lattice workflows too.

---

# 60. Exact model vs numerical representation

DualJ should distinguish conceptually:

```text
scientific model
    vs
numerical representation
```

For example:

```text
infinite periodic lattice model
    vs
finite 128 x 128 periodic approximation

continuous BZ integral
    vs
64 x 64 k mesh
```

Both finite-size and mesh choices may be part of the scientific/numerical specification, not merely machine execution.

AUTO cannot increase/decrease them arbitrarily unless an explicit accuracy contract authorizes adaptation.

---

# 61. Dynamic/adaptive discretization raises a semantic boundary

If AUTO wants to adapt:

- k-grid density;
- finite-size extent;
- real-space mesh;
- cutoff;
- timestep;

that may change numerical accuracy.

Such adaptation belongs under explicit numerical contracts.

It should not be conflated with harmless storage reordering.

---

# 62. Recommended high-level invariant taxonomy

Future DualJ physics-structure research should classify facts into at least three categories.

## A. Scientific invariants

Examples:

- physical entity identity;
- boundary topology;
- declared relation;
- local Hilbert space;
- reciprocal convention;
- Hamiltonian/operator definition.

AUTO may not change these.

## B. Numerical/approximation parameters

Examples:

- mesh resolution;
- finite-size extent;
- cutoff;
- tolerance;
- Trotter step.

These may be adaptable only under explicit contracts.

## C. Execution realization

Examples:

- memory layout;
- ordering;
- tiling;
- device placement;
- partition;
- kernel fusion;
- vectorization.

AUTO/policy may choose these when observationally legal.

This tri-partition is likely more useful than a simple WHAT/HOW split for scientific computing.

---

# 63. Stress-test model suite

Any future Physics Structural Layer design should be adversarially tested on more than square lattices.

Minimum recommended suite:

| Case | Why it matters |
|---|---|
| 1D chain | minimal sanity |
| square lattice | simple Bravais structure |
| triangular lattice | non-orthogonal primitive vectors |
| honeycomb | Bravais point ≠ physical site |
| kagome | multi-site basis + richer connectivity |
| SSH model | cell/bond distinction |
| Hubbard model | local Hilbert + hopping + onsite term |
| Haldane model | complex directed relations / Hermiticity boundary |
| QWZ model | internal orbital DOF vs geometry |
| twisted ring | topology vs field phase |
| disordered lattice | geometry survives broken translation symmetry |
| supercell model | parent/new identity mapping |
| 2D cylinder mapped to MPS | physical geometry vs algorithmic ordering |
| non-Hermitian lattice | prevents implicit Hermiticity |
| periodic continuum potential | periodicity without discrete-site ontology |

A design that only passes square-lattice examples is not sufficient.

---

# 64. Cold-atom relevance

Although lattice language naturally connects to condensed matter, it is also highly relevant to cold atoms:

- optical lattices;
- Hubbard realizations;
- synthetic dimensions;
- Floquet driving;
- lattice gauge ideas;
- site-resolved observables;
- trap inhomogeneity;
- quasimomentum/BZ physics.

Therefore this research direction fits DualJ’s broader theoretical-physics orientation rather than narrowing it unnecessarily.

---

# 65. AMO and continuum coexistence

The platform must also support systems where:

- atoms move continuously;
- the optical potential is periodic;
- there is no explicit discrete lattice-site model;
- a tight-binding approximation may or may not later be introduced.

Therefore:

```text
periodic potential
    != discrete lattice model
```

This is another reason not to make lattice the root of all physics abstractions.

---

# 66. Quantum-information relevance

Graph and local-Hilbert structures can support:

- spin systems;
- stabilizer-like models;
- tensor networks;
- quantum circuits mapped to graph structures;
- lattice code models.

But arbitrary quantum-information systems may not have a spatial Bravais lattice.

Again:

```text
Graph
!= SpatialLattice
```

must remain a first-class distinction.

---

# 67. Tensor-network relevance

A tensor-network model may use:

- a physical lattice;
- an interaction graph;
- a tensor graph;
- an algorithmic contraction tree;
- an MPS/MPO ordering.

These are related but not identical.

A future DualJ design should never identify:

```text
physical lattice edge
==
tensor-network edge
==
execution ordering
```

unless explicitly proven by the construction.

---

# 68. Potential relation to automatic differentiation

If scientific structures survive lowering far enough, future AD may exploit them.

Examples:

- differentiate Hamiltonian parameters;
- differentiate lattice deformation;
- differentiate external fields;
- optimize variational parameters.

But geometry derivatives raise difficult identity/provenance questions.

No AD semantics are frozen here.

This is simply a future compatibility consideration.

---

# 69. Potential relation to units/dimensions

A future theoretical-physics platform may eventually support units or dimensional quantities.

This document deliberately does **not** combine that problem with lattice research.

For example:

```text
\\hbar
```

being a legal quantity identifier does not imply:

- a built-in value;
- SI units;
- natural units;
- dimension analysis.

Units require an independent constitution.

---

# 70. Potential relation to symbolic algebra

DualJ may eventually support some symbolic or semi-symbolic scientific workflows.

This document does not require:

- arbitrary TeX;
- symbolic operators;
- symbolic tensor calculus;
- symbolic sums/integrals.

The Physics Structural Layer should remain useful for fully numerical workflows.

Symbolic systems may later consume the same scientific structures.

---

# 71. Public API should be smaller than the internal conceptual model

This document intentionally lists many conceptual distinctions.

That does not mean all should become public classes.

The eventual API should expose the smallest set of abstractions needed to preserve:

- identity;
- legality;
- scientific meaning;
- provenance;
- execution freedom.

Avoid class inflation.

---

# 72. Avoid terminology inflation

DualJ has a standing rule:

> Use mature mathematical-physics terminology where possible. Introduce a new symbol/object/term only when it has an irreplaceable function.

Therefore future lattice research should prefer established terms:

- Bravais lattice;
- basis;
- reciprocal lattice;
- Brillouin zone;
- site;
- bond;
- local Hilbert space;
- boundary condition;
- symmetry operation.

Do not invent branded DualJ terms for standard physics.

---

# 73. Dirty-work requirement

Any final high-level structural design must reduce to explicit calculable formulas.

Examples:

Real-space site:

\[
\mathbf r_{n,s} = \sum_i n_i\mathbf a_i + \boldsymbol\tau_s.
\]

Reciprocal vectors:

\[
\mathbf b_i\cdot\mathbf a_j=2\pi\delta_{ij}.
\]

Tight-binding relation:

\[
H = \sum_{R,\alpha,\beta}
t_{\alpha\beta}(R)\,
c^\dagger_{0,\alpha}c_{R,\beta}.
\]

A framework that cannot eventually produce such concrete formulas is not sufficient.

DualJ must remain useful for actual numerical physics, not just architecture diagrams.

---

# 74. Candidate first implementation scope — intentionally NOT authorized yet

When this research track eventually reaches implementation, a safe first implementation might be only:

```text
Bravais primitive vectors
finite cell extent
basis sites
stable site identity
real-space position derivation
periodic/open boundary identification
explicit relation families
reciprocal basis derivation
simple Brillouin-domain metadata
```

It should probably NOT initially include:

- Hubbard-specific constructors;
- automatic symmetry detection;
- full crystallography;
- DMRG;
- distributed execution;
- full Field abstraction;
- gauge systems;
- units;
- arbitrary graph unification.

This is only a future staging suggestion.

---

# 75. Candidate first physics qualification

A future first physical qualification should probably use:

1. 1D chain;
2. square lattice;
3. triangular lattice;
4. honeycomb lattice;
5. one simple tight-binding model.

The honeycomb case must verify:

```text
cell identity
basis identity
site identity
neighbor relations
real coordinates
reciprocal lattice
BZ
```

without reducing A/B sites to flat array positions as semantic authority.

---

# 76. Candidate second physics qualification

After the first layer is stable:

- SSH;
- Haldane;
- QWZ;
- Hubbard;
- disordered lattice;
- twisted boundary;
- supercell.

These tests should specifically attack:

- directed/complex relations;
- internal DOF;
- Hermiticity boundaries;
- broken translation symmetry;
- topology vs phase;
- provenance mappings.

---

# 77. Candidate execution qualification

Only after scientific identity is trustworthy should AUTO/policy qualification test:

```text
same physics
    across
row-major
blocked CPU
SIMD
CUDA
distributed partition
MPS ordering
```

The key comparison should use scientific invariants and numerical tolerances.

Do not require bitwise identity across all backends unless a specific numeric mode promises it.

---

# 78. REFERENCE vs AUTO vs POLICY for lattice systems

Conceptual contract:

## REFERENCE

- direct;
- simple;
- auditable;
- scientifically authoritative.

## AUTO

May choose:

- ordering;
- storage layout;
- tiling;
- parallel traversal;
- GPU kernels;
- partitioning;
- communication schedule.

Must preserve declared scientific/numerical semantics.

## POLICY

May constrain or select legal execution plans.

May not:

- add/remove sites;
- change boundary topology;
- change relation families;
- change basis convention;
- alter reciprocal convention;
- impose unapproved approximation.

---

# 79. A possible future “explain plan” feature

For a lattice calculation, DualJ could eventually explain:

```text
Physics:
    256 x 256 honeycomb finite realization
    periodic x/y
    two basis sites per cell
    nearest-neighbor relation

Execution:
    site storage reordered into 32 x 8 GPU tiles
    A/B data stored SoA
    relation traversal fused
    domain partitioned over 4 GPUs
    ghost sites inserted at partition boundaries
```

The explanation should make explicit:

> no physical identity or relation changed.

This would be an unusually strong scientific-computing UX.

---

# 80. Compiler/physics boundary

The compiler core should not need to understand condensed-matter jargon.

Instead, a scientific structure may expose verified properties/capabilities.

Then generic compiler infrastructure can optimize based on:

- finite entity set;
- regular local relation;
- affine coordinate derivation;
- periodicity;
- exact symmetry;
- independent regions;
- legal reductions.

This keeps compiler architecture extensible.

---

# 81. Package/library boundary

Not every scientific object deserves compiler-level representation.

A good default rule:

> If an optimization can be expressed entirely through normal library code without losing scientific identity or legality information, keep it in the library.

Promote an abstraction into platform/compiler-visible structure only if doing so unlocks a meaningful capability that cannot be recovered safely after ordinary lowering.

This gate should be strict.

---

# 82. Platform-level candidate criteria

A scientific concept may deserve platform-level representation if several of these hold:

- it recurs across many theoretical-physics domains;
- its identity must survive storage reordering;
- it controls legal transformations;
- it has useful provenance;
- it affects CPU/GPU/distributed lowering;
- losing it early causes correctness risk;
- it has clear calculable semantics;
- it can be represented without model-specific hardcoding.

Lattice/domain/entity/relation concepts score strongly on this test.

---

# 83. Anti-goal: “physics-flavored syntax with ordinary arrays underneath”

DualJ should not merely render:

```text
ψ
Γ
Σ
```

while lowering immediately to anonymous arrays and indices.

That would improve appearance but lose the deeper opportunity.

The platform should preserve structural facts where they genuinely matter.

---

# 84. Anti-goal: giant omniscient physics compiler

The opposite extreme is also rejected.

Do not build a compiler that tries to “understand all physics”.

DualJ should not infer:

- what Hamiltonian a physicist intended;
- which approximation is acceptable;
- what symmetry “should” hold;
- which basis is physically best;
- which convention is correct.

The scientist remains the authority over the science.

DualJ’s job is to preserve, verify, and exploit what was explicitly declared.

---

# 85. Anti-goal: condensed-matter DSL lock-in

Do not make:

```text
lattice
site
bond
Hamiltonian
```

mandatory primitives of every DualJ program.

Continuum users must not pay conceptual or syntax cost for lattice capabilities.

This is consistent with the broader principle:

> Level 4 depth must not increase Level 1 everyday burden.

---

# 86. Anti-goal: storage index as physics identity

Never expose a design where:

```text
site 137
```

means “the physical site” merely because the current array uses index 137.

If a flat index exists, it must be recognized as a representation coordinate or mapping result.

---

# 87. Anti-goal: renderer-owned mathematical meaning

A future lattice/BZ visualizer must never decide the scientific object.

This repeats the mathematical-symbol constitution:

```text
source / semantics
    -> presentation

never:

presentation
    -> semantic authority
```

---

# 88. Anti-goal: policy-owned approximation

`.policy` must not silently choose:

```text
cutoff = shorter
kmesh = coarser
system size = smaller
approximate symmetry = enabled
```

unless the `.duj` program explicitly authorizes an accuracy/adaptation envelope.

---

# 89. Anti-goal: automatic cell standardization with hidden remapping

Any standardization/canonicalization must surface the mapping/provenance necessary to interpret prior data and observables.

No hidden basis or coordinate rewrite.

---

# 90. Anti-goal: implicit Hermiticity

Relations do not automatically create conjugate partners.

Hermiticity belongs to operator/model authority.

---

# 91. Anti-goal: one “boundary condition” enum for everything

Do not conflate:

- geometric domain identification;
- field twist;
- gauge phase;
- absorbing boundary;
- solver-specific boundary treatment.

These may need separate layers.

---

# 92. Anti-goal: one “symmetry = true” bit

Symmetry should eventually be backed by actual operations/mappings/provenance when used as an optimization authority.

---

# 93. Anti-goal: one universal graph abstraction replacing geometry

Graphs are important.

They do not contain all spatial/reciprocal information.

Keep graph and lattice/domain concepts composable rather than identical.

---

# 94. Research questions for a future formal Gate

Before implementation, answer at least:

1. What is the smallest useful `BravaisLattice` semantic core?
2. Is finite extent part of lattice identity or a separate realization?
3. What is the canonical logical identity of a site?
4. Does `(cell coordinate, basis label)` suffice, or do stable IDs add value?
5. How are vacancies/defects represented?
6. How are open/periodic boundaries represented?
7. How are relation families defined without model-specific coefficients?
8. How are periodic image relations deduplicated?
9. How are reciprocal vectors represented and typed?
10. What coordinate convention is frozen?
11. Is BZ an object, a derived domain descriptor, or a library value?
12. How are k meshes separated from BZ?
13. How are basis orderings represented?
14. How are local Hilbert spaces attached?
15. How are multi-orbital sites represented?
16. How are fields attached to sites/bonds/cells?
17. What symmetry evidence can AUTO legally consume?
18. How is transformation provenance represented?
19. What information belongs in compiler-visible capabilities?
20. What remains ordinary library data?
21. What is serializable scientific authority?
22. What is execution-only metadata?
23. How do distributed ghost replicas preserve entity identity?
24. How does REFERENCE mode execute relation traversal?
25. What exact scientific invariants compare REFERENCE and AUTO?

---

# 95. Required prior-art audit for the future Gate

The future research gate should directly inspect authoritative documentation and/or implementations from at least:

- Kwant;
- TeNPy;
- NetKet;
- ALPS;
- TRIQS;
- ITensor;
- pybinding;
- PETSc / DMPlex;
- Kokkos;
- FEniCS / DOLFINx;
- spglib;
- SeeK-path.

The audit should not ask:

> Which API should DualJ copy?

It should ask:

- Which distinctions repeatedly appear?
- Which abstractions break down under honeycomb/multi-orbital/disorder?
- Which libraries conflate physical identity with indexing?
- Which transformations preserve provenance?
- Which execution/layout choices are kept separate?
- Which assumptions are library-specific rather than universal?

Do not claim originality simply because DualJ combines these ideas.

---

# 96. Research provenance from current discussion

The current architectural direction was informed by recurring patterns observed in established scientific-computing systems:

- lattice libraries that separate Bravais structure, basis, finite shape, and site indices;
- tensor-network libraries that distinguish physical lattice from MPS ordering;
- lattice-model libraries that describe hopping through cell displacement + basis pairs;
- reciprocal-space libraries that distinguish lattice, Brillouin zone, and k-mesh;
- mesh frameworks that separate topology/geometry from data layout and solver execution;
- portability frameworks that separate logical multidimensional indices from physical memory layout;
- crystallography tools that make standardization transformations and symmetry mappings explicit.

These observations support the DualJ WHAT/HOW separation, but they do not by themselves establish a new theorem or originality claim.

---

# 97. Suggested future Gate name

Do not start this gate automatically.

Recommended:

> **DualJ Physics Structural Layer — Gate P1: Lattice / Domain / Entity Identity Constitution**

Possible sub-phases:

```text
P1A
    Bravais / basis / finite realization / entity identity

P1B
    relation families / boundary topology

P1C
    reciprocal lattice / BZ / coordinate conventions

P1D
    local Hilbert-space attachment / fields

P1E
    symmetry certificates / provenance

P1F
    execution mapping firewall qualification
```

This is intentionally separate from numerical compiler Step 235+ numbering unless later project organization chooses to unify them.

---

# 98. Relationship to current compiler roadmap

The current source/compiler work should continue.

Do not interrupt the path toward executable `.duj` merely to implement the physics layer.

The physics layer needs:

- stable language semantics;
- stable type/value identities;
- stable source model;
- usable compiler pipeline;
- eventual execution/runtime hooks.

Therefore the correct near-term strategy is:

```text
main compiler roadmap:
    continue

physics structural research:
    preserve as parallel constitution

implementation:
    later, after an explicit gate
```

---

# 99. Step 235 naming recommendation

To avoid ambiguity with condensed-matter lattice terminology, prefer:

> **Step 235 — Control-Flow Abstract State / Join Algebra Constitution**

rather than naming the compiler subsystem simply “Lattice”.

The research may still use mathematically correct terms such as:

- lattice;
- join-semilattice;
- partial order;

inside the document.

The subsystem name should make its compiler role explicit.

---

# 100. Final architectural principles

The following should be treated as the strongest conclusions of this document.

## Principle 1 — Core language stays physics-neutral

Physics awareness belongs in structured scientific layers, not name-based compiler magic.

## Principle 2 — Physical identity precedes storage identity

```text
entity identity != storage index
```

## Principle 3 — Geometry, graph, Hilbert space, operator, and execution layout are separate authorities

Do not collapse them into one object.

## Principle 4 — Bravais point is not necessarily physical site

Honeycomb and other multi-site-basis lattices must work naturally.

## Principle 5 — Relation is not interaction

Connectivity can exist independently of coefficient/operator semantics.

## Principle 6 — Lattice does not imply Hermiticity

Hermiticity is owned by model/operator authority.

## Principle 7 — Real space and reciprocal space are linked but distinct

BZ is not k-mesh.

Coordinate conventions must be explicit.

## Principle 8 — Standardization and basis transformations require provenance

No silent canonicalization.

## Principle 9 — Symmetry used for optimization needs evidence

AUTO may exploit certified structure; it may not invent physical assumptions.

## Principle 10 — Domain topology is distinct from field transport/twist

Periodic geometry does not automatically encode a phase boundary condition.

## Principle 11 — Algorithmic ordering is HOW

MPS order, GPU order, storage order, and MPI partition do not redefine physical sites.

## Principle 12 — Ghost replicas are not new entities

Distributed representation preserves logical identity.

## Principle 13 — Numerical approximation is not automatically policy

Mesh density, cutoff, finite size, truncation, and similar choices need explicit numerical authority when they affect results.

## Principle 14 — Presentation never owns semantics

Visual lattice/BZ tools consume scientific facts.

## Principle 15 — Theoretical physics is broader than lattice physics

Lattice is a major first scientific structure, not the universal root abstraction.

---

# 101. One-line memory anchor

> **DualJ should preserve the theoretical-physics structure of a calculation — lattice/domain identity, basis, entities, relations, reciprocal structure, local state spaces, and scientific conventions — while keeping storage order, tiling, GPU mapping, MPS ordering, partitioning, and ghosting in the execution layer; the machine may reorganize the computation, but it may not rewrite the physics.**

---

# 102. Short product statement

A concise future-facing statement for this direction:

> **DualJ lets theoretical physicists describe the physical structure once, then lets the system carry that structure safely from equations and domains down to CPU, GPU, distributed, and simulated hardware execution.**

---

# 103. Status after this document

This document **does not authorize implementation**.

Current result:

```text
DualJ Physics Structural Layer
    research direction: OPEN
    lattice/domain architecture baseline: RECORDED
    public API: NOT FROZEN
    source syntax: NOT FROZEN
    compiler primitive set: NOT FROZEN
    runtime representation: NOT FROZEN
    implementation gate: CLOSED
```

Next action on the main language/compiler track remains separate.

When the physics structural layer is eventually activated, start with a research-only gate and perform a fresh primary-source/prior-art audit before implementation.
