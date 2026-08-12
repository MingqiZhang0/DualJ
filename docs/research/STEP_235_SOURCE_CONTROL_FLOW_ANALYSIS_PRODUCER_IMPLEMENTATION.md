# Step 235 — Source Control-Flow Analysis Producer Implementation

Status: production implementation complete

Authority: `STEP_235_CONTROL_FLOW_ABSTRACT_STATE_JOIN_ALGEBRA_RESEARCH.md`
at research commit `9fd38bbcd6afdcf462a493d53337cf9eee04507f`
remains frozen. This record does not begin Step 236.

## Repository reality

Implementation started on branch `feat/duj-dialect-bootstrap` at exact HEAD
`9fd38bbcd6afdcf462a493d53337cf9eee04507f`, commit `document control-flow
abstract state join constitution`. The branch was 16 commits ahead of its
upstream. The six pre-existing untracked user documents listed in the mission
were neither read as implementation input nor edited, staged, or committed.

The tracked tree still has no standalone DUJ-0001, DUJ-0003, EBNF, or Step-230
research document. The Step-230 production kernels and Steps 231–235 records
were used directly. This remains YELLOW traceability, not a semantic blocker.

Entry baselines were:

| Target | Result |
|---|---|
| `check-dualj-quantity-symbols` | PASS, 4068 assertions, 41 catalog entries, 205 generated catalog cases |
| `check-dualj-lexical-resolution` | PASS, 1114 assertions, 64 formal-law certificates |
| `check-dualj-source-results` | PASS, 12 syntax cases, 296 result assertions, 25 branch certificates |
| `check-dualj-semantics` | PASS, `RESULT_PROJECTION_INTEGRATION_PASS` |

## Files changed

Production/API: `SourceControlFlowAnalysis.h/.cpp`,
`SourceResultProducer.h/.cpp`, and `lib/DualJ/Source/CMakeLists.txt`.
Tests/build: `SourceControlFlowAnalysisTest.cpp`,
`SourceResultProducerTest.cpp`, `unittests/CMakeLists.txt`, and five
`control_flow_*.duj` fixtures (branch, loop, Move, abrupt, quantity). This
implementation record is the only documentation file added. No frozen
research file or user-owned untracked document changed.

## Architecture

The production path is now:

```text
SourceSyntax
    -> SourceLexicalResolution
    -> SourceControlFlowAnalysis
         BindingId-keyed abstract environments
         normal/targeted-abrupt routes
         branch projection/join
         structured loop fixed point
         bounded diagnostic causes
         symbolic cleanup/result-carrier actions
    -> SourceResultProducer
         exact sequential adapter OR abstract flow-point adapter
    -> frozen Step-230 result evidence/staging authority
```

`SourceControlFlowAnalysis` is source-semantic structured recursion. It has no
MLIR type, CFG, SSA version, phi, MIR, backend, runtime, or global state.
`SourceResultProducer::Frame` no longer owns branch/loop state. It retains the
old exact kernels for no-control-flow functions and for genuinely path-local
expression/result facts. Its saved loop registry is explicitly a one-pass
concrete result adapter; it does not decide the loop head or exit state.

## API and owned fields

The typed input is one parsed tree, its immutable lexical-resolution side
table, and `SourceControlFlowAuthority`. The latter answers only external call
effects and iteration authority. Unknown effects are unavailable, never pure.

The principal result types are:

- `SourceBindingFlowFact`: canonical `DataflowBindingFact`, bounded absence
  causes/witnesses, declaration span, and a cleanup/ownership attachment;
- `SourceFlowEnvironment`: deterministic BindingId-order vector;
- `SourceNormalFlow`: `NoNormalFlow` or one reachable environment;
- `SourceAbruptFlow`: Return, targeted Break/Continue, Divergence, or reserved
  StructuredPropagation category;
- `SourceLoopFixedPointRecord`: deterministic target, stable head, iterations,
  and invariant budget;
- `SourceCleanupFlowAction`: edge-oriented symbolic cleanup/result action;
- `SourceFlowPoint`: before/after facts consumed by SourceResultProducer;
- `SourceFlowCompleteness`: Complete, Unavailable, Invalid, or Incomplete,
  independent of Identity Unknown.

The ownership attachment is not a permission lattice. It records
NotApplicable/Borrowed/Owned/MaybeOwned so cleanup authority never destroys a
borrowed parameter and a conditional parameter rebind cannot silently grant
Move. MaybeOwned permits read-only use but rejects ownership transfer until a
uniform authority exists.

## Binding environment and join

All environments are keyed only by the existing `semantics::BindingId`.
Names occur only in lexical input and debug snapshots. Environments are sorted
by deterministic BindingId/declaration order. Projection retains the incoming
join domain, drops child bindings only after emitting their scope-exit cleanup
actions, diagnoses missing visible IDs, and diagnoses fixed-type mismatch.

The source wrapper delegates core joins to
`joinDataflowEnvironments`. It does not copy the Init/Identity tables. Cause
bits use bounded union and earliest-span witnesses. Ownership attachments use
a finite conservative join. The wrapper tests cover idempotence,
commutativity, associativity, same-domain failure, type failure, and
NoNormalFlow identity.

## Branch semantics

The condition is analyzed first as a real transfer point. Both arms then start
from the same post-condition environment. Normal arm states are projected to
the incoming visible domain and joined. Missing else joins the then normal
state with the post-condition incoming state. Return/divergence arms contribute
no normal predecessor. Sibling locals and explicit child shadows are removed
by BindingId projection; equal spelling is irrelevant.

Use diagnostics occur at the later requiring operation. A join itself may
legally produce MaybeInitialized/MaybeMoved when the binding is never used.
Unreachable runtime transfer never revives NoNormalFlow; the independent
lexical traversal continues to diagnose structural duplicates.

## Normal and abrupt routing

Return records a callable exit and removes local normal flow. Break and
continue carry a deterministic `SourceLoopTargetId` for the nearest loop.
Current-loop continue enters Back; current-loop break enters the exit join.
Nested-loop transfers are consumed only by their matching target. Return and
divergence escape loop equations. Structured propagation has a distinct enum
category but no payload authority yet.

## Loop fixed point

While implements:

```text
H0 = Entry
H(n+1) = Entry join Back(Body(AnalyzeCondition(Hn)))
post = ConditionFalse(H*) join current-loop Break exits
```

For uses the iterable's post-expression environment as Entry, installs its
fresh binder only in the body child environment, excludes binder/body locals
from Back, and uses exhaustion plus matching breaks as exits. Zero iteration
is always present. No loop unrolling, widening, path enumeration, or synthetic
identity allocation occurs.

The implementation checks full wrapper equality, canonical monotonic core
change, full wrapper subsumption (including bounded causes and ownership), and
a finite sanity budget of five strict changes per binding plus one (canonical
three plus two bounded attachment changes). Exhausting the budget is
`FixedPointInvariantFailure`, not language behavior. After convergence, one
stable recorded pass materializes normal/continue backedge cleanup routes;
speculative fixed-point probes never leak duplicate actions.

## Expression-effect audit

| Expression form | Can affect flow? | Current authority | Condition | Iterable | Incomplete diagnostic |
|---|---:|---|---:|---:|---|
| integer/float/bool/Unit literal | creates abstract value only | complete | typed Bool only | queried | n/a |
| identifier/quantity VARIABLE | read/use requirement | complete BindingId flow fact | yes | yes | definite/possible uninitialized or moved |
| call | arguments may read/consume; call may diverge | injected typed effect summary | yes | yes | `ExpressionEffectUnavailable` |
| binary arithmetic/comparison | ordered operand effects; fresh abstract result | complete for current scalar set | comparison Bool | query result | `InvalidOperandType` |
| left divide | operands analyzed, numerical result unavailable | no solve authority | rejected | rejected/query unavailable | typed invalid/unavailable |
| ELEMENT/ITERATION reference | future place/history effect | unavailable | rejected | rejected | existing typed source diagnostics |
| malformed/error node | unknown, not Identity Unknown | incomplete | rejected | rejected | `AnalysisIncomplete` |

The current `SourceKnownCallable` contract performs read-only argument access;
it has no Consume/mutate field. The standalone producer interface nevertheless
supports explicit Read/Consume/Unavailable effects and tests consuming
condition and iterable calls. A local callable has unavailable
intraprocedural effects rather than being silently treated as pure.

## Choice/Unknown and current-value carrier

Choice and Unknown remain only abstract provenance. Joins and solver revisits
allocate zero `ValueInstanceId` values. Static Copy produces Unknown; Move
preserves Exact/Choice/Unknown while changing source availability.

After a join, SourceResultProducer represents the runtime value as
`CurrentBinding(BindingId)`. This is a typed source carrier, not a semantic
value ID. A post-join Copy asks the runtime path's current binding value to
perform Copy. A post-join Move transfers that current value and marks the
source unavailable in abstract flow. A post-join result emits
`StageCurrentResult` before path-local cleanup. The Step-230 observation uses
the owned result's caller-independent relation while the source carrier
preserves actual Move identity for lowering. `CarrierTransfer::Copy/Move`
makes that path operation explicit without requiring abstract provenance to
masquerade as a concrete relation witness. No third merged value is entered in
the concrete value registry.

The `semanticValueCount` certificate for the two-arm owned return is three:
one real flag parameter value plus two real arm-produced values. No fourth
join/result value exists. Every standalone flow result reports
`valueInstanceAllocations == 0`.

## Cleanup bridge

The chosen v0 is predecessor/edge-oriented symbolic cleanup actions, not a
Boolean predicate domain. Action and guard are independent fields:

- `RetireCurrent` for overwrite;
- `TransferCurrent` for Move;
- `DischargeCurrent` at scope/edge exit;
- `StageCurrentResult` before return/normal-tail cleanup.

`SourceCleanupGuardKind` has an exact lowering truth table:

| Abstract binding fact | Guard |
|---|---|
| Initialized + Owned | `Always` |
| MaybeInitialized + Owned | `CurrentValuePresent` |
| Initialized + MaybeOwned | `OwnedCleanupResponsibilityPresent` |
| MaybeInitialized + MaybeOwned | `CurrentValueAndOwnedCleanupResponsibilityPresent` |
| Uninitialized or Borrowed | no owned-cleanup action |

Each action names a BindingId and edge kind, optionally a destination or loop
target. The runtime/lowering resolves the binding's actual current
ValueInstance and its owned-cleanup responsibility on that edge as distinct
facts. An initialized borrowed parameter therefore cannot be cleaned merely
because a value is present. A moved source is U and gets no discharge; a
Live/Moved join uses the value-presence guard; a Borrowed/Owned join uses the
responsibility guard; branch-local values discharge before projection. This
closes conditional overwrite and scope-exit Maybe-owned routing without moving
cleanup authority into flow.

## Result bridge

Straight-line functions use the unchanged concrete Step-230 staging and
lifetime kernels. Control-flow functions use flow points for availability and
`SourceResultObservation::CurrentBinding` when provenance is path-dependent.
Explicit returns remain predecessor-specific. Both-return arms leave
NoNormalFlow. One return arm never pollutes continuation. A path-dependent
Borrowed/Owned parameter result is typed unavailable rather than treated as
owned; read-only use remains legal.

## Tests and counts

The dedicated `check-dualj-source-control-flow` target is also executed by
`check-dualj-source-results`. At the implementation gate it reports:

```text
SOURCE_CONTROL_FLOW_ANALYSIS_TESTS_PASS
  assertions=1856
  fixtures=5
  generated_branch_cases=256
  generated_loop_cases=160
  fixed_point_certificates=165
  join_law_certificates=729
  quantity_cases=46
  cleanup_cases=19
  cleanup_guard_certificates=22
  post_join_operation_cases=6
  large_constructs=400
  large_source_bytes=18036
  large_max_fixed_point_iterations=1
```

The five real fixtures are branch, loop, Move, abrupt, and quantity programs.
The 46 quantity cases comprise the ordinary/selected-symbol matrix plus all 41
catalog symbols under branch and loop analysis. Generated branch/loop cases
are deterministic, do not enumerate runtime paths, and assert zero abstract
value allocation. The 729 source-wrapper certificates cover all triples of
nine representative constrained states. The large two-pass stress program has
400 branches and 20 loops and produces identical state/diagnostic counts. Its
measured final-gate two-pass analysis time was 35.59 ms; this is a sanity
result, not a performance contract.

The source-result integration suite reports 307 assertions and directly
checks both-arm initialization, one-arm rejection, post-join Move, post-join
return, conditional overwrite, zero-iteration rejection, parameter ownership,
CurrentBinding carriers, and absence of `AssignmentControlFlowUnsupported`.
The cleanup suite additionally certifies conditional parameter rebind paths:
Borrowed path zero cleanup and Owned path exactly one cleanup. MaybeOwned
overwrite, normal tail, explicit return, nested branch exit, and loop exit are
checked against the ownership-responsibility guard. Local MaybeInitialized
overwrite remains guarded only by current-value presence. Joined owned result
staging remains unconditional and suppresses post-stage discharge.

## AssignmentControlFlowUnsupported audit

No production statement can emit `AssignmentControlFlowUnsupported` after
this implementation. The enum remains temporarily as a source diagnostic ABI
compatibility spelling and tests assert its absence. Unsupported ELEMENT,
ITERATION, capture, local-call effect, iterator, borrowed/owned transfer, and
other future operations use their precise existing or new typed categories.

## Self-adversarial review

| Attack | Result | Evidence |
|---:|---|---|
| fake ValueInstance at join | PASS | zero analyzer allocations; registry-count certificate |
| double Move | PASS | definite-I requirement and moved cause |
| double cleanup | PASS | one edge/current-binding action with explicit guard |
| lost cleanup | PASS | separate value-presence/responsibility guards |
| stale branch-local value | PASS | projection by incoming BindingId domain |
| condition effect ignored | PASS | consuming/diverging/unavailable condition tests |
| iterable effect ignored | PASS | consuming/unavailable iterable tests |
| return path pollutes join | PASS | NoNormalFlow identity |
| break routed to Back | PASS | target-filtered exit collection |
| continue routed to exit | PASS | target-filtered Back collection |
| inner break escapes outer | PASS | distinct deterministic loop targets |
| zero iteration forgotten | PASS | entry/exhaustion in equation |
| loop identity growth | PASS | Unknown/Choice finite; zero allocations |
| branch-order nondeterminism | PASS | commutative joins and reverse certificates |
| hash-order nondeterminism | PASS | ordered vector environments |
| MaybeInitialized as permission | PASS | use-site definite-I check |
| Unknown as ownership permission | PASS | ownership attachment checked separately |
| quantity special case | PASS | all 41 catalog entries share the same laws |
| unreachable revival | PASS | transfer of NoNormalFlow remains bottom |
| typed shadow corruption | PASS | child ID projected out; old-environment initializer |
| parameter rebind mutates caller | PASS | one callee BindingId; Borrowed/Owned attachment join |
| cleanup after moved return | PASS | stage changes source to U before exit discharge scan |
| loop conditional overwrite | PASS | post-loop Maybe plus guarded retirement |
| branch conditional overwrite | PASS | guarded retirement certificate |
| result/flow disagreement | PASS | producer consumes the same flow-point table |

## Limitations and verdict colors

GREEN: BindingId-only environment; canonical branch joins; missing else;
NoNormalFlow; finite loop fixed point; targeted break/continue/return;
condition/iterable effect handling; post-join Copy/Move/return; no fake value
ID; guarded cleanup; full quantity neutrality; sequential exact-path
conservativity; independent target; source integration.

YELLOW: missing standalone authority documents; intentionally non-relational
predicate precision; current public callable descriptors expose read-only
arguments only; iterator protocols beyond injected fresh-owned elements;
value-producing-if parser placement; structured-propagation payload;
stronger divergence proof. A Borrowed/Owned path-dependent result is
conservatively unavailable until result ownership authority gains a uniform
rule. None weakens supported owned-local post-join operations.

RED: none.

Sanitizers are skipped because the repository has no configured sanitizer
target.

## Final validation

The modified production/test objects were rebuilt with `--clean-first`; the
build emitted zero warnings. Clang 22.1.6 static analysis, using the production
include/define/warning flags, reported no findings for both modified
production translation units.

| Target | Result |
|---|---|
| `check-dualj-source-control-flow` | PASS, 1856 assertions, 22 cleanup-guard certificates |
| `check-dualj-quantity-symbols` | PASS, 4068 assertions |
| `check-dualj-lexical-resolution` | PASS, 1114 assertions |
| `check-dualj-source-results` | PASS, 12 syntax cases, 307 result assertions, plus the control-flow suite |
| `check-dualj-semantics` | PASS, `RESULT_PROJECTION_INTEGRATION_PASS` |

The final targeted searches found no production emitter of
`AssignmentControlFlowUnsupported`, no string-keyed source environment, and no
CFG/SSA/phi/MLIR dependency in the source flow producer. The compatibility
enum remains, and three test assertions certify that supported Step-235
programs do not receive it.

```text
Step 235 Production:
PASS / FROZEN
```

`STEP_235_SOURCE_CONTROL_FLOW_ANALYSIS_PRODUCER_PASS`
