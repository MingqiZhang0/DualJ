# DualJ Struct v0 Closure S1 — Generic Ordinary-Expression Field RHS Integration

Implementation record. Status: IMPLEMENTED, UNCOMMITTED, awaiting
independent audit.

```text
Struct v0 Closure Gate:
    PASS / RESEARCH COMPLETE

Struct v0 Closure S1:
    CODE GO — implemented (this record)
```

## 1. Architecture

ONE generic RHS-consumption lane replaces the old syntax-kind gate:

```text
clause.initializer (actual RHS node)
    -> analyzeNode (the ordinary evaluator, exactly once per clause)
    -> exactly one authoritative normal TypedValue
    -> named-source fusion (identifiers) OR temporary/value adaptation
       (literal / binary / call result / nested construction)
    -> frozen deriveRootPlaceAuthority (field TypeSemantics from the
       authoritative program type context only)
    -> frozen 5A Copy / Move kernel
    -> frozen activation / publication
```

No category-specific Struct evaluator exists: literal, binary,
call-result and nested-construction initializers are evaluated by the
SAME ordinary evaluator every other expression uses, and the
construction consumes the resulting ordinary TypedValue.

## 2. Two authority sources, one lane

- NAMED source place (identifier RHS): the frozen current-point
  authority is unchanged — lexical BindingId -> flowFactBefore(actual
  RHS) -> current Frame identity -> fusion -> deriveProvenance.
- Evaluator-owned value/temporary: adapted from the TypedValue only.
  Owned temporaries keep their existing synthetic non-lexical BindingId
  as the transfer carrier (representation firewall, Step-233 debt) with
  SourceLocalRootProvenance (read+moveOut by the frozen authority
  derivation). Borrowed values resolve their exact identity from the
  ordinary result relation and carry
  SourceCallerRetainedProvenance{Read}: Copy fields legal, Move fields
  rejected. The derived SourceBindingFlowFact is evaluator-derived
  transfer evidence — never inserted into the abstract flow lattice,
  never a lexical binding, never name resolution.

## 3. Nominal field sources + nested construction

The nominal-field deferral is removed and the REAL Frame aggregate
  graph (not an empty view) is passed to the frozen kernels. A nested
  construction publishes an ordinary value first (deferred parent
  identity, atomic publication unchanged); the enclosing field then
  consumes it through the same lane: Copy builds a recursively fresh
  graph via the frozen whole-aggregate Copy; Move adopts the SAME V
  with the re-anchoring chain (temporary carrier -> construction
  StagingId -> parent-anchored child obligation) exactly once per
  level. Outer failure after Inner succeeded retires the Inner subtree
  exactly once through the frozen failure walk + retireAggregateSubtree.

## 4. Nested-Copy delta correction (transparent notice)

The frozen Phase-4 whole-aggregate Copy kernel's createdValues emitter
  documented the law "one ValueRecord delta per fresh identity" but, for
  NESTED graphs, emitted an intermediate fresh identity twice (once as
  a child of its owner record, once as the parent of its own record),
  producing duplicate ValueRecords that violate
  isValueRegistryWellFormed. This was unreachable before S1 (nominal
  field sources were deferred). The emitter was aligned to its own
  documented law: each fresh identity is emitted exactly once (first
  occurrence). FLAT aggregate outputs are byte-identical (the 158
  Phase-4 assertions pass unchanged). This is a defect correction, not
  an identity-law change: Copy still mints fresh parents and fresh
  children recursively.

## 5. Flow analysis

The abstract clause model now analyzes the actual RHS node as an
  ordinary expression of any kind, applies the authoritative field
  type/semantics compatibility law (wrong exact type ->
  AssignmentTypeMismatch), and applies the Move transition: named
  sources mark MovedFrom exactly like assignment; evaluator-owned
  temporaries are consumed without fabricating any binding fact (the
  abstract solver never allocates concrete ValueInstanceIds).
  Divergence/abrupt effects propagate through the ordinary Effect
  machinery; declaration-order interleaving and diagnostic ownership
  are preserved.

## 6. Divergence and failure

A diverging later RHS aborts the construction; the already-activated
  prefix is cleaned through the SAME frozen failure route (Failing ->
  reverse cleanup -> CleanedFailed); the divergence propagates to the
  function result; no parent publication; no resurrection. Wrong-typed
  ordinary expressions reject with zero mutation through type authority
  (flow AssignmentTypeMismatch + evaluator field failure).

## 7. Temporary lifecycle

- Copy: the temporary stays an independent ordinary value; cleanup-free
  temporaries create zero obligations (no fake cleanup).
- Move: the exact temporary V becomes the child; its external cleanup
  carrier rehomes exactly once to the construction StagingId and then
  to the parent-anchored obligation; the temporary is never separately
  retired afterwards.

## 8. Assignment order

`p = Position(...)` still evaluates every field expression and the full
  publication BEFORE the destination is resolved/mutated (STRUCT-V0-RHS-
  ASSIGN-01).

## 9. Files changed

- lib/DualJ/Source/SourceResultProducer.cpp (generic RHS lane in
  evaluateConstruction; real aggregate-graph view; nominal Copy deltas
  applied; deduplicated aggregate provenance helper)
- lib/DualJ/Source/SourceControlFlowAnalysis.cpp (generic clause
  model; field type/semantics authority; temporary Move law)
- include/DualJ/Semantics/AggregateValueSemantics.h (nested-Copy
  createdValues emitter aligned to its documented one-per-identity law;
  flat outputs unchanged)
- unittests/DualJ/Source/Phase5B2RealSourceConstructionTest.cpp (the
  old RHS-category fixture updated to the newly authorized ordinary-
  expression RHS domain; 114 -> 124 assertions)
- unittests/DualJ/Source/StructV0ClosureS1Test.cpp (new, 302
  assertions)
- unittests/CMakeLists.txt (check-dualj-struct-v0-s1 target)

## 10. New certificates (302 assertions)

STRUCT-V0-RHS-BINDING-01, LITERAL-01/02, BINARY-01/02, CALL-01/02/03,
NESTED-01..04 (recursive Copy graph, nested Move same-V, nested
failure subtree retirement, inner-failure prefix cleanup), ORDER-01,
DIVERGE-01, TYPE-01, TEMP-01/02, FIREWALL-01 (runtime synthetic-carrier
firewall) / FIREWALL-02 (compile-time: no RHS-category discriminator),
ASSIGN-01.

## 11. Prototype status

Untouched (166 assertions). Still detail/test-only; production has no
new dependency on it.

## 12. S1-R1: borrowed result identity firewall

The R1 audit found that the S1 adapter treated
FunctionResultRelation.source as the exact result identity for EVERY
borrowed result. Frozen result semantics separate three axes: exact
value identity (sourceValue), relation category
(SameValueInstanceAs vs ViewOf), and lifetime/provenance root
(lifetimeSource). For ViewOf(Vroot), relation.source IS the
relation/lifetime root — NOT the result's exact value — and the
ordinary borrowed call-result TypedValue always carries
sourceValue == nullopt.

Corrected adapter priority:

    1. TypedValue.sourceValue (authoritative, independently present)
    2. relation.kind == SameValueInstanceAs && relation.source (the
       frozen same-value law guarantees exact identity)
    3. otherwise: exact identity UNAVAILABLE -> fail closed

ViewOf(Vroot) is never promoted to IdentityState::exact(Vroot), never
assigned to sourceValue, never copied as a substitute result. The root
remains the relation/lifetime provenance root only. Borrowed
SameValueInstanceAs keeps caller-retained Read provenance (Copy fields
legal, Move fields reject); ownership is never synthesized.

New certificates (S1 suite, 302 -> 332):

  STRUCT-V0-RHS-BORROW-SAME-01: SameValue borrowed Copy succeeds with
    exact source identity == relation source; fresh child; root
    unchanged; no MoveOut.
  STRUCT-V0-RHS-BORROW-SAME-02: SameValue borrowed Move rejects; no
    activation, no ownership/cleanup transfer, source unchanged.
  STRUCT-V0-RHS-BORROW-VIEW-01: ViewOf borrowed field consumption
    fails closed with "no exact result identity"; zero activation, zero
    mutation, zero cleanup transfer; the root is never copied as a
    substitute result.
  STRUCT-V0-RHS-BORROW-VIEW-02: the behavioral pair proves the adapter
    has no ViewOf -> exact conversion path.
  STRUCT-V0-RHS-BORROW-VIEW-03: documented UNREACHABLE/DEFERRED — no
    ordinary ViewOf result currently carries an independent Vview (the
    borrowed call-result TypedValue always has sourceValue == nullopt);
    the sourceValue-priority lane is the future seam, no Vview machinery
    invented.

Flow: the abstract solver keeps Borrowed ownership (never MoveOut for
borrowed temporaries) and fabricates no concrete identity from ViewOf;
relation categories are not added to the flow Value, and exact identity
stays out of the abstract lattice.

## 13. S1-R1: Phase-4 nested-copy direct certificates

P4-NESTED-COPY-DELTA-01 (2-level) and P4-NESTED-COPY-DELTA-02
(3-level Deep -> N -> S) directly certify the accepted correction:
every fresh identity in the copied subtree has exactly ONE ValueRecord
in createdValues; the nested intermediate is never emitted
once-as-child plus once-as-parent; one AggregateValueRecord per copied
parent; all destination identities fresh; combined source+delta world
well-formed and coherent; authoritative types preserved; storage stays
nullopt; cleanup-free copies create no fake obligations. Phase-4 suite
158 -> 226 assertions.

Provenance uniqueness: the S1 nested-Copy certificate now also asserts
every copied fresh identity carries exactly one local-root provenance
entry (no child-plus-parent duplication).
