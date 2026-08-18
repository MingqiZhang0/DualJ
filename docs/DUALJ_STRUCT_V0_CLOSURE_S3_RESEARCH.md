# DualJ Struct v0 Closure S3-R — Caller-Side Nominal Aggregate Result Adoption

Status: RESEARCH + REPOSITORY AUDIT ONLY. No production code or test
was changed by this document. The reviewer decides the S3
implementation boundary from this report.

## 1. Execution model verdict (the critical question)

The current source evaluator uses model B: user-function call sites
consume a precomputed canonical callable contract and synthesize
caller-side effects/result values from (contract + caller arguments +
caller state). CONFIRMED in code: applyCanonicalCallSite derives the
whole CallSiteApplication from the contract and the caller facts — no
callee body is executed at any call site. The callee's concrete result
ValueInstances live only inside the callee's OWN per-function analysis
frame (publication, staging, finalAggregateGraph); they are discarded
from the callable boundary at contract formation (the contract carries
type/ownership/relation/completion/transfer mode — no concrete
identity, no graph, no child values).

Therefore:
- the caller can NEVER receive the callee's concrete parent V;
- "same V" Move-result identity is UNREPRESENTABLE in this model
  (multiple call sites would alias one representative V);
- nominal result adoption needs a per-call-site INSTANTIATION law,
  exactly like builtin results (registerOwnedValue mints a fresh value
  per call site today).

## 2. Callee nominal result path (traced)

construction publication -> nominal TypedValue (exact parent V,
aggregate record, conditional obligation) -> tail/explicit return ->
adaptResult nominal bridge -> Step-230 observation (type, ownership,
relation; concreteValue = staged V; carrierTransfer Copy/Move) ->
FunctionResultEvidence -> formation projects the CanonicalCallableContract
(resultType nominal-capable; transfer mode carried). Concrete identity
and graph are LOST exactly at contract formation (the observation's
concreteValue and the callee's finalAggregateGraph remain available as
per-analysis result EVIDENCE — a runtime layer, not the public
contract).

## 3. Caller result path (traced)

call resolution (symbol -> contract) -> applyCanonicalCallSite (contract
+ caller facts) -> analyzeCall result branch:
- Owned + SemanticallyIndependent: registerOwnedValue(fresh mint).
  BUILTIN: legal. NOMINAL: THE KNOWN DANGER IS LIVE — a naked
  ValueRecord(parentV, nominal T) with NO AggregateValueRecord plus a
  spurious conservative CleanupObligation (intrinsicTypeSemantics is
  unavailable for nominals). Reachable today for zero-argument internal
  calls to nominal-returning callees (contracts resolve; the branch
  executes).
- Owned pass-through / Borrowed relations: reuse caller roots
  (builtin-only in practice; nominal relations unreachable without
  nominal parameters).

## 4. registerOwnedValue audit

Call sites: literals (Copy builtins — legal), binary results (Copy
builtins — legal), call-result Owned+independent (builtin legal;
NOMINAL ILLEGAL — naked parent), plus the helper body. Verdict: the
helper is legal exactly for builtin types; the caller-side firewall
must route nominal aggregate results through a graph-aware path.

## 5. Contract sufficiency

A CanonicalCallableContract CANNOT reconstruct a concrete aggregate
result: it carries no concrete child ValueInstances, no aggregate
graph, no dynamic cleanup ownership, no exact result identity — and it
must not be enlarged to carry runtime values (§12-D). What CAN carry
the recipe is the per-analysis result evidence already exposed by the
whole-program result analysis (callee observations' concreteValue +
finalAggregateGraph + provenance). Type schema alone can never
fabricate children (field VALUES are not field TYPES).

## 6. Result laws per category

- Copy aggregate / Owned result: per-call-site FRESH instantiation.
  Chain today: construction temp -> callee tail-staged Copy (fresh) ->
  caller instantiation (fresh) -> assignment Copy destination (fresh).
  Four fresh instances, zero aliasing; each boundary is a frozen law
  (Step-230 staging, call-result independence, Copy assignment) — no
  double-Copy law is violated and none is collapsed in S3.
- Move aggregate / Owned result: the frozen whole-aggregate law says
  Move preserves SAME V — but SAME V is unrepresentable without
  concrete per-call execution (contract-summary model), and the frozen
  kernels additionally FORBID copying a Move aggregate's topology
  (copyAggregateValue requires Copy semantics), so no fresh
  instantiation is possible either. BLOCKED: fail closed in S3 until a
  generic interprocedural evaluator exists.
- Borrowed nominal results: unrepresentable (no nominal parameters);
  S1-R1 SameValue/ViewOf firewall unchanged; no View escape.

## 7. Options A-D

- A (concrete internal callee execution): the only route to same-V Move
  results; requires a generic interprocedural evaluator
  (per-call-site body instantiation) — large, generic, NOT Struct work;
  it is also the S4 prerequisite.
- B (instantiation recipe in the public contract): rejected — puts
  runtime topology in the compile-time contract layer.
- C (graph-aware per-analysis result evidence as the runtime recipe):
  the caller bridge resolves the callee's analysis, takes its staged
  handle observation concreteValue + finalAggregateGraph as the source,
  and instantiates a FRESH caller graph through the frozen
  copyAggregateValue (fresh parent + recursively fresh children; the
  callee's registries are never imported; caller mints guarantee
  uniqueness). Correct ONLY for Copy-semantic aggregates; reuses frozen
  kernels; no naked parents; no schema fabrication; no new result
  engine; no Step-230/236 redesign; composes with the S1/S2 bridges.
  Ordering constraint: the callee's analysis must be complete before
  the caller's call site runs (the formation machinery already does
  demand-driven per-function analysis — the bridge reuses that
  ordering).
- D (defer everything): safe but leaves Copy-aggregate returns (the
  primary §1 target, p = make(...) with Point) unusable.

RECOMMENDATION: C for the Copy lane + an explicit fail-closed firewall
for Move-semantic nominal results, with A's generic interprocedural
evaluator recorded as the architectural prerequisite for the Move lane
(S4 and beyond).

## 8. Assignment order / failure atomicity / flow

p = make(...): the call RHS completes (per-call-site instantiation)
BEFORE the destination is resolved (same law as S1). Adoption failure
creates zero partial state (copyAggregateValue is all-or-none; deltas
applied as one block). Abstract flow keeps propagating nominal type +
ownership + reachability without any concrete identity (S2-R1
separation intact).

## 9. Relation to S4

S3's bridge (callee analysis lookup + graph-aware instantiation)
composes with S4: nominal parameters need the same callee-analysis
access for argument-side value semantics, and both lanes ultimately
want the generic interprocedural evaluator (Option A) as the long-term
callable boundary — not Struct-specific call machinery.

## 10. Authority graph

callee source -> callee result analysis (CONCRETE V + graph + staged
obligation exist HERE) -> callable contract (IDENTITY/GRAPH/CLEANUP
LOST) -> invocation (contract + caller facts only) -> caller
registerOwnedValue (NAKED PARENT for nominal — the firewall point) ->
assignment. S3 inserts the graph-aware bridge between invocation and
the caller TypedValue for Copy aggregates, and fails closed for Move
aggregates.

## 11. Future certificates (planning only)

S3-CALL-COPY-01 (fresh valid graph per call site; no aliasing),
S3-CALL-MOVE-01 (fail-closed until the interprocedural evaluator),
S3-CALL-CLEANUP-01 (zero obligations for Copy; exactly-one law for the
future Move lane), S3-CALL-GRAPH-01 (no naked nominal ValueRecord ever),
S3-CALL-ASSIGN-01 (RHS adoption before destination mutation),
S3-CALL-FAIL-01 (adoption failure = zero partial graph),
S3-CALL-FIREWALL-01 (schema alone cannot fabricate caller aggregates;
compile-time firewall on the registerOwnedValue nominal path).
