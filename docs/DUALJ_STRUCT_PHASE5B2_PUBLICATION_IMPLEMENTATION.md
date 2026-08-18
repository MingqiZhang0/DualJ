# DualJ Struct Phase 5B.2-R — Whole-Value Publication / Real Construction Expression Result

Implementation record. Status: IMPLEMENTED, UNCOMMITTED, awaiting
independent audit.

```text
Struct Phase 5A:
    PASS / FROZEN

Phase 5B Syntax Gate:
    PASS / FROZEN

Phase 5B.1:
    PASS / FROZEN

Phase 5B.2-P Result/Publication Gate:
    PASS / FROZEN

Phase 5B.2:
    CODE GO — implemented (this record)
```

## 1. What this round adds

The staged construction executor from the previous 5B.2 round stopped at
"all fields activated" and explicitly deferred any demanded
construction. This round turns the completed construction into an
ordinary published DualJ expression value:

```duj
p = Position(x = a, y = b)        # assignment RHS
function make(a, b)
    Position(x = a, y = b)        # tail result
end
```

No Struct-specific value channel was fabricated: the result is an
ordinary `TypedValue` (nominal SemanticType, Owned, exact
`sourceValue` = parent V) flowing through the existing assignment /
Step-230 result staging paths.

## 2. Frozen publication state machine (implemented exactly)

```text
Constructing
    |   (all schema fields active)
    v
FINALIZATION BARRIER
    propose parent candidate (evaluator-owned fresh mint)
    validate freshness (current ValueRegistry + aggregate graph +
        already-published children + any other live identity)
    form prospective graph (frozen formAggregateValue)
    validate prospective complete publication (merged-view
        well-formedness / type coherence / value coherence,
        child-cleanup uniqueness, cleanup handoff legality)
    v
CompleteUnpublished       (validated, UNAPPLIED, finalization-local)
    v
ATOMIC PUBLICATION        (single all-or-none delta)
    v
Published
```

`CompleteUnpublished` is never collapsed into `Published`: at
CompleteUnpublished there is NO authoritative parent ValueRecord, NO
public parent ValueInstance, and NO ordinary TypedValue. The
finalization proposal (candidate + prospective graph) is
finalization-local only.

## 3. Deferred parent identity (CF-R1)

During field evaluation/activation no parent ValueInstance exists; the
evaluator records `Constructing` as the per-field phase evidence.
Only after every schema field is active does the barrier propose the
candidate. The candidate is not a reservation, not a ValueInstance, not
registry-visible, and grants no authority. Parent V is born exactly
when the atomic publication delta is applied.

## 4. Finalization barrier

One synchronous sequence under the existing serialized-evaluator
premise: candidate proposal -> freshness -> prospective graph/state
validation -> publication commit. No threads, no locks, no global
reservation.

## 5. Atomic publication delta

Applied as ONE block by the evaluator:

  A. parent ValueRecord
  B. AggregateValueRecord (exactly one, only after all fields active)
  C. parent-anchored AggregateChildCleanupObligations
  D. retirement of the activated children's external StagingId-carried
     obligations (re-anchoring: child cleanup authority exists exactly
     once, parent-anchored after publication)
  E. parent external CleanupObligation IFF the authoritative
     TypeSemantics requires cleanup — carrier is the evaluator-owned
     synthetic non-lexical BindingId, NEVER the construction StagingId
  F. ValueLifetimeProvenance::localRoot(parent V)
  G. CompleteUnpublished -> Published

No observer may see the parent record without the graph, the graph
without the record, duplicated child cleanup authority, parent cleanup
without the published parent, or a half-applied graph.

## 6. Frame aggregate graph

`Frame` now owns the smallest ValueInstanceId-based aggregate graph
state (`aggregateGraph` + `aggregateChildCleanup`): authoritative
for the current concrete evaluator world, separate from lexical/source
identity, storage/layout independent, reusing `AggregateValueRecord`
(no second Struct-specific graph model). Loop save/restore carries it.

## 7. Destinationless TypedValue result

After successful publication the evaluator returns:

  - nominal SemanticType;
  - ownership = Owned;
  - exact sourceValue = parent V;
  - destinationless temporary source authority: a synthetic non-lexical
    BindingId (the existing registerOwnedValue adapter shape).

TypedValue is not registry state. The construction execution record
remains audit evidence; ordinary expression consumers receive the
ordinary TypedValue.

## 8. Representation firewall (Step-233 preserved)

The synthetic BindingId never enters lexical declarations, never enters
frame.bindings as a user/named binding, never participates in name
resolution, and is not described as the permanent ontology of
temporaries. For cleanup-free values it exists only as the
TypedValue/source adapter and is NOT a cleanup carrier (no
CleanupObligation exists).

## 9. Cleanup-free / cleanup-requiring publication

- requiresCleanup == false: exact parent V, parent ValueRecord,
  AggregateValueRecord, provenance; ZERO parent CleanupObligation; no
  invented no-op responsibility; no OwnerCarrier requirement.
- requiresCleanup == true: exactly ONE active external parent
  obligation, carried by the evaluator-owned synthetic BindingId; child
  staging obligations absorbed/re-anchored exactly once; the
  construction StagingId never carries the parent obligation.

## 10. Assignment end-to-end

`p = Position(...)`: RHS evaluated completely (publication of the
destinationless temporary) BEFORE the destination is resolved; ordinary
canonical assignment then consumes the TypedValue. Publication knows no
destination (compile-time firewall: the production publication API
accepts no destination BindingId, no caller parent ValueInstanceId, no
plan, no caller staging).

- Move-mode nominal: SAME parent V moves into p via the frozen
  whole-aggregate Move; the external obligation rehomes from the
  synthetic temporary carrier to p's BindingId; the temporary adapter
  is no longer an active owner; no fresh aggregate clone.
- Copy-mode nominal: frozen whole-aggregate Copy mints fresh V_dest
  (+ fresh children recursively); V_source remains a distinct
  temporary until its legal lifetime ends; the Copy is never optimized
  away.

## 11. Generic temporary cleanup

An unconsumed construction temporary (statement-level construction,
non-demanded) is published and then discharged exactly once at its
statement/full-expression boundary through the frozen
retireAggregateCleanup (external obligation iff required + subtree
child obligations). Cleanup-free temporaries create and discharge
nothing.

## 12. Tail result

The published nominal TypedValue enters the existing Step-230
result-staging/lifetime authority via a narrow nominal-acceptance
bridge in adaptResult (stageOwnedFunctionResult itself stays
builtin-only): Move keeps the exact parent V and rehomes the external
obligation to a dedicated result StagingId (the frozen CalleeStaging
shape); Copy mints a fresh whole-aggregate copy. The observation law
(normalTail/explicitReturn + expectation check) is unchanged; Step 230
was not redesigned.

## 13. Flow analysis

The abstract flow solver now yields a value for fully supported
constructions: exact nominal type, no source BindingId, unknown
identity (the solver allocates NO concrete ValueInstanceIds), Owned
ownership, conservative cleanup ownership from the authoritative
context semantics. Unsupported RHS categories keep explicit
unavailability; invalid front-end constructions stay silent-invalid;
the ambiguous zero-clause classification is unchanged. The flow now
accepts an optional SourceProgramTypeContext for authoritative nominal
Copy/Move/cleanup facts (conservative behavior without it).

## 14. Unsupported field RHS categories (unchanged)

Binding-source RHS only. Literal / call / binary / computed / nested
construction / nominal-typed field sources remain explicit fail-closed
deferrals. No new temporary semantics were opened.

## 15. Call-argument status

Nominal callable signatures are NOT available in v0 (parameter/result
type resolution is builtin-only). Calls with construction arguments
therefore fail closed at call resolution with the existing
ExpressionEffectUnavailable/UnknownCallable diagnostics; no callable
semantics were redesigned. P5B2-CALL-01..03 are consequently not in
scope per the 5B.2-R constitution's conditional clause.

## 16. Prototype retirement status

The quarantined 166-assertion plan-driven prototype remains
detail/test-only; production never calls it (grep-verified). Its
still-unique certificates: construction-mint poison evidence
(constructionValueMints == 0 on every authority rejection) and the
per-failure-kind plan-prototype matrix. The reusable fusion evidence
was already re-hosted in the real 5B.2 tests (P5B2-CURRENT-01 /
FAIL-01). Retention is temporary; the plan API must not be called by
production.

## 17. R1 additions (this round)

### A. Production formation context closure

The only production path that previously omitted the construction
lineage was the per-function contract formation lane
(`ContractFormer::formContract`), reached through
`formSourceCallableContracts`. It is a REAL production callable
formation path (it forms every source callable's canonical contract,
including result typing), so it was FIXED: `formSourceCallableContracts`
now takes the SAME `SourceNominalConstructionResolution` and
`SourceProgramTypeContext` the caller formed, and `formContract` hands
them to `analyzeSourceFunctionControlFlow` and
`analyzeDualJSourceFunctionResult`. `analyzeDualJSourceProgram` (the
authoritative production entry, which owns the type context) passes
both; no production construction-aware path relies on the defaulted
nullptr parameters. The defaulted form exists only for
construction-free compatibility callers.

End-to-end certificate (`productionFormationConstructionTail`):
`struct Position{x,y}` + `function make(a, b) Position(x = a, y = b) end`
through `analyzeDualJSourceProgram` asserts: formation record Complete
with `contract->resultType() == mvm(Position)` (the frozen contract
representation accepts the nominal result); zero UnknownCallable /
ConstructionEvaluationUnavailable / InvalidConstruction diagnostics;
flow completeness Complete with zero diagnostics; the result producer
published the aggregate; the tail staged through Step 230 with the
nominal type. This strengthens P5B2-FIREWALL-02 to cover the
typeContext threading.

### B. Finalization-failure cleanup certificates

Every finalization/publication failure route in `evaluateConstruction`
(field failure, candidate-proposal rejection, publication rejection)
converges on the SAME frozen failure cleanup path
(`runFailureCleanup` = `enterAggregateConstructionFailure` ->
`cleanupFailedAggregateConstruction` -> apply retirements). New
test-only adversarial fixtures (no caller-controlled candidate/graph
authority in production) certify:

- P5B2-FINALFAIL-01: candidate collision after ALL fields active ->
  reverse exactly-once retirement of every activated child ->
  CleanedFailed -> zero parent publication;
- P5B2-FINALFAIL-02: graph-formation rejection (forged non-dense
  schema through the detail kernel) -> same cleanup, exactly once;
- P5B2-FINALFAIL-03: publication-validation rejection (registry
  mutation between proposal and publication; freshness re-validation)
  -> same cleanup, zero parent delta;
- P5B2-FINALFAIL-04: Move fields — the retired obligations keep their
  construction StagingId carrier (never re-bound; the moved source is
  never resurrected), the domain carries no live child responsibility;
- P5B2-FINALFAIL-05: double cleanup fails closed — CleanedFailed
  cannot re-enter failure, and a second cleanup over the retired
  registry rejects instead of retiring twice.

### C. Step-230 nominal result authority certificate

The nominal bridge is a narrow aggregate-aware PREPARATION layer inside
`adaptResult`, upstream of the shared Step-230 authority:

```text
nominal TypedValue
    -> (aggregate preparation: whole-aggregate Copy / same-V Move +
        aggregate cleanup-graph update)
    -> shared adaptResult -> FunctionResultExitObservation
    -> FunctionResultEvidence / expectation check
    -> Step-230 result type / evidence / staging / lifetime authority
```

No nominal-specific code independently owns expected-type decisions,
result-type compatibility, NormalTail-vs-ExplicitReturn semantics, or
handle cleanup-boundary semantics; aggregate code owns only graph-aware
whole-value Copy, same-V Move preparation, and aggregate cleanup-graph
updates. Parity certificates (P5B2-RESULT-01/02): for the same nominal
TypeSemantics, tail and explicit return produce the same result
SemanticType, the same Copy/Move disposition, the same ValueInstance
identity law, and the same cleanup staging law; only the
source-origin channel (NormalTail vs ExplicitReturn) differs.

## 18. Files changed

- include/DualJ/Semantics/AggregatePublicationSemantics.h (new)
- include/DualJ/Source/SourceAggregatePublication.h (new)
- include/DualJ/Source/SourceNominalConstruction.h (execution
  evidence: per-field phase, finalization + publication records)
- include/DualJ/Source/SourceResultProducer.h (Frame aggregate graph
  + cleanup registry exposure; AggregateValueSemantics include)
- include/DualJ/Source/SourceControlFlowAnalysis.h (type-context
  parameter on the flow entries)
- lib/DualJ/Source/SourceResultProducer.cpp (Frame aggregate graph,
  finalization/publication in evaluateConstruction, whole-aggregate
  assignment lane, nominal tail bridge, context-aware semantics)
- lib/DualJ/Source/SourceControlFlowAnalysis.cpp (context-aware
  semantics queries, construction value production)
- unittests/DualJ/Source/Phase5B2PublicationTest.cpp (new, 384
  assertions: 244 publication + 140 R1)
- unittests/CMakeLists.txt (new check target
  check-dualj-phase5b2-publication)

R1 additions:

- include/DualJ/Source/SourceCallableContractFormation.h
  (formSourceCallableContracts takes the same construction
  resolution + type context lineage)
- lib/DualJ/Source/SourceCallableContractFormation.cpp
  (ContractFormer threads constructions_ + typeContext_ into
  formContract's flow/result calls; analyzeDualJSourceProgram passes
  both)

## 19. New test coverage (384 assertions)

P5B2-PUB-01..06, P5B2-TEMP-01..05, P5B2-ASGN-01..05,
P5B2-ZERO-01..02, P5B2-FAIL-01..02, P5B2-CLEAN-01..02,
P5B2-TAIL-01..02, P5B2-FIREWALL-01 (compile-time) .. 02 (runtime),
P5B2-FINALFAIL-01..05, P5B2-RESULT-01/02, plus the production
formation end-to-end certificate (A3) and kernel-level adversarial
certificates (candidate collision, prospective coherence failure,
malformed cleanup handoff, publication freshness re-validation,
exactly-once publication).
