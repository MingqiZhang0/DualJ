# DualJ Struct Phase 5B.2 — Real Source Construction Evaluator Integration

Implementation record.

Status: IMPLEMENTED, UNCOMMITTED, awaiting independent audit.

```text
Struct Phase 5A:
    PASS / FROZEN

Phase 5B Syntax Gate:
    PASS / FROZEN

Phase 5B.1:
    PASS / FROZEN

Phase 5B.2:
    CODE GO — implemented (this record)
```

## 1. Production construction evaluator entry

ONE real evaluator for BOTH source representations, inside the
existing Analyzer (the single Frame-based evaluator):

```text
Analyzer::evaluateConstruction(node, demanded, reachable, frame)
```

No plan, no caller targetType/FieldId/staging/ValueInstance. Every
semantic coordinate is derived from: the actual source node, the
frozen construction resolution (same lineage), the current Frame, the
matching flow result, and the matching lexical result.

## 2. Explicit NominalConstruction entry

The analyzeNode dispatch routes SourceSyntaxKind::NominalConstruction
to evaluateConstruction.

## 3. Zero-field Call-shaped entry

The result analyzer's analyzeCall gate routes
ZeroFieldConstruction (the shared classification) to the SAME
evaluateConstruction; Ambiguous stays fail-closed with the flow's
canonical diagnostic only. Zero-field = zero initializer clauses in
the same engine (no separate engine).

## 4. Target / Field / staging authority

- target nominal: SourceNominalConstructionExpr.target (frozen
  resolution; beginAggregateConstruction re-validates against the
  program type context);
- FieldIds: the resolved clauses (declaration order, already
  validated); no string re-matching except diagnostics;
- staging: evaluator-owned — the Frame's own nextStaging mint. Never
  from source syntax or a caller; stable per attempt; discarded by
  the frozen failure path.

## 5. Actual RHS node / current-point authority

Each clause uses its OWN RHS child node
(children[clause.initializerIndex]) — never an index-derived
statement position, never span matching alone. From that node:
lexical resolution -> BindingId; flowFactBefore(RHS node) -> the
point recorded by the flow for exactly that node; Frame binding ->
current exact ValueInstance.

## 6. Flow/frame fusion + consistency

The validated fusion (re-hosted from the quarantined prototype):
same BindingId, flow type == frame type, flow Initialized, frame
binding present, frame identity exact, value in the authoritative
world, RHS resolves to this binding, provenance derived from the
lexical declaration kind + the function's own contract. Fused fact =
flow fact with core.identity = the Frame's exact value.

## 7. Copy / Move behavior

Field TypeSemantics decides the lane (frozen two-layer rule):
- Copy: Read only; source stays Initialized with the SAME
  ValueInstance; fresh evaluator-minted child != source;
- Move: Read + MoveOut; the EXACT same ValueInstance becomes the
  child; no child mint; source becomes the frozen MovedFrom encoding;
  cleanup carrier rehomed per the frozen 5A.2 lane.

## 8. Declaration-order execution trace (Model A)

Per field: evaluate the actual RHS (category-gated) then activate,
before the next RHS. The flow model mirrors this: each RHS is
analyzed at its own node; Move clauses mark the source MovedFrom, so
the NEXT clause sees the transition (interleaved order, proven by
P5B2-ORDER-01).

## 9. Failure atomicity

Invalid front-end construction: evaluator never starts (front-end
owns the canonical InvalidConstruction diagnostic, surfaced once at
the program level). Unsupported/authority-failing clause: no
mutation for that field; the frozen failure path
(enterAggregateConstructionFailure + cleanupFailedAggregateConstruction)
cleans the successful prefix reverse-exactly-once (P5B2-FAIL-01:
CleanedFailed state, retired rehomed obligation). No partially
complete aggregate becomes source-visible.

## 10. Zero-field behavior

S() (nominal-only): enters the real evaluator, zero clauses,
evaluator-owned staging begins, stagedComplete recorded with the
Constructing state and zero activations. NO final aggregate
publication is fabricated. Demanded (tail) construction is an
explicit deferred diagnostic (ConstructionEvaluationUnavailable),
not a fake publication. (CORRECTED by the 5B.2-P publication gate:
the precise boundary is the MISSING whole-value publication step —
SemanticType and FunctionResultValueType::mvm(SemanticType) can both
carry nominal types; what does not yet exist is the aggregate
ValueInstance itself. See
docs/DUALJ_STRUCT_PHASE5B2_CONSTRUCTION_RESULT_PUBLICATION_RESEARCH.md.)

## 11. Supported / unsupported RHS subset

Supported: Binding-source RHS (Identifier resolving to a local
binding). Unsupported (explicit deferred, fail before mutation):
literal, call result, binary/computed, nested construction,
temporary/staged. Nominal-typed field sources deferred (no aggregate
graph registry in the frame). The language syntax remains general;
unsupported categories are never parser errors.

## 12. Flow semantics

The flow's construction model is category-sensitive:
Binding-source clauses analyzed at their own RHS nodes (ordinary use
checks) with Move clauses requiring the Owned source and marking it
MovedFrom (mirroring assignment flow); non-Binding clauses stay
ConstructionEvaluationUnavailable; invalid front-end constructions
stay silent-unavailable (front-end owns the diagnostic); ambiguous
S() stays SourceInvalid. Supported constructions are no longer
globally unavailable.

## 13. Result semantics

SourceFunctionResultAnalysis gains the staged execution records
(constructions): target, staging, per-field outcomes (mode,
derived sourceValue, child, failure), stagedComplete, the
AggregateConstructionState. The construction expression itself has
no representable nominal VALUE in v0 result typing; statement-level
construction is the 5B.2 boundary (demanded positions deferred).

## 14. Diagnostic cardinality certificate

Single ownership per event: front-end invalidity -> InvalidConstruction
at the program level (once); unsupported RHS / ambiguity -> the FLOW
emits once and the result layer never re-emits; runtime kernel
rejections are recorded in the execution record without a duplicate
diagnostic. P5B2-DIAG-01/02 assert exact counts of 1.

## 15. Nullable-resolution production firewall

Construction-aware production paths fail closed without both the
resolution AND the type context (evaluateConstruction defensive gate;
the flow's analyzeConstruction likewise). The production formation
path (analyzeDualJSourceProgram) always supplies both;
P5B2-FIREWALL-02 proves the formation pipeline carries real
construction executions with zero stale unknown-callable.

## 16. Prototype retirement status (option B)

The 166-assertion plan-driven prototype is RETIRED AS PRODUCTION and
marked legacy/test-only (dualj::source::detail + quarantine notice).
It remains temporarily as a kernel-integration certificate. Coverage
migration status: the real-source path now covers Copy/Move
positives, discriminators, current-frame identity, Model A order,
failure cleanup, unsupported categories, zero-field, ambiguity, and
atomicity; the unmigrated prototype-only cases are the hand-forged
plan scenarios (fabricated flow facts, cross-plan id collisions),
whose kernel-level semantics are already certified by the frozen 5A
authority tests (AUTH-03/04/05/08/09). The prototype is deleted as
soon as the independent audit confirms equivalent coverage.

## 17. Files changed

- include/DualJ/Source/SourceNominalConstruction.h/.cpp — execution
  record types.
- include/DualJ/Source/SourceResultProducer.h + lib/...cpp —
  typeContext input, Frame construction records, evaluateConstruction,
  dispatch + zero-clause routing, front-end diagnostic surfacing,
  function-result snapshotting.
- include/DualJ/Source/SourceControlFlowAnalysis.h + lib/...cpp —
  analyzeConstruction (category-sensitive flow model), zero-clause
  routing to it.
- lib/DualJ/Source/SourceCallableContractFormation.cpp — passes
  resolution + type context (the hardened production path).
- lib/DualJ/Source/SourceProgramReadiness.cpp —
  InvalidConstruction -> SourceInvalid.
- unittests/DualJ/Source/Phase5B2RealSourceConstructionTest.cpp (NEW,
  114 assertions) + unittests/CMakeLists.txt.
- unittests/DualJ/Source/Phase5B1AZeroClauseAuthorityTest.cpp —
  ZERO-01/nonzero updated to the 5B.2 staged-complete reality
  (stronger assertions; 64 total).
- unittests/DualJ/Source/SourceProgramReadinessTest.cpp —
  detail-qualification (include-graph hygiene, no semantic change).
- This record.

## 18. Regression

See the final execution record in this round's report: Phase 5A
authority 395, Phase 5A activation 216, prototype 166, 5B.1 74,
5B.1-A 64, 5B.2 114, all 23 build check targets, build-linux.

## 19. Status

```text
Phase 5B.2:
    COMPLETE / READY FOR INDEPENDENT AUDIT

Struct Phase 5A remains:
    PASS / FROZEN

Phase 5B Syntax Gate remains:
    PASS / FROZEN

Phase 5B.1 remains:
    PASS / FROZEN
```
