# DualJ Struct Construction / Failure Research

Status: RESEARCH ONLY. No construction/failure implementation is authorized by
this document. Struct Phase 4 (Aggregate Ownership) is FROZEN by independent
review and is consumed here as input, not reopened.

Revision note: this revision closes review blocker **CF-R1 — Deferred Parent
Identity / Nested Freshness Closure** (§22). The early parent reservation
design of the previous revision is rejected and replaced by deferred parent
identity with a finalization barrier. All other laws are unchanged.

This document answers one question:

> In DualJ, what is the authoritative state machine by which a Struct value
> travels from a constructor expression to a published `ValueInstanceId` that
> ordinary programs can observe, copy, move, and clean up — and what exactly
> has happened, what must be cleaned, what must never be rolled back, and what
> was never published when a field evaluation or initialization fails at any
> point?

---

## 1. Scope

In scope:

- The semantic-core state machine of aggregate construction: pre-publication
  state, field activation, failure cleanup, atomic publication.
- Initial field installation only, under the frozen Phase 4 ownership model.
- Source-order, activation, cleanup-order, identity, and publication laws.

Out of scope (explicitly not decided here):

- Surface constructor syntax (`S(...)`, `S { ... }`, named/positional
  constructors). Abstract pseudocode is used only for explanation.
- Field Replacement (next phase), Callable Field Boundary, escaping field
  views, self-relative owner+view.
- Any parser, AST, execution-kernel, MLIR, LLVM, layout, storage, policy, or
  device work.
- Threading/concurrency design (see §9.1, serialized-evaluator premise).

---

## 2. Frozen Inputs

Consumed without modification from the frozen Phase 4 slice and prior freezes:

1. **Aggregate logical ontology** — one parent `ValueInstanceId` plus one
   child `ValueInstanceId` per logical field; the child carrier is
   `AggregateChildValue { FieldId field; ValueInstanceId value; SemanticType
   type; TypeSemantics semantics; }`
   (`include/DualJ/Semantics/AggregateValueSemantics.h:66-74`).
2. **Whole Copy** — `detail::copyAggregateValue`
   (`AggregateValueSemantics.h:428-483`): fresh parent, fresh children
   recursively, fresh `ValueRecord` deltas, source graph unchanged; freshness
   verified against the value registry, the aggregate graph, and the
   this-copy minted set.
3. **Whole Move** — `detail::moveAggregateValue`
   (`AggregateValueSemantics.h:505-591`): same parent, same children, same
   graph, same `ValueRecord`s; only the external owner carrier changes via
   `transferActiveCleanupCarrierForMove` (`SemanticState.h:293-327`).
4. **Field MoveOut = false** — frozen in `projectFieldAuthority`
   (`include/DualJ/Semantics/PlaceAuthority.h:54-57`, `moveOut' = false`
   always) and in `FieldReadRealization`
   (`include/DualJ/Semantics/FieldReadSemantics.h:33-36`, which has no
   MoveOut case). No partial move, no moved-field bitmap, no availability
   vector, no aggregate holes.
5. **Cleanup hierarchy** — child obligations
   (`AggregateChildCleanupObligation { child, parent, active }`,
   `AggregateValueSemantics.h:103-111`) are anchored to parent value
   identity and carry no external `OwnerCarrier`; only the parent has an
   externally transferable `CleanupObligation`
   (`SemanticState.h:270-278`). Every obligation is discharged exactly once
   (`detail::retireAggregateCleanup`, `AggregateValueSemantics.h:641-682`;
   double/fake cleanup fails closed). Note precisely *when* the
   parent-anchored child obligations come into existence: they are emitted
   by `formAggregateValue`, i.e. at formation time — no frozen law requires
   any parent identity while fields are still being evaluated (see §22.C).
6. **Type authority** — `SourceProgramTypeContext`
   (`include/DualJ/Source/SourceProgramTypeContext.h:98`) owns the
   `TypeUniverse`; nominal `TypeSemantics` exist only via
   `TypeUniverse::finalizeNominalType` (`include/DualJ/Semantics/TypeUniverse.h:159-179`).
   The aggregate layer has no second type system.
7. **Four validation layers, kept separate** —
   `isAggregateRegistryWellFormed` (`AggregateValueSemantics.h:122`),
   `isAggregateRegistryTypeCoherent` (`:191`),
   `isAggregateValueRegistryCoherent` (`:244`),
   `dualj::source::isAggregateRegistryAuthoritativelyConsistent`
   (`include/DualJ/Source/SourceAggregateSemantics.h:88-110`).
8. **Representation firewall** — construction semantics must not depend on
   physical offset, ABI layout, `StorageObjectId` count, address, LLVM,
   MLIR, policy, or device. Frozen hard law in
   `docs/DUALJ_CONSERVATIVE_DUAL_LANE_REPRESENTATION_SEMANTICS_RESEARCH.md`
   (§64: a representation-only transformation cannot silently produce
   stronger knowledge than its inputs justify).
9. **The critical seam** — `detail::formAggregateValue`
   (`AggregateValueSemantics.h:303-341`) is a PRE-PUBLICATION STRUCTURAL
   PRIMITIVE: "only the data-structure population primitive construction
   will later call" (`AggregateValueSemantics.h:54-62`);
   `dualj::source::formAggregateValue`
   (`SourceAggregateSemantics.h:116-127`) adds authoritative schema
   derivation and repeats: "Construction/staged initialization remains
   unauthorized." Its signature takes the parent id **as a call-time
   parameter** — it does not require the parent id to have existed earlier.
10. **Side-effect non-rollback** — frozen in
    `docs/research/STEP_236_CALLABLE_INVOCATION_ARGUMENT_EFFECT_CONSTITUTION.md`
    ("mutation-before-divergence is observable ... and is not rolled back")
    and `docs/research/STEP_239_REFERENCE_EXECUTION_RUNTIME_VALUE_MODEL_CONSTITUTION.md`
    ("no rollback — mutation and Consume survive divergence").
11. **Consume non-resurrection** — frozen in STEP_239: Consume is atomic
    ownership transfer at a boundary; "expired aliases never revive; a
    same-V owned return does not rebase them."
12. **Freshness law** — `isFreshValueInstanceId`
    (`SemanticState.h:104-113`) and `isFreshInAggregateGraph`
    (`AggregateValueSemantics.h:362-374`) judge freshness against the
    *ordinary authoritative registries*. A `MintFreshValue` callable
    **proposes**; the kernels **validate**. The mint callback is not an
    identity authority (vocabulary correction, §4).

---

## 3. Existing Semantic Kernels / Reusable Primitives

Verified to exist (exact names; nothing invented):

Fresh identity / records:

- `ValueInstanceId = StrongId<ValueInstanceIdTag>`
  (`include/DualJ/Semantics/SemanticTypes.h:108`). There is **no production
  mint**; kernels take a caller-supplied `MintFreshValue&&` callable and
  verify with `isFreshValueInstanceId` (`SemanticState.h:104-113`) and
  `isFreshInAggregateGraph` (`AggregateValueSemantics.h:362-374`).
- `ValueRecord { value, type, storage }` (`SemanticState.h:82-89`);
  `isValueRegistryWellFormed` (`SemanticState.h:91-102`).

Value creation / transfer:

- `initializeFreshValueIntoUninitializedBinding` (`SemanticState.h:844`,
  `FreshInitializationResult` at `:834`) — builtin-only path
  (`intrinsicTypeSemantics`, `SemanticTypes.h:388-394`); there is no nominal
  construction path today.
- `copyAssignIntoUninitialized` (`SemanticState.h:124`),
  `moveBindingIdentityIntoUninitialized` (`SemanticState.h:200`,
  source diagnostic `UninitializedCause::MovedFrom`, `:14-26`).
- `detail::copyAggregateValue` / `detail::copyAggregateSubtree`
  (`AggregateValueSemantics.h:428` / `:376`) and the production wrapper
  `dualj::source::copyAggregateValue` (`SourceAggregateSemantics.h:134`).
- `detail::moveAggregateValue` (`AggregateValueSemantics.h:505`) and
  `dualj::source::moveAggregateValue` (`SourceAggregateSemantics.h:158`).

Cleanup:

- `OwnerCarrier = std::variant<BindingId, StagingId>`
  (`SemanticState.h:268`); `StagingId = StrongId<StagingIdTag>`
  (`SemanticTypes.h:111`).
- `transferActiveCleanupCarrierForMove` (`SemanticState.h:293`),
  `retireActiveCleanupForOverwrite` (`SemanticState.h:349`).
- `detail::retireAggregateCleanup` / `detail::retireAggregateSubtree`
  (`AggregateValueSemantics.h:641` / `:604`) and
  `dualj::source::retireAggregateCleanup`
  (`SourceAggregateSemantics.h:181`) — exactly-once recursive retirement.
- `moveAndRehomeCleanupResponsibility`
  (`include/DualJ/Semantics/CleanupDomainSemantics.h:264`) with
  `CleanupDomainRehomeKind` (`:165`) — lexical cleanup-domain authority.

Staged publication pattern (closest existing machine):

- `OwnedFunctionResultStaging.h`: `OwnedResultStagePhase { Staged,
  CalleeLocalsCleaned, BoundaryHandedOff, CallerAdopted }` (`:20`),
  `ResultCleanupResponsibility` (`:27`), `OwnedResultStagingState` (`:34`),
  transitions `stageOwnedFunctionResult` / `completeCalleeLocalCleanup` /
  `handoffOwnedResultAtBoundary` / `adoptOwnedResultByCaller`
  (`:195/:333/:362/:395`), guard
  `isCleanupObligationProtectedByResultStaging` (`:323`). Law at `:49`:
  caller authorities do not exist before caller adoption.
- Self-assignment staging trio: `stageVectorSelfAssignment` /
  `reinstallVectorSelfAssignmentFromStaging` / `selfAssignVectorWithStaging`
  (`SemanticState.h:634/:716/:796`) — carrier swapped
  `BindingId → StagingId → BindingId`.

Aggregate formation:

- `detail::formAggregateValue` (`AggregateValueSemantics.h:303`) →
  `FormedAggregateValue { record, childObligations }` (`:298`); gates:
  nominal type, child count == schema size, single-owner dense ordinals
  `0..n-1`, unique children distinct from parent; one active child
  obligation per `requiresCleanup` field.
- `dualj::source::deriveAuthoritativeAggregateSchema`
  (`SourceAggregateSemantics.h:60-80`) — the authoritative schema
  derivation from `SourceProgramTypeContext`.

Type authority:

- `SourceProgramTypeContext::typeSemantics` (`SourceProgramTypeContext.h:144`),
  `findField` (`:160`), `projectType` (`:170`);
  `TypeUniverse::finalizeNominalType` derivation law
  (`TypeUniverse.h:140-141`: Copy iff every field Copy, empty ⇒ Copy;
  cleanup iff any field requires cleanup).

Failure conventions:

- Kernels: `[[nodiscard]] std::optional<T>`, fail-closed `std::nullopt`.
- Bounded enums + payloads where reasons are needed:
  `ContractProjectionFailureKind` with
  `std::variant<..., ContractProjectionFailure>`
  (`include/DualJ/Semantics/ContractProjection.h:84,122`);
  `UninitializedDiagnosticFact` (`SemanticState.h:19`);
  `CallableResolutionStatus` + message
  (`include/DualJ/Source/CallableInvocation.h:51`).

Established as absent (must not be pretended to exist):

- No `ConstructionDomain`, no constructor kernel, no staged field
  initialization, no half-built aggregate state, no ID reservation pool, no
  rollback machinery, no source-level expression evaluator.
  (`AggregateValueSemantics.h:54-62`;
  `docs/DUALJ_STRUCT_PHASE4_AGGREGATE_OWNERSHIP_RESEARCH.md:169-170`.)
  This revision keeps it that way: CF-R1 is closed **without** introducing
  a reservation pool, a shared reservation manager, or any new identity
  authority (§22).

---

## 4. Construction Ontology

Definitions adopted for this research (names are candidates, not frozen API):

- **Parent**: the `ValueInstanceId` the aggregate will have **after
  publication**. During `Constructing`, no parent identity exists — not as
  a value, and not as a reservation. A **parent candidate** (a proposed,
  not-yet-validated id) comes into existence only inside the bounded
  finalization operation, after all fields are active (§9).
- **Child**: a `ValueInstanceId` produced by one field's RHS evaluation and
  accepted into the construction domain. A child **is** a real, ordinary
  value: it was created by an ordinary kernel (fresh initialization, copy,
  move transfer, or a completed nested construction) and already has a
  `ValueRecord` *before it activates* (§7, child publication
  precondition). What does not exist yet is its *membership* in an
  aggregate graph.
- **Construction-private state**: exactly: the target nominal
  `SemanticType`; the construction `StagingId`; the ordered activation
  list; the phase. **No parent id, no candidate pool, no reservation
  record.** This state is not a registry and not a second runtime; it is
  one bounded fact object owned by the construction operation (§5, §19).
- **Published state**: the ordinary registries (value registry span,
  cleanup registry span, aggregate registry span, binding facts) after the
  atomic publication transition. Only published state is observable by
  field Read, whole Copy, whole Move, and cleanup retirement.
- **Ownership during construction**: every activated child that requires
  cleanup has its external `CleanupObligation` carried by the construction
  domain's dedicated `StagingId` (`OwnerCarrier` alternative,
  `SemanticState.h:268`). This reuses the frozen carrier taxonomy — the
  construction domain does not introduce a third carrier kind.
- **Cleanup**: construction-local cleanup is the retirement, in reverse
  activation order, of exactly the obligations the construction domain
  currently carries, via the existing exactly-once kernels.

**Vocabulary correction (CF-R1)**: a `MintFreshValue()` call *proposes* an
id; a semantic kernel *validates* it. Until publication legality is
established, the correct terms are **proposed candidate** and
**validated finalization-local candidate** — never "reserved parent".
Naming a proposal "reserved" would fabricate a semantic authority the
architecture does not have. The distinctions are:

1. proposed candidate (raw mint output, unchecked);
2. validated finalization-local candidate (passed freshness against the
   current authoritative registries, inside the finalization barrier);
3. actual `ValueInstanceId` (exists only from successful publication);
4. publicly reachable parent (destination binding initialized, same
   transition).

The key ontological ruling (developed in §9.1):

> A child value is *published as a value* the moment its producing kernel
> succeeds; it becomes *a field of an aggregate* only at the aggregate's
> publication. The parent identity is **deferred**: it is proposed only
> after every child exists, validated against the then-current complete
> authoritative state, and becomes a value only at publication.

This is what allows children to be produced by **existing, unmodified**
kernels while the half-built aggregate itself remains unobservable — and it
is what closes CF-R1: because the parent id does not exist during field
evaluation, no child-producing or nested mint can collide with a private
reservation it cannot see.

Answers to the brief's ConstructionDomain questions (7A):

- **A1 — must a bounded construction domain exist?** Yes, as exactly one
  bounded state object per construction operation (§19). The alternative
  (construct directly in ordinary registries) would make half-built
  aggregates visible to ordinary kernels or require private shadow
  registries — both forbidden.
- **A2 — authoritative contents**: target nominal `SemanticType`; the
  construction `StagingId`; the ordered activation list
  `(FieldId, ValueInstanceId, cleanup-carried bool)`; phase. Field order is
  *not* stored — it comes from the authoritative schema on demand.
  "Evaluated-but-not-installed RHS" is *not* stored: a produced value is
  activated in the same field step that produces it (§6), so no such
  intermediate exists in the domain. A parent id is *not* stored (CF-R1).
- **A3 — external OwnerCarrier**: the domain holds exactly one `StagingId`,
  which carries the external obligations of activated cleanup-requiring
  children until publication (§9.2).
- **A4 — does the unpublished parent enter the ordinary value registry?**
  No. Stronger after CF-R1: the parent id does not even *exist* before
  finalization; its `ValueRecord` is emitted only in the atomic
  publication delta (§9).
- **A5 — do children enter the ordinary value registry?** Yes, at the
  moment their producing kernel succeeds — they are ordinary values; only
  their *graph membership* is unpublished (§9). This is now load-bearing:
  it is the precondition that makes final parent freshness checkable
  (§7, §9.1).
- **A6 — which ids are real ValueInstances vs proposals?** Children: real
  values from production, before activation. Parent: nonexistent during
  `Constructing`; a proposal during finalization; a real ValueInstance only
  from successful publication. See the five identity moments, §9.1.
- **A7 — preventing early observation**: no parent id exists before
  publication, and nothing construction-private is installed into any
  `BindingFact` or registry; every ordinary aggregate kernel is gated on
  `isAggregateValueRegistryCoherent` over the ordinary registries, and
  field Read derives only from binding-rooted `Place`s. Observation of the
  half-built aggregate is unreachable by construction (CF-12/13/14), not
  merely rejected.

---

## 5. Construction State Machine

Minimal candidate machine (5 phases; a smaller model was evaluated and
rejected — see below):

```
                (construction domain created for target nominal type)
                            |
                            v
                     Constructing ──────────────┐
                       |  field loop:           | any field evaluation /
                       |  evaluate → activate   | activation fails
                       v  (in source order)     |
                FINALIZATION BARRIER            |
                       |  propose + validate    |
                       |  parent candidate;     | candidate /
                       |  form; four-layer      | formation /
                       |  validation            | authority fails
                       v                        v
              CompleteUnpublished            Failing
                       |  atomic publication   | reverse cleanup of
                       v                       | activated obligations
                    Published                   v
                                          CleanedFailed
```

- **Constructing**: zero or more fields activated; the ordered activation
  list grows monotonically; **no parent identity exists** (CF-R1); no
  aggregate record exists.
- **Finalization barrier** (not a long-lived phase — a bounded operation;
  see §9 and §22.F): entered when all schema fields are active. Only
  bounded semantic work may run inside it: propose parent candidate,
  validate candidate freshness, `formAggregateValue`, assemble would-be
  state, four-layer validation, apply publication delta, or fail into
  cleanup. **No** RHS evaluation, nested construction, child Copy, fresh
  child initialization, user-code call, or any value-producing semantic
  operation may run inside it.
- **CompleteUnpublished**: the audit checkpoint between successful
  four-layer validation and application of the publication delta. If a
  validated parent candidate is represented anywhere, it is
  finalization-local only (§11); it is not a long-lived state during which
  arbitrary evaluation can run.
- **Published**: the atomic delta (§9) has been applied; the value is
  ordinary. The parent `ValueInstanceId` exists from this transition, not
  before.
- **Failing**: a failure fact exists; cleanup is in progress.
- **CleanedFailed**: all construction-carried obligations retired exactly
  once, in reverse activation order; the domain carries nothing; the
  failure result (§10.4) is the only output.

Why not smaller: collapsing `CompleteUnpublished` into the finalization
operation removes the single auditable point at which the
complete-but-unpublished graph is validated as a whole before any registry
delta exists; collapsing `Failing`/`CleanedFailed` loses the exactly-once
evidence that cleanup ran. `NotStarted` was rejected: the creation of the
construction domain *is* the start of the operation. Five phases is the
minimum that carries the required distinctions.

The names are research candidates. The **transitions and their gates** are
the proposed frozen content.

---

## 6. Source Evaluation Order

Law (proposed freeze):

> Field initialization proceeds in source declaration order (=
> `SourceNominalTypeDescriptor::fields` vector order,
> `SourceProgramTypeContext.h:36-39,66-74`), strictly interleaved per field:
> **evaluate RHS, then activate, before the next field's RHS is evaluated.**

```
for field f in declaration order:
    v_f = evaluate(RHS_f)          // may itself construct/copy/move
    activate(f, v_f)               // §7; single audit point
finalize_and_publish()             // §9; bounded; proposes parent id HERE
```

The alternative — evaluate all RHS first, then install all — is rejected:

1. **Cleanup attribution**: under evaluate-all-first, a failure in RHS_k
   leaves k−1 fully evaluated values that were never "installed" anywhere;
   their cleanup ownership would dangle between the evaluator and the
   construction domain. Under per-field interleaving, every produced value
   is immediately either activated into the domain (construction-owned) or
   the construction fails with a defined owner — never ambiguous.
2. **Side-effect ordering**: interleaved evaluation makes observable
   effects occur in exactly declaration order, matching the frozen
   non-rollback law's need for a well-defined "what has observably
   happened" prefix (§12).
3. **Consume/Move safety**: with evaluate-all-first, two RHS consuming from
   related sources would have their transfers resolved before any
   installation check; interleaving localizes each transfer to its field
   step, consistent with the existing per-binding kernels.
4. **Auditability**: one activation list, appended in order, is the entire
   evidence failure cleanup needs (§11). Evaluate-all-first needs a second
   bookkeeping structure for produced-but-not-installed values.

Nested construction composes naturally: `evaluate(RHS_f)` may itself run a
full nested state machine to completion (publication included) before
`activate` for the outer field (§14). Note the CF-R1 consequence: because
each nested machine *publishes* before the outer field activates, every
nested parent id is registry-visible before the outer finalization
proposal (§22.H).

---

## 7. Field Activation Law

Definition (single, auditable activation point):

> A field **becomes active** at the moment the construction domain accepts
> ownership of the RHS-produced `ValueInstanceId` for that field:
> the child's cleanup obligation (iff its `TypeSemantics::requiresCleanup`)
> is transferred so that its `OwnerCarrier` is the construction domain's
> `StagingId`, and an activation record `(FieldId, ValueInstanceId,
> cleanup-carried bool)` is appended to the construction-private ordered
> activation list.

**Child publication precondition (CF-R1 closure; proposed freeze):**

> A field cannot become Active unless its RHS-produced child
> `ValueInstanceId` already has its authoritative `ValueRecord` applied to
> the ordinary value registry by its producing kernel.

The field step is therefore strictly ordered:

```
produce child value (ordinary kernel: fresh init / Copy / Move / nested
    construction publication)
    ↓
commit/apply the child's ordinary semantic result
    (child ValueRecord now visible in the value registry)
    ↓
transfer ownership to the construction StagingId
    ↓
append activation record
```

A construction must **not** hold an invisible fresh-child delta until
parent publication. This is consistent with — and now formally required
by — the publication model of §9: child `ValueRecord`s are emitted by the
ordinary producing kernels when the child values come into existence. It is
also what makes final parent freshness decidable: at finalization time,
`findValueRecord(child)` exists for every activated child and agrees with
its authoritative type (R1-10), so a parent candidate colliding with any
child is rejected by `isFreshValueInstanceId` (§22.I).

Consequences:

- RHS evaluation in flight is **not** activation. A value still owned by
  the evaluator's own machinery is the evaluator's obligation; the
  construction domain cleans only what it has accepted.
- `ValueInstance` creation alone is not activation; the parent-child
  relation is **not** installed at activation — graph membership exists
  only at publication (§9). Activation installs exactly one thing:
  *cleanup responsibility transfer into the construction domain*, plus the
  identity record.
- The activation list is therefore exactly the set of obligations failure
  cleanup must discharge, in exactly reverse order. Nothing else.
- A field whose type does not require cleanup still activates (its
  identity is recorded), but carries no obligation; failure cleanup skips
  it as a no-op while preserving order evidence. This mirrors
  `formAggregateValue`, which emits obligations only for
  `requiresCleanup` fields (`AggregateValueSemantics.h:303-341`).

---

## 8. Copy / Move / Consume During Initial Installation

Law: the transfer semantics of an initial field installation are determined
**solely by the field's authoritative `TypeSemantics::assignmentMode`**,
resolved through `SourceProgramTypeContext::typeSemantics`
(`SourceProgramTypeContext.h:144-147`) — never by caller-supplied flags.

- **Copy field** (`AssignmentMode::Copy`): the RHS `ValueInstanceId` is
  copied by the existing copy path (`detail::copyAggregateValue` for
  aggregates, the straight-line copy kernels for builtins). Result: a
  **fresh** child `ValueInstanceId`, source unchanged, source's cleanup
  untouched. The fresh child is what activates — after its `ValueRecord`
  delta is applied (§7).
- **Move field** (`AssignmentMode::Move`): the **same** `ValueInstanceId`
  transfers into the construction domain; the source binding becomes
  `Uninitialized`/`IdentityState::none()` with
  `UninitializedCause::MovedFrom` (`SemanticState.h:200-204`); the external
  cleanup obligation transfers carrier to the construction `StagingId` via
  `transferActiveCleanupCarrierForMove`. What activates is the transferred
  identity itself — which, being an existing value, already has its
  `ValueRecord` (§7 precondition trivially satisfied).
- **Consume as RHS**: an explicit consume of a source binding is the Move
  case at the expression boundary, consistent with the frozen STEP_239 law
  (Consume is ownership transfer; expired aliases never revive). The
  transferred identity activates; the source history is permanent (§13).

Initial installation is **not** ordinary binding assignment and is **not**
parameter passing. Precedent: `FunctionSemantics.h:44` freezes that
function entry semantics are independent of assignment semantics; the same
separation applies here. Field installation is a distinct semantic
operation — *initial installation* — that reuses the existing transfer
primitives but has its own gate set (authoritative field type, child
freshness at production, construction-domain carrier). It must not be
"explained" as assignment to a field place, because no published field
place exists yet and `PlaceAuthority` (`PlaceAuthority.h:29-37`) governs
published roots only. Nor is it
`FunctionParameterEntryDisposition { Borrow, Consume }`
(`FunctionSemantics.h:54`), which governs call boundaries.

---

## 9. ValueRecord and Aggregate Graph Publication

Ruling on the two candidate directions from the task brief:

- **Direction 2 as stated** (create ordinary `ValueRecord`s only at
  completion) is rejected for *children*: it would require private shadow
  registries and private variants of every producing kernel — a duplicate
  authority, forbidden by the Phase 4 firewall. CF-R1 independently
  confirms this rejection: deferred parent freshness is *decidable only
  because* children are registry-visible before finalization (§7, §22).
- **Adopted**: child `ValueRecord`s are published by the ordinary producing
  kernels at the moment each child value comes into existence (exactly as
  `copyAggregateValue` already emits `createdValues` deltas,
  `AggregateValueSemantics.h:471-481`). The **parent** `ValueRecord` and
  the **aggregate graph** are unpublished until the atomic publication
  transition. A `ValueRecord` without an `AggregateValueRecord` is an
  ordinary standalone value — fully coherent under
  `isAggregateValueRegistryCoherent`, which quantifies over aggregate
  records, not over bare value records.

**Finalization barrier law (proposed freeze; CF-R1):**

> Between the start of the finalization operation (all fields active) and
> the completion of publication or failure, **no** value-producing semantic
> operation may run: no RHS evaluation, no nested construction, no child
> Copy, no fresh child initialization, no user-code call. The finalization
> region performs only bounded semantic work: propose parent candidate;
> validate candidate; `formAggregateValue`; assemble would-be state;
> four-layer validation; apply publication delta; or fail into cleanup.

Under the v0 serialized-evaluator premise (§9.1) this barrier is already
the natural shape of the operation — finalization is one bounded kernel
sequence invoked after the field loop, and no evaluation is interleaved
into it. This revision freezes it explicitly so the property does not
depend on evaluator courtesy: no new value can come into existence between
candidate validation and publication, so the validated freshness fact
cannot be invalidated before it is used (R1-09).

The atomic publication transition (one logical operation; no intermediate
state is observable by any ordinary operation):

1. **Propose** a parent candidate via the caller-supplied `MintFreshValue`
   callable. This is a proposal, not an authority and not a reservation
   (§4 vocabulary).
2. **Validate** the candidate *now*, against the complete current
   authoritative state: `isFreshValueInstanceId(valueRegistry, candidate)`
   and `isFreshInAggregateGraph(aggregateRegistry, candidate)`. Because
   every activated child and every nested parent was published before this
   point (§7 precondition, §6 nesting), a collision with any of them is
   visible here and rejects the candidate. Failure ⇒ Failing (§10.6).
3. Call `dualj::source::formAggregateValue`
   (`SourceAggregateSemantics.h:116-127`) with the authoritative schema
   from `deriveAuthoritativeAggregateSchema`, the validated candidate, and
   the ordered activated child ids. `std::nullopt` ⇒ fail closed into
   Failing (§10.6). This is the **only** call site of the formation
   primitive in construction: it runs once, after every child has
   activated, consuming the complete ordered child list. There is no
   progressive construction-private graph. Its unique-children and
   parent≠child gates remain as a second, structural firewall behind the
   freshness rejection of step 2 (§22.I).
4. Assemble the would-be registry state: existing registries + parent
   `ValueRecord` + the formed `AggregateValueRecord` + formed child
   obligations + (iff parent type `requiresCleanup`) one external
   `CleanupObligation` for the parent destined for the destination
   `BindingId`. Run all four validation layers on the would-be state
   (`isAggregateRegistryWellFormed`, `isAggregateRegistryTypeCoherent`,
   `isAggregateValueRegistryCoherent`,
   `isAggregateRegistryAuthoritativelyConsistent`). Any failure ⇒ Failing.
5. Apply the delta: parent `ValueRecord` appended (the parent id becomes
   an actual ValueInstance at this instant); aggregate record appended;
   for each activated cleanup-carrying child, the `StagingId`-carried
   external obligation is retired exactly once as the formed
   parent-anchored `AggregateChildCleanupObligation` takes over (net
   effect: cleanup responsibility moves from construction carrier to
   aggregate hierarchy — never zero owners, never two carriers; §9.2);
   parent external obligation installed with carrier = destination
   binding; destination `BindingFact` becomes `Initialized` with
   `IdentityState::exact(parent)`.
6. Only after this step do field Read, whole Copy, whole Move, and
   aggregate cleanup retirement become reachable for this value — and they
   then operate through the frozen Phase 4 kernels unchanged.

`CompleteUnpublished` (§5) is exactly the checkpoint between steps 4 and 5:
validated, unapplied. Because no ordinary operation reads
construction-private state, and because every ordinary aggregate kernel is
gated on `isAggregateValueRegistryCoherent` over the *ordinary* registries,
no half-built aggregate is observable even in principle (CF-12/13/14).

**Publication moments, summarized**: child `ValueRecord`s — at child
production, before activation; parent candidate proposal and validation —
inside the finalization barrier, after all children are active; parent
`ValueRecord`, `AggregateValueRecord` graph, child obligation
re-anchoring, parent external obligation, destination binding
initialization — all in the single step-5 transition. The ordinary
aggregate registry therefore only ever contains complete published
aggregate values (fail-closed default, confirmed).

### 9.1 The five identity moments

Re-adjudicated under CF-R1 (the old four-moment model with "reservation at
construction-domain creation" is rejected; five distinctions are now
semantically clearer):

1. **Child creation** — each child becomes a real ValueInstance through
   its producing kernel; its `ValueRecord` is applied before the field
   activates (§7).
2. **Parent proposal** — only after all fields are active, the
   finalization operation requests an id candidate from the mint callable.
   The candidate is a proposal; it confers no authority and no
   reservation.
3. **Parent validation** — the candidate is checked against the current
   authoritative state (`isFreshValueInstanceId`,
   `isFreshInAggregateGraph`). A validated candidate is finalization-local:
   while it is pending, no nested construction, Copy mint, or fresh child
   creation can occur (finalization barrier, §9).
4. **Parent becomes a ValueInstance** — only in the successful atomic
   publication, when the parent `ValueRecord` is emitted.
5. **Public reachability** — the destination `BindingFact` becomes
   `Initialized` with `IdentityState::exact(parent)` in that same
   publication transition.

Concurrency premise (explicitly bounded, and now *less* load-bearing):
Struct v0 assumes a **serialized semantic kernel evaluator**. Under CF-R1
this premise is no longer asked to prove reservation uniqueness — there is
no reservation. Its only remaining role is to make the finalization
barrier trivially achievable (no interleaved value production during one
bounded kernel sequence) and to keep mint proposals sequential. If
evaluation is ever parallelized, what must be serialized is the
propose→validate→publish region (so freshness cannot go stale inside the
barrier) — still without any reservation registry. No threading mechanism
is designed here.

### 9.2 Cleanup carrier ownership across the lifecycle

For each activated cleanup-requiring child, exactly one carrier at every
instant:

| Moment | Carrier of the child's external obligation |
|---|---|
| Before activation (mid-RHS) | the producing machinery's carrier (e.g. source `BindingId`, or a nested construction's `StagingId`) — never the outer domain |
| After activation, before parent publication | the construction domain's `StagingId` |
| At/after parent publication | none external — the obligation becomes the parent-anchored `AggregateChildCleanupObligation`; the *parent's* external obligation (iff `requiresCleanup`) is carried by the destination `BindingId` |
| After parent whole-Move | parent external obligation re-carried to the destination binding by `transferActiveCleanupCarrierForMove`; child anchors unchanged (same parent V) |

The publication handoff (child `StagingId`-carried obligation retired as
the parent-anchored obligation activates) is one logical step: never zero
owners (the child is always answerable to exactly one cleanup authority),
never two carriers for one obligation (`isCleanupRegistryWellFormed`
uniqueness, `SemanticState.h:280-291`; double/fake cleanup fail-closed in
`retireAggregateSubtree`). CF-R1 note: this handoff happens at
publication, when the parent-anchored obligations are first *formed* —
the parent anchor is available exactly then, because the parent identity
is created in the same transition. No child obligation ever needs the
parent id earlier than that (§22.C).

---

## 10. Failure Semantics

### 10.1 What failure is

Construction failure = any fail-closed `std::nullopt` / rejected gate
between construction-domain creation and completed publication:

- RHS evaluation failure of field k (including a nested construction that
  itself failed);
- ownership transfer unavailable at activation (e.g. attempted Move from a
  binding without ownership authority; attempted borrow escape, §16);
- child identity collision at production (a producing kernel's mint
  proposal rejected by the producing kernel's own freshness checks);
- parent candidate freshness rejection at finalization (§9 step 2);
- `formAggregateValue` gate failure (§9 step 3);
- any of the four publication validation layers failing (§9 step 4).

### 10.2 What failure is not

- Not a parse/type error — those are
  `SourceSyntaxDiagnosticKind` / `SourceNominalFormationDiagnosticKind`
  facts produced before any construction begins.
- Not a transaction abort. Nothing is "undone"; obligations are
  *discharged*, history is not rewritten (§12, §13).
- Not a user-visible exception. Struct v0 adds no exception machinery.

### 10.3 What failure cleanup covers

Exactly the construction-carried obligations: the ordered activation list,
cleaned in reverse (§11). Not-yet-activated fields contribute nothing.
No parent artifact requires cleanup: before finalization no parent id
exists at all; a failed parent candidate never became a ValueInstance
(§10.6), so there is no parent `ValueRecord`, obligation, graph, or
binding to retire — nothing was ever emitted for it.

### 10.4 Failure result

Following the existing bounded-enum conventions
(`ContractProjectionFailureKind`, `CallableResolutionStatus`), the future
implementation should return a bounded internal result, e.g. a
`std::variant` of a success payload (published parent id + destination
binding fact) and a failure fact carrying:

- a `ConstructionFailureKind`-style enum (candidate kinds:
  `FieldEvaluationFailed`, `ActivationTransferUnavailable`,
  `ChildIdentityNotFresh`, `ParentCandidateNotFresh`, `FormationRejected`,
  `AuthorityCheckFailed`);
- the failing `FieldId` and activation ordinal where applicable;
- evidence that cleanup completed (`CleanedFailed`), so downstream
  reporting never has to guess whether obligations leaked.

This is a candidate shape, deliberately not a designed Result/Exception
language. It carries enough diagnostic fact for compiler/runtime reporting
and nothing more.

### 10.5 Can cleanup itself fail?

No new failure channel is introduced. Cleanup retirement here is a semantic
registry transition over state the construction domain provably owns
(checked at activation), executed by the existing exactly-once kernels;
their fail-closed `std::nullopt` results are *evidence of an internal
invariant violation*, not a runtime error path programs can observe. Struct
v0 does not permit user code inside cleanup. If a retirement kernel returns
`std::nullopt` during failure cleanup, that is a kernel-contract bug to be
caught by adversarial tests, not a semantic state.

### 10.6 Failed parent candidate semantics (CF-R1)

If the final parent candidate fails freshness validation, or if formation
or an authority gate fails after the candidate passed freshness:

> The candidate **never became a ValueInstance**. It has no `ValueRecord`,
> no cleanup obligation, no aggregate graph, and no binding. There is
> nothing parent-shaped to retire. Failure cleanup covers exactly the
> activated children owned by the construction domain, in reverse
> activation order (§11).

Re-proposal of the same numeric id: the freshness law
(`isFreshValueInstanceId`, `isFreshInAggregateGraph`) guarantees uniqueness
of **actual, registry-visible identities only**. A failed, never-published
proposal created no identity and burned nothing. If the same numeric id is
proposed again later and is fresh against the then-current registries at
that later validation, the identity law does not forbid accepting it; if it
has since become visible (e.g. minted by an intervening value producer),
the later validation rejects it. This document states exactly that and
invents no global "all proposed ids are burned forever" rule — no frozen
semantics requires one.

**The failure law, frozen-candidate form** (brief §18): construction
failure is *rollback of unpublished ownership obligations* — it MAY clean
construction-owned values, active child obligations, and unpublished
aggregate resources; it MUST NOT reverse prior external mutation, I/O,
already-observed side effects, or source Consume/Move history. This
document freezes that law (§11–§13) and found no counterexample. CF-R1
does not disturb it.

---

## 11. Reverse Cleanup Law

Law (proposed freeze):

> On any failure after k ≥ 0 activations, the construction domain retires
> exactly the k activated obligations, in strictly reverse activation
> order, each exactly once, then transitions to `CleanedFailed`.

- **D1 — only activated children**: cleanup touches only obligations the
  domain currently carries (carrier == construction `StagingId`). Proved
  per-construction by the activation list itself.
- **D2 — never-activated fields produce no cleanup**: no value was
  accepted, no carrier transfer occurred, no obligation exists. A field
  whose RHS failed mid-evaluation is cleaned — if it produced anything —
  by the failing evaluation's own machinery before its failure fact
  propagates; the outer domain never saw it.
- **D3 — nested recursion**: if an activated child is itself a published
  aggregate (installed per §14), its retirement uses
  `detail::retireAggregateSubtree` (`AggregateValueSemantics.h:604-639`),
  which already implements recursive exactly-once discharge with
  double/fake-cleanup fail-closed witnesses. The reverse-order law applies
  at each level independently: outer fields reverse their own activation
  order; each nested subtree is discharged by its frozen kernel.
- **Reverse-order rationale**: it is the unique order consistent with
  obligation acquisition embodied in `OwnedResultStagePhase` (callee
  locals cleaned before boundary handoff, `OwnedFunctionResultStaging.h:333`)
  and in lexical cleanup scopes (`CleanupScopeSemantic`,
  `CleanupDomainSemantics.h:15-22`, child scopes retire before parents).
  Forward order would clean a potentially-depended-upon value before its
  dependents; reverse order never does.
- **D4 — cleanup failure**: §10.5.

---

## 12. External Side-Effect Non-Rollback

Law (freeze candidate; consistent with STEP_236/STEP_239 frozen law):

> Construction failure cleanup discharges construction-owned obligations.
> It is **not** transactional rollback of computation history. Observable
> effects already produced by evaluated RHS expressions — I/O, mutation of
> other objects, global state updates, external calls — remain in effect.

Concretely: if field `a`'s RHS performed I/O and field `b` fails, cleanup
retires `a`'s obligation if one exists, but the I/O happened. DualJ already
tracks effect capability, not effect reversal (`IoPermission`,
`PublicContract.h:62`). No rollback mechanism exists anywhere in the
semantic layer and none is added.

This law is what makes the state machine small: failure handling needs only
the activation list, because everything not on the list is either (a)
someone else's obligation or (b) irreversible history.

---

## 13. Consume Non-Resurrection

Law (freeze candidate; direct consequence of STEP_239):

> A value consumed/moved into a construction domain is really transferred.
> If a later field fails, cleanup may discharge the transferred value (now
> construction-owned), but the source binding is **not** restored: it stays
> `Uninitialized` with `UninitializedCause::MovedFrom`, its aliases stay
> expired, and its Move/Consume history is unchanged.

Example: `a: MoveType ← consume(x)` activates; `b` fails. Result: the
transferred value is retired exactly once by reverse cleanup; `x` remains
moved-from. Resurrecting `x` would require re-minting or rebasing an
identity — both forbidden: identity transfer is carrier-only
(`moveAggregateValue` keeps the same V), and rebasing expired aliases is
frozen as impossible ("expired aliases never revive", STEP_239).

---

## 14. Nested Aggregate Construction

Scenario: `Outer { inner: Inner, x: Float64 }`.

- Evaluating RHS for `inner` runs Inner's **complete** state machine,
  including finalization and publication. The result is an ordinary
  published Inner value carried by a temporary/staging carrier. There is
  no "half-built Inner inside a half-built Outer": the nested machine
  finishes or fails entirely before the outer activation step. Under CF-R1
  this ordering is additionally what makes identity closure work: Inner's
  parent id was proposed, validated, and published *before* Outer ever
  proposes its own candidate, so Inner's parent is registry-visible to
  Outer's finalization freshness check (§22.H).
- If Inner's construction fails, the outer field evaluation fails; Outer
  installs nothing invalid (CF-08).
- Installation into Outer follows §8 by Inner's authoritative
  `TypeSemantics`: Copy ⇒ fresh copy of the whole Inner graph (source
  Inner unchanged); Move ⇒ same root identity transferred, child structure
  carried along by the frozen graph.
- If Outer fails at a later field: the installed Inner is on the outer
  activation list; reverse cleanup retires it via
  `detail::retireAggregateSubtree` — the whole Inner subtree (its own
  children included) exactly once (CF-07).
- Parameter-passing precedent preserved: just as
  `FunctionParameterEntryDisposition` is independent of assignment
  (`FunctionSemantics.h:44`), "Inner was produced by an expression" does
  not auto-imply Copy or Move; the field's authoritative semantics decide.

---

## 15. Zero-Field Struct

Law (CF-R1 corrected):

> Zero-field construction has no field evaluation at all: `Constructing`
> immediately reaches the finalization barrier (the activation list is
> empty). There it proposes a parent candidate, validates freshness against
> the current registries, forms via `formAggregateValue` (whose gates
> accept `children.size() == schema.size() == 0` trivially), passes the
> four layers, and publishes like any other aggregate. No early
> reservation is required or present.

- The value is nominally distinct: its `SemanticType` is the
  `NominalTypeInstanceId`, never collapsed to a builtin or unit.
- It receives its own fresh parent `ValueInstanceId` and `ValueRecord` at
  publication; identity is not optimized away because of empty layout —
  the representation firewall (§2.8) forbids layout reasoning from
  reaching this layer at all.
- Its `TypeSemantics` come from `TypeUniverse::finalizeNominalType`:
  empty field set ⇒ `AssignmentMode::Copy`, `requiresCleanup == false`
  (`TypeUniverse.h:140-141`). Whole Copy therefore mints a fresh identity;
  no cleanup obligation exists, consistent with `formAggregateValue`
  emitting zero child obligations.
- Failure cleanup of a construction that failed *before* any activation
  (including a zero-field construction whose candidate or formation fails)
  is the empty reverse traversal: nothing happens, `CleanedFailed` (CF-01,
  R1-06, R1-07).

---

## 16. Borrow / View Firewall

Law (proposed freeze):

> Construction accepts only owned results into ownership positions. A
> borrowed observation can never become an owned field by passing through
> a constructor.

Grounding in frozen machinery:

- Field Read of a Move-typed field already yields only
  `FieldReadRealization::BorrowedObservation`
  (`FieldReadSemantics.h:33-36,74-85`) — it mints no owned value.
- Root authority derivation already distinguishes ownership:
  `deriveRootPlaceAuthority` maps `SourceOwnershipFlowState::Borrowed` to
  `{read=true, mutate=false, ...}` with no ownership transfer capability
  (`SourcePlaceAuthority.h:73-97`).
- Therefore, at activation (§7), the transfer into the construction
  domain's `StagingId` has **something to transfer only if the RHS
  produced an owned value**. A borrowed RHS has no external obligation
  carried by the observer; attempting Move installation from borrowed
  authority fails closed — there is no owned carrier to re-carrier.
- The single legal path from a borrowed observation to an owned field is an
  **explicit Copy** of a Copy-typed field: the copy kernel mints a fresh
  owned identity, which then activates normally. Move-typed fields admit
  no such conversion (copy of a Move aggregate fails closed,
  `AggregateValueSemantics.h:393-394`), so a borrowed Move-typed value can
  never be installed — fail closed.

Escaping field projections/views and self-relative owner+view remain
deferred (§20); nothing in construction creates a view. Construction is
not a borrow-escape loophole (CF-18).

---

## 17. Construction vs Field Replacement

Boundary law:

> **Initial installation** (this phase) creates the child of a field that
> has never held a value, inside an unpublished aggregate.
> **Field replacement** (next phase) exchanges the child of an already
> published, ordinary-observable aggregate.

They differ in every gate that matters:

| Aspect | Initial installation | Field replacement (future) |
|---|---|---|
| Aggregate state | pre-publication, unobservable | published, observable |
| Old child | does not exist | exists, must be retired exactly once |
| Authority | construction domain + authoritative schema | `PlaceAuthority.replace` on a published root (`PlaceAuthority.h:29-37`) |
| Failure visibility | nothing was ever observable | intermediate states would be observable — hence a different protocol |
| Validation | four layers once, at publication | coherence must hold at every observable instant |

The two may later share the cleanup-retirement primitives
(`retireAggregateSubtree`, `retireActiveCleanupForOverwrite`), but sharing
a primitive does not merge the operations. This research defines and
freezes **initial installation only**; no replacement semantics, code, or
"replace during construction" hybrid is introduced. A construction that
needs "replacement" of an already-activated field is by definition still in
initial installation: the not-yet-published field is simply re-done before
publication under the ordinary failure/cleanup rules — and since the
aggregate is unobservable, this raises no replacement-phase questions.

---

## 18. Adversarial Scenarios CF-01..CF-18

- **CF-01 first field fails** — Zero activations. Reverse cleanup of the
  empty list: nothing. Under CF-R1 no parent id was ever proposed; no
  `ValueRecord`, no graph, no binding. Result: `CleanedFailed`, nothing
  observable. Verdict: **no child active, no cleanup, parent never
  proposed and never published.**
- **CF-02 third field fails after two succeed** — Activation list = [a, b].
  Reverse cleanup retires b's then a's construction-carried obligations,
  each exactly once. c never activated: no obligation. Verdict: **reverse
  cleanup of exactly the first two active obligations.**
- **CF-03 field A side effect, field B fails** — a's obligation (if any)
  retired; the side effect stands (§12). Verdict: **construction-local
  cleanup; external side effect remains.**
- **CF-04 field A consumes x, field B fails** — Transferred value retired
  once; `x` stays moved-from (§13). Verdict: **x does not resurrect.**
- **CF-05 field A is Copy** — Copy kernel minted a fresh child (validated
  fresh by the copy kernel itself); source unchanged; fresh child
  activates after its `ValueRecord` is applied. Verdict: **source
  ValueInstance unchanged; fresh field ValueInstance.**
- **CF-06 field A is Move** — Same V transferred; source uninitialized
  (MovedFrom); carrier now the construction `StagingId`. Verdict: **same V
  transferred; source no longer owns it.**
- **CF-07 nested Inner succeeds, Outer later fails** — Inner published as
  an ordinary value, then installed into Outer per §14; Outer failure
  retires the whole Inner subtree exactly once via
  `retireAggregateSubtree`. Verdict: **Inner's ownership transferred to
  Outer's domain at activation; cleanup discharges it recursively,
  exactly once.**
- **CF-08 nested Inner itself fails** — Inner's own machine ends
  `CleanedFailed`; Outer's field evaluation receives failure; Outer
  activates nothing for that field and enters Failing with only prior
  activations. Verdict: **no invalid child installed, ever.**
- **CF-09 zero-field Struct** — Publishes per §15: own fresh identity
  proposed and validated at finalization, nominal type, Copy semantics, no
  obligations. Verdict: **publishes correctly; no layout tricks; no early
  reservation.**
- **CF-10 duplicate/reused parent id** (re-adjudicated, CF-R1) — There is
  no construction-start reservation. A duplicate/reused parent **candidate**
  fails at **finalization freshness validation** (§9 step 2): proposed only
  after all children are active, checked against the current
  `ValueRegistry` + `AggregateGraph`, before any parent artifact exists.
  Verdict: **fails at finalization, before publication; the candidate never
  becomes a ValueInstance (§10.6).**
- **CF-11 duplicate child id** (re-adjudicated, CF-R1) — Child-producing
  kernel freshness is preserved unchanged: a producing kernel's colliding
  mint proposal is rejected by that kernel's own
  `isFreshValueInstanceId` / `isFreshInAggregateGraph` checks; two fields
  resolving to the same child id are still rejected by
  `formAggregateValue`'s unique-children gate. Added: **parent-vs-child
  collision** is rejected *first* by `ValueRegistry` freshness at
  finalization, because every activated child's `ValueRecord` already
  exists before the parent candidate is proposed (§7 precondition);
  `formAggregateValue`'s unique/self-exclusion gates remain the second
  fail-closed structural firewall (§22.I). Verdict: **fails, fail-closed
  at the earliest gate.**
- **CF-12 pre-publication parent observed by field Read** — Impossible by
  API: field Read derives from a `Place` rooted in a `BindingId`
  (`Place.h`; `PlaceRootKind::Binding` is the only root kind) plus flow
  facts; under CF-R1 there is not even a parent id before finalization,
  and no binding ever receives one before publication.
  `deriveFieldReadSemantics` has no input channel for a bare unpublished
  id. Verdict: **impossible by API — unreachable, not merely rejected.**
- **CF-13 pre-publication parent whole-Copied** — `copyAggregateValue`
  requires `isAggregateValueRegistryCoherent` over ordinary registries
  containing the source record; the parent has no record (and, before
  finalization, no id at all). Verdict: **rejected / unreachable.**
- **CF-14 pre-publication parent whole-Moved** — `moveAggregateValue`
  operates on binding pairs and requires the coherent registry; no binding
  points at the parent. Verdict: **rejected / unreachable.**
- **CF-15 cleanup obligation activated twice** — Activation appends once
  per field per construction; duplicate child ids are rejected (CF-11), so
  one obligation can never be carried twice for one child;
  `isCleanupRegistryWellFormed` uniqueness is re-checked at publication.
  Verdict: **impossible; any witness fails closed.**
- **CF-16 failure cleanup attempts twice** — The Failing → CleanedFailed
  transition consumes the activation list; after it the domain carries
  nothing and the machine is terminal. `retireAggregateSubtree` fails
  closed on an already-inactive obligation (double-cleanup witness).
  Verdict: **exactly-once invariant maintained.**
- **CF-17 construction succeeds but authority check fails before
  publication** — The four-layer check runs on the would-be state *before*
  the delta is applied (§9 step 4); failure ⇒ Failing, reverse cleanup, no
  publication; the validated candidate never becomes a ValueInstance
  (§10.6). Verdict: **fails closed; no ordinary runtime-invalid
  aggregate publication.**
- **CF-18 borrowed field value attempts ownership escape** — Per §16: a
  borrowed observation carries no transferable ownership; Move installation
  from it fails closed. Only an explicit Copy of a Copy-typed field
  creates an owned child. Verdict: **rejected unless an explicit legal
  Copy creates the owned value.**

### CF-R1 adversarial scenarios R1-01..R1-10

- **R1-01 nested construction former collision** — Outer starts; under the
  corrected model Outer has **no** parent id. Inner constructs, finalizes,
  and publishes with parent V100. Outer completes its remaining fields,
  reaches finalization, and its mint proposes V100.
  `isFreshValueInstanceId(valueRegistry, V100)` is false — Inner's
  `ValueRecord(V100)` has existed since Inner published, before Outer's
  field activated (§7 precondition). Verdict: **rejected at finalization;
  the collision class is closed by registry visibility, not by any
  reservation.**
- **R1-02 child Copy former collision** — Outer has no parent id. A Copy
  field produces child V100; `ValueRecord(V100)` is applied before the
  field activates. Outer's final parent proposal V100:
  `isFreshValueInstanceId` false. Verdict: **rejected.**
- **R1-03 child Move identity** — A Move field activates the existing
  value V100 (its `ValueRecord` long since present). Outer's final parent
  proposal V100: not fresh. Verdict: **rejected because V100 is an
  existing ValueInstance.**
- **R1-04 multiple nested levels** — Outer → Middle → Inner. Each nested
  machine completes (including finalization and publication) before the
  enclosing field activates; no unfinished level holds any parent id; each
  parent id is proposed only at its own level's finalization, when every
  descendant id is already registry-visible. By induction over nesting
  depth, every proposal is checked against a registry state that contains
  all previously created identities. Verdict: **no private-reservation
  collision class exists at any depth.**
- **R1-05 globally fresh final parent** — All children complete; proposal
  V500 is absent from the value registry and the aggregate graph.
  Verdict: **finalization may proceed** to formation, four-layer
  validation, and publication.
- **R1-06 zero-field Struct** — No field evaluation exists; `Constructing`
  reaches finalization immediately; propose, validate, form the empty
  aggregate, publish (§15). Verdict: **resolved with no early
  reservation.**
- **R1-07 parent candidate collision** — Candidate fails freshness.
  Verdict: **no parent ValueInstance, no parent `ValueRecord`, no graph,
  no binding; reverse-clean the currently activated children;
  `CleanedFailed` (§10.6).**
- **R1-08 formation fails after candidate passes freshness** — The
  candidate was validated finalization-locally, then `formAggregateValue`
  or an authority gate rejects. Verdict: **the candidate never becomes an
  actual published ValueInstance; the parent remains absent; child failure
  cleanup proceeds normally (§10.6).**
- **R1-09 no evaluation after candidate validation** — The finalization
  barrier law (§9) forbids any value-producing operation between candidate
  validation and publication/failure; under the serialized-evaluator
  premise the region is one bounded kernel sequence with no evaluation
  interleaved. Since no new value can come into existence inside the
  barrier, the validated freshness fact cannot be invalidated before use.
  Verdict: **proved by the barrier law + serialized premise; frozen
  explicitly so it does not rest on evaluator courtesy.**
- **R1-10 child ValueRecord visibility** — Research invariant: immediately
  before parent candidate validation, for every activated child,
  `findValueRecord(child)` exists and its type agrees with the
  authoritative field type. This follows from the §7 child publication
  precondition (production commits the child's ordinary result before
  activation) plus `isValueRegistryWellFormed` uniqueness. Verdict:
  **frozen as a research invariant; the future implementation's
  adversarial tests must witness it.**

---

## 19. Minimal Implementation Surface

Question posed by the brief: **can existing SemanticState primitives + one
small construction-specific state object implement this?**

Answer: **Yes** — and after CF-R1 the claim is *stronger*, because the
`Constructing`-phase state needs even less than previously proposed. The
required future slice is:

1. **One construction state object** (a struct, not a class hierarchy):
   phase enum (5 values, §5), target `SemanticType` (nominal), the
   construction `StagingId`, and the ordered activation list
   `(FieldId, ValueInstanceId, cleanup-carried bool)`. **No parent id
   field.** Nothing else. No registries, no caches, no type data, no
   reservation record.
2. **A field-step kernel** per field: resolve field semantics via
   `SourceProgramTypeContext::typeSemantics`; run the Copy/Move transfer
   using existing kernels; require the child's ordinary result (incl. its
   `ValueRecord`) already applied (§7 precondition); transfer the external
   obligation to the construction `StagingId` via
   `transferActiveCleanupCarrierForMove`; append the activation record.
   Fail-closed `std::optional`.
3. **A finalization/publication kernel** implementing §9 steps 1–6 as one
   bounded operation: obtain a parent candidate from the mint callable,
   validate freshness against the current registries, call
   `dualj::source::formAggregateValue`, run the four validation layers on
   the would-be state, then apply the atomic delta including the carrier
   handoff of §9.2. The parent candidate is a **local value of this
   kernel** (brief option B), not a persistent field — fewer states, less
   invalid-state surface. Fail-closed.
4. **A failure-cleanup kernel**: reverse traversal of the activation list,
   calling `retireAggregateSubtree` / `retireActiveCleanupForOverwrite` as
   appropriate; emits the `CleanedFailed` evidence. Fail-closed.
5. **A bounded result type** per §10.4 (variant of success payload /
   failure fact).
6. **A source adapter** (later phase, when an evaluator exists): walks the
   authoritative schema in declaration order and drives the field-step
   kernel, then invokes the finalization/publication kernel once. No
   parser/syntax decisions here.

What is deliberately **not** needed: new carrier kinds, private registries,
a second type/schema/semantics path (the adapter consumes
`deriveAuthoritativeAggregateSchema`), rollback machinery, a general
transaction framework, **a reservation registry, a shared reservation
manager, or any new identity authority** (CF-R1), or any change to frozen
Phase 4 kernels.

Type-safety closure (brief §15): root nominal type, authoritative fields,
field `SemanticType`s, and field `TypeSemantics` all come from
`SourceProgramTypeContext` / `TypeUniverse` queries. The construction
kernels take **no** schema, semantics, or type parameters from callers;
the P4-A/P4-B authority holes are not reintroduced. Type, schema, and
semantics can never arrive as three detached inputs.

---

## 20. Deferred Items

- Constructor surface syntax and parser/AST nodes (all forms: `S(...)`,
  `S { ... }`, `new S(...)`, named/positional/generated constructors).
- Field Replacement (next phase; §17 boundary; may share cleanup
  primitives but is a distinct operation).
- Callable Field Boundary; escaping field projections/views; self-relative
  owner+view.
- Any source-level evaluator driving construction (the adapter in §19.6);
  the interleaved order law (§6) constrains that evaluator's design.
- Parallel evaluation. If it ever arrives, the propose→validate→publish
  finalization region must be serialized so freshness cannot go stale
  inside the barrier (§9.1) — note this is *not* a reservation subsystem;
  no such subsystem is introduced in any case.
- Rich diagnostic payloads beyond the bounded failure fact (§10.4).
- MLIR/LLVM/layout/storage realization of construction; Step 240 E2E.

---

## 21. Risks / Open Questions

1. **Carrier handoff granularity (§9.2)**: the publication step retires N
   child `StagingId`-carried obligations while forming N parent-anchored
   obligations. This is specified as one logical transition, but the future
   implementation must sequence registry mutations so that no intermediate
   *ordinary* state is visible to any kernel. Under the finalization
   barrier (§9) and the serialized-evaluator premise this is automatic; it
   is still the slice's most delicate point.
2. **Builtin-only existing fresh-init**: `initializeFreshValueIntoUninitializedBinding`
   resolves semantics via `intrinsicTypeSemantics` (builtin-only). The
   field-step kernel must resolve through the authoritative
   `SourceProgramTypeContext::typeSemantics` instead (as the aggregate
   layer already does with its `semanticsOf` resolver). This is a wiring
   requirement, not new semantics.
3. **Failure-fact payload minimalism**: exactly how much diagnostic fact
   (field ordinal? failing kernel identity?) belongs in the v0 failure
   result is left to the implementation review; enum + `FieldId` +
   cleanup-completed evidence is the proposed floor.
4. **Zero-field regression guard**: trivially satisfied by the machine,
   but adversarial tests should include it to prevent an "empty means
   skip publication" regression.
5. **No source evaluator exists**: the state machine is defined against
   abstract RHS evaluation. Any future evaluator must preserve the
   interleaved order law (§6); that law constrains evaluator design and
   should be cited when the evaluator is specified.
6. **Barrier enforcement is structural, not yet witnessed by code**: the
   finalization barrier is sound under the serialized premise, but the
   future implementation review should confirm the field-step kernel and
   the finalization kernel are not callable in interleaved order (e.g. by
   making the finalization kernel consume the construction state object).

---

## 22. CF-R1 — Deferred Parent Identity Closure

This section records the blocker, the rejected design, and the correction.
It is the normative account of parent identity for this research.

### 22.A The blocker

The previous revision required: (a) the parent `ValueInstanceId` is minted
and reserved at construction-domain creation; and (b) no shared reservation
authority is needed, justified by "Struct v0 has a serialized semantic
evaluator." That justification is invalid:

> serialized execution ≠ only one live construction domain.

Nested construction makes multiple construction domains simultaneously live
under a single-threaded evaluator, and the frozen freshness checks
(`isFreshValueInstanceId`, `isFreshInAggregateGraph`) inspect only the
*ordinary authoritative registries* — they cannot see another domain's
private reservation.

Concrete counterexamples (both under one serialized evaluator):

- *Nested*: Outer starts and reserves parent V100. Evaluating `Outer.inner`
  starts Inner's construction; Inner's mint proposes V100 (say for one of
  its children or its own parent). V100 ∉ ValueRegistry and ∉
  AggregateGraph — Outer's parent is unpublished — so the existing checks
  judge V100 fresh. The private reservation is violated undetectably.
- *Child Copy*: Outer reserves parent V100; a later Copy field's mint
  proposes V100 for the fresh child; the registries still judge it fresh.
  Same hole, no nesting required.

Therefore claims A (parent reserved at domain creation) and B (no shared
reservation authority needed) cannot both hold. One of them had to go.

### 22.B Frozen-law audit (does any frozen law require an early parent id?)

**No.** Audited frozen surfaces:

- `CleanupObligation { value, scope, carrier, active }`
  (`SemanticState.h:270-278`) is keyed by the *child's* value id and
  carries a `BindingId`/`StagingId` carrier — no parent field. The
  construction-phase carrier model (children carried by the domain's
  `StagingId`) never references a parent id.
- `AggregateChildCleanupObligation { child, parent, active }` *does* name
  the parent — but it is created only by `formAggregateValue`
  (`AggregateValueSemantics.h:303-341`), i.e. at formation time, which this
  architecture places after all fields are active. The frozen cleanup
  hierarchy (§2.5) constrains the *published* graph, not the construction
  process.
- `formAggregateValue(schema, type, parent, children)` takes the parent id
  as an ordinary call-time parameter; nothing in its gates requires the id
  to have existed earlier.
- `copyAggregateValue` / `moveAggregateValue` / `retireAggregateCleanup`
  operate exclusively on published aggregates reached through bindings.
- No frozen source-order, activation, cleanup, non-rollback,
  non-resurrection, borrow-firewall, or representation-firewall law
  mentions parent identity timing.

Conclusion: no already-frozen semantic law depends on the parent id
existing before field evaluation. Deferred parent identity is legal.

### 22.C Corrected parent identity law (proposed freeze)

> During `Constructing`, **no parent `ValueInstanceId` exists** — not as a
> value, not as a reservation. Construction-private state is exactly:
> target nominal type, construction `StagingId`, ordered activation list,
> phase evidence. After all fields are active, the bounded finalization
> operation proposes a parent candidate, validates it against the
> then-current `ValueRegistry` and `AggregateGraph`, forms the complete
> aggregate, validates the would-be publication, and publishes atomically.
> The parent becomes an actual ValueInstance only in that publication
> transition. A failed candidate never became a ValueInstance (§10.6).

Why this works (formal argument): before the parent candidate is proposed,
every field RHS has completed; every activated child is already a real
ValueInstance; every activated child already has its `ValueRecord` (§7
precondition); every completed nested Struct has already published (§6,
§14). Therefore at proposal time, all existing child ids, all nested
aggregate parent ids, and all previous ordinary values are visible in the
authoritative registries — which are exactly what the frozen freshness
checks inspect. Freshness of the candidate is thus decidable with the
existing identity law and nothing else.

### 22.D Finalization barrier (proposed freeze)

Stated in §9 and repeated here normatively: between "all fields active" and
"publication success/failure", only bounded non-producing semantic work may
run (propose, validate, form, validate, apply, or fail). No RHS evaluation,
no nested construction, no Copy mint, no fresh initialization, no
user-code call. This is already implied by the architecture's shape
(finalization is one bounded kernel sequence after the field loop, under a
serialized evaluator); it is frozen explicitly so the freshness fact
validated at proposal cannot be invalidated before use (R1-09).

### 22.E Nested proof (R1-01, R1-04)

By induction on nesting depth. Base: a depth-0 construction proposes its
parent when all its (non-aggregate or already-published) children are
registry-visible; freshness is checked against the complete current world.
Step: assume every construction nested inside level L publishes its parent
before level L's corresponding field activates (frozen nested-completion
law, §14). Then when level L finalizes, every descendant parent id and
child id is registry-visible, so level L's candidate validation sees them
all and rejects any collision. No level ever holds a parent id while a
descendant is constructing, so no private-reservation collision class
exists. ∎

### 22.F Child-collision proof (R1-02, R1-03, R1-10)

Every activated child has its `ValueRecord` applied before activation (§7
precondition; R1-10 invariant). The parent candidate is proposed strictly
after all activations and checked with `isFreshValueInstanceId` against the
value registry that contains those records, and with
`isFreshInAggregateGraph` against the aggregate graph. Any candidate equal
to a Copy-produced child (R1-02), a Move-transferred existing child
(R1-03), or any other existing value is rejected before formation.
`formAggregateValue`'s unique-children / parent≠child gates remain as an
independent second firewall — defense in depth, not the first line. ∎

### 22.G Implementation-surface consequence

The `Constructing` state object shrinks (no parent id field); the parent
candidate becomes a local of the bounded finalization/publication kernel;
no reservation registry, reservation manager, global construction list, or
identity authority is introduced. The mint callable remains a *proposer*;
the kernels remain the *validators*. CF-G25 re-evaluated accordingly
(§23.M).

### 22.H What did not change

Source order (§6), the activation point (§7), the construction `StagingId`
carrier model (§4, §9.2), reverse exactly-once cleanup (§11), external
side-effect non-rollback (§12), Consume non-resurrection (§13), nested
completion before outer activation (§14), zero-field nominal identity
(§15), the borrow/view firewall (§16), initial installation ≠ field
replacement (§17), four-layer publication validation (§9), and the
representation firewall (§2.8) are all preserved verbatim in substance;
CF-R1 touched only parent identity timing and its direct consequences.

---

## 23. Final Gate

This research:

- defines the construction ontology (§4), state machine (§5), evaluation
  order (§6), activation point with the child publication precondition
  (§7), copy/move/consume installation semantics (§8), ValueRecord/graph
  publication moments with the finalization barrier (§9), failure and
  reverse-cleanup laws including failed-candidate semantics (§10–§11),
  non-rollback and non-resurrection laws (§12–§13), nested and zero-field
  cases (§14–§15), the borrow/view firewall (§16), and the
  construction-vs-replacement boundary (§17);
- adjudicates CF-01..CF-18 and R1-01..R1-10 explicitly (§18);
- closes CF-R1 with deferred parent identity, no reservation subsystem,
  and no new identity authority (§22);
- identifies a minimal future implementation surface built on existing
  frozen kernels plus one small state object (§19);
- introduces no schema/TypeSemantics authority injection, no
  layout/storage/policy authority, no syntax decision, and no code;
- reopens nothing in the frozen Phase 4 slice and found no logical
  contradiction at the construction boundary — the pre-publication seam of
  `formAggregateValue` is consumed exactly as documented.

**CF-R1: PASS / CLOSED**

**Struct Construction / Failure Research:
PASS / ARCHITECTURE CLOSED / CODE GO CANDIDATE**

**Construction / Failure Implementation:
NOT SELF-AUTHORIZED — WAITING FOR INDEPENDENT REVIEW.**

Only external review can convert CODE GO CANDIDATE into CODE GO.
