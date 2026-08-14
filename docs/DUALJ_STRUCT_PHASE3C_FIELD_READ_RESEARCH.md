# DualJ Struct Production Phase 3C — Field Read Research

Research record. Status: research gate record FIRST, implementation only
after the gate below closes PASS.

Inputs: frozen constitution (formula authority, identity separation,
type-vs-authority firewall, Place model, Field MoveOut firewall, frozen
projection authority, Mutate firewall, fail-closed unknown), Phase 3A
(FieldId/FieldPath/projection validator), Phase 3B checkpoint
`0a2b40f` (PlaceAuthority + provenance, provisional freeze candidate).

Evidence classes used below: FROZEN INPUT, EXISTING CODE FACT,
RESEARCH DERIVATION, FUTURE / DEFERRED.

## 1. Scope and hard boundary

Phase 3C is narrowly: reading / observing a field place under the frozen
Place + authority model (FROZEN INPUT).

Phase 3C is NOT: field mutation, field replacement, partial move,
aggregate construction, aggregate ownership implementation, callable
field Consume, escaping field View, Step240 E2E (FROZEN INPUT).

## 2. Existing kernels inspected (one dependency layer)

EXISTING CODE FACTS:

- `semantics::ValueInstanceId` is a bare identity
  (`SemanticTypes.h:100,108`); `ValueRecord { value, type, storage }`
  (`SemanticState.h:82-89`) carries no owner, no children, no cleanup.
- No read kernel produces a value. Reads are legality classifications
  (`classifyBindingUse`, `SemanticState.h:908-943`); "read to produce"
  exists only as the source side of the Copy/Move assignment kernels.
- Copy kernel (`copyAssignIntoUninitialized`, `SemanticState.h:124-188`):
  source binding and source ValueRecord untouched; destination gets a
  FRESH caller-minted `ValueInstanceId`. This is the existing exact
  meaning of "owned extraction by Copy".
- Move kernel (`moveBindingIdentityIntoUninitialized`,
  `SemanticState.h:200-266`): SAME `ValueInstanceId` transfers; source
  becomes `Uninitialized` + `MovedFrom`. This is whole-value extraction.
- All `SemanticState.h` kernels resolve type semantics via
  `intrinsicTypeSemantics`, which returns `nullopt` for EVERY nominal
  type (`SemanticTypes.h:388-394`): the existing kernels are
  builtin-only. The unified fail-closed query for this program is
  `SourceProgramTypeContext::typeSemantics(SemanticType)`
  (`SourceProgramTypeContext.h:139-147` → `TypeUniverse::typeSemantics`,
  `TypeUniverse.h:195-205`): builtin intrinsically, nominal via
  finalized derived semantics; unknown/foreign/unresolved → `nullopt`,
  never a guessed Copy.
- Borrowed/observed relations exist only at function-result granularity:
  `FunctionResultRelation::viewOf(ValueInstanceId)` +
  `FunctionResultOwnership::Borrowed` (`FunctionResultEvidence.h:16-19,
  79-118`); `ValueLifetimeDependency { dependent, source, ... }`
  (`CleanupDomainSemantics.h:43-52`) anchors a dependent to a semantic
  value identity, never a carrier.
- Source-layer binding read (`analyzeIdentifier`,
  `SourceControlFlowAnalysis.cpp:552-608`) NEVER mutates the
  environment; availability invalidation happens only at transfer sites
  (assignment/return/consume), always on whole `BindingId`s. No
  field-level transfer site exists or can be expressed.
- There is NO aggregate/child value representation anywhere: no parent
  → child `ValueInstanceId` containment, no field observation record.
  `Place` is deliberately ephemeral and locator-only (`Place.h:102-126`).
- There is NO field-access surface syntax: no Dot token, no syntax kind,
  no lexical use kind (`SourceSyntax.h:32-76,143-167`;
  `SourceLexicalResolution.h:46-54`). Parser grammar is an architecture
  boundary: adding `s.field` syntax is OUT of Phase 3C.
- Result staging distinguishes Borrowed vs Owned via
  `TransferKind { Unit, Copy, Move, Borrow, Unknown }` and
  `FunctionResultOwnership { Owned, Borrowed }`
  (`SourceResultProducer.cpp:290-301`).

## 3. Field read ontology (closed)

The five notions the phase must distinguish (FROZEN INPUT §12):

- **Read** — the L2 authority axis (`PlaceAuthority.read`). It is a
  ceiling, not an operation.
- **Copy extraction** — an owned result realized as a FRESH
  `ValueInstanceId`, source value unchanged. Existing-law precedent:
  the Copy kernel.
- **Borrow/view observation** — a non-owning relation to the SAME
  logical child value; no new identity, no ownership, no cleanup
  obligation. Existing-law precedent shape: `viewOf` /
  `ValueLifetimeDependency` (result granularity; reused here as the
  conceptual shape only, not plumbed).
- **Owned result** — a result the receiver may treat as its own value
  (identity fresh for Copy; identity-transferred for Move).
- **ValueInstance identity** — the `ValueInstanceId` a fact/record
  refers to; identity is never minted by an observation.

RESEARCH DERIVATION (from frozen inputs + existing kernels):

1. A field read requires `PlaceAuthority.read == true`; everything else
   fails closed (FROZEN INPUT §13.1).
2. Field MoveOut is unconditionally false for any non-empty FieldPath
   (FROZEN INPUT §2.5, §2.6). Therefore a field read can NEVER be
   realized as a Move extraction: Move extraction of a child would be
   exactly a partial move of the parent, which is unrepresentable
   (no moved-field bitmap, no availability vector, no holes).
3. For a Copy-semantic field type, owned extraction MAY be realized as
   a fresh Copy ValueInstance — this matches the existing Copy kernel
   law exactly (source untouched, fresh identity), so it is the only
   owned-extraction form consistent with existing expression/value
   semantics (FROZEN INPUT §13.3).
4. For a Move-semantic field type, plain field Read must NOT secretly
   extract ownership (FROZEN INPUT §13.4). Owned extraction is
   therefore UNAVAILABLE; the only legal realization is a non-owning
   observation (borrowed relation to the child value). This is the v0
   law. Rationale: the only existing owned-extraction-with-source-
   preservation form is Copy; the only Move form invalidates the
   source, which the Field MoveOut firewall forbids. No third form may
   be invented (Unknown grants no permission, §2.8).
5. Field Read itself (the observation) never moves, mutates, replaces,
   or retires anything (FROZEN INPUT §13.2). It consumes authority and
   type semantics only.

## 4. Root/field availability interaction (closed)

L2 (this phase): the authority gate only. L3 — availability,
moved-from, borrow/dependency conflicts, type operation law — stays in
the existing kernels on the ROOT binding fact (`classifyBindingUse`,
`analyzeIdentifier`; InitState/absentCauses), which operate on whole
bindings and are untouched (FROZEN INPUT §13.1; EXISTING CODE FACT §2).
Whole-aggregate availability remains complete/unavailable at v0
granularity; a field read adds no per-field availability state
(FROZEN INPUT §2.5).

## 5. ValueInstance relation (closed for v0)

Phase 3C does NOT create the aggregate ValueInstance graph (that is
Phase 4, FROZEN INPUT §20-21). Consequently the field read substrate
classifies the read and its result kind WITHOUT resolving a concrete
child `ValueInstanceId`:

- The child value is conceptually `Field(parentV, FieldId)` where
  `parentV` is the root binding's current `ValueInstanceId` at
  execution time (FROZEN INPUT §21). Resolution of that identity is
  Phase 4.
- A Copy extraction result is a fresh `ValueInstanceId` minted by the
  eventual executor (precedent: caller-minted `freshValue` in the Copy
  kernel); the Phase 3C classification only certifies that this
  realization is legal for the field's type semantics.
- A borrowed observation creates NO identity and NO cleanup obligation;
  the parent's single cleanup carrier is unaffected (existing
  uniqueness invariant `isCleanupRegistryWellFormed`,
  `SemanticState.h:280-291`, preserved by non-participation).

## 6. Representation firewall (closed)

Field semantic identity is `FieldId` (`{TypeDeclarationId owner,
FieldOrdinal ordinal}`), explicitly NOT an offset/ABI slot/MLIR/LLVM
index (`SemanticTypes.h:256-292`) (FROZEN INPUT §14). The field read
substrate consumes: the validated `Place`, the derived
`PlaceAuthority`, and the field terminal type's `TypeSemantics`
resolved through `SourceProgramTypeContext::typeSemantics`. It has no
access to, and no representation for, layout, offset, storage,
topology, or policy. Two different fields of the same type classify
identically; the classification cannot observe declaration order
except through the FieldId validation already frozen in Phase 3A.

## 7. Callable compatibility seam (closed)

FROZEN INPUT §13.6: Read field — legal in principle (this phase's
classification); Mutate field — authority may exist (`mutate' =
parent.mutate`) but execution is later; Consume field — REJECTED
because Field MoveOut = false. No callable field plumbing is
implemented; the classification result simply has no Consume/MoveOut
form, so any future callable consume of a field place fails closed at
this substrate.

## 8. Implementation boundary (closed)

Allowed (per marathon §17), and sufficient:

- Pure semantics query: classify a field read from
  `PlaceAuthority` + field `TypeSemantics`
  (`include/DualJ/Semantics/FieldReadSemantics.h`).
- Source adapter: derive authority (Phase 3B), validate path (Phase
  3A), resolve terminal field type + type semantics (existing context
  queries), fold to the pure classification
  (`include/DualJ/Source/SourceFieldRead.h`).
- Tests (`unittests/DualJ/Source/Phase3CFieldReadTest.cpp`) + target
  registration.

Forbidden and absent by construction: mutation/replacement execution,
MoveOut of a field, aggregate construction/ownership, callable field
wiring, escaping View, partial move, runtime layout, parser syntax.

The substrate is a CLASSIFICATION (what a read of this field place may
legally be realized as), not an executor: no `ValueInstanceId` is
minted, no registry is mutated, no observation record is created. This
is exactly the "semantic substrate needed for field Read" and nothing
more.

## 9. Research gate

All questions closed; no contradiction with frozen inputs or existing
kernels found; one dependency layer inspected; no scope expansion
required (no parser, TypeUniverse, Phase3A, Place, callable,
control-flow, policy, or Step240 edits needed).

```text
Phase 3C Research:
    PASS
```
