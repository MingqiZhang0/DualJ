# DualJ PARAM-BOUNDARY-SURFACE — Explicit Consuming Parameter + Named-Owner Call Intent

Implementation record. Status: IMPLEMENTED, UNCOMMITTED, awaiting
independent audit.

```text
PARAM-BOUNDARY-SURFACE-F: PASS / FROZEN
DualJ PARAM-BOUNDARY-SURFACE:  CODE GO — implemented (this record)
```

## 1. Files changed

- include/DualJ/Source/SourceSyntax.h
- lib/DualJ/Source/SourceSyntax.cpp
- include/DualJ/Source/CallableInvocation.h
- lib/DualJ/Source/CallableInvocation.cpp
- include/DualJ/Source/SourceResultProducer.h
- lib/DualJ/Source/SourceResultProducer.cpp
- include/DualJ/Source/SourceControlFlowAnalysis.h
- lib/DualJ/Source/SourceControlFlowAnalysis.cpp
- include/DualJ/Source/SourceCallableContractFormation.h
- lib/DualJ/Source/SourceCallableContractFormation.cpp
- lib/DualJ/Source/SourceProgramReadiness.cpp
- unittests/DualJ/Source/ParamBoundarySurfaceTest.cpp (new)
- unittests/CMakeLists.txt
- Frozen-law spelling updates (call sites only, assertions unchanged):
  unittests/DualJ/Source/CallableInvocationTest.cpp,
  unittests/DualJ/Source/StructV0ClosureS4Test.cpp,
  unittests/DualJ/Source/ArgumentFreshnessTest.cpp,
  unittests/DualJ/Source/SourceControlFlowAnalysisTest.cpp,
  unittests/DualJ/Source/CallableContractFormationTest.cpp,
  unittests/DualJ/Source/Phase5AConstructionAuthorityTest.cpp

## 2. Declaration syntax implementation

- SourceParameterSyntax gains `consumingModifier` + `consumingSpan`
  (SourceSyntax.h): syntax-only declaration evidence.
- Parser (SourceSyntax.cpp, parseFunction parameter loop): an
  Identifier spelling `consuming` is a contextual modifier IFF the
  next token is a parameter-name token (Identifier |
  QuantitySymbolCandidate); otherwise it is an ordinary parameter
  named `consuming`. One token of lookahead; scoped to the parameter
  slot only (function names, struct fields, loop binders untouched).
  `consuming x:T`, `consuming \psi:T`, `consuming consuming:T`
  are modifiers; `consuming:T` and `consuming` are names.

## 3. Contextual parsing law (call site)

- In the call-argument loop, an Identifier `consuming` is an
  acknowledgement marker IFF immediately followed by a bare
  source-name token (Identifier | QuantitySymbolCandidate). The
  marker admits ONLY the bare name: any postfix/binary continuation
  fails through the existing argument-list recovery (parse error —
  the frozen malformed-modifier category).
- `f(consuming(x))` and `f(consuming (x))` are untouched ordinary
  calls (marker requires a name token; `(` never follows a marker).
- `f(consuming)` remains an ordinary identifier argument.
- Named-construction clause heads (`S(consuming = …)`) are decided
  by the pre-existing structural look-ahead BEFORE the argument loop —
  never reinterpreted.
- `SourceCallArgumentIntentSyntax{kind, span}` +
  `SourceSyntaxNode::argumentIntents` — a dense vector parallel to
  `children` for Call nodes (precedent: NominalConstruction
  initializers). Invariant: exactly one intent entry per call
  argument; the callee expression is never an intent slot; intents
  are never bindings, never lexically resolved.

## 4. Call marker AST representation

- The marker produces the SAME child expression as the unmarked
  argument (an Identifier / quantity occurrence node); the intent
  lives only in `argumentIntents`. No expression kind learns about
  ownership. The marker performs ZERO ownership transition at parse
  or evaluation time (certified by DIVERGE-01 and NAMED-CALL-01).

## 5. Marker-vs-contract validation

- Additive surface-law predicates next to the kernel
  (CallableInvocation.h/.cpp): `checkUnexpectedTransferAcknowledgement`
  and `checkMissingTransferAcknowledgement`. applyCanonicalCallSite
  (Phase A + AFRESH + Phase B) is byte-unchanged.
- Evaluator (SourceResultProducer.cpp, analyzeCall) and flow
  (SourceControlFlowAnalysis.cpp call analysis) run the SAME law:
  1. unexpected-acknowledgement — a pure contract-vs-intent predicate
     BEFORE the kernel (marker on a CallerRetains slot);
  2. kernel Phase A/AFRESH/Phase B — unchanged;
  3. missing-acknowledgement — ONLY after kernel success: a Consume
     slot whose AFRESH witness is DirectSource (caller-visible named
     source with proven legal transfer authority) requires the
     marker. On violation the successful kernel result is DISCARDED:
     zero caller-state change.
- The ordering implements the frozen §14 diagnostic priority exactly:
  borrowed/view/MoveOut/staleness blockers always produce their own
  kernel diagnostics first and never get a misleading fix-it.

## 6. Named-owner rule / ephemeral rule

- Named owner + Consume slot + no marker => MissingOwnershipTransferAcknowledgement
  (new kinds in SourceDiagnosticKind / SourceControlFlowDiagnosticKind;
  classified SourceInvalid in readiness).
- Marker on CallerRetains => UnexpectedOwnershipTransferAcknowledgement.
- EvaluationOwned ephemerals transfer with no marker; the v0 grammar
  offers no marker form over a non-name argument (certified).

## 7. Diagnostic ordering

- MissingOwnershipTransferAcknowledgement: emitted only when adding
  the marker would fix the call (all independent blockers cleared).
- UnexpectedOwnershipTransferAcknowledgement: pure contract check.
- OwnershipTransferAuthorityUnavailable / ArgumentAuthorityExpired /
  AliasConsumeConflict / UseAfterConsume / UseAfterMove: preserved,
  never collapsed.

## 8. Copy-semantic / cleanup certificates

- Int64: `take(consuming n)` transfers SAME V; n becomes
  MovedFrom/Uninitialized; no Copy fallback (kernel Consume gate
  never consults assignmentMode).
- Cleanup-requiring nominal: exactly-one obligation deactivates at
  Phase B; cleanup-free values fabricate nothing.
- Consume never implies requiresCleanup anywhere in the new code.

## 9. Alias / double-Consume / AFRESH nesting / pass-through

- `cr(consuming q, q)` (Consume+Read, SAME V, one boundary): legal;
  no marker on the retained slot.
- `cc(consuming q, consuming q)`: AliasConsumeConflict, zero state
  change; the missing-marker law never fires on a kernel rejection.
- `outer(consuming q, inner_take(consuming q))`: ArgumentAuthorityExpired
  for the outer slot; exactly one consumption (the inner one).
- `outer(consuming q, inner_read(q))`: legal (deferred outer
  Consume commits at the boundary).
- `x = pass(consuming x)` with Owned+SameValue(0): SAME V rehomed
  under a NEW current authority; no resurrection; exactly-one
  cleanup. Formation projects the ConsumedParameterSource lane from
  the source-declared consuming parameter.
- Divergence: `outer(consuming q, diverge())` never commits; q
  stays owned.

## 10. Formation integration

- seedDeclarationEvidence: `consuming` is declaration evidence
  exactly like a declared contract's OwnershipTransferred boundary.
  Disposition = Consume iff (source modifier OR declared Consume).
  The frozen unmarked default remains Borrow.
- Declared-contract consistency: an EXPLICIT source `consuming`
  contradicting a declared CallerRetains fact fails with the new
  formation diagnostic BoundaryOwnershipDeclarationMismatch
  (SourceInvalid). The typed declared path remains valid: a declared
  Consume over UNMARKED source still supplies the disposition (the
  pre-surface host-injected route).
- Body-entry lanes: evaluator prepareFrame and flow parameterIsConsumed
  read the contract fact when a contract supplies it, otherwise the
  source modifier — the same dual-source declaration-evidence pattern
  already used for parameter types. One coherent route:
  syntax → formation seed → formed contract → body lanes.

## 11. Compatibility

- `x:T` → `consuming x:T` and the reverse are both BREAKING per
  classifyBoundaryOwnershipCompatibility (certified).
- Parameter rename keeps the canonical contract byte-identical
  (operator== across two spellings — certified).
- ABI untouched: no layout/calling-convention work.

## 12. Production reachability

1. parser emits parameter modifier metadata — parseFunction;
2. parser emits call-argument intent metadata — parsePrimary;
3. lexical resolution never reinterprets the marker as a binding —
   intents are outside children, never declared, never resolved;
4. formation receives Consume declaration evidence —
   seedDeclarationEvidence;
5. evaluator receives argument intent — analyzeCall;
6. flow receives argument intent — call analysis;
7. marker validation compares against the resolved canonical
   contract — the two shared predicates take the ResolvedCallable's
   contract;
8. AFRESH unchanged — kernel Phase A byte-identical;
9. Step-236 unchanged — applyCanonicalCallSite untouched;
10. old typed declared-contract path intact — declared-Consume over
    unmarked source forms normally (certified).

## 13. Regression

Full clean build (ninja clean + ninja) rc=0; all suites rc=0:

```text
PARAM-SURFACE                      181  (new suite, check-dualj-param-surface)
STEP236-AFRESH                      78
Struct v0 Closure S4               170
Struct v0 Closure S3                93
Struct v0 Closure S2               264
Struct v0 Closure S1               332
callable-invocation               1342 (+ stress)
source-control-flow               1856
source-results                     307
callable-contract-formation       2393
source-program-readiness           667
phase5b2-publication               384
source-syntax                       20
lexical-resolution                1114
quantity-symbols                  4068
type-context                       161
type-universe                      122
DataflowTransfer (DualJSemanticsTests)     rc=0 silent-pass
MLIR adapter                              rc=0
ContractProjection                       rc=0
ResultProjection                         rc=0
```

All other suites at their frozen counts. Six pre-surface test
PROGRAMS were updated for the frozen breaking law (call sites only,
zero assertion changes): unmarked named-owner calls into Consume
slots now spell `consuming` — CallableInvocationTest (`take(x)`,
`take_return(x)`, generated `take(\psi)`), StructV0ClosureS4Test
(`consume(q)` ×2, `consume_pos(a)`, `eat(q)`, `both(q, …)`),
ArgumentFreshnessTest (14 call sites),
SourceControlFlowAnalysisTest (`consume(v)` ×3,
`consume_condition(v)`, `consume_iterable(v)`),
CallableContractFormationTest (declared Consume chain),
Phase5AConstructionAuthorityTest (`consume(x)`). Each suite
returns to its exact frozen count.

check-standalone (lit): 10 passed, 1 unsupported, rc=0.

## 14. Negative audits

- No KwConsuming; the lexer keyword chain is unchanged; `consuming`
  still lexes as Identifier everywhere.
- No ConsumeExpression / UnaryConsume / MoveExpression syntax kind.
- Every production read of `consumingModifier` is a declaration-
  evidence read (parser write; formation seed; prepareFrame;
  parameterIsConsumed). No new rule derives Consume from MvmType,
  nominal type, assignmentMode, requiresCleanup, body behavior,
  handle transfer, function spelling, `!`, policy, target, or
  backend.
- applyCanonicalCallSite has no new branches; the two surface-law
  predicates are additive free functions consumed identically by both
  worlds.

## 15. Deferred scope (untouched)

- Mutate surface; general `consume x` expression; field MoveOut;
  method/self receiver spelling; closure capture; generics;
  function-type ownership syntax; ABI/layout. No Step-236 redesign,
  no AFRESH semantics change, no Struct S5.

## Stop conditions

None triggered: no global reserved keyword; ordinary argument passing
remains non-assignment; no hidden Copy fallback; the marker never
consumes during argument evaluation; the marker never overrides the
contract; no marker-driven dispatch; no field MoveOut; no Mutate
syntax; no new AFRESH semantics; no Step-236 redesign; no general
consume expression; no method/closure/generic implementation; no
ABI/layout work; no policy/backend ownership authority.

## Final status

DualJ PARAM-BOUNDARY-SURFACE:
    IMPLEMENTED — READY FOR INDEPENDENT AUDIT

Do not self-freeze. Do not begin Struct S5.
Do not begin VALUE-CONSUME-SURFACE.
Do not commit/push/reset/rebase/stash.
