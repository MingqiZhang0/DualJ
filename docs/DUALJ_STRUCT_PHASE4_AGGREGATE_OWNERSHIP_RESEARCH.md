# DualJ Struct Production Phase 4 — Aggregate Ownership Research

Research record. Status: research gate record FIRST, implementation only
after the gate below closes PASS.

Inputs: frozen constitution (§20–§38 of the marathon directive), Phase 3B
checkpoint `0a2b40f` (PlaceAuthority, provisional), Phase 3C checkpoint
`38d6bdb` (field read classification, provisional; `FieldReadSemantics.h`
explicitly defers child identity resolution to this phase).

Evidence classes: FROZEN INPUT, EXISTING CODE FACT, RESEARCH DERIVATION,
FUTURE / DEFERRED.

## 1. Existing integration surface (EXISTING CODE FACTS)

- `ValueInstanceId` is a bare identity; `ValueRecord { value, type,
  storage }` carries no owner, no children, no cleanup
  (`SemanticState.h:82-89`).
- `CleanupObligation { value, scope, carrier, active }` with
  `OwnerCarrier = std::variant<BindingId, StagingId>`
  (`SemanticState.h:268-278`). Registry well-formedness = at most one
  obligation per value (`SemanticState.h:280-291`). This is the existing
  "exactly one external cleanup carrier" invariant.
- Kernel style: registries in as `std::span<const T>`, deltas out as
  `std::optional<ResultStruct>`; nothing mutates in place; fresh
  `ValueInstanceId`s are always caller-minted arguments
  (`copyAssignIntoUninitialized`, `moveBindingIdentityIntoUninitialized`,
  `transferActiveCleanupCarrierForMove`, `retireActiveCleanupForOverwrite`,
  `initializeFreshValueIntoUninitializedBinding`).
- All existing assignment kernels gate on `intrinsicTypeSemantics`, which
  is `nullopt` for every nominal type: nominal values cannot pass through
  the builtin kernels. Aggregate kernels must take caller-resolved
  `TypeSemantics` (the unified `TypeUniverse::typeSemantics` /
  `SourceProgramTypeContext::typeSemantics` query) and fail closed.
- Struct AssignmentMode is ALREADY derived by the frozen rule:
  `TypeUniverse::finalizeNominalType` commits Copy iff every field is
  Copy, requiresCleanup iff any field requires cleanup
  (`TypeUniverse.h:159-179`). Zero-field nominal finalizes to
  `{Copy, false}` (tested, `TypeUniverseTest.cpp:614-617`). Phase 4
  consumes this derivation; it never re-derives mode from size, layout,
  device, or policy (FROZEN INPUT §25).
- Nothing in the layer models composite cleanup ("cleaning X cleans
  Y"). `ValueLifetimeDependency` anchors dependents to value identity,
  never to a carrier (`CleanupDomainSemantics.h:43-52`).
- The universe does not retain nominal field schema; field identity is
  `FieldId { TypeDeclarationId, FieldOrdinal }` (Phase 3A), ordinals are
  declaration positions, explicitly not offsets.

## 2. Aggregate model (RESEARCH DERIVATION from FROZEN INPUT §21-§22)

v0 representation (names not frozen, model is):

```cpp
struct AggregateChildValue {        // the Field(parentV, FieldId) carrier
  FieldId field;                    // semantic identity, never offset/index
  ValueInstanceId value;            // the child ValueInstance
  SemanticType type;                // field type (from formation schema)
  TypeSemantics semantics;          // field semantics (from formation)
};

struct AggregateValueRecord {
  ValueInstanceId value;            // the ONE parent logical ValueInstance
  SemanticType type;                // nominal aggregate type
  std::vector<AggregateChildValue> children;  // keyed by FieldId
};
```

- One aggregate = one parent `ValueInstanceId`; each logical field value
  = one child `ValueInstanceId` (FROZEN INPUT §22).
- Child identity is never byte range / address / offset / ABI slot /
  MLIR result / LLVM index: the carrier key is `FieldId`, the payload is
  a `ValueInstanceId` (FROZEN INPUT §22, §31).
- A child value MAY itself be the parent of a nested record (nested
  aggregates, §34-D). Registry well-formedness enforces: unique parents;
  unique fields per record; unique child values per record; every child
  value has AT MOST ONE owning record globally (single-owner, no
  competing parent); no cycles.
- The graph carries no storage/layout data; a logical aggregate may map
  to zero/one/many StorageObjects without any semantic change
  (FROZEN INPUT §31; P4-15/16 are representation-absence certificates).

## 3. Cleanup hierarchy (RESEARCH DERIVATION from FROZEN INPUT §26, §33)

```cpp
struct AggregateChildCleanupObligation {
  ValueInstanceId child;
  ValueInstanceId parent;   // owning aggregate value identity
  bool active;
};
```

- The parent's EXTERNAL obligation stays in the existing
  `CleanupObligation` registry with the existing `OwnerCarrier`
  (BindingId/StagingId) — the parent external carrier is the only
  externally transferable unit (FROZEN INPUT §33).
- Children have NO external carrier. Their obligation is anchored to the
  parent VALUE IDENTITY, which Move never changes — so a whole Move
  needs no child-obligation action at all, and no child can
  independently escape as an owner in v0 (no kernel moves or retires a
  child obligation except whole-aggregate retirement).
- A child obligation exists IFF the field's `TypeSemantics.requiresCleanup`;
  an external parent obligation exists IFF the aggregate's
  `TypeSemantics.requiresCleanup` (FROZEN INPUT §26: composite record
  only when actually required; empty/trivial structs stay clean).
- Discharge: whole-aggregate retirement retires the external obligation
  (existing `retireActiveCleanupForOverwrite` shape) AND every active
  descendant child obligation exactly once; an already-inactive child
  obligation fails closed (double-cleanup witness); a missing or
  unexpected obligation fails closed (fake-cleanup witness).
- This preserves the frozen invariant exactly: one external carrier per
  owned value, child obligations live exactly once inside the aggregate
  hierarchy, no double cleanup, no competing owner.

## 4. Whole Move (RESEARCH DERIVATION from FROZEN INPUT §23, §27)

Whole Move = carrier transfer only:

- SAME parent `ValueInstanceId`, SAME children, SAME graph records —
  the kernel returns no graph delta because there is none.
- Source binding: `Uninitialized` + `IdentityState::none()` +
  `MovedFrom` diagnostic (same transition shape as
  `moveBindingIdentityIntoUninitialized`, but gated on caller-resolved
  aggregate `TypeSemantics` with `assignmentMode == Move` instead of the
  builtin-only intrinsic query).
- External cleanup carrier transfers BindingId → BindingId via the
  existing `transferActiveCleanupCarrierForMove` law (active, matching
  carrier, same scope, same value).
- After Move the old Binding place cannot reacquire the value
  (Uninitialized; P4-07). Already-existing child borrows are anchored
  to child value identity and are unaffected by carrier change —
  existing lifetime law, not redesigned here (FROZEN INPUT §23; §34-H).
- No partial move: there is no child availability state, no moved-child
  flag, no hole; MoveOut of a field is unrepresentable (3B firewall +
  3C classification has no Move realization). P4-08 certificate:
  attempting the aggregate Move kernel on a non-aggregate (child) value
  fails closed.

## 5. Whole Copy (RESEARCH DERIVATION from FROZEN INPUT §24)

Whole Copy = fresh graph, recursively:

- Gate: caller-resolved aggregate `TypeSemantics.assignmentMode == Copy`
  (a struct containing a Move field is Move — Copy fails closed; P4-05).
- Fresh parent `ValueInstanceId` (caller-minted), fresh child
  `ValueInstanceId`s (caller-minted via a mint callback, each checked
  fresh against the existing graph and the already-minted set),
  recursively for nested aggregate children (whose own records are found
  in the registry by child identity and must themselves be Copy —
  contradiction with the claimed aggregate mode fails closed).
- Semantic Copy, not memcpy/clone/ABI copy: the source graph is
  untouched; no identity is shared between source and copy
  (FROZEN INPUT §24; §34-E).
- Copy installs fresh child cleanup obligations (for requiresCleanup
  fields) parented to the fresh parents — the copy is an independent
  ownership hierarchy.
- Field Read after whole Copy observes the COPIED child:
  `findAggregateChild(copyParent, field) != findAggregateChild(
  sourceParent, field)` (§34-G; composed with 3C's classification).

## 6. Formation primitive (boundary: FROZEN INPUT §29)

Construction is the NEXT phase. Phase 4 defines only the data-structure
population primitive construction will later call:

`formAggregateValue(schema, type, parent, children)` validates the
schema (single owner declaration, dense ordinals 0..n-1, unique fields),
requires a nominal type, checks child count/uniqueness/self-exclusion,
and emits the record plus child obligations for requiresCleanup fields.
No constructor syntax, no staged initialization, no ConstructionDomain,
no failure rollback (FUTURE / DEFERRED).

## 7. Child lookup (3C seam)

`findAggregateChild(registry, parentV, FieldId) -> optional<
ValueInstanceId>` resolves the conceptual `Field(parentV, FieldId)`
carrier of Phase 3C. Wrong-owner or bogus-ordinal FieldId and unknown
parent fail closed (§34-K; P4-14). Observation/borrow pinning to the
child identity uses existing lifetime machinery later; escaping field
views remain FENCED (FROZEN INPUT §13.5, §36).

## 8. Adversarial closure (§34)

A. Empty struct: distinct parent V, zero children, Copy (vacuous),
   no cleanup obligations at all. B. Copy-scalar struct: parent +
   children, no obligations. C. One Move field: aggregate Move;
   cleanup iff the field requires it; external parent obligation +
   one child obligation. D. Nested: child value is the inner record's
   parent; recursion in Copy, identity preservation in Move. E. Copy:
   all identities fresh, source intact. F. Move: carrier transfer only.
   G. Read-after-Copy observes the copied child identity. H. Read-before-
   Move: borrow anchors to unchanged child identity; old binding dead.
   I. Retirement discharges the subtree exactly once, fail-closed on
   double/fake. J. No-cleanup aggregate: zero obligations, retirement
   is a verified no-op. K. Foreign FieldId: nullopt everywhere.
   L. Layout change: graph untouched — no layout input exists.

## 9. Replacement compatibility (FROZEN INPUT §28)

The graph supports the frozen future direction (parent V preserved, old
child retired once, new child installed under the same FieldId) without
any partial-move state: children carry no availability/move flags
(compile-time certified). `s.field = rhs` execution is NOT implemented
(FUTURE / DEFERRED).

## 10. Deferred (explicitly NOT this phase)

Construction/failure semantics; field replacement execution; callable
field boundary; escaping field views; partial move; self-relative
aggregates (FROZEN INPUT §30); destructuring; equality/hash/order;
generics surface; Step240 runtime nominal E2E; policy/layout lowering.

## 11. Research gate

All §34 questions closed; model consistent with frozen inputs and with
existing kernel style (span-in/delta-out, caller-minted identities,
fail-closed); no STOP-listed file needs modification (no parser,
TypeUniverse identity, Phase3A FieldId, Place, callable, control-flow,
policy, or Step240 changes); integration extends SemanticState
capabilities only by ADDING a sibling header.

```text
Phase 4 Research:
    PASS
```
