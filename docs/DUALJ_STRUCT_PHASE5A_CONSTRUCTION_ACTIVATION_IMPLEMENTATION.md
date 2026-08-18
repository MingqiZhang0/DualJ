# DualJ Struct Phase 5A — Construction / Activation / Failure Cleanup Implementation Note

Status: IMPLEMENTED, UNCOMMITTED, awaiting independent adversarial review.
Scope: Phase 5A only — construction state, field activation, cleanup
carrier transfer into the construction StagingId, reverse failure
cleanup. No finalization/publication (Phase 5B).

## 1. Frozen inputs

- `docs/DUALJ_STRUCT_CONSTRUCTION_FAILURE_RESEARCH.md` — PASS /
  ARCHITECTURE CLOSED; CF-R1 Deferred Parent Identity CLOSED (checkpoint
  commit `81e4653`, "Freeze Struct construction and failure semantics").
- Phase 4 aggregate ownership — PASS / FROZEN / CHECKPOINTED
  (`0df5b8d`, "Harden Struct aggregate ownership evidence").

Embodied frozen laws: deferred parent identity (no parent
`ValueInstanceId` exists during `Constructing`); source declaration
order evaluate → activate; single auditable activation point; child
publication precondition (a field cannot become Active unless the
child's authoritative `ValueRecord` already exists with the
authoritative field type); cleanup-carrier transfer into the
construction `StagingId`; reverse exactly-once failure cleanup;
external side-effect non-rollback; Consume non-resurrection; nested
aggregate cleanup via the frozen subtree kernel; authority only from
`SourceProgramTypeContext`; representation firewall.

## 2. Implemented state

`include/DualJ/Semantics/AggregateConstructionSemantics.h`:

- `enum class AggregateConstructionPhase { Constructing, Failing,
  CleanedFailed, CompleteUnpublished, Published }` — the complete
  five-value frozen machine (brief option A); Phase 5A implements only
  `Constructing → Failing → CleanedFailed`. `CompleteUnpublished` /
  `Published` have no incoming transition in this slice.
- `enum class AggregateConstructionFailureKind` — bounded failure
  evidence: `InvalidConstructionState`, `NoRemainingField`,
  `MissingChildValueRecord`, `ChildTypeMismatch`,
  `ChildAggregateIncoherent`, `DuplicateChildIdentity`,
  `CleanupOwnershipUnavailable`, `CleanupStateMalformed`.
- `struct AggregateFieldActivation { FieldId field; ValueInstanceId
  child; bool cleanupCarried; }`.
- `struct AggregateConstructionState { phase; SemanticType targetType;
  StagingId staging; std::optional<AggregateConstructionFailureKind>
  failure; std::vector<AggregateFieldActivation> activations; }`.
  **No parent member of any kind** (compile-time asserted in tests).

## 3. Cleanup carrier decision

Preflight verdict: no existing helper expresses the transition.
`transferActiveCleanupCarrierForMove` / `retireActiveCleanupForOverwrite`
(`SemanticState.h:293/:349`) are BindingId→BindingId /
BindingId-carrier only; `moveAndRehomeCleanupResponsibility`
(`CleanupDomainSemantics.h:264`) requires lexical scope/binding-domain
facts a construction `StagingId` does not possess. No frozen file was
modified. Two narrow primitives were added inside the new construction
header (`namespace detail`):

- `rehomeActiveCleanupToStaging(cleanupRegistry, value,
  destinationStaging)` — finds the unique active obligation for `value`
  from the registry itself (no caller-asserted source carrier), rejects
  missing/inactive/already-staging-carried (double-activation witness),
  changes only the carrier. No second obligation, no zero-owner state.
- `retireActiveCleanupFromStaging(cleanupRegistry, value, staging)` —
  requires the current carrier to be exactly this domain's `StagingId`;
  flips only `active` to false. Anything else fails closed as an
  internal semantic inconsistency.

No broad arbitrary `OwnerCarrier → OwnerCarrier` transfer API exists.

## 4. Activation API

L0 (`dualj::semantics::detail`):

```cpp
std::optional<AggregateConstructionState>
beginAggregateConstruction(SemanticType targetType, StagingId staging);

std::optional<AggregateFieldActivationResult>
activateNextAggregateField(
    const AggregateConstructionState& state,
    std::span<const AggregateFieldSchema> schema,   // L0 trusted evidence
    std::span<const ValueRecord> valueRegistry,
    std::span<const CleanupObligation> cleanupRegistry,
    std::span<const AggregateValueRecord> aggregateRegistry,
    ValueInstanceId child);
```

L1 (`dualj::source`, `include/DualJ/Source/SourceAggregateConstruction.h`):

```cpp
std::optional<semantics::AggregateConstructionState>
beginAggregateConstruction(const SourceProgramTypeContext&,
                           SemanticType targetType, StagingId);

std::optional<semantics::detail::AggregateFieldActivationResult>
activateNextAggregateField(const SourceProgramTypeContext&,
                           std::span<const ValueRecord>,
                           std::span<const CleanupObligation>,
                           std::span<const AggregateValueRecord>,
                           const AggregateConstructionState&,
                           ValueInstanceId child);
```

Properties:

- Authority: the next field is `schema[activations.size()]`; the schema
  is derived inside the L1 wrapper via
  `deriveAuthoritativeAggregateSchema(context, state.targetType)`. The
  production API has **no** FieldId/ordinal, SemanticType, TypeSemantics,
  or cleanupRequired parameter.
- ValueRecord precondition: `findValueRecord(child)` must exist and
  `record.type == authoritative field type`; a nominal child must have
  its `AggregateValueRecord` present, with registry-wide runtime
  validity (`isAggregateRegistryWellFormed` + `TypeCoherent` +
  `ValueRegistryCoherent`; L1 additionally
  `isAggregateRegistryAuthoritativelyConsistent`).
- Cleanup handoff: cleanup-required field → rehome FIRST, append
  activation record only on success; cleanup-free field → any existing
  obligation for the child is contradictory state and rejects.
- Atomicity: kernels are pure delta functions over const spans; any
  failure returns `std::nullopt` and the caller's state and registries
  are untouched.
- Duplicate firewall: a child already in the activation list rejects;
  activation beyond the schema count rejects; any phase other than
  `Constructing` rejects.

## 5. Failure cleanup API

```cpp
std::optional<AggregateConstructionState>
enterAggregateConstructionFailure(const AggregateConstructionState&,
                                  AggregateConstructionFailureKind);

std::optional<AggregateConstructionFailureCleanup>
cleanupFailedAggregateConstruction(
    std::span<const ValueRecord>, std::span<const CleanupObligation>,
    std::span<const AggregateChildCleanupObligation>,
    std::span<const AggregateValueRecord>,
    const AggregateConstructionState&);   // phase must be Failing
```

Reverse-order law: activations are walked last-to-first; each
cleanup-carried child's external obligation (still carried by this
domain's `StagingId`, verified) is retired exactly once; a nominal
child's whole subtree is retired recursively exactly once via the frozen
`detail::retireAggregateSubtree`. The returned `cleanupTrace` is a
bounded, non-authoritative order witness (research-sanctioned) so tests
observe reverse order directly. `CleanedFailed` is terminal: a second
cleanup call, a second failure entry, or any later activation rejects.
Failure cleanup creates no parent artifacts and takes no binding facts —
a moved-from source cannot be resurrected through it.

## 6. Tests

- `unittests/DualJ/Semantics/Phase5AConstructionActivationTest.cpp` —
  28 test functions, 185 assertions: 5A-S02/S05/S06/S07, 5A-A01..A12,
  5A-C01..C12, 5A-F01..F12 (L0), plus compile-time firewalls (no parent
  member, no storage/offset member, no binding/record member on the
  cleanup result).
- `unittests/DualJ/Source/Phase5AConstructionAuthorityTest.cpp` —
  11 test functions, 57 assertions: 5A-S01/S03/S04/S05, 5A-A03,
  5A-X01..X07 (L1 authority attacks: forged FieldId impossible by API
  shape, forged type/semantics/cleanup-flag rejected, foreign universe
  and foreign same-name domain rejected, storage irrelevance).
- Optional-safety discipline: every optional dereference is guarded by
  `if (!expect(x.has_value())) return false;`.

## 7. Regression

- Phase 4 ownership: 158 assertions PASS (unchanged).
- Phase 4A evidence: 132 assertions PASS (unchanged).
- Full unit suite: 23/23 in `build`, 23/23 in `build-linux`
  (21 previous + 2 new Phase 5A binaries).
- lit: 11 discovered, 10 passed, 1 unsupported (unchanged).

## 8. Deferred Phase 5B seams

Deliberately absent from this slice: final parent candidate proposal
and freshness validation, the Finalization Barrier transition,
`CompleteUnpublished`, atomic parent publication (parent `ValueRecord`
+ `AggregateValueRecord` via `formAggregateValue` for the current
construction), child obligation re-anchoring from the construction
`StagingId` to parent-anchored obligations, the parent's external
cleanup obligation, destination Binding initialization, and the nested
constructor result target question (how a nested constructor expression
returns a published owned value without an ordinary user-visible
destination Binding — noted for Phase 5B / source-adapter review;
Phase 5A adopts an already-published owned child regardless of which
carrier currently holds its obligation, so this question does not block
5A).

## Phase 5A.1 — Prepared Child Evidence Closure

External-review blocker P5A-B1: the original L1 activation API accepted a
bare `ValueInstanceId child`. That proved "V exists and has the right
type" but not "V was legally prepared for THIS field under the field's
authoritative Copy/Move semantics". Two counterexamples closed here:

- **Copy alias attack**: a Copy field (e.g. `x: Int64`) could adopt the
  source value V7 itself, because V7 exists and its type matches. Frozen
  initial-install Copy law requires a FRESH copied ValueInstance with the
  source unchanged; type match is not Copy evidence.
- **Move carrier theft**: activation could locate V42's obligation and
  re-carrier it to the construction StagingId while the source binding x
  remained `Initialized(V42)` — finding the carrier is not permission to
  take it, and carrier possession is not proof of a legal ownership
  transfer.

### Existing-evidence audit (PE-A1..A5)

- PE-A1: `CopyAssignmentResult.createdValue` (`SemanticState.h:115-188`,
  builtin copy, binding-destination) and `detail::AggregateCopyResult
  {records, createdValues, childObligations}`
  (`AggregateValueSemantics.h:356-360`, binding-free aggregate copy)
  prove fresh-copy creation — by executing the producing kernel, whose
  freshness checks reject collisions.
- PE-A2: `MoveBindingResult` (`SemanticState.h:190-266`) proves a source
  binding became `Uninitialized`/`none()` with a `MovedFrom` diagnostic
  while the same identity moved — but only binding→binding.
  `AggregateMoveResult` is the aggregate analog, likewise
  binding-targeted.
- PE-A3: `OwnedResultStagingState` + its four transitions
  (`OwnedFunctionResultStaging.h`) prove an owned staged result has a
  legitimate carrier — the future staged-temporary lane's evidence.
- PE-A4: all of the above are plain aggregates — data snapshots. Their
  authority comes from the kernel that produced them, not from the type.
  A standalone "evidence object" passed across an API boundary would
  itself be caller-constructible and would merely rename the hole.
- PE-A5: YES — the seam closes by composing existing producer results
  inside fused operations, with no parallel ownership system.

### Chosen architecture (R1..R8)

- R1 (missing fact): a bare id carries no proof that the field's
  authoritative preparation (fresh Copy / ownership-surrendering Move)
  actually happened.
- R2 (minimum evidence): none as an object — the design FUSES
  preparation with activation (research §19 allows this), so the
  evidence never exists as a forgeable artifact. The L1 operations
  themselves perform/verify the preparation.
- R3 (Copy proof): the actual frozen producer runs inside the operation
  — `source::copyAggregateValue` for a nominal child, or the builtin
  fresh-value step mirroring `copyAssignIntoUninitialized`'s
  `createdValue` law (`isFreshValueInstanceId` +
  `detail::isFreshInAggregateGraph` validation of the mint proposal).
  The child id is the validated fresh identity; `child != source` is a
  consequence, not the proof.
- R4 (Move proof): the child id is DERIVED from the source binding's
  exact identity; the source must be `Initialized(exact V)` with the
  authoritative field type, and — for cleanup-requiring fields — the
  unique active obligation for V must currently be carried by THAT
  binding. The result is one atomic delta: `sourceAfter` = MovedFrom +
  diagnostic, `rehomedCleanup` carrier = construction StagingId,
  activation appended. No intermediate state (source moved-from but
  still owning, or construction owning while source usable) is
  representable in the result.
- R5 (Consume): at the expression boundary Consume IS this Move lane —
  same identity transfer, same source transition; non-resurrection is
  preserved because failure cleanup takes no binding facts.
- R6 (future temporaries): the staged lane (owned temporary evidenced by
  `OwnedResultStagingState`, e.g. a future nested constructor result) is
  DEFERRED to Phase 5B / source-evaluator integration. There is no
  fallback: no production path trusts "bare child + arbitrary current
  StagingId carrier" (tested:
  `moveRejectsStagingCarriedWhileSourceInitialized`).
- R7 (cleanup helpers): the narrow primitives remain in `detail`,
  renamed/re-documented as `ensureActiveCleanupOwnedByStaging` (accepts
  an obligation already carried by THIS staging — the fresh-Copy-root
  case created by the fused Copy lane) and
  `retireActiveCleanupFromStaging` (unchanged). They are carrier
  mechanics, reachable at production only through the fused lanes; the
  ownership proof happens before them. No broad OwnerCarrier→OwnerCarrier
  API exists.
- R8 (frozen files): NO frozen Phase 4/common file was modified
  (`AggregateValueSemantics.h`, `SourceAggregateSemantics.h`,
  `SemanticState.h`, `CleanupDomainSemantics.h` all untouched).

### Why the evidence cannot be caller-forged

There is no evidence type to construct. The production API surface for
activation is exactly two functions; both take only `(context,
registries, state, source-descriptor)` where the source-descriptor is
either a lookup-only value id (Copy reads; it grants no ownership) or a
source `BindingFact` whose ownership is verified against the cleanup
registry inside the operation. Tying to construction/field is
structural: the ordinal is `state.activations.size()`, the staging is
`state.staging`, the mode is `context.typeSemantics` of the
authoritative field type. Replay, wrong-field, and wrong-construction
attacks are inexpressible rather than filtered (a compile-time
static_assert proves no raw-id production overload exists).

### Atomicity

Both lanes are pure delta functions: every check runs before any result
is assembled; on failure `std::nullopt` and the caller's state,
registries, and source binding are byte-identical. The Move result
bundles `{state', child, sourceAfter, sourceDiagnostic,
rehomedCleanup}`; the Copy result bundles `{state', child,
createdValues, createdRecords, createdChildObligations,
createdExternalCleanup}` — each applied by the caller as one logical
transition.

### P5A-T1 fixture correction

Removed unchecked dereferences:

- L0 fixture: was 10 `*universe.canonicalInstance(...)` + 10
  `*universe.finalizeNominalType(...)` dereferences in member
  initializers. Now `createFixture() -> std::optional<Fixture>` with
  every step checked (`if (!instE || ...) return std::nullopt;`); the
  fixture holds plain value members (the id types are pure values; the
  `TypeUniverse` is local to the factory). Every test begins with
  `if (!expect(fixture.has_value())) return false;`.
- L1 fixture: `typeOf(name)` now returns `std::optional<SemanticType>`
  (no `desc(name)->instance` deref); all call sites guard. Descriptor
  pointers (`desc("B")`, `desc("M")`, `desc("N")`, `desc("P")`,
  `findNominalType`) are guarded before use.
- The `if (!expect(x.has_value())) return false;` guard idiom covers
  every optional/pointer dereference in both test files; a recording-only
  `expect` is never the last check before a dereference.

### New tests (5A.1)

L0 (216 assertions, was 185): fixture factory conversion;
`stagingPreownedValueAcceptedAtDetail` replaces
`alreadyStagingCarriedRejected` to match the documented ensure semantics
(preowned fresh-Copy root accepted; duplicate firewall still rejects
re-activation).

L1 (189 assertions, was 59): raw-id absence static_assert;
P5A1-COPY-01..10 (fresh child installs, order forced, type mismatch,
mint collision, aggregate fresh graph, per-construction preparation,
no mode/cleanup authority, source unchanged); P5A1-MOVE-01..12 (atomic
transition, staging-carried-while-initialized reject, wrong/missing
carrier, unknown value, wrong binding type, moved-from source, schema
exhaustion, replay reject, failure keeps source MovedFrom);
P5A1-MODE-01/02/03/04/05 (lane mismatches reject; no caller mode or
cleanup authority; foreign domain rejects); P5A1-STAGE-D01 (no
bare-id/staging fallback — structural static_assert plus the behavioral
staging-carrier rejection).

### Regression after 5A.1

- Phase 5A activation: 216 assertions PASS (>= 185).
- Phase 5A authority: 189 assertions PASS (>= 59).
- Phase 4 ownership: 158 PASS; Phase 4A evidence: 132 PASS (unchanged).
- Full unit suites: 23/23 `build`, 23/23 `build-linux`.
- lit: 11 discovered, 10 passed, 1 unsupported (unchanged).

---

## Phase 5A.2 — Canonical Source / Cleanup Domain Authority Closure

Status: corrective implementation complete, pending narrow independent
re-review. Corrective delta: 0 added, 3 modified
(`include/DualJ/Source/SourceAggregateConstruction.h`,
`unittests/DualJ/Source/Phase5AConstructionAuthorityTest.cpp`, this
record).

### 1. P5A-B2 counterexample

The Move lane accepted `const BindingFact& source` — a detached,
caller-supplied snapshot. "BindingId{5}, MoveType, Initialized,
exact(V20)" could be asserted by the caller without any proof that this
is the canonical flow state of BindingId{5}, or that the root's
ownership disposition actually permits MoveOut. Cleanup-carrier
coincidence was never permission.

### 2. Canonical source authority audit

Existing frozen authority (unchanged, reused): `SourceBindingFlowFact`
(one fact coupling `DataflowBindingFact{BindingId, SemanticType, ...}`
+ ownership attachment), positively discriminated `SourceRootProvenance`
(`SourceLocalRootProvenance` / `SourceCallerRetainedProvenance{access}`),
and `deriveRootPlaceAuthority` (frozen place-authority derivation).
MoveOut authority is derived from these — never from a detached fact.

### 3. Chosen Move authority path

```text
SourceBindingFlowFact + SourceRootProvenance
        -> deriveRootPlaceAuthority
        -> require read == true && moveOut == true
        -> derive exact child V from the authoritative core
        -> prove cleanup carrier == source binding
        -> atomic Move + activation result
```

### 4. Why cleanup carrier alone is not Move permission

Carrying the obligation proves cleanup ownership for a cleanup-requiring
field; it says nothing about the root's semantic transfer permission
(borrowed, MaybeOwned, and caller-retained Read/Mutate roots can never
MoveOut, whatever their carrier state).

### 5. P5A-B3 counterexample

The Copy lane accepted a bare `CleanupScopeId cleanupScope` caller
parameter and minted the fresh child's obligation into it. A cleanup
scope is cleanup-domain authority, not a caller-supplied number.

### 6. Cleanup-domain authority audit (CD-A1..A4)

- CD-A1: authoritative scope facts exist only in STATIC form:
  `CleanupScopeSemantic` (lexical scope tree) and
  `BindingCleanupDomain` (binding -> scope) with
  `cleanupDomainForBinding`; the source producer keeps one internal
  scope for its own execution state.
- CD-A2: that authority is lexical/binding-scoped, not construction
  staging-scoped.
- CD-A3: the Copy lane therefore CANNOT authoritatively derive the
  fresh child's scope today — no construction-domain -> cleanup-scope
  fact exists.
- CD-A4: minimal correct fallback = fail closed (see 7).

### 7. Cleanup-requiring Copy: SAFELY DEFERRED

The production Copy lane no longer accepts any CleanupScopeId input and
returns nullopt for a cleanup-requiring field rather than minting a
guessed, borrowed, or default scope. Cleanup-free Copy fields remain
fully supported (no obligation, no scope). In current v0 formation this
branch is additionally unreachable (every cleanup-requiring field type
is Move-mode), but it stays defensively fail-closed. The Move lane is
unaffected: it rehomes an EXISTING obligation and preserves that
obligation's scope — it never mints one.

### 8. COPY-05 old false claim

The old test claimed two constructions over the same stale registry
snapshot with the same mint proposal yield "two DISTINCT fresh
children"; in fact both succeed with the same child id — freshness is
enforced by the committed registry, never by construction identity.

### 9. New sequential test

`copySequentialFreshness` (P5A2-COPY-SEQ-01..05): A proposes V100 and
succeeds; A's publication delta is applied to the world snapshot; B
proposes V100 against the committed world and is rejected fail-closed
(no retry loop); B proposes V101 and succeeds; A.child != B.child.

### 10. Regression (after 5A.2)

- Phase 5A activation: 216 assertions PASS (unchanged).
- Phase 5A authority: 205 assertions PASS (was 189; new:
  P5A2-BIND-02..05 canonical moveOut authority rejections, BIND-01
  positive control, COPY-SEQ sequential freshness, plus the two new
  compile-time firewalls — detached BindingFact Move input and bare
  CleanupScopeId Copy input are both non-compiling shapes).
- Phase 4 ownership 158 PASS; Phase 4A evidence 132 PASS (unchanged).
- Full unit suites: 23/23 `build`, 23/23 `build-linux`.
- lit: 11 discovered, 10 passed, 1 unsupported (unchanged).

### 11. Authority sweep

`SourceAggregateConstruction.h`: no `const BindingFact&` input; no
`CleanupScopeId` parameter (2 occurrences are negative firewall
comments); `ValueInstanceId` appears only as Copy's lookup-only source,
the result child, and kernel-validated mint proposals; `AssignmentMode`
/ `requiresCleanup` appear only as authoritative-schema checks. No raw
child-id activation, no caller mode/cleanup authority.

---

## Phase 5A.2A — Final Evidence Closure

Status: corrective implementation complete, pending final independent
Phase 5A audit. Delta this correction: 0 added, 3 modified
(`unittests/DualJ/Source/Phase5AConstructionAuthorityTest.cpp`, this
record, plus prose repair in the same test file — no production file
changed).

### 1. Independent review P5A-E1

The mandatory SCOPE-D02 gate ("cleanup-requiring Copy fails closed")
lacked executable adversarial evidence: the deferral branch existed but
was justified only by "current v0 formation seems unable to construct
Copy + requiresCleanup". That is not sufficient for a mandatory gate.

### 2. Route selection

Audit of the frozen derivation laws (UC-A1..A5, see below) shows the
authoritative v0 type universe cannot form Copy + requiresCleanup.
Runtime representability (Route A) is therefore impossible without
forging TypeSemantics / descriptors / L0 calls — forbidden. Selected:
**ROUTE B — V0 UNREPRESENTABILITY CERTIFICATE**.

### 3. UC-A1..UC-A5 (from frozen code)

- UC-A1: builtin semantics come from the frozen
  `builtinTypeSemantics` switch (SemanticTypes.h).
- UC-A2: no builtin is Copy + requiresCleanup: Float64/Int64/Bool =
  {Copy, false}; VectorFloat64 = {Move, true}.
- UC-A3: nominal assignmentMode is derived in
  `TypeUniverse::finalizeNominalType`: starts {Copy, false}; any field
  with assignmentMode Move makes the aggregate Move.
- UC-A4: nominal requiresCleanup is the OR of field requiresCleanup.
- UC-A5: strict structural induction over the current v0 universe:
  base (builtins) holds by UC-A2; step — nominal Copy implies every
  field Copy, which by induction implies no field requiresCleanup,
  hence aggregate requiresCleanup == false. Equivalently
  requiresCleanup == true implies assignmentMode == Move.

### 4. Executable certificate

`copyCleanupRequirementIsUnrepresentableInV0()` (P5A2-SCOPE-D02):

- enumerates ALL current builtin semantic kinds and asserts
  Copy => !requiresCleanup;
- enumerates every successfully formed nominal in the fixture
  (E empty, B scalars, P nested Copy, M Move+cleanup, N Move+cleanup)
  through the authoritative `SourceProgramTypeContext::typeSemantics`
  and asserts Copy => !requiresCleanup;
- positive controls (non-vacuous): Float64/Bool = {Copy,false};
  VectorFloat64 = {Move,true}; M and N = {Move,true}; E/B/P =
  {Copy,false}.

The production branch `if (requiresCleanup) return nullopt;` remains as
the future defensive fail-closed safety net.

### 5. Scope limitation

This certificate covers ONLY the current v0 semantic type universe under
its present frozen derivation laws. It makes no claim about future
user-defined resource/destructor types, generics, FFI, or plugin types,
which may legitimately change the Copy/cleanup relationship.

### 6. P5A-H1 mechanical comment corruption fixed

A 5A.2 mechanical replacement had inserted `SourceLocalRootProvenance{}`
into the prose of the foreign-domain test comment. Restored to plain
semantic text. A full prose sweep confirms zero API tokens remain
inside comment prose.

### 7. Regression (after 5A.2A)

- Phase 5A activation: 216 assertions PASS (unchanged).
- Phase 5A authority: 235 assertions PASS (was 205; the certificate
  adds the SCOPE-D02 evidence + controls).
- Phase 4 ownership 158 PASS; Phase 4A evidence 132 PASS (unchanged).
- Full unit suites: 23/23 `build`, 23/23 `build-linux`.
- lit: 11 discovered, 10 passed, 1 unsupported (unchanged).

### 8. Phase5A remains UNCOMMITTED

No commit, no push, no reset/amend/rebase/stash. Pending final
independent Phase 5A audit.

---

## Phase 5A.3 — Copy Source Observation Authority Closure

Status: IMPLEMENTED, awaiting independent adversarial review.
Delta: 0 added, 3 modified
(`include/DualJ/Source/SourceAggregateConstruction.h`,
`unittests/DualJ/Source/Phase5AConstructionAuthorityTest.cpp`, this
record).

### 1. Original counterexample

The production Copy lane accepted a bare `ValueInstanceId sourceValue`.
"V7 exists in the registry + its type matches" proves existence and
typing, never that a current source expression has authority to observe
V7. Identity is not authority; registry visibility is not observation
permission.

### 2. Why ValueInstanceId is not observation authority

A ValueInstanceId is an identity token. Observation permission derives
from the canonical source fact (what the current binding flow actually
is) + positively discriminated provenance, reduced through the frozen
place-authority derivation — the same authority chain the Move lane
already uses.

### 3. Frozen authority chain reused

`SourceBindingFlowFact` (one fact coupling BindingId + SemanticType +
ownership) + `SourceRootProvenance` → `deriveRootPlaceAuthority` →
`PlaceAuthority`. No new evidence object, no new registry.

### 4. Binding-source Copy canonical path

```text
SourceBindingFlowFact + SourceRootProvenance
        -> deriveRootPlaceAuthority
        -> require read == true            (NEVER moveOut)
        -> authoritative core must be Initialized(exact V)
        -> core type == authoritative field type
        -> DERIVE exact source ValueInstanceId from the core
        -> world-fact check (derived V is a real registry value)
        -> frozen Copy producer
        -> fresh child, activation
```

### 5. Why Copy requires Read only

Copy observes; Move transfers. `read == true` is the observation gate;
`moveOut` is the transfer gate. Borrowed and caller-retained readable
roots are legal Copy sources, and the source stays unchanged after the
Copy (the result carries no source delta).

### 6. Why Borrowed sources legally Copy

Borrowed roots derive `read == true` under positive Local provenance
and under caller-retained Read/Mutate ceilings. The Borrowed positive
control test (P5A3-COPY-READ-04) pins that the lane was NOT tightened
to Owned-only.

### 7. raw-ID production bypass closed

The production signature now takes `(sourceFlow, provenance, mint)`;
the old bare-id form is non-compiling (compile-time firewall
`HasBareSourceValueCopyInput`). The only `ValueInstanceId sourceValue`
remaining in the header is the post-authorization internal derivation
from the authoritative core — not a production input.

### 8. Non-Binding RHS sources still deferred

Literal/temporary/nested-constructor/staged-result sources have no
frozen authoritative non-forgeable RHS fact yet; they remain DEFERRED.
There is NO bare-id fallback in the production API for them.

### 9. Atomicity

All authority validation precedes any mint/producer call; every failure
(unknown ownership, non-readable derivation, non-Initialized core,
type mismatch, derived-id not in registry, mint collision, schema
mismatch) returns nullopt with the construction state, registries, and
source facts unchanged.

### 10. New adversarial tests

- P5A3-COPY-READ-01..05: local Owned / caller-retained Read /
  caller-retained Mutate / Borrowed positive controls; source unchanged.
- P5A3-COPY-AUTH-01: compile-time bare-id firewall.
- P5A3-COPY-AUTH-02/06: documented unrepresentable (closed provenance
  variant; defensive read gate).
- P5A3-COPY-AUTH-03/04: non-Initialized (Uninitialized/MovedFrom) reject.
- P5A3-COPY-AUTH-05/08: stale/detached id (exact V8 not in registry)
  reject.
- P5A3-COPY-AUTH-07: foreign semantic domain reject.
- P5A3-COPY-AUTH-09: mismatched authoritative type reject.
- P5A3-COPY-AUTH-10 + atomicity: world unchanged after all rejections.
- P5A3-COPY-MOVE-01..03: borrowed readable Copy-OK/Move-fail;
  caller-retained Read read=true/moveOut=false; Owned Copy leaves source
  initialized and registry untouched.

### 11. Authority sweep

Production Copy entry: canonical `(SourceBindingFlowFact,
SourceRootProvenance, mint)`. No bare source id, no detached
BindingFact, no CleanupScopeId, no caller AssignmentMode /
requiresCleanup, no Copy-requires-MoveOut, no Copy-requires-Owned.
Copy gate = `read` only; Move gate = `read && moveOut`.

### 12. Regression (after 5A.3)

- Phase 5A activation: 216 assertions PASS (unchanged).
- Phase 5A authority: 267 assertions PASS (was 235).
- Phase 4 ownership 158 PASS; Phase 4A evidence 132 PASS (unchanged).
- Full unit suites: 23/23 `build`, 23/23 `build-linux`.
- lit: 11 discovered, 10 passed, 1 unsupported (unchanged).

### 13. Status

```text
Phase 5A.3:
    IMPLEMENTED
    awaiting independent adversarial review

Struct Phase 5A:
    HOLD pending final independent audit

Phase 5B:
    NOT AUTHORIZED
```

---

## Phase 5A.3 — Final Authority Proof Closure

> CORRECTION (final freeze audit verdict, superseded by the 5A.3-C
> record below): the claim "stale SourceBindingFlowFact is
> unrepresentable" holds only for the old well-behaved acquisition
> discipline, NOT for the L1 API boundary. The audit's probe proved the
> stale-but-registry-live fact IS representable and IS accepted by the
> raw helper at that boundary. Phase 5A.3-C below closes the coupling
> structurally.

Status: corrective closure implemented in response to the independent
adversarial audit (4 findings). Delta: 0 added, 3 modified
(`include/DualJ/Source/SourceAggregateConstruction.h`,
`unittests/DualJ/Source/Phase5AConstructionAuthorityTest.cpp`, this
record). No commit.

### 1. Currentness investigation

Question: what makes a `SourceBindingFlowFact` CURRENT and
authoritative at this exact source-program point?

Answer: it is a canonical current program-point fact BY PRODUCTION
CONSTRUCTION (case B, not a merely well-formed snapshot):

- Canonical producer: `SourceControlFlowFunctionAnalyzer`
  (`lib/DualJ/Source/SourceControlFlowAnalysis.cpp`), entered only via
  `analyzeSourceControlFlow` / `analyzeSourceFunctionControlFlow`
  (`SourceControlFlowAnalysis.h`). Facts are constructed at exactly
  four sites, all inside that producer, as the dataflow state of a
  binding at one recorded program point.
- Current-flow environment: every fact lives in a
  `SourceFlowEnvironment` attached to one
  `SourceFlowPoint{syntaxKind, span, before, after}`
  (`SourceControlFlowAnalysis.h`; recorded at
  `SourceControlFlowAnalysis.cpp:383-389` and `:527`). Environments are
  the dataflow fixed point in program order: the environment at point
  P IS the program state at P.
- API boundary: the ONLY production retrieval is
  `SourceControlFlowFunctionResult::findFlowPoint(span, kind)`
  (exact match on both keys, `SourceControlFlowAnalysis.cpp:1341-1349`)
  consumed by `SourceResultProducer::flowFactBefore(node, binding,
  frame)` (`lib/DualJ/Source/SourceResultProducer.cpp:622-634`): the
  current node's exact (span, syntaxKind), then a BindingId match
  inside that point's before-environment. There is no point-omitting
  fact lookup (now compile-time asserted:
  `HasPointOmittingFactLookup == false`), no binding-keyed global fact
  table, and no production API that enumerates another point's facts.
- Frozen invariant / precedent: the identical fact shape was frozen by
  independent audit in Phase 3B (`derivePlaceAuthority`) and in the
  Phase 5A.2 Move lane (the frozen Move canonical source-authority
  path). The frozen adjudication is that the canonical fact IS the
  current program-point fact; point membership is established at
  acquisition, not re-proven inside the lane (no frozen fact carries a
  point/epoch token).

### 2. Canonical producer / authority path found

```text
source text
  -> parse / lexical resolution
  -> analyzeSourceControlFlow  (ONLY producer; facts exist only per
                                SourceFlowPoint)
  -> findFlowPoint(currentNode.span, currentNode.kind)
       -> before.environment -> BindingId match   (ONLY consumer)
  -> copyPrepareAndActivateNextAggregateField(context, registries,
       state, CURRENT fact, provenance, mint)     (pure derivation)
```

### 3. Is a stale SourceBindingFlowFact representable?

By the canonical production path: NO — unrepresentable. The stale fact
is an EARLIER point's snapshot of the same binding; it exists in the
flow result only as that earlier point's environment, and no production
code path retrieves an earlier point's fact at a later point (the
lookup keys on the current node only). At the L1 pure-function
boundary a hand-forged stale aggregate is structurally
indistinguishable from the current fact (the frozen fact deliberately
carries no point token) — exactly like a hand-forged registry record;
it bypasses the production path and is not a production input. Adding
an in-lane epoch/point token would be a NEW authority system and is
deliberately absent, consistent with the frozen 3B / 5A.2 shapes.

Strict unrepresentability proof (P5A3-COPY-AUTH-CERT-01, runtime
certificate against the REAL producer):

- a rebinding program analyzed by the real pipeline yields the frozen
  ordinary-uninitialized encoding at the earlier assignment's before
  point and `Initialized` (the CURRENT fact) at the later assignment's
  before point; the current-point lookup returns the current fact and
  cannot return the stale earlier state without naming the earlier
  point;
- a Move transfer program yields the frozen `MovedFrom` encoding with a
  real witness span at the transfer point's after environment;
- compile-time: no point-omitting fact lookup exists.

### 4. Exact stale-but-registry-live adversarial result

Scenario (probe-verified against the built production lane): registry
holds V7 AND V10 (both `Float64`); current fact `B -> exact(V10)`;
attacker evidence `B -> exact(V7)`.

- Current fact: authorized; Copy of V10 into a fresh minted child
  (child != V10, mint ran exactly once).
- Stale evidence at the L1 pure-function boundary: structurally
  accepted (child = minted fresh value) — the lane cannot distinguish
  it, because the frozen fact carries no point token and the lane is a
  pure derivation function. NO fake rejection test is asserted for
  this case (it would be fabricated).
- Through the canonical production path the stale evidence is
  unrepresentable (section 3): the only production fact retrieval at
  the copy site returns the current fact. The registry check inside
  the lane is the producer's world-fact precondition (derived identity
  must be a real, exactly-typed registry value), NOT a currentness
  mechanism.

### 5. Actual moved-from representation

Frozen encoding (producer-verified):
`InitState::Uninitialized` + `IdentityState::none()` + a non-empty
`SourceAbsentCauseSummary` with `MovedFrom` cause bit and a
`movedFromWitness` span (ordinary uninitialized carries the
`NeverInitialized` bit and a `neverInitializedWitness`; a
non-initialized fact with EMPTY cause bits is malformed per the frozen
environment invariant `isSourceFlowEnvironmentWellFormed`). The old
AUTH-03/04 fixture used an empty `SourceAbsentCauseSummary{}` and
proved nothing about either real encoding.

### 6. Corrected AUTH-03 / AUTH-04 evidence

- AUTH-03: real ordinary-uninitialized fact (NeverInitialized bit +
  witness) -> reject, mint calls == 0.
- AUTH-04: real moved-from fact (MovedFrom bit + witness) -> reject,
  mint calls == 0.
- Both reject through the SAME boundary gate (`core.init !=
  Initialized`): the boundary deliberately does not consult the cause
  witness — observation of a non-initialized source is rejected
  regardless of why it is absent. The two runtime cases remain
  justified because the two frozen input encodings are distinct; both
  encodings are additionally cross-authenticated against the REAL flow
  producer in the CERT-01 certificate.

### 7. Counting / poison mint result

`CountingMint` (poison semantics: any invocation during a rejection is
itself a failure):

- uninitialized source (AUTH-03): calls == 0
- moved-from source (AUTH-04): calls == 0
- detached non-world source evidence (AUTH-05): calls == 0
- source type mismatch (AUTH-09): calls == 0
- authorized current-fact Copy (AUTH-08 positive control): calls == 1
  (non-vacuous).

ALL source-authority validation therefore precedes any mint / Copy
producer invocation; the Copy producer semantics were not modified.

### 8. Foreign-domain evidence audit

Existing frozen certificates already cover the required case:
`foreignUniverseNominalRejected()` (finalized nominal from a raw
foreign `TypeUniverse` -> begin rejects) and
`foreignDomainSameNameRejected()` (the same textual struct formed in a
different `SourceProgramTypeContext` -> begin rejects) prove
same-logical-spelling/schema + different semantic domain/universe is
rejected by the identity/domain authority. The Copy lane's
foreign-domain rejection is THE SAME authority: a foreign nominal IS a
different `SemanticType` (nominal instance ids are domain-scoped by
the frozen `TypeUniverse`), so the lane's `source.type !=
expected.type` gate is the nominal-identity/domain gate; there is no
separate domain check and none is needed. The old AUTH-07
(builtin-expected `Float64` field vs foreign nominal B) only exercised
an ordinary builtin-vs-nominal type mismatch and proved nothing about
domain identity; it was replaced by this citation record, not by a
duplicate test.

### 9. Files changed

- `include/DualJ/Source/SourceAggregateConstruction.h` — Copy-lane
  currentness contract + unrepresentability proof documented at the
  production boundary (no semantic change).
- `unittests/DualJ/Source/Phase5AConstructionAuthorityTest.cpp` —
  corrected AUTH-03/04 (real frozen encodings), honest AUTH-05/08
  reframe with stale-but-registry-live record and current-fact positive
  control, AUTH-07 citation, CountingMint poison atomicity,
  P5A3-COPY-AUTH-CERT-01 real-producer currentness certificate +
  compile-time no-point-omitting-lookup firewall.
- `docs/DUALJ_STRUCT_PHASE5A_CONSTRUCTION_ACTIVATION_IMPLEMENTATION.md`
  — this record.

### 10. Regression (after final closure)

- Phase 5A authority: 307 assertions PASS (was 267).
- Phase 5A activation: 216 assertions PASS (unchanged).
- All 19 `build` unit check targets PASS (semantics + runtime pairs,
  type universe, syntax, lexical, control flow 1856, type context 161,
  results 307, 3A 84, 3B 69, 3C 80, 4 158, 4A 132, 5A 216/307, program
  readiness 667, quantity 4068, contract formation 2393, callable
  invocation 1342, MLIR adapter exit 0).
- `build-linux`: Phase 5A activation 216 PASS, Phase 5A authority
  307 PASS.

### 11. Authority sweep

Copy source evidence remains exclusively
`(SourceBindingFlowFact, SourceRootProvenance, mint)`; no bare source
id (`HasBareSourceValueCopyInput == false`), no detached BindingFact,
no CleanupScopeId, no caller mode/cleanup authority, no
Copy-requires-MoveOut, no Copy-requires-Owned, and NO new
CopySourceAuthority / epoch token / registry / provenance system was
invented. Currentness is by production construction (frozen producer +
exact current-point lookup), identical to the frozen 3B and 5A.2 Move
authority shapes. The stale-but-registry-live substitution is
unrepresentable by the canonical production path and is recorded as
such — no fake rejection test exists for it.

### 12. Status after closure

```text
Phase 5A.3:
    COMPLETE / READY FOR FINAL INDEPENDENT FREEZE AUDIT

Struct Phase 5A:
    HOLD (not self-frozen; awaiting the final independent freeze audit)

Phase 5B:
    NOT AUTHORIZED
```

---

## Phase 5A.3-C — Current Program-Point Authority Coupling Closure

> CORRECTION (final audit verdict, superseded by the 5A.3-D record
> below): the 5A.3-C wrapper still accepted caller-selected authority
> coordinates (flow, node, BindingId). It closed only fact-selection,
> not invocation identity — the audit's authority-coordinate
> substitution counterexamples were accepted. 5A.3-D below removes the
> public source-authority surface entirely and adjudicates Phase 5A as
> a preconditioned semantic-kernel layer.

Status: structural closure implemented in response to the final freeze
audit verdict (HOLD — CURRENT PROGRAM-POINT AUTHORITY COUPLING NOT
CLOSED). Delta: 0 added, 3 modified
(`include/DualJ/Source/SourceAggregateConstruction.h`,
`unittests/DualJ/Source/Phase5AConstructionAuthorityTest.cpp`, this
record). No commit. No frozen file outside the 5A.3 surface was
modified; Move/Read/MoveOut SEMANTICS are unchanged.

### 1. Exact current-point coupling seam

The seam: the production Copy/Move lanes accepted a caller-selected
`SourceBindingFlowFact` value. The stale-but-registry-live probe
(V7 + V10 both live, current B->V10, attacker evidence B->V7)
returned ACCEPTED on the old raw helper. Producer authenticity (A) and
point membership (B) do not imply invocation currentness (C); the old
surface closed only A+B by acquisition discipline.

### 2. All affected production consumers (cross-cutting audit)

- `SourceBindingFlowFact` production: ONLY
  `SourceControlFlowFunctionAnalyzer`
  (`lib/DualJ/Source/SourceControlFlowAnalysis.cpp`, 4 sites).
- `SourceBindingFlowFact` consumption in lib: ONLY
  `SourceResultProducer.cpp` via the private point-scoped
  `flowFactBefore`/`flowAssignmentAccepted` (exact (span, syntaxKind)
  lookup).
- `findFlowPoint`: ONLY `SourceResultProducer.cpp` (+ declaration).
- `flowFactBefore`: ONLY `SourceResultProducer.cpp` (private member of
  the driver in an anonymous namespace).
- `copyPrepareAndActivateNextAggregateField` /
  `movePrepareAndActivateNextAggregateField`: NO lib callers before
  this change (tests only) — the production surface was the public
  header itself.
- `deriveRootPlaceAuthority` / `derivePlaceAuthority` /
  `deriveFieldReadSemantics`: pure classification derivations (frozen
  3B/3C; no mint, no mutation). Unchanged; they are kernels, not
  mutating authority-sensitive lanes.
- APIs that could directly receive a caller-selected fact before this
  change: the 5A Copy lane, the 5A Move lane (identical trust shape),
  and the 3B/3C pure derivations (by frozen design).

### 3. Does Move share the seam?

YES — Move used the identical
`SourceBindingFlowFact + SourceRootProvenance` trust shape, so a
caller-selected stale fact could pass the Move boundary the same way.
The seam was a shared Copy/Move authority-coupling issue, not a Copy
issue. Phase 5A.2 Move SEMANTICS (Read + MoveOut, exact-current source
derivation, ownership/carrier proof, atomic transition, cleanup
rehoming) remain valid and UNCHANGED; only the production input
surface gained the point coupling here.

### 4. Existing authority primitives available

- `SourceFlowPoint` + `SourceControlFlowFunctionResult::findFlowPoint`:
  the point-bound fact container + exact (span, syntaxKind) lookup —
  reused verbatim.
- `SourceControlFlowFunctionResult`: canonical per-function analysis
  result (produced only by the canonical analyzer).
- `SourceSyntaxNode`: the invocation's own node; its (span, kind) are
  the frozen point keys.
- `ProgramAnalysisInstanceId`: analysis-LINEAGE token only; it cannot
  identify a program point (lineage != point membership) — deliberately
  NOT used.
- `SourceResultProducer`/`Frame`: the current evaluator; its private
  `flowFactBefore` discipline is the lookup pattern the production
  wrappers now inline. Frame is private to the .cpp — not a public
  primitive.

### 5. Chosen minimal closure (audit direction A + C, no new authority
subsystem)

- New production surface for BOTH lanes: `(context, registries, state,
  flow, current node, source BindingId, provenance [, mint])`. The
  fact is DERIVED INSIDE the authority boundary by
  `detail::currentPointFact` = the frozen lookup verbatim
  (`findFlowPoint(current.span, current.kind)` -> `before.environment`
  -> BindingId match); fail closed BEFORE any mint/producer/mutation
  when the point is missing, before-flow unreachable, or the binding
  not visible at that point.
- The raw fact-taking functions are demoted to
  `dualj::source::detail::copyPrepareAndActivateNextAggregateFieldKernel`
  / `movePrepareAndActivateNextAggregateFieldKernel` with an explicit
  current-point PRECONDITION — internal preconditioned semantic
  kernels (the repo's existing detail-kernel convention, e.g.
  `semantics::detail::activateNextAggregateField`), NOT production
  authority boundaries.
- No new authority subsystem: no CopySourceAuthority/MoveSourceAuthority,
  no epoch integer, no new registry, no second provenance system, no
  `current=true` flag, no ProgramAnalysisInstanceId injection. Only
  existing frozen primitives are reused.

### 6. Why a stale P1 fact can no longer drive a P2 Copy

The production Copy surface has NO fact parameter, so the attack
"P2 invocation consumes P1's fact" has no API expression
(compile-time firewalls `HasDetachedSourceFactCopyInput == false`,
`HasBareSourceValueCopyInput == false`; the surface REQUIRES
(flow, current node, BindingId) — `HasPointOmittingSourceCopyInput ==
false`). The fact is derived from the point the invocation names: at
P2 the derived fact IS P2's fact; P1's fact is bound to P1's point
and is reachable only by invoking AT P1 (which is then correctly P1's
invocation). Every rejection path (point missing, binding absent,
uninitialized, moved-from, type mismatch, unknown derived identity)
fails closed before any mint — proven with CountingMint poison
assertions (mint calls == 0) in P5A3-C-COPY-02..07.

### 7. Same result for Move

Identical wrapper closure (`HasDetachedSourceFactMoveInput == false`);
P5A3-C-MOVE-02..05 prove fail-closed-before-mutation at each gate with
the construction state and all registries untouched. Move kernel
semantics byte-identical to the frozen 5A.2 lane.

### 8. API visibility / firewall proof

- Production surface: `dualj::source::copyPrepareAndActivateNextAggregateField`
  / `movePrepareAndActivateNextAggregateField` — take (flow, current
  node, BindingId, provenance), never a fact/id/detached BindingFact.
- Kernels: `dualj::source::detail::...Kernel` + documented current-point
  precondition (the frozen detail-kernel convention).
- Compile-time firewalls (all static_assert): `HasRawIdProductionActivation`,
  `HasDetachedBindingFactMoveInput`, `HasDetachedSourceFactMoveInput`,
  `HasBareCleanupScopeCopyInput`, `HasBareSourceValueCopyInput`,
  `HasDetachedSourceFactCopyInput`, `HasPointOmittingSourceCopyInput`,
  `HasPointOmittingFactLookup` — all false.

### 9. Tests added

- `copySourcePointCoupling()` (P5A3-C-COPY-02..07): production Copy
  wrapper driven through the REAL pipeline — P1/P2 point-bound fact
  derivation (pointer-exact), uninitialized/moved-from/type-mismatch/
  absent-binding fail-closed before mint, stale-attack world (V7+V10)
  untouched, poison mint counts all zero.
- `moveSourcePointCoupling()` (P5A3-C-MOVE-02..05): same for the Move
  wrapper; state/registries untouched on every rejection.
- All previous kernel-level behavior tests (AUTH-03/04 real encodings,
  AUTH-05/08, AUTH-09, READ/MOVE matrices, atomicity, freshness,
  SCOPE-D02, CERT-01) retained unchanged, retargeted at the detail
  kernels — no test deleted or weakened.
- Honest production-surface success record: the frozen abstract flow
  facts carry no exact identities for fresh values, so production
  success paths through the real pipeline fail closed at the derived
  identity gate (correct and safe for this slice); concrete identity
  fusion is Phase 5B evaluator integration scope and remains deferred.

### 10. Regression (after 5A.3-C)

See the final execution record in this round's report: Phase 5A
authority assertions, Phase 5A activation assertions, full unit
suites, build-linux Phase 5A.

### 11. Authority sweep (5A.3-C)

Production source evidence = (flow, current node, BindingId,
provenance [, mint]); no fact input, no bare id, no detached
BindingFact, no CleanupScopeId, no caller mode/cleanup authority, no
Copy-requires-MoveOut, no Copy-requires-Owned, no new authority
subsystem. Currentness is structurally coupled: the invocation names
its point and the fact is derived from it. All previously confirmed
5A.3 correctness (Borrowed Read Copy, caller-retained Read/Mutate,
non-Binding RHS deferred, etc.) is preserved at the kernel level.

### 12. Status after 5A.3-C

```text
Phase 5A.3:
    COMPLETE / READY FOR FINAL FREEZE AUDIT
    (current program-point membership is structurally coupled to the
    authority-sensitive production invocation — not caller discipline)

Struct Phase 5A:
    HOLD (not self-frozen; awaiting the final independent freeze audit)

Phase 5B:
    NOT AUTHORIZED
```

---

## Phase 5A.3-D — Authority-Coordinate Substitution Closure / Final
Surface Adjudication

Status: final surface adjudication in response to the freeze audit
verdict (HOLD — CALLER-SELECTED AUTHORITY COORDINATES). Delta: 0
added, 3 modified
(`include/DualJ/Source/SourceAggregateConstruction.h`,
`unittests/DualJ/Source/Phase5AConstructionAuthorityTest.cpp`, this
record). No commit. No frozen file outside the 5A.3 surface modified.

### 1. Same-flow wrong-node result

Real rebind flow (P1 x ordinary-uninitialized, P2 x Initialized);
caller declares intended invocation = P2 but supplies P1's node. The
detail coordinate wrapper derives exactly the coordinate it was handed
(P1's fact) and the kernel rejects at the init gate (mint calls == 0).
The rejection is a coincidence of P1's fact state — NOTHING in the API
knows the intended point was P2. Recorded as a PRECONDITION
VIOLATION, not a production rejection (no fabricated rejection).

### 2. Cross-analysis substitution result

Two independent canonical analyses of the SAME text produce colliding
coordinates: identical spans and identical BindingIds (per-resolver
BindingId issuance restarts). `SourceControlFlowFunctionResult` /
`SourceFlowPoint` / `SourceFlowEnvironment` / `SourceBindingFlowFact`
are plain public aggregates with NO lineage token: a caller-fabricated
flow result carrying x->exact(V7) / y->exact(V10) FULLY AUTHORIZES
this world's Copy of V7 through the detail wrapper (fresh child, mint
calls == 1). A real foreign-lineage flow reaches the identical gates
as a same-lineage flow. Honest result: canonical != belonging to this
invocation; no analysis-lineage coupling exists at this layer and none
is claimed.

### 3. Same-point wrong-BindingId result

At the same forged point (x readable, y readable, both Float64,
registry-live V7/V10), supplying BindingId{y} while the "RHS denotes
x" yields Copy of V10 AUTHORIZED (fresh child, mint calls == 1). The
kernel follows the caller-selected BindingId and has NO knowledge of
the source/RHS expression. PRECONDITION VIOLATION record.

### 4. Exact Phase 5A authority boundary

Phase 5A is a PRECONDITIONED SEMANTIC-KERNEL LAYER for construction:
given an already-authoritative current source fact (and, for the
coordinate wrappers, given the ACTUAL current flow/node/lexical
binding), the kernels are correct, atomic, fail-closed, and
authority-safe under their explicit preconditions. Phase 5A does NOT
own source-evaluator invocation authority and does not claim
current-source authority from caller-selected coordinates. This is
the audit's CASE A.

### 5. Whether current wrappers remain public

NO. Both coordinate wrappers and both fact-based kernels live ONLY in
`dualj::source::detail` with explicit precondition documentation. The
public names `copyPrepareAndActivateNextAggregateField` /
`movePrepareAndActivateNextAggregateField` no longer exist at
`dualj::source` scope.

### 6. All public mutating 5A APIs after cleanup

Exactly three, none of which takes source evidence:
`beginAggregateConstruction(context, targetType, staging)`,
`enterAggregateConstructionFailure(state, kind)`, and
`cleanupFailedAggregateConstruction(context, registries, state)`.

### 7. Detail/preconditioned kernels after cleanup

- `dualj::source::detail::copyPrepareAndActivateNextAggregateFieldKernel`
  (fact-based; precondition: current authoritative fact);
- `dualj::source::detail::movePrepareAndActivateNextAggregateFieldKernel`
  (fact-based; same precondition; 5A.2 semantics unchanged);
- `dualj::source::detail::copy…/move…NextAggregateField` (coordinate
  wrappers; precondition: actual current flow + actual current node +
  actual lexical source BindingId);
- `dualj::source::detail::currentPointFact` (the frozen exact
  current-point lookup, lifted into the kernel layer).

### 8. Future integration responsibility

The actual coupling of (evaluator frame, current syntax node,
lexical-resolution binding, current flow point, concrete current
ValueInstance) to these kernels belongs to the source-evaluator
integration layer — the integration phase per the existing 5A record
("Phase 5B / source-evaluator integration") — which is NOT AUTHORIZED
and is not implemented here. Phase 5A's freeze contract does not
require, and does not fake, that coupling.

### 9. Why no caller-selected authority coordinate remains on a claimed
production boundary

Because no such production boundary exists: the public mutating
surface has no source-authority entry at all. Compile-time firewalls
(P5A3-D-SURFACE-01..03) pin that every legacy shape — bare id,
detached BindingFact, caller-selected fact, partial or full
(flow, node, BindingId) coordinate sets — fails unqualified lookup at
`dualj::source` scope (the names exist only inside
`dualj::source::detail`, which ADL does not search). The kernels
accept caller-forgeable inputs and therefore are NOT advertised as
fail-closed production authority; their correctness claims are
strictly bounded by their documented preconditions.

### 10. Tests / firewalls

- `authorityCoordinateSubstitutionAudit()` records the honest results
  of all three audits above (no fabricated rejections).
- `copySourcePointCoupling()` / `moveSourcePointCoupling()` remain as
  detail-level preconditioned-kernel behavior tests (fail-closed
  before mint/mutation under the precondition's coordinates),
  reframed in comments.
- Firewalls: `HasRawIdProductionActivation`,
  `HasDetachedBindingFactMoveInput`, `HasDetachedSourceFactMoveInput`,
  `HasPublicMoveSourceEntry`, `HasBareCleanupScopeCopyInput`,
  `HasBareSourceValueCopyInput`, `HasDetachedSourceFactCopyInput`,
  `HasPointOmittingSourceCopyInput`, `HasPublicCopySourceEntry`,
  `HasPointOmittingFactLookup` — all false.
- All previous kernel-level tests (real Uninitialized/MovedFrom
  encodings, AUTH-03/04/05/08/09, READ/MOVE matrices, poison mint
  atomicity, freshness, SCOPE-D02, CERT-01) retained unchanged — no
  test deleted or weakened.

### 11. Regression (after 5A.3-D)

See the final execution record in this round's report: Phase 5A
authority assertions, Phase 5A activation assertions, full unit
suites, build-linux Phase 5A.

### 12. Status after 5A.3-D

```text
Phase 5A.3:
    COMPLETE / READY FOR FINAL FREEZE AUDIT
    (CASE A: Phase 5A exposes only clearly preconditioned semantic
    kernels, with no false claim of production current-point authority)

Struct Phase 5A:
    HOLD (not self-frozen; awaiting the final independent freeze audit)

Phase 5B:
    NOT AUTHORIZED
```
