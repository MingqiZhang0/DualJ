# DualJ STRUCT-F
# Tensor Network / Quantum-Inspired Aggregate Factorization Research Monograph

> **Historical research record — Historical Syntax Epoch: pre-0.0.1.**
> Code examples in this document may use pre-0.0.1 surface syntax (for
> example colon-typed `name : Type` declarations or the `result`-era
> handler spelling) and are **not** current executable DualJ authority.
> The current 0.0.1 language surface is defined by the DLR under
> `language-reference/source/docs/`.

**Document status:** Long-term research archive / adversarial theory notebook  
**Project:** DualJ  
**Research line:** `STRUCT-F — Aggregate Factorization / Semantic Boundary Protocols`  
**Companion production document:** `DUALJ_STRUCT_ARCHITECTURE_AND_PRODUCTION_ROADMAP.md`  
**External prior-art verification:** 2026-08-13  
**Production status:** This document does **not** block Struct v0 production. Struct v0 should finish first, then the DualJ mainline resumes Step 240.  
**Novelty status:** **Research candidate only. Priority audit incomplete. No originality claim is authorized by this document.**

---

> **One-sentence research thesis**
>
> The strongest Tensor-Network / quantum-information-inspired direction for DualJ Struct is not to turn structs into tensors, but to study whether a dependent nominal aggregate admits an **operation-specific, direction-sensitive, fresh-identity-aware minimal semantic boundary protocol** derived from existing DualJ ownership, lifetime, cleanup, validity, and representation facts—while strictly separating analysis compression, operation locality, and actual resource splitting.

---

# Part I — Why this document exists

## 1. Scope

This document records the long-term research that grew out of the question:

> Can ideas from Tensor Networks or quantum computing produce a real innovation **for Struct itself**, rather than merely letting users store tensors or qubits inside a Struct?

The investigation started with intuitive analogies:

- entanglement ↔ field coupling;
- tensor-network cut ↔ struct split;
- bond dimension ↔ interface complexity;
- Schmidt decomposition ↔ aggregate factorization;
- treewidth ↔ analysis complexity;
- quantum no-cloning ↔ Move/Copy discipline.

Most of those analogies were too weak, too imprecise, or collided strongly with prior art.

The research therefore evolved into a much narrower problem:

> **Given a nominal aggregate with authoritative DualJ semantic identities and obligations, what is the smallest information that must cross a logical region boundary so that a particular operation can be analyzed exactly?**

The answer, if it exists, is not expected to be a scalar “entanglement score.”  
It is closer to a **behavioral protocol** with:

- finite or orbit-finite control structure;
- a direction;
- an operation/capability index;
- explicit fresh-identity support;
- lifetime / ownership / cleanup obligations;
- exact or certified-conservative representation.

This document develops that idea carefully and records what must *not* be confused with it.

---

## 2. Relationship to Struct v0 production

This research line is deliberately separated from the production-critical Struct v0 roadmap.

Struct v0 is intentionally conservative:

```text
nominal aggregate
complete construction
field projection
whole Move
structural Copy
field replacement
hierarchical cleanup
no partial Move
no half-moved parent
no self-relative owner+view
no escaping field-derived borrowed result
```

That conservative scope is a feature, not a temporary embarrassment.

A major research conclusion is:

> **Struct v0 does not need Tensor Networks, BDDs, SAT, QPUs, nominal automata, or a general relational aggregate solver.**

Those tools become relevant only when future language capabilities actually create relational state spaces or cross-region protocols that cannot be represented structurally and cheaply.

Therefore the mainline order remains:

```text
finish Struct v0
    ↓
final adversarial audit
    ↓
freeze Struct v0
    ↓
resume Step 240
```

`STRUCT-F` remains a separate long-term research branch.

---

# Part II — Epistemic status and terminology discipline

## 3. Status legend

This monograph uses the following labels.

| Label | Meaning |
|---|---|
| **FROZEN BASELINE** | Already part of current DualJ semantic architecture or the Struct v0 production constitution. |
| **STRONG CANDIDATE** | Architecture/research idea that has survived current adversarial reasoning but is not frozen. |
| **THEOREM TARGET** | A statement worth proving; not assumed true unless explicitly marked proven. |
| **NO-GO / COUNTEREXAMPLE** | A negative result or explicit construction that rules out an attractive shortcut. |
| **PRIOR ART** | A materially overlapping established idea; cannot be claimed as DualJ novelty. |
| **YELLOW** | Potential future feature; semantic prerequisites are incomplete. |
| **REJECTED** | A framing or design direction that should not be used. |

---

## 4. Terminology we should avoid

The following phrases are intentionally **not** adopted as normative DualJ vocabulary:

```text
Semantic Entanglement
Struct Schmidt Rank
Struct Entanglement Entropy
Semantic Bond Dimension
Quantum Ownership Graph
Tensor Struct
```

Reasons:

1. they suggest stronger mathematical structure than has been established;
2. many DualJ relations are directed and ordered, unlike ordinary bipartite entanglement measures;
3. different algebras produce different notions of rank/factorization;
4. a low-rank analysis representation does not imply resource splittability;
5. quantum-program-analysis prior art already uses genuine entanglement/separability terminology.

Preferred working vocabulary:

```text
Aggregate Factorization Certificate
Operation-Specific Separability
Directional Boundary Protocol
Residual Boundary Protocol
Nominal Support
Contextual Boundary Quotient
Borrowed Regional Capability
Destructive Owned Factorization
```

Even these remain research vocabulary, not user syntax.

---

# Part III — Authoritative DualJ facts: the research may derive from them, never replace them

## 5. The no-second-authority rule

`STRUCT-F` is allowed to derive analysis structures from DualJ semantic truth.

It is **not** allowed to become a second source of truth.

The authority direction must remain:

```text
DualJ source semantics
    ↓
ValueInstance / OwnerCarrier / Place / Dependency / Cleanup / Validity
    ↓
derived aggregate research model
    ↓
optional analysis representation
    ↓
certificate / diagnostic / optimization decision
```

Never:

```text
tensor graph says "safe"
    ↓
override source ownership semantics
```

The derived model may summarize, factor, eliminate, or conservatively approximate authoritative facts. It may not invent permissions.

---

## 6. Frozen semantic ingredients relevant to STRUCT-F

The long-term research assumes the following conceptual distinctions remain available:

```text
Binding
ValueInstance
StorageObject
OwnerCarrier
CleanupObligation
CleanupScope / CleanupDomain
PlaceDescriptor
Dependency / lifetime provenance
ValidityDomain
AssignmentMode
Read / Mutate / Consume
Copy / Move
callable boundary contract
representation validity
```

Critical identities:

```text
Binding != ValueInstance != StorageObject
```

Critical transition laws:

```text
Copy:
    creates fresh ValueInstance

Move:
    preserves same ValueInstance
    transfers responsibility/carrier
```

Critical authority law:

```text
policy / backend / representation
    cannot redefine source semantic legality
```

---

# Part IV — The first major correction: three different kinds of “factorization”

## 7. Schema factorization, state factorization, operation factorization

Quantum information distinguishes:

1. how a physical system is partitioned into subsystems;
2. whether a particular state is entangled across that partition;
3. whether an operator acts locally or couples the partitions.

This distinction transfers usefully to Struct if the quantum terminology is removed.

For a DualJ aggregate we must distinguish:

### 7.1 Schema / projection structure

What fields logically exist?

```text
State
├─ psi
├─ view
└─ energy
```

This is nominal type structure.

### 7.2 Current semantic coupling

What relationships exist **for this particular aggregate value now**?

```text
psi V42 ── lifetime/dependency ──> view V51

energy V52
```

The schema does not determine this completely.

### 7.3 Operation coupling

What relationships does a particular operation:

- read;
- invalidate;
- create;
- transfer;
- delete;
- re-anchor?

For example:

```duj
read(state.energy)
```

may be local, while:

```duj
state.psi = newPsi
```

may affect a view whose lifetime depends on the old child `ValueInstance`.

---

## 8. Formal design rule

> **Schema independence does not imply current-state independence. Current-state independence does not imply operation locality.**

This rule should survive even if every Tensor-Network-specific idea is later abandoned.

---

# Part V — The second major correction: analysis compression, operation locality, and resource splitting are different problems

## 9. Three independent questions

### 9.1 Analysis compressibility

Can the reachable semantic relation be represented compactly?

Possible representations:

- structural recursion;
- finite table;
- affine constraints;
- BDD;
- SAT/CSP;
- factor graph;
- Boolean Tensor Train / MPS-like representation.

### 9.2 Operational separability

For operation `O`, can region `A` be analyzed using only:

```text
local facts of A
+
a small summary of B
```

without observing all of B?

### 9.3 Resource splittability

Can one actual owned Struct value become two independently owned values, each with a complete lifetime/cleanup story?

These do not imply one another.

---

## 10. Core firewall

> **Low representation complexity does not imply operational separability. Operational separability does not imply owned-resource splittability.**

Example:

```text
owner V1
view  V2 -> V1
```

This relation might have an extremely compact logical representation.

But that does not mean `owner` and `view` can become two independent owned factors.

Likewise, two regions may be independent for `Read` while still inseparable for `Cleanup`.

---

# Part VI — Why a simple dependency graph is insufficient

## 11. Pairwise edges lose n-ary semantics

A graph with edges such as:

```text
a -- b
b -- c
```

is not expressive enough for arbitrary semantic invariants.

Some relations are naturally n-ary:

```text
exactly one of {a,b,c} is active
```

or:

```text
valid iff mode=Borrowed implies root∈{a,b}
```

Flattening these into pairwise edges can introduce false independence or false coupling.

---

## 12. Preferred derived structure: typed factor / hypergraph

A more faithful research representation is:

```text
variable/value nodes:
    child ValueInstances
    projection states
    finite abstract states

relation/factor nodes:
    ownership
    dependency/lifetime
    validity
    cleanup
    representation constraints
    control-flow correlation
```

Important:

> This factor/hypergraph is a **derived analytical view**, not semantic authority.

It may be rebuilt from canonical facts at any time.

---

## 13. Heterogeneous layers are preferable to one universal edge type

Rather than:

```text
GenericSemanticEdge { flags... }
```

the research should preserve distinct layers:

```text
Identity / Alias
Ownership / Responsibility
Lifetime / Dependency
Availability / Initialization
Cleanup order
Representation / Stable-address validity
```

An operation then selects the layers relevant to its proof obligation.

---

# Part VII — The third major correction: DualJ boundaries are directed

## 14. Quantum bonds are often symmetric; DualJ obligations are often not

Examples:

```text
view -> owner
```

The view depends on the owner.  
The owner does not depend symmetrically on the view for its own existence.

```text
caller owner -> callee owner
```

Consume is a directed responsibility transfer.

```text
B must cleanup before A
```

Cleanup order is directed.

Therefore a single symmetric scalar:

```text
SemanticBondDimension(A | B)
```

would erase essential structure.

---

## 15. Directional boundary protocol

The research object should allow:

```text
Protocol(B -> A, operation O)
```

to differ from:

```text
Protocol(A -> B, operation O)
```

For `Read(A)`, the `B -> A` interface may be empty.

For `Replace(A)`, B may need to report whether any live dependent roots point into A.

For `Cleanup(A)`, ordering obligations may require information in both directions.

---

# Part VIII — The fourth major correction: fresh ValueInstance identities make the problem nominal, not merely finite-state

## 16. Why ordinary finite-state modeling is incomplete

DualJ can continually allocate fresh semantic identities:

```text
V1
V2
V3
...
```

Repeated Copy can create arbitrarily many new `ValueInstanceId`s over a program execution.

Therefore the complete identity space is not a small finite enum.

But the concrete numeric value of an internal ID is usually not source-observable.

What matters is:

```text
same identity?
different identity?
fresh relative to what?
which place/carrier owns it?
which dependencies point to it?
```

---

## 17. Freshness equivariance — THEOREM TARGET F0-T1

Let `π` be a bijective renaming of internal `ValueInstance` names that preserves explicitly fixed public/external names.

Research target:

> If a semantic state is renamed consistently by `π`, source-level legality and semantic transitions should rename equivariantly.

Conceptually:

\[
\mathrm{Sem}(\pi\cdot s, O)
=
\pi\cdot \mathrm{Sem}(s,O).
\]

This would formalize the idea that:

```text
V42
```

versus:

```text
V9001
```

does not matter by itself.

The relevant mathematics belongs to nominal sets and automata over infinite alphabets with finite support.

This is **prior-art mathematics**, not a DualJ novelty claim.

---

## 18. Per-instance support bound — THEOREM TARGET F0-T2

For a fixed finite Struct schema, if:

- no unbounded by-value recursion exists;
- the supported dependency fragment exposes at most a bounded number of external roots;
- control metadata is drawn from a finite abstraction;

then an individual aggregate instance may require only a bounded number of semantic identities in its support even though the global ID namespace is infinite.

Potential consequence:

```text
infinite identity namespace
+
bounded per-instance support
```

may admit orbit-finite / register-like analysis structures.

This theorem is conditional and must be proved for the exact DualJ fragment before use.

---

## 19. Boundary complexity is at least two-dimensional

A boundary may have:

```text
one behavioral control state
```

but still need to remember:

```text
which external ValueInstance is the dependency root
```

So:

```text
control state count = 1
identity support = 1
```

is not equivalent to complete independence.

Therefore a future interface complexity should not be collapsed prematurely to one scalar.

A useful research pair is:

```text
behavioral orbit complexity
nominal support size
```

Potentially there are tradeoffs between them.

---

# Part IX — Minimal boundary behavior

## 20. Single-step finite case

Consider a cut:

\[
L \mid R
\]

and a particular operation \(O\).

Let:

\[
F_O(l,r)
\]

be the complete semantic outcome observable at the boundary, such as:

```text
Allowed + postcondition class
Rejected(reason class)
```

Suppose R sends a deterministic summary `m(r)` to L.

L must determine `F_O(l,r)` from:

```text
l
+
m(r)
```

for every legal `l`.

---

## 21. Contextual response equivalence

Define:

\[
r_1 \equiv_O r_2
\]

iff:

\[
F_O(l,r_1)=F_O(l,r_2)
\]

for every legal left-side context `l`.

Then R states in the same equivalence class are behaviorally indistinguishable to L for operation O.

---

## 22. Minimal deterministic message proposition

### Proposition — finite single-step version

For an exact deterministic one-way summary from R to L, the coarsest sound partition of R is the contextual response equivalence above.

### Proof sketch

**Necessity.**

If `r1` and `r2` have different response functions but map to the same message, there exists some `l` such that:

```text
F_O(l,r1) != F_O(l,r2)
```

The decoder receives the same `(l,message)` in both cases and cannot produce both distinct exact outcomes.

Contradiction.

**Sufficiency.**

Encode each equivalence class as one message.  
All members of a class produce the same response for every legal L context, so the class determines the result exactly.

---

## 23. Interpretation

This gives a canonical notion of:

> “What does the other side minimally need to tell me for this exact deterministic query?”

It is much stronger than:

```text
number of crossing edges
```

and more semantically meaningful than choosing an arbitrary summary predicate.

However, the underlying idea is Myhill–Nerode / contextual equivalence / communication-style minimization.

It is **not** automatically a new theorem.

The DualJ research question is the specialization to:

- fresh semantic identities;
- directed ownership/lifetime obligations;
- ordered cleanup;
- operation-indexed aggregate semantics.

---

## 24. Operation locality corollary — THEOREM TARGET F2-T1

If the right-side contextual quotient for operation `O` has:

```text
one behavioral class
zero nominal support
no residual cleanup / lifetime obligation
```

then the operation is a strong candidate for true semantic locality relative to that boundary.

The exact statement must specify which postconditions are included in the observation model.

---

# Part X — Why we must not use “Schmidt rank” literally

## 25. Different algebras give different factorizations

A 0–1 matrix can have different ranks / factorizations over:

```text
Boolean semiring
GF(2)
real numbers
complex numbers
```

Real/complex linear algebra permits cancellation.

Semantic safety generally does not.

An unsafe witness cannot become safe because:

```text
+1 + (-1) = 0
```

in an unrelated algebraic representation.

---

## 26. Algebra firewall

> **The analysis algebra is part of the query semantics unless equivalence has been proved.**

Changing:

```text
Boolean contraction
```

to:

```text
real-valued low-rank contraction
```

is not automatically an implementation optimization.

It may change the meaning.

---

## 27. Query-typed semiring idea

The same factor topology may support different queries under different algebras:

### Boolean semiring

```text
Does any violating abstract state exist?
```

### Natural-number semiring

```text
How many violating abstract states exist?
```

### Tropical / cost semiring

```text
What is the minimum-cost counterexample?
```

### Provenance-style algebra

```text
Which constraints contributed to the witness?
```

These are different queries with different authority.

Only a query whose semantics have been proven suitable may authorize a safety result.

---

# Part XI — Exact, conservative, and heuristic Tensor-Network analysis

## 28. Exact relation

If:

\[
\widehat R = R,
\]

an exact solver may participate directly in a proof.

---

## 29. Certified over-approximation

If:

\[
R \subseteq \widehat R,
\]

then `Rhat` includes all real possible states and perhaps extra false possibilities.

If every state in `Rhat` is safe, the real system is safe.

Therefore:

> **A certified over-approximate Tensor/BDD/factor representation may participate in safety proof.**

Its cost is false rejection, not unsound permission.

---

## 30. Under-approximation

If:

\[
\widehat R \subseteq R,
\]

a bad state found in `Rhat` is a genuine bad state.

But failure to find one proves nothing about the full relation.

Useful role:

```text
counterexample search
fuzzing guidance
witness discovery
```

---

## 31. Uncertified numerical approximation

Ordinary low-rank approximation:

\[
\widehat R \approx R
\]

without a one-sided inclusion certificate cannot authorize safety.

It may be used for:

- heuristics;
- partition proposals;
- variable-order proposals;
- profiling;
- speculative optimization planning.

It must never convert Unknown into permission.

---

# Part XII — Boolean Tensor Networks as an actual compiler algorithm

## 32. Constraint encoding

Suppose a future Struct fragment has finite abstract semantic state variables:

```text
initialized?
ownership role
borrow/dependency class
cleanup responsibility
representation validity
...
```

Each authoritative local semantic rule becomes a constraint factor:

\[
\phi_e.
\]

For candidate operation `O`, construct:

```text
CurrentSemanticConstraints
AND
Violation(O)
```

Then query satisfiability.

---

## 33. Exact Boolean contraction interpretation

A Boolean-semiring tensor/factor contraction may act as exact counterexample search:

```text
SAT
    -> a violating semantic assignment exists

UNSAT
    -> no violating assignment exists
```

provided:

1. the encoding is sound and complete for the relevant semantic fragment;
2. the contraction is exact or yields an independently checkable certificate;
3. all freshness/cleanup structure omitted from the Boolean layer is handled separately.

This is a real possible use of Tensor Network technology.

It is not merely metaphorical.

---

## 34. Prior-art collision

SAT/#SAT as tensor-network / diagram contraction is established prior art.

Therefore:

> **“DualJ uses Tensor Networks to solve constraints” is not a novelty claim.**

Any research novelty must come from the *semantic problem formulation*, interface theorem, certificate integration, or DualJ-specific operation/resource distinction—not the solver ingredient itself.

---

# Part XIII — Why the compiler should classify the semantic constraint language before choosing TN

## 35. Do not assume exponential hardness

It would be a research mistake to assert:

```text
Struct semantics are exponential
therefore Tensor Networks are needed
```

before classifying what constraints the language actually generates.

Struct v0 deliberately restricts the state space.

Its ownership relation has strong structure:

```text
one live owned ValueInstance
    -> one current responsibility carrier
```

and v0 excludes:

```text
partial Move
self-relative owner+view
general relational field escape
```

The resulting constraint family may be much easier than arbitrary SAT/CSP.

---

## 36. Constraint-language classification — STRUCT-F0

Let \(\Gamma\) denote the set of primitive relations generated by a chosen DualJ aggregate fragment.

First ask:

\[
\operatorname{CSP}(\Gamma)
\]

what class of problem is this?

Possible outcomes:

```text
pure structural recursion
Horn-like
2-SAT-like
affine / XOR
bounded-width CSP
general finite-domain CSP
nominal / infinite-domain CSP with symmetry
```

Only after this classification should we choose a solver.

Finite-domain CSP tractability has deep existing algebraic theory, including the CSP dichotomy.

Therefore:

> Solver architecture must follow semantic expressiveness; research taste must not force the semantics into a Tensor Network.

---

# Part XIV — Stabilizer/Gottesman–Knill gives a better architecture lesson than “quantum Struct”

## 37. The useful lesson

The strongest lesson from stabilizer simulation is architectural:

> Find a common subtheory that is closed under a useful class of operations and admits an exact compact representation. Pay the general-state cost only when an operation leaves that subtheory.

This is much more useful for DualJ than copying qubit terminology.

---

## 38. Candidate analysis ladder

A future Aggregate analyzer could use:

```text
Lane 0 — structural exact
    ↓ if insufficient

Lane 1 — restricted relational exact
    e.g. affine / Horn / specialized finite relation
    ↓ if operation leaves fragment

Lane 2 — BDD / SAT / exact factor/TN
    ↓ if too expensive

Lane 3 — certified over-approximation
    ↓ if still unavailable

Lane 4 — whole-aggregate conservative fallback
```

Every lane must implement the same semantic authority.

Changing lanes must never change source meaning.

---

## 39. Why this resembles DualJ Representation-Aware design

The analysis subsystem itself can follow DualJ’s broader representation philosophy:

```text
one logical semantic relation
many admissible internal representations
```

This is a particularly attractive internal dogfooding opportunity.

But:

```text
representation switch
```

may not silently recover information that was already discarded.

---

# Part XV — Information-loss provenance inside the compiler

## 40. Lossy abstract-domain transition

Suppose:

```text
Exact relational state
    ↓ coarsen
partition summary
```

correlation information is lost.

Later:

```text
partition summary
    ↓ convert
Tensor Train
```

does not recover the original exact relation.

A more sophisticated container cannot recreate information that was never retained.

---

## 41. Research rule

> **Abstract-domain materialization is not recovery.**

Exact precision can be restored only by:

- re-analysis from authoritative facts;
- retained proof/recovery evidence;
- a proven inverse for the specific transition.

This mirrors the existing DualJ representation-recovery discipline.

---

# Part XVI — Treewidth, Boolean-width, rank-width: useful tools, poor novelty claims

## 42. What graph width can do

For factor/TN analysis, structural width may predict:

- contraction complexity;
- dynamic-programming table size;
- decomposition quality;
- where to coarse-grain.

Treewidth and Tensor-Network contraction order are already deeply connected.

Boolean-width and related cut measures already study how many distinct boundary-neighborhood behaviors occur across cuts.

Therefore a new scalar:

```text
DualJ Semantic Width
```

would be a very weak research contribution unless it has genuinely new semantics and theorems.

---

## 43. Recommended use

Treat:

```text
treewidth
boolean-width
rank-like quantities
BDD size
TN bond dimension
```

as:

```text
analysis planning / complexity metrics
```

not semantic permissions.

They help decide:

```text
which backend?
which elimination order?
which partition?
which slice variable?
```

They do not decide:

```text
MoveOut allowed?
cleanup split legal?
borrow safe?
```

---

# Part XVII — Slicing / cutset conditioning

## 44. Exact complexity reduction by enumeration

If a few semantic variables create most of the coupling, the compiler can choose a finite separator:

```text
mode ∈ {0,1,2}
```

and analyze:

```text
slice mode=0 exactly
slice mode=1 exactly
slice mode=2 exactly
```

then combine all slices.

If the cases are exhaustive, this is exact.

---

## 45. Why this is attractive for DualJ

It satisfies:

```text
less analysis precision/computation
    never becomes more permission
```

Instead of immediately falling from:

```text
exact
```

to:

```text
whole aggregate Unknown
```

the compiler may trade:

```text
a small finite number of cases
```

for:

```text
much lower structural width per case
```

This is a promising solver technique after F0 expressiveness classification.

---

# Part XVIII — Local-to-global composition

## 46. Pairwise compatibility is insufficient — NO-GO

Consider three overlapping regions:

```text
{x,y}
{y,z}
{z,x}
```

with constraints:

```text
x = y
y = z
z != x
```

Each pair can look locally compatible on its overlap.

Globally there is no solution.

Therefore:

> **Pairwise regional compatibility does not imply a valid global aggregate state.**

---

## 47. Why this matters

A future regional checker must not do:

```text
all neighboring region interfaces agree
    -> global program safe
```

for arbitrary cyclic decompositions.

This is exactly the kind of attractive compositional shortcut that can be unsound.

---

## 48. Acyclic decomposition opportunity

Database / K-relation theory gives a strong prior-art pattern:

```text
acyclic hypergraph / join tree
```

is a special regime where local consistency has much stronger global consequences.

A DualJ specialization could seek:

> Under a precisely defined aggregate relation fragment, an acyclic region cover plus complete shared-boundary consistency may be sufficient for global semantic consistency.

This would be a **specialization theorem**, not a claim that DualJ invented the local-to-global result.

---

# Part XIX — Cleanup is not a commutative tensor product

## 49. The cleanup-order barrier — NO-GO

Suppose successful activation order inside an aggregate is:

```text
a
c
b
d
```

DualJ cleanup requires reverse successful activation:

```text
d
b
c
a
```

Now suppose ownership/dependency analysis suggests factors:

```text
A = {a,b}
B = {c,d}
```

Independent local cleanup gives:

```text
A: b,a
B: d,c
```

No simple factor order:

```text
A then B
```

or:

```text
B then A
```

necessarily reproduces:

```text
d,b,c,a
```

---

## 50. Consequence

> **Ownership independence does not imply cleanup independence.**

Therefore any destructive owned factorization requires a cleanup-order transformation certificate.

This is a much stronger constraint than “no dependency edge crosses the cut.”

---

## 51. Operation-specific separability is necessary

The same regions may be:

```text
Read-separable
```

but:

```text
Cleanup-inseparable
```

or:

```text
MoveOut-inseparable
```

or:

```text
RepresentationRelocation-inseparable
```

This justifies capability/operation indexing as a structural requirement rather than an optimization detail.

---

# Part XX — A clean boundary-certificate formulation

## 52. Crossing obligations

For a candidate cut:

\[
X \mid \bar X
\]

every semantic obligation crossing the boundary must receive an authoritative disposition for operation `O`.

Possible dispositions:

```text
transfers with X
remains with remainder
rewritten / re-anchored by an authorized semantic rule
discharged before the operation
irrelevant to O by theorem
represented in residual boundary protocol
```

Anything else:

```text
Unknown / unsupported
```

must reject or conservatively fall back.

---

## 53. Boundary transformation principle — STRONG CANDIDATE

> **An operation across an aggregate cut is permitted only when every semantic obligation crossing that cut has a complete authoritative boundary transformation certificate.**

This may become one of the strongest future DualJ aggregate laws.

It must not be reduced to “the graph cut is empty.”

---

# Part XXI — Cut certification alone does not solve partial Move

## 54. Earlier optimistic idea

A tempting proposal was:

```text
field subset X has no dangerous crossing dependencies
    -> allow MoveOut(X)
```

This is insufficient.

---

## 55. Residual-state problem — NO-GO

Even if extracting X is semantically separable from the rest, the original nominal parent may be left with missing fields.

Then the language must answer:

```text
what is the semantic type/state of the remainder?
which whole-parent operations remain legal?
how does cleanup work?
can the parent be moved?
can it be borrowed?
can it be destructured?
```

The cut certificate only answers separation safety.

It does **not** define the residual aggregate state.

---

## 56. Implication

> **Cut-certified partial Move does not eliminate partial-state semantics.**

Rust’s partial moves demonstrate one mature design choice:

- moved fields become deinitialized;
- the whole parent may become unusable;
- untouched fields may remain individually usable under rules.

DualJ v0 intentionally avoids this entire state family.

---

# Part XXII — Partial Move + branch correlation: a simple relational No-Go

## 57. Example

Future hypothetical:

```duj
if cond
    move(a)
else
    move(b)
end
```

Reachable abstract states:

```text
(Moved, Live)
(Live, Moved)
```

---

## 58. Product-domain impossibility

A pure independent per-field domain represents states as:

\[
A \times B.
\]

To include both reachable states:

```text
A must contain Live and Moved
B must contain Live and Moved
```

so the product also contains:

```text
(Live, Live)
(Moved, Moved)
```

which are not actual post-states.

Therefore:

> **An independent product abstraction cannot represent this correlation exactly.**

This is a small but useful theorem showing when relational analysis first becomes genuinely justified.

---

## 59. Consequence for future solver research

Partial Move itself is not the whole complexity source.

The key combination is:

```text
field-level state change
+
control-flow alternatives
+
correlation-sensitive future legality
```

That is a natural first benchmark for:

- affine constraints;
- BDDs;
- SAT/CSP;
- Boolean TN/BMP.

---

# Part XXIII — BDD and MPS/BMP are alternative representations, not competing semantics

## 60. Boolean relation representation

A future exact reachable-state relation can be encoded in many ways:

```text
explicit tuples
BDD
SAT formula
affine system
factor graph
Boolean TN / TT / BMP
```

The logical relation is the authority.

The representation is replaceable.

---

## 61. Current research relevance

Recent work on Binary Matrix Product representations explicitly connects MPS/TT-style structures and BDDs for Boolean functions.

This supports an important architectural point:

> Tensor-Network-inspired representations can be legitimate **classical Boolean compiler data structures** without importing quantum semantics.

But again:

```text
BMP/BDD relation compression
```

is prior art, not DualJ novelty.

---

# Part XXIV — Spatial factorization is not enough; operations create temporal memory

## 62. Struct behavior is history-sensitive

Consider:

```text
borrow child
replace another field
move aggregate
return borrow
cleanup
```

The legality of a future action may depend on obligations established earlier.

Therefore a boundary summary may need to represent not just:

```text
current snapshot
```

but:

```text
what future operation sequences remain legal
```

---

## 63. Process-tensor inspiration

Quantum process tensors represent multi-time processes and temporal correlations; MPO/TN representations can compress such histories.

DualJ should not import quantum process semantics.

The useful structural lesson is:

> The interface may need to be a **stateful behavioral protocol**, not a static field summary.

---

## 64. Spatial + temporal research view

Conceptual “spacetime” network:

```text
Region A @ t -------- Region B @ t
     |                      |
 operation A             operation B
     |                      |
Region A @ t+1 ------ Region B @ t+1
```

Internal indices/states can be eliminated, leaving an external transition relation.

Possible interpretations:

```text
sequential composition
    = contract temporal boundary

private field elimination
    = contract spatial boundary

callable contract
    = exposed behavioral interface

branch
    = relation union

loop
    = fixed-point / repeated protocol transition
```

This is a research representation, not source semantics.

---

# Part XXV — Boundary protocol as a nominal state machine

## 65. From boundary state to boundary protocol

A strong long-term object is:

```text
DirectionalNominalBoundaryProtocol
```

conceptually containing:

```text
finite/orbit-finite control states
identity registers/support
allowed actions
transition rules
lifetime obligations
cleanup obligations
observable outcomes
```

Again, this is a research concept, not an API name.

---

## 66. Why register-automaton-like structure is plausible

A region may need:

```text
finite control
+
remember exactly which external ValueInstance is the root
```

This resembles finite-control automata with registers/names.

Nominal automata and supported-set theory already provide mathematical machinery for such infinite-name / finite-support systems.

Therefore:

> The mathematics should be reused, not rebranded.

The DualJ research question is whether its particular aggregate semantic fragment fits a tractable orbit-finite model.

---

# Part XXVI — Place-anchored and ValueInstance-anchored regional capabilities

## 67. One “FactorView” type would be ambiguous

Because DualJ distinguishes:

```text
Place
```

from:

```text
ValueInstance dependency origin
```

a future “borrow a region” feature actually has at least two semantics.

---

## 68. Projection/place-anchored region

Represents logical positions:

```text
State.energy
State.time
```

If:

```duj
state.energy = newEnergy
```

the region may continue to denote the projection, now containing a new child value.

---

## 69. Value-anchored region

Represents the current child identities:

```text
Venergy1
Vtime7
```

If `energy` is replaced:

```text
Venergy1 ends
```

and any capability whose validity depends on that identity must be retired or invalidated.

---

## 70. Research consequence

> Future regional capability design must say whether it is anchored to projections or current values.

This distinction is likely more important than the surface syntax used to express the region.

---

# Part XXVII — Borrowed regional factor: the safest likely user-facing outcome

## 71. Candidate first feature

Rather than permitting arbitrary partial Move, a future feature could allow:

> a compiler-certified **borrowed regional capability** over a subset of logical projections.

Example conceptual use:

```text
SimulationState
├─ lattice
├─ wavefunction
├─ energy
├─ time
├─ diagnostics
└─ cache
```

A callable may only need:

```text
Read energy
Mutate time
```

The compiler could expose a restricted region authority.

---

## 72. Why this fits DualJ better than partial Move

The parent aggregate remains the unique owner.

Therefore no need to:

- destroy the parent identity;
- create a half-moved nominal object;
- split cleanup responsibility;
- invent independent owned factor types.

The region is a capability, not a new owner universe.

---

## 73. Prior-art caution

Field-/place-sensitive capability analysis is not novel in itself.

Rust and Place Capability Graph research cover substantial territory in place-sensitive ownership and borrowing over composite types.

Potential DualJ distinctiveness must therefore come from the exact integration with:

- `ValueInstance`;
- operation-specific boundary derivation;
- ordered cleanup;
- nominal boundary protocols;
- its source/policy/representation constitution.

---

# Part XXVIII — Destructive owned factorization

## 74. Stronger future feature

A more radical operation might be:

```text
consume S
    ->
owned FactorA
+
owned FactorB
+
possibly ResidualProtocol
```

The original parent identity terminates.

---

## 75. Mandatory proof obligations

Before such a split can be legal:

### Type closure

What are the semantic types of A and B?

Options might include:

- explicit declared factor types;
- tuples;
- row/subaggregate types;
- generated internal projection types.

Nothing is frozen.

### Ownership closure

Every live owned child must still have exactly one responsibility carrier.

### Lifetime closure

Every crossing dependency must be:

- transferred;
- re-anchored legally;
- retained in a residual protocol;
- or discharged.

### Cleanup closure

The transformation must preserve required cleanup semantics.

### Representation closure

Any stable-address / FFI / layout obligations must remain valid.

---

## 76. Parent identity law

For destructive split:

```text
parent V ends
```

If factors are later joined:

```text
join(A,B)
```

the result should ordinarily be a **fresh parent ValueInstance**.

It should not resurrect an identity whose lifetime has already ended.

---

# Part XXIX — Bonded factorization

## 77. Tensor-network cut lesson, translated correctly

Cutting a tensor network does not generally make two independent networks.

It exposes an open bond.

For DualJ, the useful analogue is:

```text
S
    ->
A
+
Residual Boundary Protocol
+
B
```

The residual protocol is not a numerical tensor index.

It represents unresolved semantic responsibility.

---

## 78. Possible residual obligations

A residual protocol might need to carry:

```text
external lifetime root
which identity a view depends on
cleanup coordination state
permitted action sequence
representation validity condition
cross-factor invariant state
```

---

## 79. True independence / erasure criterion — THEOREM TARGET F6-T1

A residual protocol might be erasable only if it has:

```text
one behaviorally indistinguishable control state
zero external identity support
no lifetime obligation
no cleanup coordination
no representation condition
```

Then it can collapse to semantic `Unit` for the relevant operation family.

The exact theorem requires a precise observation model.

---

# Part XXX — Why a unique “minimal field factor” may not exist

## 80. Closure intuition can fail

A tempting API:

```text
factorClosure(requestedFields)
```

returns **the** smallest legal field superset.

But general relational semantics may have multiple incomparable legal completions.

Example abstractly:

```text
dependent object needs A OR B
```

Then:

```text
{dependent,A}
```

and:

```text
{dependent,B}
```

may both be legal, while:

```text
{dependent}
```

is not.

There may be no unique smallest field subset.

---

## 81. More canonical target

This is another reason to prefer:

```text
minimal behavioral boundary protocol
```

over:

```text
unique minimal field group
```

Multiple decompositions may implement the same boundary behavior.

The behavior is more canonical than the chosen partition.

---

# Part XXXI — Canonical boundary vs canonical internal graph

## 82. We do not need a canonical internal factor graph

Tensor Networks have gauge freedoms; canonical-form questions are substantial prior art.

DualJ does not need to canonicalize every internal dependency representation.

What matters more is:

> Two internal representations that produce identical permitted boundary behavior may share one canonical external semantic summary.

---

## 83. Separate compilation / resilience opportunity

A library may have a large private aggregate graph.

Compilation could eliminate private semantics into a public boundary protocol.

Later internal versions may change:

```text
private field topology
```

while preserving:

```text
public semantic behavior
```

This could support:

- separate compilation;
- semantic caching;
- resilience;
- incremental compilation.

But data abstraction / representation independence already has deep prior art.  
This is an architectural opportunity, not an automatic novelty claim.

---

# Part XXXII — Quantum no-cloning and linearity: useful pressure tests, poor novelty claims

## 84. What no-cloning contributes

The useful lesson is:

> Copy is extra structure. It is not an operation every resource supports automatically.

This aligns strongly with DualJ’s existing type-determined Copy/Move model.

---

## 85. Structural Copy as a graph transformation

For a dependent aggregate, Copy should be viewed as:

```text
allocate fresh identities
+
duplicate legal payloads
+
transform dependency structure
+
install new cleanup obligations
```

not merely:

```text
copy every field independently
```

This pressure test becomes important for future owner+view aggregates.

---

## 86. Prior-art boundary

Linear/affine quantum type systems and ownership/borrowing for quantum languages already exist.

Guppy explicitly combines imperative ownership/borrowing with quantum linearity/no-cloning constraints.

Therefore:

```text
DualJ Copy resembles no-cloning discipline
```

is formal inspiration only.

It is not a novelty claim.

---

# Part XXXIII — Witness/certificate thinking from quantum information

## 87. Cheap negative witness vs strong positive certificate

Entanglement witnesses illustrate a general methodological idea:

> A cheap witness may certify the presence of a property without reconstructing the entire state.

For DualJ, analogous asymmetric proof tools could be useful:

```text
cheap witness of unsafe coupling
```

may reject an operation quickly.

But a positive safety result may require a stronger complete certificate.

---

## 88. Research rule

Do not require every analysis path to perform full aggregate tomography.

Allow:

```text
fast negative witnesses
```

such as:

```text
active dependent root crosses replacement cut
```

to reject immediately.

Positive permission remains subject to authoritative completeness.

Again, the analogy should stay internal; do not name compiler objects “entanglement witnesses.”

---

# Part XXXIV — Quantum processors and annealers

## 89. What QPU may do

If future QPUs/annealers are ever used in STRUCT-F, they may propose:

```text
graph partition
separator
decomposition tree
contraction order
candidate factorization
variable ordering
```

---

## 90. What QPU may never do directly

A QPU result must not directly authorize:

```text
MoveOut
lifetime validity
cleanup splitting
source type identity
```

Classical semantic verification remains authoritative.

---

## 91. Why novelty claims must be conservative

Quantum annealing has already been applied to graph partitioning.

QEX has already proposed quantum computing for classical program analysis.

Therefore:

```text
use QPU to optimize compiler analysis
```

is not, by itself, a new research claim.

For DualJ it would be an optional optimizer backend.

---

# Part XXXV — Solver trust and proof checking

## 92. Large solver outside the semantic TCB

A desirable architecture is:

```text
heuristic / TN / BDD / QPU
        ↓
candidate decomposition / witness / proof plan
        ↓
exact solver or proof producer
        ↓
small verifier
        ↓
semantic authorization
```

Rather than:

```text
third-party tensor library returned "safe"
    -> trust result
```

---

## 93. Counterexample and proof asymmetry

For many safety queries:

- one concrete semantic counterexample is easy to check;
- absence of all counterexamples may need a global proof.

The toolchain should exploit this asymmetry.

---

# Part XXXVI — Prior-art collision map

## 94. Ideas that are clearly not standalone novelty

The following are already strongly covered in the literature and must **not** be advertised as original DualJ inventions:

| Idea | Prior-art family |
|---|---|
| Partition abstract domain for entanglement/coupling | Quantum entanglement abstract interpretation |
| Separability logic | Quantum Separation Logic / BI |
| Ownership + borrowing in quantum language | Guppy and linear quantum PL |
| Field/place capability graph | Rust Place Capability Graphs |
| Partial move state | Rust |
| Ownership transfer algebra | Separation logic / PCMs / morphisms |
| Constraint factorization | CSP / factor graph / SAT |
| SAT/#SAT as Tensor Network | Tensor-network rewriting / ZH |
| Treewidth controls TN contraction | Tensor-network/treewidth literature |
| Boolean function as MPS-like structure | BMP / BDD literature |
| Nominal finite-support automata | Nominal automata / supported sets |
| Minimal contextual automata | Myhill–Nerode family |
| Local-to-global acyclic gluing | Database / K-relation theory |
| Graph cut width metrics | treewidth / boolean-width / rank-width families |
| Process memory as MPO/TN | process-tensor literature |
| Efficient closed quantum subtheory | Gottesman–Knill / stabilizer simulation |
| Canonical TN gauge form | Tensor-network canonical-form literature |
| QPU graph partitioning | Quantum annealing |
| Quantum computing for classical program analysis | QEX |

---

# Part XXXVII — Current narrow novelty candidate

## 95. Candidate statement

The most defensible narrow research candidate currently is:

> **Automatically derive operation- and direction-specific minimal behavioral interfaces for dependent nominal aggregates from canonical fresh-identity, ownership, lifetime, validity, ordered-cleanup, and representation semantics; permit multiple proof-preserving relational representations of those interfaces while strictly separating analysis compressibility, operation locality, and actual resource splittability.**

This is deliberately a *combination* claim.

No individual ingredient is currently treated as novel.

---

## 96. Why it may still be interesting

Potential distinguishing ingredients in combination:

1. `ValueInstance` fresh identity is semantic and survives Move but not Copy.
2. Boundary protocols may need nominal identity support.
3. Interfaces are operation-specific rather than a global independence relation.
4. Interfaces are direction-sensitive.
5. Ordered cleanup is part of factorization legality.
6. Analysis factorization is derived, never a second authority.
7. Resource splitting has stricter conditions than analysis compression.
8. Solver representations are proof-preserving and representation-independent.
9. Conservative fallback is constitutional: Unknown never grants permission.

---

## 97. What remains unproven

We have **not** established:

- that no prior language system has an equivalent formulation;
- that the minimal nominal protocol exists in the desired class;
- that it is efficiently computable;
- that it yields useful asymptotic or practical gains;
- that the operation-indexed width has favorable mathematical properties;
- that a standalone paper would be strong enough.

Therefore status remains:

```text
NOVELTY CANDIDATE
PRIORITY AUDIT INCOMPLETE
NO PUBLIC ORIGINALITY CLAIM
```

---

# Part XXXVIII — Theorem and No-Go program

## 98. F0-T1 — Freshness equivariance

**Goal:** prove renaming of internal fresh identities preserves semantics.

Status:

```text
THEOREM TARGET
```

---

## 99. F0-T2 — Bounded support / orbit-finite fragment

**Goal:** identify a useful aggregate semantic fragment for which support is bounded and the quotient is orbit-finite.

Status:

```text
THEOREM TARGET
```

Failure is allowed and would be informative.

---

## 100. F0-T3 — Struct v0 tractability / TN-unnecessary theorem

**Goal:** prove the current Struct v0 legality fragment is structurally decidable without general relational machinery.

Desired conclusion:

```text
Struct v0:
    exact structural checker sufficient
```

This would justify keeping STRUCT-F entirely outside the v0 implementation.

---

## 101. F1-N1 — Product-domain correlation No-Go

Already has a simple proof for partial Move + branch XOR-style correlation.

Status:

```text
STRONG NO-GO
```

---

## 102. F2-T1 — Minimal finite single-step boundary quotient

The finite deterministic response-quotient proposition in this document.

Status:

```text
PROVED AT ABSTRACT FINITE MODEL LEVEL
NOT YET SPECIALIZED TO FULL DUALJ
```

---

## 103. F2-T2 — Nominal minimal boundary protocol

Generalize the finite quotient to fresh names / orbit-finite protocol states.

Status:

```text
THEOREM TARGET
```

Heavy prior art in nominal Myhill–Nerode theory must be respected.

---

## 104. F2-T3 — Communication/interface lower bound

Show that contextually distinguishable boundary behaviors impose a lower bound on any exact deterministic modular summary.

Status:

```text
THEOREM TARGET
```

The general technique is prior art; DualJ specialization would need a concrete nontrivial family.

---

## 105. F3-T1 — Exact backend representation independence

For a fixed exact logical abstract relation:

```text
explicit
BDD
SAT
Boolean TN/BMP
```

must yield identical legality answers.

Status:

```text
THEOREM / TEST TARGET
```

---

## 106. F3-T2 — Certified over-approx soundness

If the abstract relation is a proven over-approximation, successful universal safety checking must imply source safety for the modeled fragment.

Status:

```text
THEOREM TARGET
```

Standard abstract-interpretation structure; DualJ specialization only.

---

## 107. F4-N1 — Pairwise local consistency No-Go

Cyclic region systems can be pairwise consistent but globally inconsistent.

Status:

```text
ESTABLISHED GENERAL PRIOR ART
MANDATORY DUALJ ADVERSARIAL TEST
```

---

## 108. F4-T1 — Acyclic aggregate gluing theorem

Seek a precise DualJ fragment in which join-tree/acyclic regional summaries compose globally.

Status:

```text
THEOREM TARGET
```

Must be positioned as specialization/integration, not invention of local-to-global acyclicity.

---

## 109. F5-N1 — Cleanup-order factorization barrier

Ownership-separable regions can remain cleanup-inseparable.

Status:

```text
STRONG DUALJ-SPECIFIC COUNTEREXAMPLE
```

This is one of the most important adversarial cases.

---

## 110. F5-N2 — Cut certificate does not define residual type

A clean dependency cut does not, by itself, define the semantic state/type of a partially moved parent.

Status:

```text
STRONG DESIGN NO-GO
```

---

## 111. F6-T1 — Residual protocol erasure

Find sufficient and necessary conditions under which a residual boundary protocol is semantically trivial and can be erased.

Status:

```text
THEOREM TARGET
```

---

## 112. F6-T2 — Destructive factorization correctness

If future source-level owned factorization is introduced, prove:

```text
no duplicate owner
no lost owner
no dangling dependency
cleanup semantics preserved
parent identity terminates exactly once
```

Status:

```text
FUTURE / YELLOW
```

---

# Part XXXIX — Research Gates

## 113. STRUCT-F0 — Aggregate Semantic Expressiveness + Nominal Foundation

Do not start with a tensor backend.

Tasks:

1. define the authoritative fact vocabulary used by the research model;
2. prove or refute freshness equivariance;
3. determine support bounds;
4. classify ownership/lifetime/cleanup relation shapes;
5. identify the actual constraint language \(\Gamma\);
6. determine whether Struct v0 is already in a simple exact fragment;
7. construct the first future feature that genuinely leaves that fragment.

**Exit criterion:**

```text
we know what problem class we are solving
```

not merely:

```text
we have a tensor representation
```

---

## 114. STRUCT-F1 — Typed Semantic Factorization

Tasks:

- build a derived typed factor/hypergraph;
- preserve heterogeneous relation layers;
- formalize schema/state/operation separation;
- define crossing obligations;
- test n-ary invariants;
- test nested aggregates.

**Stop line:**

No factor edge may become new semantic authority.

---

## 115. STRUCT-F2 — Directional Nominal Boundary Protocol

Tasks:

- define operation-indexed observation model;
- finite response quotient;
- nominal support;
- directionality;
- protocol transitions;
- minimality/lower-bound theorem targets.

This is currently the conceptual center of the research line.

---

## 116. STRUCT-F3 — Proof-Preserving Multi-Representation Analysis

Candidate backends:

```text
structural
affine
BDD
SAT/CSP
Boolean TN/BMP
```

Tasks:

- exact equivalence;
- over-/under-approx certificates;
- algebra firewall;
- representation-switch provenance;
- slicing;
- decomposition heuristics.

No backend receives semantic authority.

---

## 117. STRUCT-F4 — Local-to-Global + Temporal Protocols

Tasks:

- overlapping regional summaries;
- join-tree theorem;
- cyclic adversarial examples;
- temporal action sequences;
- protocol memory;
- callable boundary summarization;
- loop/fixed-point interaction.

---

## 118. STRUCT-F5 — Borrowed Regional Capabilities

Only after F0–F4:

- projection-anchored vs value-anchored region;
- Read/Mutate capability subsets;
- no ownership split;
- no cleanup split;
- callable boundary integration;
- escape restrictions;
- effect on public contracts.

This is the preferred first user-facing research outcome.

---

## 119. STRUCT-F6 — Destructive Owned Factorization

Very late.

Must solve:

- factor type formation;
- ownership redistribution;
- lifetime closure;
- cleanup-order transformation;
- residual protocol;
- reconstruction identity;
- public syntax;
- ABI implications.

This gate may remain closed indefinitely without harming DualJ.

---

## 120. STRUCT-F7 — Optional QPU / Advanced Optimizer Backends

Only after a classical exact research model exists.

QPU/annealer may propose:

- partitions;
- cuts;
- orders.

Classical proof checking remains mandatory.

---

# Part XL — Benchmark families for future research

## 121. Family A — Trivial independent scalars

```text
struct A {
    x: Float64
    y: Float64
}
```

Purpose:

- zero-support local interface;
- baseline separability;
- backend overhead should be near zero.

---

## 122. Family B — Move-semantic independent fields

```text
struct A {
    x: Vector
    y: Vector
}
```

Under v0:

- whole Move only;
- no partial state explosion.

Future partial Move provides comparison.

---

## 123. Family C — Owner + external view

```text
owner child
view depends on external root
```

Purpose:

- nominal support;
- external dependency preservation on Copy.

---

## 124. Family D — Self-relative owner + view

```text
owner V1
view V2 -> V1
```

Currently Deferred.

Purpose:

- rebasing;
- Copy transformation;
- Move validity;
- representation dependence.

---

## 125. Family E — Branch-correlated partial state

```text
if c:
    move a
else:
    move b
```

Purpose:

- product-domain No-Go;
- affine/XOR lane;
- BDD/BMP comparison.

---

## 126. Family F — Cleanup interleaving barrier

Activation order:

```text
a,c,b,d
```

candidate ownership factors:

```text
{a,b}
{c,d}
```

Purpose:

- prove resource split is stricter than ownership cut.

---

## 127. Family G — Cyclic regional consistency

Constraints:

```text
x=y
y=z
z!=x
```

Purpose:

- local-to-global No-Go;
- acyclic vs cyclic decomposition.

---

## 128. Family H — Multi-root field-derived result

Future:

```text
handle depends on field a and field b
```

Purpose:

- nominal support > 1;
- callable public-contract pressure.

---

## 129. Family I — Representation relocation

Logical fields independent, but one view depends on stable address/layout.

Purpose:

- Read-separable;
- relocation-inseparable.

---

# Part XLI — What would count as success?

## 130. Research success does not require a flashy new syntax

Strong outcomes include:

### Outcome A

A proof that Struct v0 belongs to a simple exact fragment and advanced TN machinery is unnecessary.

That is a success.

### Outcome B

A precise minimal boundary-protocol theorem with useful compiler consequences.

### Outcome C

A sharp No-Go showing when regional analysis or resource split cannot be compositional.

### Outcome D

A practical adaptive solver architecture that maintains exactness or certified conservatism.

### Outcome E

A borrowed regional capability whose semantics are simpler and safer than conventional partial moves.

---

# Part XLII — What would count as failure?

## 131. Research failure modes

The line should be stopped or narrowed if it reduces to:

```text
ordinary dependency graph
+
new terminology
```

or:

```text
run SAT using Tensor Network syntax
```

or:

```text
treewidth heuristic for field grouping
```

or:

```text
quantum annealer proposes partitions
```

without a new semantic theorem, strong integration result, or useful language capability.

---

# Part XLIII — Publication / novelty discipline

## 132. No paper claim yet

Current status:

```text
not paper-ready
not originality-established
not priority-audited enough
```

A publishable story would require a center strong enough that the historical DualJ development narrative can be removed.

---

## 133. Minimum novelty gate

Before any novelty claim:

1. select **one** central theorem/result;
2. perform theorem-by-theorem prior-art audit;
3. identify the precise assumption gap;
4. produce a proof or sharp counterexample family;
5. demonstrate the result is not merely:
   - separation logic renamed;
   - nominal automata renamed;
   - CSP/TN application;
   - graph width renamed;
   - Rust partial move variation;
6. show a concrete compiler/language consequence.

---

## 134. Preferred paper shapes if research succeeds

Potential shapes, in decreasing plausibility:

### A. Programming-languages / semantics paper

A minimal boundary protocol theorem for dependent nominal aggregates with ownership/lifetime/cleanup.

### B. Compiler-analysis paper

Adaptive exact relational representations with proof-preserving fallback and real implementation evidence.

### C. No-Go / structural theorem paper

A sharp local-to-global or factorization impossibility tied to ordered cleanup / nominal ownership.

### D. Quantum-inspired methods paper

Only if the Tensor/quantum machinery is genuinely essential—not decorative.

---

# Part XLIV — Priority reference map

The following sources were re-checked while preparing this monograph.

They are grouped by the idea they constrain.

---

## 135. Quantum program analysis / separation / ownership

**[P01] Simon Perdrix — “Quantum entanglement analysis based on abstract interpretation” (2008).**  
Entanglement abstract domain represented as a partition of memory; sound approximation.  
https://arxiv.org/abs/0801.4230

**[P02] Li Zhou, Gilles Barthe, Justin Hsu, Mingsheng Ying, Nengkun Yu — “A Quantum Interpretation of Bunched Logic for Quantum Separation Logic” (2021).**  
BI separating conjunction describes separable quantum states.  
https://arxiv.org/abs/2102.00329

**[P03] Mark Koch et al. — “Imperative Quantum Programming with Ownership and Borrowing in Guppy” (2025).**  
Imperative ownership/borrowing combined with quantum linearity/no-cloning discipline.  
https://arxiv.org/abs/2510.13082

**[P04] Aarthi Sundaram, Robert Rand, Kartik Singhal, Brad Lackey — “A Rich Type System for Quantum Programs” (2021).**  
Efficient quantum typing for a structured subtheory; includes separability certification.  
https://arxiv.org/abs/2101.08939

---

## 136. Classical ownership / place / separation prior art

**[P05] Zachary Grannan et al. — “Place Capability Graphs: A General-Purpose Model of Rust’s Ownership and Borrowing Guarantees” (2025).**  
Place-sensitive capability graph supporting composite types, borrows, signatures, loops.  
https://arxiv.org/abs/2503.21691

**[P06] František Farka et al. — “On Algebraic Abstractions for Concurrent Separation Logics” (2020).**  
Ownership transfer via PCM morphisms and separating relations.  
https://arxiv.org/abs/2010.12686

**[P07] Rust Reference — Field access / movable places / destructors.**  
Official reference showing field moves, deinitialization, partial initialization and drop behavior.  
https://doc.rust-lang.org/reference/expressions/field-expr.html  
https://doc.rust-lang.org/reference/expressions.html  
https://doc.rust-lang.org/reference/destructors.html

---

## 137. Tensor Networks / CSP / Boolean representation

**[P08] Niel de Beaudrap, Aleks Kissinger, Konstantinos Meichanetzidis — “Tensor Network Rewriting Strategies for Satisfiability and Counting” (2020).**  
SAT/#SAT represented through tensor/diagrammatic structures; Boolean vs complex interpretation.  
https://arxiv.org/abs/2004.06455

**[P09] Eugene F. Dumitrescu et al. — “Benchmarking treewidth as a practical component of tensor-network–based quantum simulation” (2018).**  
Contraction complexity/order and treewidth connection.  
https://arxiv.org/abs/1807.04599

**[P10] Danylo Lykov et al. — “Tensor Network Quantum Simulator With Step-Dependent Parallelization” (2020).**  
Step-slicing / parallel contraction strategy.  
https://arxiv.org/abs/2012.02430

**[P11] Umut Eren Usturali et al. — “A Matrix Product State Representation of Boolean Functions” (2025).**  
Binary Matrix Product representation closely related to BDDs; MPS/TT-style Boolean representation.  
https://arxiv.org/abs/2505.01930

**[P12] Dmitriy Zhuk — “A Proof of the CSP Dichotomy Conjecture” (2017/2020).**  
Finite-domain constraint languages divide between tractable and NP-complete classes under the established algebraic characterization.  
https://arxiv.org/abs/1704.01914

---

## 138. Nominal / infinite-name systems

**[P13] Mikołaj Bojańczyk, Bartek Klin, Sławomir Lasota — “Automata theory in nominal sets” (2014).**  
Automata over infinite alphabets structured by automorphism groups; nominal/orbit-finite machinery.  
https://arxiv.org/abs/1402.0897

**[P14] Thorsten Wißmann — “Supported Sets — A New Foundation For Nominal Sets And Automata” (2022).**  
Finite representation foundation for nominal sets and automata, including register automata.  
https://arxiv.org/abs/2201.09825

---

## 139. Local-to-global / database factorization

**[P15] Albert Atserias, Phokion G. Kolaitis — “Consistency, Acyclicity, and Positive Semirings” (2020).**  
Pairwise-to-global consistency characterized by acyclic hypergraph structure for K-relations over positive semirings.  
https://arxiv.org/abs/2009.09488

**[P16] Albert Atserias, Phokion G. Kolaitis — “Consistency of Relations over Monoids” (JACM 2025).**  
Broader systematic local-vs-global consistency treatment.  
https://doi.org/10.1145/3721855

---

## 140. Width / decomposition prior art

**[P17] Y. Rabinovich, J. A. Telle — “On the boolean-width of a graph: structure and applications” (2009).**  
Boolean-width as a cut/decomposition complexity measure.  
https://arxiv.org/abs/0908.2765

**[P18] Mihail Stoian, Richard Milbradt, Christian B. Mendl — “On the Optimal Linear Contraction Order of Tree Tensor Networks, and Beyond” (2022).**  
Tree Tensor Network contraction ordering; connection to database join ordering.  
https://arxiv.org/abs/2209.12332

---

## 141. Temporal / process Tensor Networks

**[P19] Chu Guo, Kavan Modi, Dario Poletti — “Tensor network based machine learning of non-Markovian quantum processes” (2020).**  
Process represented as MPO; temporal memory/compression motivation.  
https://arxiv.org/abs/2004.11038

---

## 142. Stabilizer / tractable-subtheory inspiration

**[P20] Scott Aaronson, Daniel Gottesman — “Improved Simulation of Stabilizer Circuits” (2004).**  
Efficient exact classical simulation of the stabilizer/Clifford subtheory.  
https://arxiv.org/abs/quant-ph/0406196

---

## 143. Gauge/canonicalization / renormalization inspiration

**[P21] Arturo Acuaviva et al. — “The minimal canonical form of a tensor network” (2022).**  
Tensor-network gauge freedom and canonical form.  
https://arxiv.org/abs/2209.14358

**[P22] Glen Evenbly, Guifre Vidal — “Tensor Network Renormalization” (2014).**  
Coarse-graining and removal of short-range correlations.  
https://arxiv.org/abs/1412.0732

---

## 144. QPU / quantum classical-program-analysis caution

**[P23] Yicheng Guang et al. — “On the Potential of Quantum Computing in Classical Program Analysis” (2025).**  
QEX explicitly proposes quantum computing for analysis of classical program states/data dependencies.  
https://arxiv.org/abs/2510.11045

**[P24] Hayato Ushijima-Mwesigwa, Christian F. A. Negre, Susan M. Mniszewski — “Graph Partitioning using Quantum Annealing on the D-Wave System” (2017).**  
Quantum annealing for graph partitioning.  
https://arxiv.org/abs/1705.03082

---

## 145. Witness methodology

**[P25] Jens Eisert, Fernando G. S. L. Brandao, Koenraad M. R. Audenaert — “Quantitative entanglement witnesses” (2006).**  
Witnesses can certify entanglement-related properties without full tomography.  
https://arxiv.org/abs/quant-ph/0607167

---

# Part XLV — Immediate research recommendation

## 146. What not to do next

Do **not** now implement:

```text
SemanticFactorGraph
TensorOwnershipChecker
SemanticBondDimension
QPU partitioner
Struct partial Move
destructive factorization
```

The production Struct core should finish first.

---

## 147. First future STRUCT-F research mission

When the project intentionally returns to STRUCT-F, begin with:

# `STRUCT-F0 — Aggregate Semantic Expressiveness / Nominal Foundation`

Questions, in order:

1. Which authoritative facts are actually required?
2. Is the semantic transition system equivariant under internal ValueInstance renaming?
3. What is the support bound per aggregate instance?
4. Which relations are function-like, Horn-like, affine, ordered, or genuinely general?
5. Does current Struct v0 already admit a simple exact structural theorem?
6. Which **single future feature** first breaks that tractable structure?
7. Only then: which representation/backend is appropriate?

---

## 148. Preferred first breaking features to test

In order:

```text
1. partial field Move
2. branch-correlated partial state
3. multi-root field-derived borrow
4. self-relative owner+view
5. regional borrowed capability
6. custom cleanup/destructor interactions
7. destructive owned factorization
```

This ordering is chosen because it lets the research identify exactly where complexity enters.

---

# Part XLVI — Final research constitution

## 149. Constitutional clause candidate

A concise candidate to preserve in future formal research documents:

> **Aggregate semantic relations may admit a certified factorization. Such factorization is derived from authoritative ownership, dependency, validity, cleanup, and representation facts and is never an independent source of semantic truth. Different operations may require different directional separation certificates. Absence of a complete certificate grants no operation. Struct v0 exposes no partial owned factor extraction.**

Chinese working version:

> **Aggregate 的语义关系可以存在经证明的因子分解。该分解只能由现有 ownership、dependency、validity、cleanup 与 representation 权威事实推导，不能成为独立真值来源。不同操作和方向可以要求不同的可分离性证明。缺少完整 certificate 不产生任何权限。Struct v0 不开放 partial owned factor extraction。**

---

# 150. Final verdict

The research started from a broad question:

```text
Can quantum / Tensor Network ideas make Struct innovative?
```

The answer after adversarial narrowing is:

```text
Yes, possibly —
but not by making Struct "quantum"
and not by encoding every field as a tensor.
```

The strongest surviving direction is:

```text
fresh semantic identities
+
operation-specific directed coupling
+
minimal contextual boundary behavior
+
ordered cleanup
+
proof-preserving factorized analysis
```

Tensor Networks contribute:

```text
factorization
boundary interfaces
contraction/elimination
decomposition complexity
slicing
coarse-graining
multiple representations
```

Quantum information contributes:

```text
subsystem/state/operator separation
no-cloning pressure
tractable closed subtheories
process-memory thinking
witness asymmetry
gauge/canonicalization caution
```

Programming-language and database theory contribute the harder warning:

```text
most simple versions of these ideas already exist elsewhere.
```

Therefore the DualJ research must remain narrow and theorem-driven.

The current final status is:

```text
STRUCT-F:
    RESEARCH OPEN

Struct v0 production:
    NOT BLOCKED

Novelty:
    CANDIDATE ONLY

Immediate mainline:
    FINISH STRUCT v0

After Struct v0:
    RESUME STEP 240

STRUCT-F implementation:
    DEFER UNTIL AN EXPLICIT FUTURE RESEARCH RETURN
```

The guiding principle is simple:

> **Do not add quantum complexity to Struct merely because the analogy is beautiful. Keep only the parts that produce a sharper semantic theorem, a stronger No-Go, a verifiable compiler algorithm, or a genuinely safer and more expressive aggregate capability.**
