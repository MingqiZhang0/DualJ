# DualJ Struct Phase 5B.2-P1 — Destinationless Publication / Temporary OwnerCarrier Closure

Status: RESEARCH ONLY (final publication gate closure). No production
code changed by this document.

```text
Struct Phase 5A:
    PASS / FROZEN

Phase 5B Syntax Gate:
    PASS / FROZEN

Phase 5B.1:
    PASS / FROZEN

Phase 5B.2-P:
    HOLD -> CLOSED by this gate (P1)

Phase 5B.2:
    HOLD
```

## 0. Accepted findings (unchanged)

1. SemanticType can represent nominal Struct types.
2. FunctionResultValueType / SourceFlowValueType can carry
   SemanticType::Nominal.
3. The primary missing value step is aggregate parent identity /
   publication.
4. During Constructing: NO parent ValueInstanceId exists.
5. Parent candidate is proposed only after all fields are active.
6. Candidate != reservation != ValueInstance.
7. Parent becomes an actual ValueInstance only during successful
   publication.
8. StagingId != ValueInstanceId.
9. Storage/layout/ABI is irrelevant to this semantic operation.
10. formAggregateValue is the existing aggregate graph formation
    primitive; no second graph universe.
11. Phase 5A remains frozen.

## 1. CompleteUnpublished correction (state-machine precision)

The previous gate conflated CompleteUnpublished with publication. The
correct frozen machine is:

```text
Constructing
    |   (all fields active; NO parent id)
    v
FINALIZATION BARRIER
    propose candidate (fresh mint)
    validate freshness (against current authoritative registries)
    form prospective graph (formAggregateValue over the
        finalization-local candidate)
    validate prospective publication (graph coherence + cleanup
        handoff legality)
    v
CompleteUnpublished
    = validated, UNAPPLIED
    candidate still finalization-local
    NO authoritative parent ValueRecord
    NO public aggregate ValueInstance
    NO ordinary TypedValue result
    v
ATOMIC PUBLICATION (single delta; all components or none)
    v
Published
    = parent actually becomes a ValueInstance
      parent ValueRecord exists
      AggregateValueRecord in the ordinary registry
      child obligations re-anchored to parentV
      parent external cleanup authority exists (cleanup-requiring
        nominals only)
      the ordinary nominal TypedValue exists
```

Nothing is placed in CompleteUnpublished that the frozen law places in
Published.

## 2. Central question

How can a construction expression produce a fully-published owned value
WITHOUT an ordinary user-visible destination Binding — for assignment
RHS, tail result, and future call argument — through ONE
construction-result model? Answer: publication needs no destination;
the destinationless owned temporary flows through the existing
evaluator temporary source/transfer adapter (the synthetic carrier of
§4A — a CLEANUP carrier only when TypeSemantics requires cleanup);
publication does not need any destination.

## 3. Assignment order is frozen

DUJ-0003: evaluate RHS completely BEFORE resolving the destination
place, BEFORE assignment commit. Publication of Position(...) therefore
cannot require the destination BindingId of p = Position(...). Any
design requiring p during publication is RED. The chosen model
satisfies this: publication completes with the owned temporary before
p is ever resolved.

## 4. OwnerCarrier audit (actual code)

A. Existing carrier variants: OwnerCarrier =
   std::variant<BindingId, StagingId> (SemanticState.h:268);
   CleanupObligation{ValueInstanceId value, CleanupScopeId scope,
   OwnerCarrier carrier, bool active} (SemanticState.h:270-278).
B. Can an owned temporary exist without a user-visible BindingId? YES.
C. Its exact carrier: an EVALUATOR-OWNED HIDDEN carrier BindingId —
   registerOwnedValue (SourceResultProducer.cpp) mints
   newBinding(frame) and uses that BindingId ONLY as the
   CleanupObligation carrier + TypedValue.sourceBinding; it is never
   pushed into frame.bindings, never named, never lexically
   resolvable, never user-visible.
D. The hidden/evaluator-owned temporary SOURCE/TRANSFER ADAPTER IS
   an existing concept: the call-argument abrupt-route discharge
   distinguishes it by findNamedBindingById(frame, carrier) ==
   nullptr (SourceResultProducer.cpp, "Discharge their
   still-caller-owned cleanup responsibilities on the argument
   abrupt route exactly once"). It is a CLEANUP carrier only when a
   CleanupObligation exists (§4A).
E. registerOwnedValue creates a BindingId carrier (not a scope
   carrier, not a StagingId carrier); the obligation is scope-anchored
   (frame.scope) AND carrier-carrying.
F. Ordinary fresh expression temporaries are cleaned exactly once by
   the same discharge law: rehomed on Move consumption, discharged on
   the abrupt route / end-of-expression exactly once (active=false).

## 4A. Representation firewall — semantic law vs v0 encoding (P1B)

Two layers are frozen SEPARATELY.

SEMANTIC LAW (corrected — cleanup is conditional on TypeSemantics):

    A published destinationless owned temporary:
      - has an authoritative exact ValueInstance;
      - can be consumed independently of any user destination Binding;
      - participates in ordinary value-flow.

    IF TypeSemantics requires cleanup:
      - exactly one active external cleanup responsibility exists
        after publication;
      - that responsibility has exactly one carrier;
      - it remains until transferred/re-homed or its lifetime
        legally ends.

    IF TypeSemantics does NOT require cleanup:
      - no CleanupObligation is required;
      - no cleanup OwnerCarrier is semantically required.

    No no-op / fake CleanupObligation is invented.

REPRESENTATION VS CLEANUP (kept separate):

    A. current v0 temporary source/adapter representation:
       the evaluator-owned synthetic non-lexical BindingId
       (TypedValue.sourceBinding / the registerOwnedValue adapter).

    B. cleanup responsibility:
       CleanupObligation + OwnerCarrier.

    For a cleanup-REQUIRING temporary the synthetic BindingId may
    serve as BOTH the evaluator source adapter AND the
    CleanupObligation carrier. For a cleanup-FREE temporary it may
    still exist as the source/transfer adapter, but it is NOT a
    cleanup authority — no CleanupObligation exists. Not every
    synthetic BindingId is a cleanup carrier.

CURRENT V0 REPRESENTATION (representation firewall, preserved):
    SourceResultProducer represents the temporary source/transfer
    adapter using an evaluator-owned synthetic non-lexical BindingId
    (the registerOwnedValue adapter). Step 233 already classifies
    this adapter and records its replacement by a distinct
    temporary-carrier abstraction as SemanticState technical debt
    (LEXICAL_SCOPE_BINDING_RESOLUTION_IMPLEMENTATION.md:
    128-135: "Replacing this adapter with a distinct
    temporary-carrier abstraction is technical debt for the
    SemanticState boundary").

Therefore the synthetic BindingId MUST NOT be frozen as the permanent
ontology of temporary ownership or as a universal cleanup carrier. A
future dedicated temporary-carrier/source abstraction may replace it
provided .duj semantics, ValueInstance identity, cleanup, and
sequencing are unchanged.

## 5. No fake user binding

No new user-visible binding is invented. The carrier is the existing
evaluator-owned synthetic carrier (v0 encoding = non-lexical
BindingId) — a representation with the required behavior, not a
fabricated binding and NOT a claim that a temporary IS a BindingId.

## 6. Staging carrier after publication — REJECTED

The StagingId is the per-attempt CONSTRUCTION-DOMAIN identity: it
carries the rehomed CHILD obligations during construction and dies at
completion. Leaving the PARENT's external obligation on the StagingId
after publication would (a) extend an attempt identity past the
attempt, (b) conflate the construction domain with the
expression-temporary lifetime, and (c) break the ordinary consumer
paths — assignment rehomes BindingId-carried obligations via the
frozen kernels, and tail/argument consumption expects the ordinary
expression carrier. At publication the children's staging-carried
external obligations are discharged (responsibility moves INTO the
aggregate domain — roadmap §37), and the parent obligation — for
cleanup-requiring nominals only — is born on the v0 synthetic
temporary carrier (§4A). MODEL T1 REJECTED.

## 7. Candidate temporary-carrier models

- MODEL T1 (parent obligation stays on StagingId): rejected (§6).
- MODEL T2 (publication creates an evaluator-owned temporary Binding
  carrier): IDENTICAL mechanism to T4 — the existing hidden carrier.
- MODEL T3 (new scope-temporary OwnerCarrier variant distinct from
  BindingId/StagingId): unnecessary new carrier variant; rejected.
- MODEL T4 (the existing synthetic temporary carrier): CHOSEN as the
  v0 REPRESENTATION, because the existing evaluator already provides
  a synthetic carrier with the required behavior (§4, §4A). It is NOT
  a proof that "a temporary IS a BindingId" — the semantic concept is
  the destinationless temporary carrier; the v0 encoding is the
  synthetic BindingId (§4A firewall).
- MODEL T5 (other frozen representation): none found.

T4 analysis: assignment (frozen kernels rehome the synthetic carrier;
Move preserves V; Copy creates the fresh graph and the original
obligation is discharged per the temporary-lifetime law of §12); tail
result (semantic compatibility PASS; the implementation certificate
remains — §14); argument passing (semantic compatibility PASS;
implementation certificate remains — §15); drop-unused (the semantic
law of §12); cleanup exactly once (one parent obligation); Move
identity preserved (same V); no fake user binding; no
staging/value conflation (StagingId dies at publication); nested
construction composes (frozen CF-R1: nested publishes before the
outer activate); failure (delta atomic, nothing appears).

## 8. Publication target generalized (law classification)

The older construction/failure research worded public reachability as
"destination binding initialized, same transition" (its vocabulary
item 4). Classification:

- FROZEN (unchanged): deferred parent identity; candidate ->
  validated finalization-local candidate -> actual ValueInstance only
  at publication; children are ordinary values before graph
  membership; the atomic publication delta; the no-partial-visible
  law; the finalization barrier contents.
- DESTINATION-SPECIFIC WORDING (refined by this gate): item 4's
  "destination binding initialized" is one POSSIBLE consumer of
  reachability, not the definition of publication. This gate refines
  public reachability = the PUBLISHED OWNED TEMPORARY (the v0
  source/transfer adapter is the synthetic carrier; a CLEANUP
  carrier only for cleanup-requiring nominals — §4A).
- REFINED SHAPE (preferred, supported by the existing value model):
  publication decomposes into (A) VALUE PUBLICATION — parent
  ValueRecord, AggregateValueRecord, re-anchored child obligations,
  discharged staging obligations, parent external obligation on the
  synthetic temporary carrier WHEN TypeSemantics requires cleanup —
  followed separately by (B) CONSUMER TRANSFER — assignment /
  function-result adaptation / parameter passing.

The nested/destinationless constructor-result question that the old
research explicitly deferred is exactly what this gate answers.

## 9. State table

| | Constructing | CompleteUnpublished | Published-owned-temporary | assignment consumed |
|---|---|---|---|---|
| parent candidate | none | finalization-local validated | became the ValueInstance | V bound |
| parent ValueInstance | NO | NO | YES (V) | V |
| parent ValueRecord | NO | NO | YES | YES |
| AggregateValueRecord in ordinary registry | NO | NO | YES | YES |
| child external obligations | on StagingId | on StagingId (validated handoff) | discharged; parent-anchored internal | internal |
| parent external cleanup | NO | NO | YES on hidden carrier (if required) | rehomed to p (Move) / discharged (Copy temp dropped) |
| ordinary TypedValue | NO | NO | YES {mvm(nominal), Owned, V} | consumed |
| consumer binding | none | none | none (temporary) | p |

## 10. Atomic publication delta (destinationless)

One atomic delta, all components or none:

1. parent ValueRecord{parentV, SemanticType::nominal(target), no
   storage};
2. AggregateValueRecord via frozen formAggregateValue;
3. AggregateChildCleanupObligations {child, parentV, active} for the
   children (responsibility moved into the aggregate domain);
4. discharge of the children's staging-carried external obligations
   (active=false, exactly once);
5. parent external CleanupObligation{parentV, scope, synthetic
   temporary carrier, active} — ONLY when the nominal TypeSemantics
   requires cleanup; for cleanup-free nominals this component is
   ABSENT (no obligation, no cleanup carrier — §4A);
6. runtime provenance localRoot(parentV);
7. the ordinary TypedValue{mvm(nominal), Owned, independent, parentV,
   Copy/Move transfer per TypeSemantics, synthetic source adapter,
   parentV, span} — the EVALUATOR VIEW returned AFTER the delta
   commits (the TypedValue itself is not registry state; its
   sourceBinding slot is the v0 source/transfer adapter, not a
   cleanup authority unless item 5 exists).

No half-published aggregate is observable: before the delta nothing
of the parent exists; after it everything exists.

## 11. Cleanup-free vs cleanup-requiring (P1B invariants)

FINAL INVARIANTS:

    cleanup-requiring: exactly ONE external cleanup responsibility
    cleanup-free:      ZERO cleanup responsibilities
    both:              valid destinationless owned expression values

Cleanup-free nominal (all-Copy fields): publication still mints
parentV + ValueRecord + graph; NO CleanupObligation is created and
NO cleanup OwnerCarrier is semantically required (TypeSemantics says
none — never force one, never invent a no-op obligation). The
synthetic source/transfer adapter may still exist as the evaluator
representation; it is not a cleanup authority here.

Cleanup-requiring nominal: exactly ONE active external parent cleanup
responsibility exists after publication; its carrier is the v0
synthetic temporary carrier (representation firewall, §4A); it is
rehomed/transferred by the frozen kernels on consumption and never
left on the construction StagingId.

## 12. Unused construction expression (corrected wording)

SEMANTIC LAW (frozen here):
    An owned temporary that is not transferred/consumed must end its
    lifetime at the applicable full-expression / explicit-discard /
    scope / result boundary and — WHEN a cleanup responsibility
    exists (cleanup-requiring types only) — discharge cleanup
    exactly once. Cleanup-free temporaries simply end; nothing is
    discharged and no obligation is invented.

EXISTING PRECEDENTS (verified, but NOT claimed as one universal
path):
    - call-argument temporary cleanup (the abrupt-route discharge,
      SourceResultProducer.cpp);
    - later-argument divergence cleanup (the same abrupt route);
    - non-consumed Read/Mutate temporary cleanup (the same
      still-caller-owned discharge pattern);
    - the full-expression temporary lifetime constitution (Step 236
      argument evaluation order).

IMPLEMENTATION REQUIREMENT (Phase 5B.2, NOT a research RED):
    construction temporaries must be wired into the existing
    appropriate cleanup boundary; if the generic ordinary
    expression-statement path does not yet discharge an arbitrary
    bare expression-statement temporary, 5B.2 must add/bridge that
    path WITHOUT changing the semantic law above.

For Position(...) in a non-demanded context: if the current
source/result discipline permits evaluation without outward value
propagation, the produced owned temporary is cleaned exactly once at
the applicable boundary; the same invariant applies to any explicit
future/current discard form. This publication gate does NOT decide
final user-facing discard syntax.

## 13. Assignment consumption

p = Position(...): publication finishes FIRST (frozen RHS-first
order). Move-mode nominal: the frozen Move assignment kernel rehomes
— p binds to the SAME aggregate V (identity preserved; no second
aggregate). Copy-mode nominal: the frozen whole-aggregate Copy
(copyAggregateValue) creates a FRESH parent + fresh children (Copy
semantics REQUIRE this — not a construction special case); the
original temporary is then dropped by the existing discharge law.
No fresh-construction special-casing.

## 14. Tail-result consumption (corrected split)

SEMANTIC COMPATIBILITY: PASS. A published nominal TypedValue with
Owned + exact V is compatible with the existing Step-230
owned-result staging/lifetime model; the same aggregate V survives
into the result observation; cleanup responsibility follows the
frozen function-result ownership laws (out of ABI scope).

IMPLEMENTATION CERTIFICATE STILL REQUIRED IN 5B.2: the synthetic
temporary carrier must successfully enter the actual result
producer / flow staging path, and same-V Move/result behavior plus
cleanup responsibility must be tested. The result staging model is
NOT redesigned here.

## 15. Argument compatibility (corrected split)

SEMANTIC COMPATIBILITY: PASS. Existing call semantics already define
owned temporaries and full-expression cleanup / Consume handling;
the same owned-temporary representation serves
consume(Position(...)) and read(Position(...)) later. No Struct-only
argument channel.

IMPLEMENTATION CERTIFICATE REQUIRED: once construction results become
executable argument TypedValues, 5B.2 must prove consume(...),
read(...), and later-argument divergence after Position(...) behave
per the frozen call laws. Argument execution itself may remain
outside 5B.2, but the publication representation must not block it.

## 16. Zero-field sharp certificate

Empty(): zero activations -> finalization barrier (propose candidate,
validate, form the EMPTY graph — formAggregateValue accepts a
zero-length children span matching the empty schema — validate) ->
CompleteUnpublished -> atomic publication of exactly ONE aggregate
ValueInstance -> owned temporary result. Zero child obligations; no
parent obligation (Empty is Copy/cleanup-free). No dependence on
destination Binding or field activation.

## 17. Failure model

Before publication (candidate failure, graph validation failure,
cleanup-handoff failure): NO parent ValueInstance, NO parent
ValueRecord, NO AggregateValueRecord in the ordinary registry, NO
TypedValue result — because the delta is atomic (all or none) and the
candidate is finalization-local.

## 18. Constitutional amendment status

A (filling an explicitly deferred Phase-5B seam) for the evaluator
side, PLUS a RESEARCH-LEVEL refinement of the old
construction/failure publication LAW: its destination-specific
wording ("publicly reachable parent = destination binding
initialized") is refined to "publicly reachable = published
destinationless owned temporary" (v0 representation: the synthetic
source/transfer carrier of §4A; a CLEANUP carrier only when
TypeSemantics requires cleanup).
The frozen part of that law (deferred parent, candidate lifecycle,
atomic delta, children-are-values-before-membership, no partial
visibility) is untouched. Phase 5A kernels remain frozen; this is NOT
silently presented as "no amendment" merely because the kernels are
untouched — the research-level publication wording is explicitly
classified and refined above.

## 19. Required final rule

```text
Constructing (all fields active; no parent id)
    -> FINALIZATION BARRIER (propose candidate; validate freshness;
       form prospective graph; validate prospective publication)
    -> CompleteUnpublished (validated, unapplied, finalization-local)
    -> ATOMIC DESTINATIONLESS VALUE PUBLICATION
         parentV born HERE (ValueInstance birth point)
         ValueRecord + AggregateValueRecord + re-anchored child
         obligations + discharged staging obligations +
         parent external cleanup responsibility IF TypeSemantics
         requires it (carrier = the destinationless temporary
         carrier; the current v0 adapter may encode it as a
         synthetic BindingId — §4A representation firewall)
    -> Published owned temporary (nominal TypedValue{Owned, exact V})
    -> ordinary consumer: assignment (Move preserves V / Copy makes
       the fresh graph; original dropped per §12) | tail result |
       future call argument
```

Failure at any pre-publication step: nothing appears (atomic).

## 19A. Implementation requirements (engineering obligations, not
research REDs)

The following are Phase 5B.2 implementation certificates after gate
freeze — NOT unresolved semantic questions:

A. atomic parent publication implementation;
B. Frame aggregate graph registry;
C. synthetic temporary carrier creation for the published aggregate;
D. generic/appropriate cleanup of an unconsumed construction
   temporary (bridge the ordinary expression-statement path if it
   does not yet discharge it — §12);
E. assignment from a published nominal temporary (Move preserves V;
   Copy whole-graph; original dropped);
F. tail-result staging from a published nominal temporary (the
   synthetic carrier must enter the actual result staging path);
G. zero-field publication;
H. cleanup-free vs cleanup-requiring publication;
I. failure atomicity;
J. future/if-in-scope call-argument compatibility
   (consume/read/later-argument-divergence).

## 20. Remaining RED

NONE in the research gate, once the distinctions above are explicit:
the semantic law and the v0 encoding are separated by the
representation firewall (§4A); the temporary-lifetime semantic law is
frozen with the generic discharge recorded as an implementation
requirement, not a research RED (§12); the tail/argument splits state
semantic compatibility PASS with implementation certificates
remaining (§14/§15); the publication delta and state machine are
final. Implementation remains gated on freezing this constitution.

---

```text
Phase 5B.2-P Result/Publication Gate:
    PASS / READY FOR FINAL INDEPENDENT FREEZE AUDIT

Phase 5B.2:
    HOLD
```
