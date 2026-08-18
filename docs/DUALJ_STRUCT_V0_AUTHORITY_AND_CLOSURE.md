# DualJ Struct v0 — Final Authority and Closure Document

Status: Struct v0 Closure S5 (final authority / reachability audit).
This document is the ONE consolidated authority record for the frozen
Struct v0 surface. Historical research and per-round implementation
records remain valid history; superseded prototype mechanisms are
marked below.

## 1. Frozen feature set

- Named Struct construction (clause form `S(x = e, ...)` and the
  zero-field `S()` call-shaped form) through the frozen Syntax Gate.
- Declaration-order RHS evaluation; each clause initializer is an
  ORDINARY expression evaluated exactly once by the ordinary evaluator
  (no syntax-kind-specific Struct evaluator).
- The complete-construction state machine
  (Constructing -> CompleteUnpublished -> Published) with the
  finalization barrier (deferred parent identity) and atomic
  publication.
- Aggregate graph / child identity: parent + children ValueRecords,
  exactly one AggregateValueRecord per formed aggregate parent,
  parent-anchored child cleanup obligations.
- Copy / Move whole-aggregate semantics; nested aggregate Copy
  (recursively fresh); one ValueRecord per fresh identity.
- Field read `p.x` / nested `p.a.x` through one flattened FieldPath.
- Copy-field extraction (fresh Owned independent result) and Move-field
  borrowed projection (Borrowed SameValue(childV), NO MoveOut).
- Function nominal results (inferred or annotated `-> T`), caller-side
  handle instantiation (S3), nominal parameters, nominal call arguments.
- The explicit consuming parameter surface (`consuming x: T`
  declaration evidence; `f(consuming x)` caller acknowledgement) with
  the frozen missing/unexpected-acknowledgement laws.
- AFRESH argument-authority validation (STEP236) with the four witness
  shapes (EvaluationOwned / DirectSource / BorrowedCapability /
  UnwitnessedBorrow).
- SAME-V pass-through ownership (Owned SameValueInstanceAs results:
  SAME V, NEW authority).
- Cleanup orthogonality: `TypeSemantics.requiresCleanup` is the single
  cleanup authority; Copy/Move/Consume never imply cleanup.

## 2. Authority map

| operation | authoritative function / module | production callers | obsolete alternative? | action | final invariant |
|---|---|---|---|---|---|
| nominal type identity | `SourceProgramTypeContext` (TypeUniverse finalized nominals); domain-scoped `SemanticType` equality | formation, flow, evaluator | none | retained | two same-shape nominals are never equal |
| TypeSemantics | `SourceProgramTypeContext::typeSemantics` (builtin intrinsic + finalized derived nominal) | `authoritativeTypeSemantics`, `FunctionAnalyzer::typeSemantics`, flow well-formedness/join, Step-236 Consume gate | hardcoded builtin table in the abstract identifier lane — DELETED (S5 RED fix) | consolidated | exactly one Copy/Move/cleanup table; unavailable is never guessed |
| type spelling | `SourceProgramTypeContext::resolveTypeSpelling` | parameter / return / variable annotations, flow entry, formation seed | none (all former sites route through it; context-less consumers keep the builtin-only fail-closed path) | retained | one shared builtin+finalized-nominal resolver |
| field descriptor lookup | `SourceProgramTypeContext::findField` (finalized rule) via `resolveSourceFieldPath` | field read (flow + evaluator), construction clauses | none | retained | FieldId only; never ordinal/offset/text search |
| construction resolution (WHAT is constructed) | `resolveSourceNominalConstructions` (SourceNominalConstruction.h/.cpp) | formation, flow, evaluator | plan-driven prototype — RETIRED in S5 | deleted | pure function of (parse, lexical, context); field order / duplicate / missing legality owned here |
| construction semantics (HOW it is constructed) | `Analyzer::evaluateConstruction` (SourceResultProducer.cpp) driving the frozen kernels `beginAggregateConstruction` / `copyPrepareAndActivateNextAggregateFieldKernel` / `movePrepareAndActivateNextAggregateFieldKernel` (SourceAggregateConstruction.h detail) | NominalConstruction AST nodes, call-argument and assignment RHS lanes | `Analyzer::executeConstruction` plan walk — RETIRED in S5 | deleted | exactly ONE construction engine; ONE generic ordinary-expression RHS lane |
| child activation | semantics-layer `detail::activateNextAggregateField` (AggregateConstructionSemantics.h) via the frozen prepare-and-activate kernels | the one construction engine | none | retained | activation derives the next field from declaration order; caller cannot select |
| failure cleanup | `enterAggregateConstructionFailure` + `cleanupFailedAggregateConstruction` + `retireAggregateSubtree` | the one construction engine (reverse prefix cleanup) | none | retained | exactly-once subtree retirement; no parent artifact |
| publication | `proposeAggregateFinalization` (finalization barrier) + `publishAggregateConstruction` (AggregatePublicationSemantics.h / SourceAggregatePublication.h) | the one construction engine | none (no helper materializes a naked nominal parent) | retained | one all-or-none delta: parent ValueRecord + AggregateValueRecord + re-anchored child obligations + (iff requiresCleanup) one parent external obligation |
| aggregate graph birth (topology-only primitive) | `instantiateAggregateResultValue` (SourceResultInstantiation.h) via `formAggregateValue` | S3 `Analyzer::instantiateOwnedResult` and S4 `registerParameter` ONLY | none | retained | pure delta, no provenance, no external obligation, no ownership semantics; merged-world validated all-or-none |
| whole Struct Copy | `semantics::detail::copyAggregateValue` (AggregateValueSemantics.h) via `source::copyAggregateValue` | field-read OwnedCopyExtraction, construction Copy lane, assignment Copy, result-return Copy | none | retained | fresh parent + recursively fresh children; source unchanged; one ValueRecord per fresh identity |
| whole Struct Move | `moveAggregateValue` (assignment) + `movePrepareAndActivateNextAggregateFieldKernel` (construction field) + in-place rehome lanes (result-return, SAME-V pass-through) | assignment / construction / Step-230 / call results | none | retained | SAME graph, source authority retired, exactly-one cleanup rehome |
| field read | `resolveSourceFieldPath` + `deriveFieldReadSemantics` (SourceFieldRead.h) + `findAggregateChild` traversal, consumed by `analyzeFieldAccess` (flow + evaluator) | all `p.x` syntax | none | retained | Copy terminal = fresh Owned; Move terminal = Borrowed SameValue, NO MoveOut, no intermediate evaluation |
| function-result adoption | Step-230 result staging/lifetime authority + S3 `instantiateOwnedResult` caller-side existence | every call result | none | retained | Owned+SemanticallyIndependent instantiates fresh; Owned SameValue rehomes SAME V; borrowed folds witness |
| parameter witness creation | `Analyzer::registerParameter` authorized by the parameter boundary | every function entry | none (S3 result authority never creates parameters) | retained | parameterRoot provenance only; retained witnesses never gain external obligations; Consume witness gains one iff requiresCleanup |
| call boundary ownership | `applyCanonicalCallSite` (CallableInvocation.h/.cpp): validate -> AFRESH -> atomic Phase B | flow call analysis + evaluator analyzeCall | none | retained | whole application validates before any boundary consumption commits |
| AFRESH | `ArgumentAuthorityWitness` + `validateAuthorityContinuity` / `deriveFallbackWitness` inside `applyCanonicalCallSite` | every argument of every call (both worlds) | none (no AST-derived fallback) | retained | proof artifact; grants no capability; fail-closed for unwitnessed borrows |
| consuming source surface | `SourceParameterSyntax::consumingModifier` (declaration evidence) + `SourceSyntaxNode::argumentIntents` (caller acknowledgement) + `checkUnexpectedTransferAcknowledgement` / `checkMissingTransferAcknowledgement` | parser, formation seed, prepareFrame, flow parameterIsConsumed, both call lanes | none | retained | markers never create ownership, override contracts, alter resolution, cause early Consume, or bypass AFRESH |
| diagnostics (canonical kinds) | flow owns `FieldProjectionUnavailable`, `AssignmentTypeMismatch`, marker-law kinds in both worlds; resolution owns `InvalidConstruction`; kernel maps its `CallSiteDiagnosticKind` per kind | one owner per root cause | `ConstructionEvaluationUnavailable` is a RETIRED sentinel: declared, converted, classified, but never emitted — the 5B.1-A suite asserts its NON-emission (`!hasFlowDiagnostic` / `!hasResultDiagnostic`) and the 5B.2 suites assert `== 0`; the zero-clause S() lane produces a supported construction execution record instead | retained as a negative canary | same-root-cause dual-world emissions are the frozen per-world convention (readiness disposes them), not duplicated authority. The task's "OwnershipTransferAuthorityUnavailable" name maps to the real `OwnershipTransferUnavailable` |

## 3. Deferred feature list (verified ABSENT in S5)

Field mutation; field MoveOut; arbitrary rvalue member roots; methods /
receivers; consuming receiver; general `consume x` expression (no
ConsumeExpression / UnaryConsume / MoveExpression / KwConsuming);
closure ownership capture; full generics; layout/ABI (no offset/layout
authority in the source layer); policy ownership semantics (zero policy
reads in the source type-context layer). Each was grepped across
include/DualJ/Source + lib/DualJ/Source in S5.

## 4. Semantic invariants

1. Exposed Owned nominal aggregates always have a coherent
   ValueRecord + AggregateValueRecord + complete child graph;
   `registerOwnedValue` fails closed for nominals; no parent-only
   ValueRecord, no schema-without-value, no TypedValue without a graph.
2. Copy / Move decision driver is the authoritative
   `TypeSemantics.assignmentMode` — never size / target / policy /
   cleanup / optimization (the S5 abstract-lane consolidation removed
   the last hardcoded builtin table).
3. `TypeSemantics.requiresCleanup` alone decides cleanup: Copy => no
   cleanup, Move => cleanup, Consume => cleanup are all FALSE.
4. Synthetic BindingIds are representation adapters only (transfer
   carriers); they are never lexical bindings, never name-resolved,
   never ontology.
5. Failure atomicity: construction failure leaves no parent publication
   and cleans the activated prefix exactly once; a missing
   acknowledgement discards the already-valid Step-236 candidate with
   ZERO caller-state change (S5-DISCARD-01).
6. Publication is one atomic block; no observer can see a partial
   graph.

## 5. End-to-end source examples (certified by check-dualj-struct-v0-s5)

A. `struct Position x: Float64 y: Float64 end`,
   `function make(x: Float64, y: Float64) -> Position Position(x = x, y = y) end`,
   `p = make(1.0, 2.0)`, `z = p.x` — construction, publication, S3
   caller-side instantiation, assignment Copy, field read (S5-CHAIN-A-01).

B. `function take(consuming p: Position) -> Float64 ...`,
   `take(consuming p)` — nominal parameter witness, contextual
   surface, AFRESH, Step-236, caller invalidation (S5-CHAIN-B-01).

C. `take(make(1.0, 2.0))` — EvaluationOwned ephemeral transfers with
   no marker (S5-CHAIN-C-01).

D. `passthrough(consuming p: State) -> State` with tail `p`;
   `q = passthrough(consuming q)` — SAME V, NEW authority, exactly-one
   cleanup rehome, non-resurrection of old observations
   (S5-CHAIN-D-01).

E. Fail-closed matrix (S5-MATRIX-*): missing field, duplicate field,
   unknown field, wrong field order, invalid RHS, use-after-move,
   stale aggregate root, borrowed field to Consume, missing consuming
   acknowledgement, unexpected consuming acknowledgement, stale AFRESH
   argument, same-V double Consume, malformed-graph firewall after
   nested failure — every row rejects through the current
   authoritative layer.

F. S5-RED-FIX-01: an Owned Move-nominal binding read inside a
   structured-control function keeps the frozen Move carrier transfer
   (the abstract lane derives transfer from the authoritative
   TypeSemantics).

## 6. Production reachability (all features reachable from real .duj source)

`parseDualJSource` (SourceSyntax.cpp) -> `analyzeDualJSourceProgram`
(SourceCallableContractFormation.cpp): formNominalTypes ->
resolveSourceSyntaxLexically -> resolveSourceNominalConstructions ->
formSourceCallableContracts -> analyzeDualJSourceResults (flow analysis
+ frame evaluation). Concrete feature edges:

- Struct construction: parser NominalConstruction node -> resolution
  (clause validity) -> flow analyzeConstruction (abstract mirror) ->
  evaluator evaluateConstruction -> frozen kernels -> atomic
  publication.
- Field read: parser FieldAccess chain -> lexical (base only) -> flow
  analyzeFieldAccess -> evaluator analyzeFieldAccess ->
  resolveSourceFieldPath + deriveFieldReadSemantics +
  findAggregateChild per segment.
- Nominal function return: tail/explicit-return TypedValue -> adaptResult
  (Step-230 evidence; nominal-aware staging) -> formation result
  contract (flow-derived) -> S3 caller-side instantiation / SAME-V
  rehome.
- Nominal parameter call: prepareFrame + registerParameter witness ->
  contract -> applyCanonicalCallSite -> caller effects.
- Consuming nominal call: consumingModifier + argumentIntents ->
  formation BoundaryOwnership -> Step-236 Phase B -> caller
  invalidation; marker law before/after the kernel per the frozen
  priority.

## 7. Known adapter debt (documented, not ontology)

- Synthetic non-lexical BindingIds as transfer carriers
  (Step-233 debt): construction temporary carrier, registerOwnedValue,
  instantiateOwnedResult, field-Copy extractions, SAME-V rehome.
- The abstract flow solver mirrors the evaluator's laws with its own
  lattice predicates (ownership categories, conservative cleanup
  guards); the concrete world is always gated by the evaluator
  kernels, and abstract/concrete parity is certified
  (STEP236-FRESH-FLOW-PARITY-01).
- The 1-argument legacy overload
  `classifySourceOwnedCurrentCleanupGuard(binding)`
  (SourceControlFlowAnalysis.h/.cpp) has ZERO production callers: it is
  a builtin-only wrapper over the same authoritative parameterized
  core, retained by the frozen S4 record; its single caller is the
  frozen flow test exercising the builtin guard table. It grants no
  nominal semantics (intrinsic lookup fails closed) and is not a
  second authority.
- `detail::SourceStructConstructionIntent` survives ONLY as a
  compile-time firewall marker type for the 5B.2 P5B2-FIREWALL
  concepts; it is not an API (see
  SourceStructConstructionIntegration.h).

## 8. Superseded prototype mechanisms

- The Phase 5B.1 plan-driven construction prototype (external plan,
  `executeStructConstruction`,
  `Analyzer::executeConstruction`, `activateConstructionField`,
  the outcome/failure-kind records, and the 166-assertion
  `Phase5BStructConstructionIntegrationTest`) was DELETED in S5.
  Struct construction has exactly one semantic engine.
- The pre-S1 RHS-category gate, the pre-S2 nominal flow transition
  branch, the pre-S3 result paths, and the pre-S4 duplicate spelling
  resolvers were removed in their rounds (historical records in the
  per-round implementation docs).
