# DualJ Conservative Dual-Lane Representation Semantics
## Classical Computational Lane + Representation-Aware Computational Lane
### Research Constitution, Formal Architecture, Safety Boundaries, and Long-Term Roadmap

**Status:** Long-term research constitution / architecture baseline  
**Date:** 2026-08-12  
**Project:** DualJ  
**Primary audience:** DualJ language/runtime/compiler researchers and theoretical-physics users  
**Implementation status:** **Research only. Production implementation is not authorized by this document.**  
**Main compiler status:** The classical DualJ compiler/source-semantics roadmap continues independently.  
**Representation track status:** Open for formal research, prior-art audit, theorem design, and isolated prototypes.

---

# 1. Executive statement

DualJ shall maintain two long-term computational lanes:

1. a **Classical Computational Lane**;
2. an optional **Representation-Aware Computational Lane**.

These two lanes share **one source language, one scientific semantics, one ownership/value model, one logical computation, and one numerical authority**. They are not two different languages and must never drift into two meanings of the same `.duj` program.

The classical lane is permanent. It is not a deprecated fallback and is not retained merely for compatibility.

The representation-aware lane is a conservative extension. It may enlarge the set of legal ways a logical scientific value can exist and be computed, including sparse, factorized, low-rank, tensor-train, quantized tensor-train, hierarchical, compressed, procedural, and future representations, while remaining subordinate to source-level scientific and numerical semantics.

The central research question is therefore not:

> How can DualJ support tensor networks?

It is:

> **How can a scientific programming language allow the representation of a logical value to change—possibly dynamically and possibly approximately—while preserving source-level scientific meaning, numerical contracts, alias/view semantics, recoverability information, and a permanently available classical computational lane?**

---

# 2. Strongest architectural invariant

> **DualJ has one scientific semantics and multiple admissible realizations.**

```text
                     .duj source
                         |
                         v
             Scientific / Numeric Semantics
                         |
                         v
                   Logical Program
                         |
            +------------+-------------+
            |                          |
            v                          v
     Classical Lane          Representation-Aware Lane
            |                          |
            +------------+-------------+
                         |
                         v
                  Physical Layout
                         |
                         v
                    Storage
                         |
                         v
                     Machine
```

The two lanes are realization strategies. They are not separate source semantics.

---

# 3. Why the classical lane is permanent

The classical lane has long-term roles that remain important even if representation-aware execution becomes extremely advanced.

It provides:

- predictable conventional execution;
- the easiest path to audit;
- compatibility with established BLAS/LAPACK/FFTW/C/Fortran/MPI ecosystems;
- a differential-testing baseline;
- a recovery anchor when exact checkpoints are retained;
- strong performance for small, irregular, mutation-heavy, or genuinely high-rank workloads;
- a simple user experience for physicists who do not want adaptive representation behavior;
- an independently complete route if the representation research line fails.

Therefore:

> **Representation-Aware execution extends the classical lane; it never obsoletes it.**

---

# 4. Representation-Aware does not mean “Tensor Network Mode”

Do not define the architecture as:

```text
TensorNetworkMode
QTTMode
LowRankMode
CompressedMode
```

Those names would freeze a foundational layer around current techniques.

The deeper abstraction is:

> **A logical DualJ value may admit multiple mathematical representations.**

Candidate representation families include:

- dense;
- sparse;
- block sparse;
- low-rank matrix factorization;
- Tucker;
- tensor train;
- quantized tensor train;
- hierarchical Tucker;
- tree tensor networks;
- compressed numerical blocks;
- procedural/lazy representations;
- symmetry-blocked representations;
- hybrids;
- future structures not yet invented.

Tensor networks are major pressure tests, not the definition of the architecture.

---

# 5. One source program, multiple legal realizations

The desired model is:

```duj
Y = A * X
```

not separate handwritten versions such as:

```text
classical_version.duj
qtt_version.duj
```

The classical lane may use ordinary dense/sparse computation. The representation-aware lane may use an exact factorized kernel, direct TT contraction, QTT operation, or hybrid plan—provided the selected realization satisfies the same source-level obligations.

---

# 6. Classical does not mean dense-only

The classical lane should be defined behaviorally, not by a fixed format list.

Conventional scientific computation already includes:

- dense arrays;
- CSR/CSC sparse matrices;
- block sparse structures;
- strided and tiled arrays;
- distributed conventional matrices;
- ordinary graph and sparse representations explicitly requested by the program.

A robust definition is:

> **The classical lane does not permit the compiler/runtime to silently substitute the programmer-visible mathematical representation with a structurally different representation whose correctness requires a new representation-level refinement or approximation certificate.**

Thus:

```text
Declared dense object -> tiled dense layout
```

can remain classical.

But:

```text
Logical dense tensor -> compiler-generated QTT
```

belongs to the representation-aware lane.

---

# 7. Classical is not mathematical truth

Never define:

```text
Classical = exact mathematics
Representation = approximation
```

A Float64 classical implementation is still finite-precision numerical execution.

The authority is:

```text
source scientific semantics
+
DualJ numerical semantics
```

Both computational lanes refine that authority.

---

# 8. Representation exactness is relative to the active numerical contract

A mathematically exact representation transformation can change floating-point operation order. Therefore “exact representation” must not mean bitwise equality to one particular classical run unless the active DualJ numerical mode explicitly requires that.

Long-term principle:

> **Exact representation means that the representation layer introduces no additional approximation beyond the currently active DualJ numerical semantics.**

---

# 9. Three orthogonal control axes

DualJ should conceptually keep three different decisions separate.

## 9.1 Execution authority

```text
REFERENCE
AUTO
POLICY
```

Question:

> Who chooses execution strategy?

## 9.2 Representation regime

Conceptually:

```text
CLASSICAL
REPRESENTATION-AWARE
```

Question:

> What representation substitutions are permitted?

## 9.3 Scientific/numerical contract

Question:

> What deviations from the ideal/logical computation are scientifically legal?

Approximation authority belongs here, not in `.policy` and not in the representation-mode switch.

---

# 10. Mode is a permission ceiling

Representation mode does not define what a value means.

It defines what the planner is allowed to consider.

Therefore:

```text
representation-aware = enabled
```

must **not** automatically authorize:

- lossy compression;
- TT rank truncation;
- mixed precision;
- approximate solvers;
- approximate symmetry;
- model changes.

---

# 11. Suggested internal regimes

Names are not frozen, but a useful internal model is:

```text
CLASSICAL_ONLY
ADAPTIVE_EXACT
ADAPTIVE_CERTIFIED
```

The product-facing interface may be simpler.

---

# 12. CLASSICAL_ONLY

The planner uses the conventional computational universe and physical-layout optimizations without introducing a new mathematical representation layer that requires additional representation-level reasoning.

---

# 13. ADAPTIVE_EXACT

The planner may additionally use exact alternate representations such as:

- exact sparse realization;
- exact factorization;
- exact TT;
- exact procedural representation;
- lossless compressed representation;
- exact dynamic transitions.

Exactness is an obligation, not a property inferred from the format name.

---

# 14. ADAPTIVE_CERTIFIED

Approximate representation substitutions become available only when the source scientific/numerical contract permits them and the implementation can establish the required certificate.

Possible examples:

- truncated factorization;
- TT/QTT rounding;
- lossy scientific compression;
- representation-level mixed precision;
- approximate factorization.

Again:

> **The regime does not itself create approximation authority.**

---

# 15. Classical plan inclusion

For program \(P\), define:

\[
\mathcal C(P)
\]

as legal classical plans.

Let:

\[
\mathcal R_{\mathrm{exact}}(P)
\]

be legal exact representation-aware plans.

For scientific contract \(K\), let:

\[
\mathcal R_K(P)
\]

be certified plans legal under \(K\).

Desired invariant:

\[
\boxed{
\mathcal C(P)
\subseteq
\mathcal R_{\mathrm{exact}}(P)
\subseteq
\mathcal R_K(P)
}
\]

when \(K\) authorizes additional approximation.

This formalizes:

> **Representation-aware execution enlarges the legal plan space; it does not delete classical plans.**

---

# 16. Semantic inclusion is not a performance guarantee

The inclusion above does not imply:

\[
T_{\mathrm{representation}}
\le
T_{\mathrm{classical}}.
\]

The profitability model can be wrong.

It may underestimate:

- rank growth;
- conversion cost;
- mutation frequency;
- memory pressure;
- communication cost.

A profitability mistake may make the run slower. It must never make it semantically invalid.

---

# 17. Legal, feasible, profitable

Representation planning should be split into three questions.

## 17.1 Legality

Is a candidate allowed by:

- source semantics;
- numerical semantics;
- scientific contracts;
- alias/view state;
- active borrows;
- representation capabilities;
- certificates?

## 17.2 Feasibility

Can the current target execute it?

Examples:

- memory capacity;
- supported precision;
- supported device primitives;
- available address space;
- runtime capabilities.

## 17.3 Profitability

Among legal and feasible candidates, which is expected to be best?

Examples:

- runtime;
- memory;
- communication;
- energy;
- conversion cost.

---

# 18. Hard firewall: legality vs profitability

```text
LEGALITY
    conservative
    semantic
    certificate-driven

PROFITABILITY
    heuristic
    empirical
    learned
    fallible
```

A learned model may suggest QTT.

It may not authorize an approximation.

---

# 19. AI/ML may propose, never authorize

Future AI/ML systems may recommend:

- TT vs dense;
- tensorization;
- axis order;
- rank targets;
- transition points;
- target placement.

They may participate in candidate generation and cost prediction.

They may not decide scientific legality.

---

# 20. Foundational identity separation

The long-term model should preserve:

\[
\boxed{
\text{Logical Value}
\neq
\text{Mathematical Representation}
\neq
\text{Physical Layout}
\neq
\text{Storage Object}
\neq
\text{Address}
}
\]

This extends existing DualJ principles such as:

```text
ValueInstance != StorageObject != address
```

---

# 21. Logical Value

Owned by source/numerical semantics.

It answers:

> What value does the program logically define?

Its identity cannot be replaced by a TT core set, sparse index structure, or current buffer address.

---

# 22. Mathematical Representation

Examples:

```text
Dense
Sparse
Factorized
TT
QTT
HT
Procedural
```

It answers:

> In what mathematical/structural form is the logical value currently realized?

---

# 23. Physical Layout

Examples:

```text
row-major
tiled
interleaved
GPU-resident
NUMA-partitioned
distributed
per-core contiguous
```

A TT can have multiple physical layouts. A dense tensor can have multiple physical layouts.

Representation and layout are not the same axis.

---

# 24. StorageObject

Concrete machine-managed storage.

A dense representation may own one StorageObject.

A TT representation may own many:

```text
core_1
core_2
...
core_n
```

---

# 25. Address

A physical address exists only when a particular storage realization exposes stable addressability.

Not every logical element requires an independent physical address.

---

# 26. Candidate internal identity: RepresentationInstance

Do not implement this yet, but research should test whether the runtime needs:

```text
ValueInstance
        |
        v
RepresentationInstance
        |
        v
one or more StorageObjects
```

A transition could replace one RepresentationInstance with another while preserving the logical ValueInstance.

This must be reconciled with existing Move/Copy/Mutation semantics before adoption.

---

# 27. Representation relation

Let:

- \(v\) be a logical value;
- \(\rho\) a representation scheme;
- \(s\) concrete representation state;
- \(\Gamma\) a correctness certificate.

Define conceptually:

\[
\mathcal R_\rho(s,v;\Gamma).
\]

Meaning:

> `s` is a legal realization of logical value `v` in representation `ρ`, justified by certificate `Γ`.

---

# 28. Exact dense example

\[
\mathcal R_{\mathrm{dense}}(s,v)
\iff
\operatorname{decode}(s)=v.
\]

---

# 29. Exact sparse example

\[
\mathcal R_{\mathrm{sparse}}(s,v)
\iff
\operatorname{expand}(s)=v.
\]

---

# 30. Exact factor example

For:

\[
A=UV^\top,
\]

\[
\mathcal R_{\mathrm{factor}}((U,V),A)
\iff
UV^\top=A.
\]

---

# 31. Approximate factor example

\[
\mathcal R_{\mathrm{factor}}((U,V),A;\epsilon)
\iff
\|UV^\top-A\|\le\epsilon.
\]

---

# 32. Tensor-train example

Exact:

\[
\operatorname{contract}(G_1,\ldots,G_d)=X.
\]

Approximate:

\[
\left\|
\operatorname{contract}(G_1,\ldots,G_d)-X
\right\|
\le\epsilon.
\]

Rank is complexity information. Rank is not, by itself, correctness evidence.

---

# 33. Certificate is authority-bearing

A certificate may establish:

- exact relation;
- norm bound;
- residual bound;
- observable error;
- structural invariant preservation;
- conditional validity.

A raw field like:

```text
error = 1e-8
```

without a declared metric, scope, provenance, and proof rule is not sufficient.

---

# 34. Do not collapse all errors into one scalar

Scientific numerical errors can include:

```text
StateL2Error
EnergyError
NormDrift
SolverResidual
CompressionError
RoundoffBound
TimeDiscretizationError
ObservableError
```

They are not automatically additive or commensurate.

---

# 35. Typed Scientific Certificate Ledger

A future compiler/runtime may maintain heterogeneous certificate evidence.

Conceptually:

```text
CertificateLedger
    representation error
    roundoff evidence
    solver residual
    discretization evidence
    QoI guarantees
    provenance
```

The ledger should preserve type distinctions instead of pretending all evidence is one budget number.

---

# 36. Scientific Error Contract

Future source contracts may need to express requirements such as:

\[
\|X-\tilde X\|_2\le10^{-8},
\]

\[
|E(X)-E(\tilde X)|\le10^{-7},
\]

\[
|\langle O\rangle_X-\langle O\rangle_{\tilde X}|
\le10^{-6}.
\]

Exact syntax is deferred.

---

# 37. Quantity of Interest matters

A small pointwise or norm error does not automatically guarantee small error in:

- derivatives;
- extrema;
- topological features;
- observables;
- distribution tails.

Scientific representation validity may therefore depend on downstream quantities of interest.

---

# 38. Observation-relative correctness

Let:

\[
\mathcal O=\{O_1,\ldots,O_m\}.
\]

A contract may require:

\[
d_i(O_i(v),O_i(\tilde v))\le\epsilon_i.
\]

This gives an observational notion of equivalence, but it must not be used to discard information unless future observable demand is proven sufficiently constrained.

---

# 39. Demand-relative representation

If whole-program analysis proves that a value is only ever used through:

```text
norm(X)
energy(X)
```

and never arbitrary indexing, a more compact representation may be legal.

But demand-relative representation must come from proof/static facts, not prediction.

Unknown FFI/reflection/dynamic use forces conservative assumptions.

---

# 40. Representation capabilities

Not every representation must pretend to be a fully mutable array.

Candidate capabilities:

```text
PointRead
PointWrite
SliceRead
SliceWrite
Reduce
InnerProduct
Contract
Transform
Materialize
Append
RandomMutation
```

A TT may support contraction very efficiently and point mutation poorly.

A procedural representation may support point reads but no mutation.

---

# 41. Unsupported operation triggers transition

If source semantics allows:

```duj
X[i] = value
```

but the current representation cannot legally support it, the runtime may transition:

```text
QTT -> Dense -> mutate
```

The source operation must not become illegal merely because Representation-Aware mode is enabled.

---

# 42. Logical existence vs materialization

A logical value can exist without a dense element-by-element buffer.

Therefore:

```text
logical existence
!=
materialization
```

Materialization is an execution event.

---

# 43. Compute without materialization

Desired optimization class:

```text
TT input
  -> TT operation
  -> TT output
```

rather than:

```text
TT
  -> full materialization
  -> dense compute
  -> recompress
```

This applies beyond tensor networks to sparse, procedural, compressed-block, and hybrid representations.

---

# 44. First foundational pressure tests should NOT use TT/QTT

Start with:

```text
Dense Exact
Sparse Exact
Factor Exact
Factor Approximate
```

If the semantics cannot handle these cleanly, TT/QTT will only hide foundational defects.

---

# 45. Pressure test A — exact matrix factorization

Logical:

\[
y=Ax.
\]

Factorized:

\[
A=UV^\top,
\]

so:

\[
y=U(V^\top x).
\]

Test:

- logical identity;
- exact substitution;
- materialization;
- transition;
- layout independence.

---

# 46. Pressure test B — approximate factorization

Assume:

\[
\|A-\tilde A\|\le\epsilon_A.
\]

Then one useful bound is:

\[
\|(A-\tilde A)x\|
\le
\epsilon_A\|x\|.
\]

This tests certificate transformation.

---

# 47. Pressure test C — mutation

```duj
A[i,j] = x
```

Dense may update directly.

Factorized representation may require:

- rank update;
- structural rebuild;
- recompression;
- transition to another representation.

Source mutation semantics remain authoritative.

---

# 48. Pressure test D — alias/view

Conceptual:

```duj
B = view(A, ...)
A[...] = ...
use(B)
```

Force:

```text
Dense -> Factorized -> Dense
```

The view must continue to observe the correct logical value.

---

# 49. Pressure test E — FFI pointer

Expose a physical pointer to foreign code.

Test:

- materialization;
- representation pinning;
- read-only call;
- mutable call;
- certificate invalidation;
- re-import/re-certification.

---

# 50. TT/QTT comes after the foundation

Only after the above survives should TT/QTT test:

- huge logical dimensions;
- non-materialized elements;
- rank growth;
- quantized index structure;
- compressed-domain operation;
- dynamic deoptimization.

---

# 51. Place is not necessarily an address

Representation-aware execution reinforces:

> **Place is a semantic location, not necessarily a physical address.**

For QTT:

\[
X(i_1,\ldots,i_d)
=
G_1[i_1]\cdots G_d[i_d].
\]

The logical element may have no stable address.

---

# 52. Logical Place / materialized Place / physical address

Exact terminology remains open, but the compiler may eventually need separate concepts for:

```text
logical place
materialized place
physically addressable place
```

Do not freeze surface syntax before Place research closes.

---

# 53. Raw pointer is a representation escape

A physical pointer exposes storage layout to external code.

Likely law:

> **An active raw-address borrow may pin all representation/layout properties required to keep the address valid.**

Transitions that would invalidate it become illegal until the borrow ends or an explicit safe boundary is created.

---

# 54. FFI copy boundary

Alternative:

```text
representation
 -> temporary classical buffer
 -> FFI
```

Read-only FFI may discard the temporary afterward.

Mutable FFI must re-import changes and re-establish or invalidate certificates.

---

# 55. Foreign mutation is a certificate boundary

Unknown foreign code can arbitrarily change data.

Old certificates must not survive automatically.

They must be:

```text
invalidated
or
re-established
```

---

# 56. Alias coherence

Forbidden state:

```text
A observes new TT realization
B alias observes stale Dense realization
```

unless `B` is explicitly a snapshot/copy.

Aliases/views must stay coherent with the same logical ValueInstance.

---

# 57. Views should be logical mappings

A robust future view should conceptually contain:

```text
base logical ValueInstance
logical selector/map
```

rather than semantic authority being only:

```text
pointer + offset
```

---

# 58. Transition must be atomic to observers

No observer may see a half-committed representation transition.

Implementation may use:

- copy-on-write;
- epochs;
- locks;
- generation swaps;
- RCU-like techniques.

No mechanism is frozen here.

---

# 59. Transactional transition rule

Desired pattern:

```text
current valid realization
        |
        +-> build candidate
        +-> certify candidate
        +-> feasibility check
        +-> profitability check
                |
           +----+----+
           |         |
         PASS      FAIL
           |         |
         commit    discard
           |         |
      release old  keep old
```

A failed optimization cannot destroy the last valid representation.

---

# 60. Representation Transition Graph

Representations can be modeled as states with transition edges.

```text
Dense <-> CSR
  |
  v
Exact Factor
  |
  | certified lossy
  v
Approx Factor
  |
  v
Approx Dense
```

Each edge may carry:

- exactness class;
- certificate transformer;
- conversion cost;
- temporary memory;
- hardware requirements;
- recoverability properties.

---

# 61. Exact and lossy edges are different semantic objects

Do not reduce both to generic:

```text
convert()
```

An exact edge preserves logical information.

A certified-lossy edge intentionally discards information while preserving an authorized scientific guarantee.

---

# 62. Information-set interpretation

Let:

\[
\gamma(s,\Gamma)
\]

be the set of logical values compatible with representation state `s` and certificate `Γ`.

Exact representation:

\[
\gamma(s,\Gamma)=\{v\}.
\]

Approximate representation:

\[
\gamma(s,\Gamma)
=
\{x:\|x-\tilde v\|\le\epsilon\}.
\]

---

# 63. Information preorder

If:

\[
\gamma_1\subseteq\gamma_2,
\]

then state 1 carries at least as much information about the source-level value as state 2.

This is an order-theoretic concept and must not be confused with condensed-matter spatial lattices.

---

# 64. Storage conversion cannot manufacture information

Hard law:

> **A representation-only transformation cannot silently produce stronger knowledge about the source-level value than its inputs justify.**

Thus:

```text
Approx TT -> Dense
```

cannot become “exact” merely because Dense looks conventional.

---

# 65. Materialization vs recovery

These are fundamentally different operations.

## Materialization

Changes the representation of the current valid state.

Example:

```text
Approx TT -> Approx Dense
```

Approximation history remains.

## Recovery

Restores information that was previously lost.

This requires extra evidence.

---

# 66. Recovery witnesses

Potential witnesses:

- exact checkpoint;
- retained original representation;
- deterministic replay/recomputation path;
- retained lossless residual;
- external exact source data.

Without such a witness, lossy information does not reappear.

---

# 67. Non-recovery law

For non-injective lossy transition:

\[
T:X\mapsto\tilde X,
\]

without retained recovery information, there is generally no exact inverse:

\[
T^{-1}(\tilde X)=X.
\]

This elementary fact should become an explicit runtime/language rule.

---

# 68. Precise meaning of “fallback to classical”

Avoid:

> Representation mode can always fall back to classical.

Use:

> **Representation-aware execution may fall back to a classical representation of the currently valid certified state when a legal materialization path exists. Exact recovery of a pre-loss state requires an explicit recovery witness.**

---

# 69. Scientific deoptimization

Promising concept:

```text
optimized representation
    -> less specialized/classical representation
```

while preserving the appropriate scientific correctness relation.

Possible classes:

```text
Exact Scientific Deoptimization
Certified Scientific Deoptimization
Recovery Deoptimization
```

This deserves dedicated prior-art research.

---

# 70. Exact scientific deoptimization

Example:

```text
Exact TT -> Dense
```

with the same logical value under the active numeric contract.

---

# 71. Certified scientific deoptimization

Example:

```text
Approx TT -> Dense
```

where Dense contains the current approximation and carries forward its certificate/provenance.

---

# 72. Dense is not an exactness class

Dense may store an approximate value.

TT may store an exact value.

Therefore representation kind and exactness/certificate status must be separate dimensions.

---

# 73. Method rank vs representation rank

This distinction is especially important for theoretical physics.

## Method/ansatz rank

Example:

\[
|\psi_\chi\rangle
\]

where MPS bond dimension \(\chi\) defines a variational ansatz or numerical method.

Changing \(\chi\) may change the numerical-method semantics.

## Representation rank

A logical full tensor is stored internally using TT rank \(r\).

Changing \(r\) may be a representation optimization when the scientific contract authorizes the resulting approximation.

Therefore:

\[
\boxed{
\text{Method Rank}
\neq
\text{Representation Rank}
}
\]

---

# 74. Refined semantic hierarchy

A more precise internal hierarchy than simple WHAT/HOW may be:

```text
SCIENTIFIC MODEL SEMANTICS
        |
        v
NUMERICAL METHOD SEMANTICS
        |
        v
LOGICAL COMPUTATION
        |
        v
REPRESENTATION SEMANTICS
        |
        v
PHYSICAL LAYOUT
        |
        v
EXECUTION / MACHINE
```

This prevents the compiler from confusing a physical/numerical approximation with a storage optimization.

---

# 75. MPS vs storage TT example

Suppose a DMRG method uses:

```text
MPS bond dimension = 128
```

That may be part of the numerical method.

Separately, an intermediate full tensor may be represented using TT rank 24 for storage/computation.

AUTO may be allowed to change the second.

AUTO must not change the first unless the numerical method explicitly authorizes adaptive bond dimension.

---

# 76. Representation planning is an online switching problem

Each representation has operation-dependent cost.

Transitions have cost too.

The runtime therefore balances:

```text
compute cost
memory cost
communication cost
conversion cost
```

across an operation sequence.

---

# 77. Hysteresis

Avoid oscillation such as:

```text
TT -> Dense -> TT -> Dense
```

near a crossover threshold.

Representation planners may require hysteresis and future-use prediction.

This is profitability logic only.

---

# 78. Legality-constrained planning objective

Conceptually:

\[
\min_{\text{plan}}
C_{\mathrm{compute}}
+
C_{\mathrm{memory}}
+
C_{\mathrm{communication}}
+
C_{\mathrm{conversion}}
\]

subject to:

\[
\text{semantic legality},
\]

\[
\text{certificate validity},
\]

\[
\text{borrow/address constraints},
\]

\[
\text{recovery constraints}.
\]

---

# 79. Transition graph may be dynamic

Available edges may depend on:

- source scientific contract;
- active numeric mode;
- current certificate;
- active views/borrows;
- hardware;
- operation demand;
- rank/sparsity state.

The transition graph is not merely a fixed file-format conversion table.

---

# 80. Rank explosion and deoptimization

A TT may evolve:

```text
rank 8
rank 24
rank 70
rank 220
```

At some point Dense may become cheaper.

The runtime may transition:

```text
TT -> Dense GPU
```

without changing source-level identity.

---

# 81. Classical plan can be legal but infeasible

A logical object with \(2^{80}\) elements can have a legal classical interpretation but cannot materialize on current hardware.

Therefore:

```text
LEGAL
!=
FEASIBLE
```

This does not violate the permanent-classical-lane principle.

---

# 82. User-facing infeasibility diagnostics

Future tooling could report:

```text
Classical lane:
    semantically legal
    estimated materialized storage: ...
    infeasible on current target

Representation lane:
    QTT candidate
    estimated storage: ...
    certificate: PASS
```

---

# 83. Classical lane as differential-testing baseline

For tractable sizes, run both lanes and compare:

- outputs;
- observables;
- certificates;
- rank growth;
- runtime crossover;
- memory crossover.

---

# 84. Empirical agreement is not a certificate

Tooling must distinguish:

```text
FORMALLY CERTIFIED
MEASURED DIFFERENCE
SHADOW VALIDATION
HEURISTIC PREDICTION
```

Measured agreement complements formal evidence; it does not replace it.

---

# 85. Shadow validation

Representation-aware execution may periodically recompute:

- selected observables;
- reduced problems;
- small blocks;

using the classical lane.

Uses:

- debugging;
- regression testing;
- implementation validation;
- planner calibration.

---

# 86. Classical lane as interoperability anchor

Legacy ecosystems often demand:

```text
pointer + shape + stride
```

Classical materialization provides the general bridge to:

- BLAS;
- LAPACK;
- FFTW;
- C;
- Fortran;
- MPI;
- vendor libraries.

---

# 87. Checkpoint semantics

A representation-aware checkpoint should preserve more than compressed bytes.

Potential authority:

```text
logical object identity
representation schema
layout metadata
certificate/provenance
numeric regime
recovery-anchor relation
```

---

# 88. Approximate checkpoint is not exact checkpoint

If only an approximate representation is stored, restoration produces a certified approximate state.

Do not label it exact unless an exact recovery witness exists.

---

# 89. Representation provenance

A useful scientific record could contain:

```text
0-812:
    Dense FP64

813:
    Dense -> QTT
    certified bound ...

813-2300:
    QTT

2301:
    QTT -> Dense GPU
    reason: rank crossover
```

This strengthens reproducibility and debugging.

---

# 90. Exact recovery anchors

A high-assurance execution mode may periodically preserve exact anchors.

Between anchors, certified approximate representations may be used.

If recovery is needed:

```text
rollback exact anchor
+
recompute
```

This is not the same as materialization.

---

# 91. Recovery has cost

Exact anchors require:

- storage;
- I/O;
- recomputation.

Recovery strategy is therefore a planning dimension, but scientific correctness remains a separate authority.

---

# 92. Do not focus on arbitrary byte compression

High-entropy or encrypted bytes will not magically become low-rank.

DualJ should exploit semantic structure before serialization erases it.

Preferred direction:

```text
semantic tensor/domain/field
    -> representation synthesis
```

rather than:

```text
opaque bytes
    -> guess structure
```

---

# 93. QTT and index factorization

For:

\[
N=2^L,
\]

an index can be factorized:

\[
i\leftrightarrow(i_1,\ldots,i_L).
\]

QTT can make enormous logical spaces compact when the resulting tensor has low rank.

This is a representation opportunity, not a universal compression guarantee.

---

# 94. Physics Structural Layer interaction

Physics structures can provide semantic facts such as:

```text
axis = momentum
axis = time
entity = lattice site
field lives on Brillouin zone
symmetry orbit
```

Representation planning may use these facts, but may not change them.

---

# 95. Representation synthesis must preserve scientific identity

The planner must not arbitrarily merge or reinterpret:

- momentum axes;
- spin;
- orbital labels;
- site identity;
- reciprocal-space coordinates;

unless the transformation is an explicit scientific/mathematical operation with correct provenance.

---

# 96. Basis transformation vs representation transformation

Changing matrix basis is not the same as changing storage/representation.

A true basis transformation is a mathematical operation.

It must not be silently performed by representation planning.

---

# 97. Hybrid representations

Long-term representations may compose:

```text
BlockSparse + LowRank
QTT + symmetry blocks
Hierarchical structure + compressed leaves
```

Avoid freezing a rigid enum that prevents composition.

No representation algebra is frozen by this document.

---

# 98. Representation does not dictate hardware

A TT may run on:

```text
CPU
GPU
distributed target
simulated hardware
```

Dense may run on the same targets.

Do not equate representation family with device family.

---

# 99. Capability-driven hardware interaction

Future targets may advertise:

```text
efficient low-rank contraction
structured sparse primitives
compressed-memory decode
fast block reductions
```

The planner should react to capabilities rather than vendor names.

---

# 100. Optionality protects Level 1 ergonomics

A user choosing the classical line should not need to learn:

- TT ranks;
- certificate ledgers;
- transition graphs;
- materialization rules.

The representation-aware line is advanced depth.

It must not burden basic DualJ programming.

---

# 101. Classical default is a sane early product choice

During early DualJ development:

```text
Classical = stable/default
Representation-aware = experimental/opt-in
```

is a healthy staging strategy.

No user-facing syntax is frozen here.

---

# 102. No surface syntax yet

This document does not authorize:

```text
mode representation
--representation=adaptive
@compressed
```

The semantic model must close before syntax.

---

# 103. No public Representation API yet

Do not freeze names such as:

```text
Representation
RepresentationInstance
CertificateLedger
RecoveryAnchor
```

without a dedicated gate.

---

# 104. No production implementation yet

This subsystem touches:

- ValueInstance;
- Place;
- View;
- mutation;
- aliasing;
- FFI;
- concurrency;
- numeric semantics;
- StorageObjects.

Premature integration could destabilize the classical line.

---

# 105. Main compiler roadmap remains independent

The classical compiler/source-semantics roadmap continues toward a complete runnable `.duj` path.

Representation research must not block it.

---

# 106. Two engineering lines

```text
CLASSICAL MAIN LINE
    production compiler
    conventional execution
    complete language semantics

REPRESENTATION RESEARCH LINE
    formal models
    research documents
    prior-art audit
    isolated prototypes
    theorem work
```

The two lines meet only through explicit reviewed gates.

---

# 107. Failure containment

Hard project requirement:

> **If the entire Representation-Aware research program fails, Classical DualJ must still succeed as a complete theoretical-physics language and systems platform.**

---

# 108. Prior-art caution

The following individual ideas are not sufficient novelty claims:

- dynamic representation switching;
- data-structure synthesis;
- sparse-format abstraction;
- algorithm/schedule separation;
- approximate computing annotations;
- automatic precision selection;
- compressed in-memory arrays;
- compressed-domain computation;
- TT/QTT arithmetic;
- adaptive rank;
- TN topology search;
- tensor compression by synthesis;
- generic deoptimization.

DualJ novelty, if any, must be much more sharply formulated.

---

# 109. Candidate novelty region

The strongest current candidate is:

> **A conservative dual-lane scientific representation semantics in which one source-level program admits classical and representation-aware realizations; transitions may be exact or scientifically certified; information loss is explicit; materialization and recovery are distinguished; aliases/views/FFI remain coherent; approximation authority stays in source scientific contracts; and classical execution remains permanently available.**

This is a research hypothesis, not an originality claim.

---

# 110. Theorem target A — Classical Conservativity

Adding the representation subsystem and selecting the classical regime should preserve existing DualJ semantics:

\[
\operatorname{Sem}_{\mathrm{new,classical}}(P)
=
\operatorname{Sem}_{\mathrm{old}}(P).
\]

---

# 111. Theorem target B — Exact Representation Substitution

If every selected representation kernel/transition satisfies exact refinement under the active numerical contract, representation-aware execution should be observationally equivalent to a legal classical realization under that same contract.

---

# 112. Theorem target C — Certified Representation Refinement

For source scientific contract \(K\):

\[
P_R\models K
\]

whenever all selected representation operations satisfy their certificate obligations.

---

# 113. Theorem target D — Certificate-Preserving Materialization

Materializing an approximate representation into a classical physical form must not erase or silently strengthen approximation status.

---

# 114. Theorem target E — Information-Loss Non-Recovery

A non-injective lossy transition without additional recovery evidence cannot guarantee exact rollback to the pre-loss state.

---

# 115. Theorem target F — Alias-Coherent Transition

Representation substitution must preserve source-visible alias/view relationships.

---

# 116. Theorem target G — Pinned-Address Safety

If an active physical-address borrow depends on a representation/layout, transitions invalidating that address are illegal until the borrow ends or a safe boundary is created.

---

# 117. Theorem target H — Transactional Transition Safety

A failed candidate conversion/certification cannot destroy the current valid realization.

---

# 118. Theorem target I — Mode Erasure

Representation mode configuration should not be needed to assign meaning to an ordinary `.duj` program.

Removing the mode setting leaves the same logical program semantics.

---

# 119. Theorem target J — Classical Inclusion

Representation-aware plan spaces retain classical plans where target-feasible.

---

# 120. Scientific deoptimization as a focused research target

A potentially interesting theorem package may distinguish:

```text
exact deoptimization
certified deoptimization
recovery deoptimization
```

and prove their preservation properties.

This requires dedicated priority auditing before any novelty claim.

---

# 121. Gate R0 — Classical Conservativity

Goal:

- define the classical lane precisely;
- define where representation mode enters the compiler;
- prove/argue mode erasure;
- ensure current behavior remains unchanged.

No tensor networks.

---

# 122. Gate R1 — Representation Refinement Core

Goal:

Define exact relationships among:

```text
Logical Value
Representation
Layout
StorageObject
```

Questions:

- Is `RepresentationInstance` required?
- What identity does it carry?
- Can one representation own multiple StorageObjects?
- How does transition interact with ValueInstance?

---

# 123. Gate R1 pressure tests

Use only:

```text
Dense Exact
Sparse Exact
Factor Exact
```

and exact materialization/transition.

---

# 124. Gate R2 — Certified Representation / Information Loss

Formalize:

- certificates;
- lossy transitions;
- information preorder;
- materialization;
- recovery witnesses;
- provenance.

---

# 125. Gate R2 pressure tests

Use approximate factorization and prove:

- certificate propagation;
- approximate factor -> dense materialization;
- certificate history persists;
- exact rollback needs an anchor.

---

# 126. Gate R3 — Place / Mutation / Alias / FFI

Likely the most dangerous semantic gate.

It must cover:

```text
X[i]
views
mutation
raw pointer
foreign mutation
representation pinning
transition atomicity
alias coherence
```

No production integration before this gate is closed.

---

# 127. Gate R4 — Online Representation Planner

Separate:

```text
Legality
Feasibility
Profitability
```

Then study:

- operation costs;
- conversion costs;
- hysteresis;
- future-use prediction;
- rank growth;
- hardware constraints.

---

# 128. Gate R5 — Scientific Certificate Ledger

Study heterogeneous composition of:

```text
roundoff certificates
low-rank certificates
compression certificates
solver residuals
QoI certificates
discretization certificates
```

without forcing them into one scalar metric.

---

# 129. Gate R6 — Tensor-Network Qualification

Only after R0–R5.

Use TT/QTT/possibly HT to test:

- non-materialization;
- rank growth;
- index factorization;
- huge logical dimension;
- dynamic deoptimization;
- representation capabilities.

---

# 130. Relationship to Physics Structural Layer

The two research tracks are complementary:

```text
Physics Structural Layer
    What scientific object is this?

Representation Semantics
    In what mathematical form may it exist?

Execution Layer
    How does that representation run on hardware?
```

---

# 131. Example combined object

Conceptually:

```text
Scientific object:
    field on Brillouin-zone mesh

Mathematical representation:
    QTT

Physical layout:
    GPU-resident cores
```

The QTT representation must not redefine the field’s domain or physical meaning.

---

# 132. Representation must not infer physics

A TT object does not automatically become:

- a wavefunction;
- an MPS ansatz;
- an entangled state.

Scientific meaning comes from the source-level type/domain/model.

---

# 133. Representation mode must not mutate the scientific model

Forbidden without explicit source authority:

- dropping weak interactions;
- shrinking system size;
- imposing a new symmetry;
- changing boundary conditions;
- changing a declared mathematical basis;
- modifying a variational bond dimension that belongs to the method.

---

# 134. Approximation authority taxonomy

Future research should classify approximations by authority:

```text
Scientific-model approximation
Numerical-method approximation
Representation approximation
Machine-arithmetic approximation
```

Similar mathematics does not imply equal authority.

---

# 135. Representation transition is not source assignment

Changing:

```text
Dense -> TT
```

is not:

- assignment;
- Copy;
- Move;
- source mutation.

It is a representation event for the same logical value realization.

---

# 136. Move semantics compatibility

A Move of a logical ValueInstance must preserve existing DualJ identity rules regardless of representation.

Representation storage transfer is subordinate to the language Move semantics.

---

# 137. Copy semantics compatibility

A Copy creates the appropriate new logical ValueInstance according to type semantics.

Physical sharing/copy-on-write is allowed only if it remains observationally consistent with language Copy rules.

---

# 138. Approximation and ValueInstance identity

A deep research question:

If runtime state stores approximation \(\tilde v\) for logical \(v\), does ValueInstance still denote \(v\)?

A promising model is:

> the source-level ValueInstance denotes a ghost logical value; runtime realizations are related to it through certificates.

This is not frozen.

---

# 139. Ghost logical trajectory

Conceptually:

```text
source/numerical semantics:
    v0 -> v1 -> v2 -> ...

runtime representation states:
    s0 -> s1 -> s2 -> ...

invariant:
    R(si, vi; Gamma_i)
```

The logical trajectory need not be materialized.

---

# 140. Exact kernel proof obligation

For source operation:

\[
f:V_1\times\cdots\times V_n\to V,
\]

and representation kernel:

\[
K:S_1\times\cdots\times S_n\to S,
\]

we desire:

\[
\bigwedge_i \mathcal R_i(s_i,v_i)
\Rightarrow
\mathcal R\left(K(s_1,\ldots,s_n),f(v_1,\ldots,v_n)\right).
\]

---

# 141. Approximate kernel proof obligation

A certified kernel may derive:

\[
\Gamma_{\mathrm{out}}
=
\Phi_K(\Gamma_1,\ldots,\Gamma_n,\text{facts})
\]

and prove the output representation relation under \(\Gamma_{\mathrm{out}}\).

---

# 142. Facts may be problem-specific

Certificate transformers may need:

- operator norms;
- conditioning;
- Lipschitz bounds;
- residual estimators;
- symmetry facts;
- problem-specific theorems.

There is no promise of a universal epsilon algebra.

---

# 143. Unknown means unavailable

If no valid certificate transformer exists:

```text
representation kernel = unavailable
```

The compiler must switch/materialize or reject the candidate.

Unknown is not permission.

---

# 144. Certificate monotonicity

A transition must not silently claim stronger evidence than its inputs justify.

Stronger certificates require new computation, retained information, or additional proof/evidence.

---

# 145. Authority ordering

A useful hierarchy:

```text
source scientific/numerical contract
    > representation regime
    > AUTO/POLICY preference
    > profitability heuristic
```

Lower layers cannot widen higher-level authority.

---

# 146. `.policy` role

Future policy may request:

```text
prefer QTT
avoid materialization
prefer GPU
limit memory
switch representation at threshold
```

It may not authorize a scientific error not permitted by `.duj`.

---

# 147. Representation mode role

Representation mode says:

> Search the extended representation space.

It does not say:

> Approximation is allowed.

---

# 148. Source contract role

Only source/application scientific authority defines the admissible numerical/scientific envelope.

---

# 149. Tooling transparency

A future inspector may show:

```text
X

Logical type/domain:
    ...

Representation:
    QTT

Exactness:
    Certified

Rank profile:
    ...

Materialized:
    No

Certificate:
    ...

Physical layout:
    GPU

History:
    Dense -> QTT -> ...
```

---

# 150. Explain-plan opportunity

Future diagnostics can answer:

```text
Why QTT?
Why not Dense?
Why did rank grow?
Why did runtime deoptimize to Dense?
Was approximation used?
What certificate remains valid?
Was information lost?
Can exact recovery still occur?
```

This is especially valuable to theoretical physicists.

---

# 151. Reproducibility considerations

Dynamic representation selection may depend on:

- compiler version;
- hardware;
- cost model;
- learned heuristics.

Future reproducibility tooling may need:

- plan capture;
- planner version;
- deterministic replay mode;
- representation-history logging.

---

# 152. Distributed representation

One representation may itself be distributed.

Examples:

```text
Dense tiles distributed
Sparse blocks distributed
TT cores distributed
```

Distributed ownership is a physical execution issue, not a new logical value.

---

# 153. Ghost data

Ghost/halo storage remains execution-layer duplication.

A ghost replica is not a new logical entity/value.

---

# 154. Communication-aware representation

Representation-aware execution may reduce communication through:

- low-rank factors;
- compressed blocks;
- sparse data.

Transport compression and persistent mathematical representation should remain distinct concepts.

---

# 155. Temporary vs persistent representation

A temporary factorization may exist only across one operation.

A persistent TT/QTT representation may survive across many operations.

Persistent representations impose stronger requirements for:

- mutation;
- aliases;
- FFI;
- checkpointing;
- concurrency.

---

# 156. Representation ownership integrates with existing ownership

Do not invent a second ownership universe.

RepresentationInstances/StorageObjects must remain subordinate to the logical ValueInstance and existing DualJ cleanup/ownership semantics.

---

# 157. Testing philosophy

Every representation implementation should be tested through:

- formal obligations;
- classical differential tests;
- mutation cases;
- alias cases;
- FFI cases;
- transition failures;
- multi-target runs.

---

# 158. Metamorphic tests

Examples:

```text
Dense -> Exact Factor -> Dense
```

should preserve exact semantics under the relevant numerical contract.

Approximate cycles must preserve justified certificate bounds.

---

# 159. Serialization tests

Serialize under one representation/layout and restore under another compatible target.

Logical scientific semantics and certificate/provenance must remain interpretable.

---

# 160. Multi-target matrix

Same `.duj` source:

```text
Classical CPU
Classical GPU
Representation CPU
Representation GPU
```

Compare permitted observations, performance, and certificate status.

---

# 161. Anti-goal: universal adaptive array

Do not make every ordinary array secretly representation-adaptive from the first implementation.

The feature must remain controlled and optional.

---

# 162. Anti-goal: representation-specific source rewrites

The scientist should not need to rewrite the same physical algorithm for every representation.

Explicit representation-specific algorithms remain valid when the numerical method itself is representation-specific.

---

# 163. Anti-goal: approximation by mode flag

A representation mode cannot create an approximation permission.

---

# 164. Anti-goal: classical = truth

Classical is a realization lane, not mathematical truth.

---

# 165. Anti-goal: TT = approximate

TT may be exact or approximate.

---

# 166. Anti-goal: exact rollback after lossy transition

No exact recovery without retained information.

---

# 167. Anti-goal: cost heuristic as proof

A model predicting low error is not a certificate.

---

# 168. Anti-goal: rank as certificate

Low rank says nothing by itself about scientific correctness.

---

# 169. Anti-goal: one global epsilon account

Different scientific error notions need typed reasoning.

---

# 170. Anti-goal: two compiler forks

Do not create independent classical and representation-aware frontends/type systems.

One semantic backbone is mandatory.

---

# 171. Anti-goal: classical lane as legacy baggage

It is permanent and architecturally protected.

---

# 172. Anti-goal: TT-first implementation

Do exact/approximate factorization first.

---

# 173. Candidate product statement

> **DualJ keeps a complete classical execution path while optionally allowing the compiler to redesign how scientific values are represented, provided every transformation remains inside the program’s declared scientific and numerical semantics.**

---

# 174. Candidate research statement

> **DualJ studies representation as a formally constrained layer between logical scientific values and machine storage, with classical computation retained as a permanent conservative subspace of the execution model.**

---

# 175. Why this matters for theoretical physics

Theoretical-physics workloads often contain:

- huge structured tensors;
- Green functions;
- wavefunctions;
- high-dimensional functions;
- correlation tensors;
- lattice fields;
- reciprocal-space data;
- multiscale objects.

Their logical size and best physical representation may differ enormously.

DualJ can potentially exploit that difference without forcing the physicist to rewrite the science.

---

# 176. Prior-art audit requirements

Before any originality claim, dedicated audits should cover:

- data representation synthesis;
- dynamic data structures;
- representation independence/data refinement;
- approximate program transformations;
- mixed precision formalism;
- scientific lossy compression;
- QoI-preserving compression;
- sparse tensor compilers;
- TT/QTT arithmetic;
- dynamic low-rank methods;
- deoptimization;
- online reconfiguration;
- mutable compressed arrays.

---

# 177. What not to claim

Do not claim:

```text
first language with compressed tensors
first adaptive representation compiler
first compiler with error bounds
first language with TT/QTT
```

These are too broad and likely false.

---

# 178. Potential novelty requires the full authority structure

The most distinctive candidate combination is:

```text
one source scientific semantics
+
permanent classical lane
+
representation-aware conservative extension
+
exact/certified transition distinction
+
information-loss provenance
+
scientific deoptimization
+
alias/mutation/address safety
+
source-owned approximation authority
```

---

# 179. Recommended first prototype

An isolated matrix-vector prototype:

\[
y=Ax.
\]

Representations:

```text
Dense A
Factor A = UV^T
```

Execution regimes:

```text
Classical
Adaptive Exact
Adaptive Certified
```

No production DualJ integration yet.

---

# 180. Prototype success criteria

Demonstrate:

1. one logical operation;
2. exact factor substitution;
3. approximate factor certificate;
4. materialization;
5. materialization vs recovery distinction;
6. transition cost;
7. classical path unchanged.

---

# 181. Prototype failure criteria

Stop and redesign if:

- representation requires changing source semantics;
- certificate meaning is ambiguous;
- aliases cannot remain coherent;
- approximate materialization loses provenance;
- classical mode changes merely because the subsystem exists.

---

# 182. Research track name

Recommended:

> **DualJ Representation Semantics / Certified Adaptive Representation**

or:

> **DualJ Conservative Dual-Lane Representation Research**

Avoid a Tensor-Network-specific name.

---

# 183. Formal status

```text
Classical Computational Lane:
    REQUIRED / PERMANENT

Representation-Aware Lane:
    RESEARCH DIRECTION APPROVED

Representation mode surface syntax:
    NOT FROZEN

Representation IR:
    NOT FROZEN

RepresentationInstance identity:
    NOT FROZEN

Certificate Ledger:
    RESEARCH CANDIDATE

TT/QTT integration:
    DEFERRED UNTIL LATE QUALIFICATION

Production implementation gate:
    CLOSED
```

---

# 184. Recommended next research action

Do not implement TT/QTT yet.

When this research line is activated, begin with:

> **R0 — Classical Conservativity / Dual-Lane Boundary Research**

Then proceed only after adversarial review.

The production compiler continues its classical roadmap independently.

---

# 185. Final constitutional paragraph

DualJ is not choosing between conventional scientific computing and representation-aware computing.

It intentionally preserves both.

The classical lane provides permanence, predictability, interoperability, validation, and an independently complete language implementation.

The representation-aware lane creates a research space in which scientific values may be stored and computed through alternate structured representations—potentially low-rank, sparse, compressed, tensorized, procedural, or hybrid—without rewriting the source-level science.

Representation flexibility remains subordinate to scientific meaning.

A faster representation is useful only when it is legal.

A smaller representation is useful only when its scientific validity is known.

A classical materialization does not erase approximation history.

A lossy transition may reduce information, and exact recovery then requires retained evidence.

A planner may speculate about performance, but not about scientific correctness.

The long-term DualJ objective is therefore not to replace classical numerical computing.

It is to build a language where **classical computation remains permanently available while representation becomes a formally controlled optimization dimension**.

---

# 186. Memory anchor

> **One scientific semantics. Two permanent computational lanes. Classical execution remains first-class; representation-aware execution may change how values exist, but never what the science means.**
