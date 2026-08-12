# Step 236 Callable Invocation Argument Effect Production Implementation

## Status

- Starting HEAD: `1304a0983fb0a3437b4677da4db258c1cfcba258`
- Starting branch: `feat/duj-dialect-bootstrap`
- Work kind: production implementation of the frozen Step 236 constitution
- Gate: PASS, subject to the final repository-safety commands recorded in the
  handoff report

This implementation does not change the frozen research constitution and does
not introduce Consume source syntax, backend lowering, CFG, SSA, PHI, FFI, or
policy authority.

## Starting baselines

Before edits, the repository passed:

- `check-dualj-quantity-symbols`: 4068 assertions
- `check-dualj-lexical-resolution`: 1114 assertions
- `check-dualj-source-control-flow`: 1856 assertions
- `check-dualj-source-results`: 307 result assertions, plus its existing
  syntax, lexical, quantity, and flow subtests
- `check-dualj-semantics`: `RESULT_PROJECTION_INTEGRATION_PASS`

## Authority inventory

The implementation reuses these frozen owners:

- CCIR / Contract Core: positional `ContractParameterIndex`,
  `BoundaryOwnership`, `AccessPermission`, result ownership/relation,
  lifetime dependency, retention, topology, and observable semantics.
- lexical resolution: `CallableSymbolId` for internal callable identity.
- function evidence: `FunctionSemantics`,
  `FunctionBoundaryAccessAnalysis`, `FunctionCompletionAnalysis`, and
  `FunctionResultEvidence`.
- cleanup and lifetime: `SemanticState`, `CleanupDomainSemantics`,
  `FunctionResultLifetimeProvenance`, and retirement/capability facts.
- Step 230: `OwnedFunctionResultStaging` and result projection remain the only
  staging and result-lifetime authority.
- Step 235: structured source flow, abrupt routes, loop abstraction, and
  fixed-point convergence remain the control-flow authority.

The pre-production duplicate authorities were the flat
`SourceFlowArgumentEffect`/`SourceFlowCallCompletion` path and direct
`SourceExternalRelationKind`/`SourceExternalOwnedTransferKind` interpretation.
The flat flow enums are removed. The external enums remain only as a legacy
declaration adapter which must validate into the canonical contract before a
call can be applied.

## Production architecture

### Canonical callable contract

`CanonicalCallableContract` is an owning, validated CCIR projection. It does
not define new Read/Mutate/Consume/result/retention vocabularies. It adds typed
parameter/result signatures and the existing Step 230 result transfer fact to
the CCIR public view.

`CallableCompletion` is now a canonical public-contract axis with
`NormalOnly`, `MayDiverge`, and `AlwaysDiverges`. It participates in
well-formedness, directional compatibility, and fingerprint serialization.
`FunctionCompletionAnalysis` projects into this axis only when its evidence is
complete.

### Resolved callable identity

`ResolvedCallableIdentity` is a tagged typed identity:

- internal: existing `CallableSymbolId`
- external: `ExternalCallableId`

External spelling is used only to resolve a declaration. Semantic application
receives a `ResolvedCallable` and never a raw callee string. Result type does
not participate in dispatch.

### Internal and external adapters

Complete internal/provisional evidence is keyed by `CallableSymbolId`, checked
for canonical well-formedness and signature equality, then returned with an
internal resolved identity. A real-source local call certificate exercises
parser, lexical resolution, typed identity, canonical validation, source flow,
source result production, and Step 230 projection. A local callable with no
complete provisional contract is typed unavailable. This preserves the frozen
direct-recursion rule and performs no recursive or SCC inference.

Canonical external declarations use stable `ExternalCallableId` values. The
legacy external declaration surface is converted once to a canonical contract;
unknown or incomplete result/transfer evidence remains unavailable and never
defaults to Read, Pure, NoEscape, or an independent result.

### Call-site application

`applyCanonicalCallSite` is the sole callable-boundary semantic application.
Its input is a resolved identity and canonical contract, evaluated positional
arguments, caller binding/value/root/cleanup/capability facts, and source
spans. Its output contains positional parameter relations, a complete caller
post-state, ownership transfers, alias expirations, actual-root-substituted
result facts, completion, and typed diagnostics.

SourceControlFlowAnalysis and SourceResultProducer both consume this same
application type and function. Neither pass interprets Read/Mutate/Consume,
result relation, or completion independently. They retain separate projections
because one owns abstract structured flow and the other owns concrete Step 230
result evidence; their boundary decision is shared.

## Evaluation, validation, and atomic commit

Arguments are evaluated left-to-right by the existing source evaluator.
Abrupt completion of any argument prevents outer boundary application. Earlier
argument side effects remain, and earlier caller-owned temporaries are retired
on that abrupt route.

Phase A constructs every positional relation and validates, without changing
caller state:

1. canonical well-formedness, arity, types, and capability validity;
2. the entire Consume set using actual `ValueInstanceId`/lifetime roots;
3. definite ownership and unique cleanup responsibility;
4. Consume value/root identity;
5. result relation after actual-root substitution;
6. borrowed-result lifetime and temporary constraints;
7. retention after actual-root substitution.

Unknown roots may alias, so they are never treated as distinct. Duplicate
Consume is diagnosed before any transfer check can produce a post-state.

Phase B is reached only after all validation succeeds. It builds a complete
post-state, transfers every guaranteed Consume, and expires all remaining
caller aliases rooted in a consumed value. Callers commit that returned
post-state only on success. Rollback is not used for correctness.

The duplicate-Consume certificate covers same binding/same value,
different bindings/same root, and unknown/maybe-alias inputs. Every rejected
case preserves the input caller snapshot, initialization, ownership, cleanup
responsibility, and alias validity.

## Read, Mutate, and Consume

Read observes the same logical value. It does not rebind, copy, move, escape,
or transfer cleanup, including for Move-semantic vectors and repeated calls.

Mutate uses the canonical access axis. It preserves caller `BindingId`,
`ValueInstanceId`, ownership, and cleanup responsibility. It carries no
NoAlias or Exclusive claim. Parameter rebinding remains a callee binding
operation rather than a caller rebind.

Consume is a guaranteed boundary ownership transfer after all arguments have
completed normally. It preserves the same `ValueInstanceId`, moves the unique
cleanup responsibility away from the source carrier, and does not clone or
create a fresh value. Consume source syntax remains intentionally unspecified.

## Alias expiry and actual-root substitution

Only the ownership carrier receives a moved/uninitialized state. Other caller
bindings rooted in the consumed value receive
`CallCapabilityValidity::ExpiredConsumedRoot` (or the conservative maybe-expired
form for an imprecise root). Their next use receives `UseAfterConsume`; they are
not misrepresented as owner moves or unknown identifiers.

An owned same-value result rehomes the consumed `ValueInstanceId` and its one
cleanup obligation in the result carrier. Previously expired aliases do not
revive; a new alias must be derived from the result.

Result and retention relations are checked after substituting positional
parameters with actual roots. Thus a nominally borrowed P1 result/retention is
rejected when actual P1 aliases an actually consumed P0 root, and succeeds when
the roots are proven distinct.

## Results, temporaries, and Step 230

Independent owned results use the existing concrete result producer on a real
path and bounded unknown identity in abstract flow. Same-value owned results
preserve their transferred value identity. Borrowed results carry the validated
actual root and cannot outlive an argument temporary.

Read and Mutate temporaries keep caller/full-expression cleanup responsibility
until after the call. Consume temporaries transfer that responsibility and are
not cleaned again by the caller. If a later argument diverges, the outer
Consume is not established and earlier temporary cleanup is discharged once
on the abrupt argument route.

Step 236 supplies only the validated call-result ownership/relation/transfer
facts. SourceResultProducer still passes those facts into the Step 230 staging,
lifetime, and cleanup authorities.

## Completion and structured control flow

`NormalOnly` produces only a normal continuation. `AlwaysDiverges` applies
boundary effects and then produces only a divergence route. `MayDiverge`
preserves both the post-boundary normal state and a divergence route; mutation
and Consume are not rolled back.

Real-source certificates cover calls in if conditions, while conditions, and
for iterables. Iterable calls occur before binder introduction. A loop call
fixed-point certificate reports zero flow `ValueInstanceId` allocations and a
deterministic finite solution. Independent call results in the flow solver use
bounded abstract identity rather than allocating concrete IDs on revisits.

## Files changed

- `include/DualJ/Semantics/PublicContract.h`
- `include/DualJ/Semantics/PublicContractSerialization.h`
- `include/DualJ/Semantics/CanonicalCallableContract.h`
- `include/DualJ/Source/CallableInvocation.h`
- `include/DualJ/Source/SourceControlFlowAnalysis.h`
- `include/DualJ/Source/SourceResultProducer.h`
- `lib/DualJ/Source/CallableInvocation.cpp`
- `lib/DualJ/Source/SourceControlFlowAnalysis.cpp`
- `lib/DualJ/Source/SourceResultProducer.cpp`
- `lib/DualJ/Source/CMakeLists.txt`
- `unittests/DualJ/Source/CallableInvocationTest.cpp`
- `unittests/DualJ/Source/SourceControlFlowAnalysisTest.cpp`
- `unittests/DualJ/Semantics/PublicContractTest.cpp`
- `unittests/CMakeLists.txt`
- this production implementation record

The six pre-existing user-owned untracked documents are outside this scope and
remain untouched.

## Test certificates and counts

`check-dualj-callable-invocation` reports:

- assertions: 1342
- real-source fixtures: 10
- alias-pair certificates: 18 (9 distinct-root legal; 8/9 same-root legal)
- generated three-parameter cases: 405
- Consume atomicity cases: 3
- alias-expiry cases: 5
- result-relation cases: 260
- temporary cases: 8
- completion cases: 6
- internal/external structural-equivalence cases: 3
- public compatibility cases: 169, plus the existing CCIR compatibility
  compile-time suite
- quantity cases: 50, generated from the 41-entry catalog where applicable
- control-flow call cases: 3
- loop fixed-point call certificates: 1
- large stress calls: 300

The complete callable-invocation executable, including the 300-call stress
fixture and all generated cases, ran in 0.01 wall-clock seconds on the recorded
workspace host. This is an observation, not a language-level performance
promise.

The source bytes explicitly assert the Step 234 spelling `\\psi`; the catalog
generates every quantity identifier rather than copying a second catalog.
Ordinary `psi` remains an ordinary identifier and left-divide syntax is not
changed.

The forced clean rebuild of all relevant production objects and the dedicated
test produced zero warnings. Clang 22.1.6 Static Analyzer, invoked with the
actual Ninja compile flags on `CallableInvocation.cpp`,
`SourceControlFlowAnalysis.cpp`, and `SourceResultProducer.cpp`, reported zero
findings.

## Legacy and allocation audits

- `SourceFlowArgumentEffect`: no remaining occurrence.
- `SourceControlFlowAuthority`: canonical provider plus iteration projection;
  no flat call-effect owner remains.
- `SourceExternalRelationKind` and `SourceExternalOwnedTransferKind`: legacy
  declaration/test adapter only; source semantics run only after canonical
  validation.
- string lookup: lexical lookup and external declaration resolution only;
  `CallSiteApplication` accepts typed identity and contains no spelling key.
- Consume mutation: the only caller transition is Phase B in
  `CallableInvocation.cpp`; source passes commit only a successful complete
  post-state.
- value allocation: the abstract source-flow call path allocates no semantic
  values; concrete independent results allocate only in path-local result
  production; same-value results reuse the transferred identity.

## Adversarial review

| # | Attack | Verdict | Evidence |
|---:|---|---|---|
| 1 | Vector Read auto-Move | PASS | repeated real-source Read retains the binding |
| 2 | callee rebinds caller | PASS | boundary relation separates parameter position from caller binding |
| 3 | Mutate changes ValueInstance | PASS | generated R/M/C post-state equality |
| 4 | Mutate implies noalias | PASS | same-root M/M is accepted |
| 5 | Read cleans borrowed value | PASS | no Read ownership transfer |
| 6 | Consume leaves caller cleanup | PASS | transfer deactivates caller obligation |
| 7 | Consume gives two owners | PASS | one transfer/result rehome path |
| 8 | same-value C/C partially transfers | PASS | complete prevalidation and unchanged snapshot |
| 9 | different-binding same-value C/C missed | PASS | actual roots conflict |
| 10 | unknown alias assumed distinct | PASS | unknown roots conservatively conflict |
| 11 | Consume+Read alias creates second owner | PASS | Read relation has no cleanup responsibility |
| 12 | caller borrow usable after Consume | PASS | capability expiry and use-site diagnostic |
| 13 | pass-through revives old alias | PASS | old capability stays expired |
| 14 | nominal borrow aliases consumed root | PASS | actual-root substitution rejects it |
| 15 | retention aliases consumed root | PASS | actual-root retention validation rejects it |
| 16 | temporary Read leak | PASS | post-call temporary retirement |
| 17 | temporary Consume double cleanup | PASS | responsibility transferred once |
| 18 | later divergence loses earlier temp | PASS | abrupt-route retirement certificate |
| 19 | argument order reordered | PASS | source evaluator remains left-to-right |
| 20 | outer boundary after argument divergence | PASS | application is skipped |
| 21 | mixed completion collapsed | PASS | canonical `MayDiverge` has two routes |
| 22 | Consume+MayDiverge restores ownership | PASS | both routes use post-boundary state |
| 23 | local call resolved by spelling | PASS | internal semantic lookup uses `CallableSymbolId` |
| 24 | external/internal summaries disagree | PASS | three structural-equivalence groups |
| 25 | source flow/result disagree | PASS | shared canonical application authority |
| 26 | unknown summary defaults Read/Pure | PASS | typed unavailable |
| 27 | recursion inferred from itself | PASS | no inference; incomplete provisional contract is unavailable |
| 28 | result type influences dispatch | PASS | identity and argument signature only |
| 29 | public Read to Mutate accepted | PASS | directional compatibility rejects it |
| 30 | NoEscape to MayEscape accepted | PASS | existing CCIR retention compatibility rejects it |
| 31 | loop call allocates IDs per probe | PASS | zero-allocation fixed-point certificate |
| 32 | fake ValueInstance for SameValue | PASS | result preserves actual transferred root |
| 33 | Step 230 staging bypassed | PASS | production result observation uses Step 230 bridge |
| 34 | wrong quantity spelling reintroduced | PASS | byte assertion and catalog-generated `\\psi` |
| 35 | policy changes ownership | PASS | no policy input to contract/application |
| 36 | backend noalias becomes source authority | PASS | no backend input or noalias fact |

## Limitations and gate assessment

YELLOW, explicitly bounded by the frozen scope:

- final user-facing Consume declaration syntax remains unspecified;
- local calls require a complete canonical/provisional contract; automatic
  private call-graph inference is not implemented;
- direct recursion without such a provisional contract is unavailable;
- mutual recursion/SCC inference, richer aggregate multi-root views, general
  effects, FFI, and backend call lowering remain deferred.

Completion CCIR representation / fingerprint schema migration: the frozen
Step 236 constitution listed this as an open YELLOW. It is closed by the
Step 236-B finalization
(`docs/research/STEP_236B_PRE_FREEZE_CONTRACT_SCHEMA_FINALIZATION.md`):
Contract Core V0 schema and canonical byte encoding are explicitly
pre-freeze development interfaces with a defined first-freeze gate, golden
certificates are deferred to that gate, completion evidence can no longer
default to `NormalOnly`, and the `CallableCompletion` wire tags were
reallocated out of the `InvocationPhase` tag domain.

RED: none.

The hard production blockers are closed: validation failure cannot partially
mutate caller state; aliases rooted in consumed values expire; actual consumed
roots cannot support borrowed results or retention; mixed completion is
canonical; flow and result production share one application authority; unknown
facts do not receive permissive defaults; loops do not grow value identity; and
Step 230 remains the staging/lifetime owner.

Gate verdict:

- Step 236 Production callable semantics: PASS / FROZEN.
- Contract Core V0 schema/encoding: PRE-FREEZE. The V0 identifiers do not
  yet promise cross-compiler-revision byte stability; the first explicit
  Contract Core V0 freeze gate establishes golden canonical bytes and
  fingerprints and activates the post-freeze version-bump rules.
