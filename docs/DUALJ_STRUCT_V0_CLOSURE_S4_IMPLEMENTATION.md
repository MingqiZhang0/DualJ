# DualJ Struct v0 Closure S4 — Nominal Parameters + Call-Argument Integration

Implementation record. Status: IMPLEMENTED, UNCOMMITTED, awaiting
independent audit.

```text
Struct v0 Closure S4-R:  PASS / FROZEN
Struct v0 Closure S4:    CODE GO — implemented (this record)
```

## 1. Files changed

- include/DualJ/Source/SourceProgramTypeContext.h/.cpp — the ONE shared
  type-spelling resolver `resolveTypeSpelling` (builtin table OR
  finalized nominal namespace).
- include/DualJ/Source/SourceResultProducer.h/.cpp —
  `resolveSourceSemanticType(type, context)` becomes the single
  signature/annotation resolver; prepareFrame (parameter + explicit
  handle annotation) and typed variable declarations route through it;
  `registerParameter` gains the nominal witness graph + the general
  value-category rule; call-argument observations supply authoritative
  TypeSemantics; abstract snapshot fidelity is context-aware.
- include/DualJ/Source/SourceControlFlowAnalysis.h/.cpp — flow entry
  parameter spellings resolve through the shared route; cleanup-guard
  classification takes supplied TypeSemantics (legacy intrinsic
  overload preserved); environment well-formedness and the join family
  accept the shared program type context; flow call-argument
  observations supply authoritative TypeSemantics.
- include/DualJ/Source/CallableInvocation.h + lib/DualJ/Source/
  CallableInvocation.cpp — `EvaluatedCallArgument` gains
  `authoritativeSemantics`; the Step-236 Consume cleanup gate uses
  supplied semantics with the intrinsic fallback (nominal still fails
  closed without an authority). The frozen transition is otherwise
  byte-identical.
- lib/DualJ/Source/SourceCallableContractFormation.cpp —
  seedDeclarationEvidence resolves parameter/result spellings through
  the shared resolver.
- unittests/DualJ/Source/StructV0ClosureS4Test.cpp (new, 170
  assertions) + unittests/CMakeLists.txt
  (check-dualj-struct-v0-s4 target).
- docs/DUALJ_STRUCT_V0_CLOSURE_S4_RESEARCH.md (S4-R, frozen) and this
  record.

No production code outside the source layer changed; no existing test
was modified (the full matrix re-passed byte-identically — see §17).

## 2. Shared type-spelling authority: before / after

BEFORE: three builtin-only resolvers —
`resolveSemanticType` (SourceResultProducer.cpp), its delegate
`resolveSourceSemanticType`, and the flow's `resolveType` — each
consulting only `resolveBuiltinTypeSpelling`; nominal spellings in
callable signatures were unresolvable at every layer.

AFTER: ONE authoritative route —
`SourceProgramTypeContext::resolveTypeSpelling(spelling)` — builtin
spelling table OR `findNominalType` with the FINALIZED-descriptor
rule (unknown / invalid / still-forming / foreign nominals resolve to
nothing; the same finalized rule `findField` enforces). All three
former sites plus typed variable annotations route through it;
context-less consumers keep the legacy builtin-only path (nominal
spellings fail closed there). No `resolveNominalParameterType`,
`resolveStructReturnType`, or `resolveNominalFlowType` exists.
Nominal identity stays nominal identity: domain-scoped
`SemanticType` equality everywhere — two types with identical fields
are never equal (S4-TYPE-IDENTITY-01).

## 3. Parameter-passing authority

Unchanged: `applyCanonicalCallSite` (Step-236) remains the ONE
call-site authority — validate (arity/types/capability/alias transfer
set/cleanup) then atomic Phase-B parameter-effect commit — consumed by
both the flow and the evaluator. No nominal arguments ever route
through `transferDataflowAssignment`; no nominal-specific transition
algebra was added. The ONLY kernel change is the Consume cleanup gate
now consuming caller-supplied authoritative TypeSemantics
(EvaluatedCallArgument::authoritativeSemantics) with the intrinsic
fallback — the frozen S2-R1 pattern (semantics in, kernel generic).

## 4. CallerRetains nominal law

`inspect(p: Position) -> p.x` with `a = Position(...); x =
inspect(a)`: contract `CallerRetains` + retainedAccess `Read`
(exact nominal parameter type); argument current/readable through the
ordinary identifier authority; no MoveOut required; `a` stays
Initialized/Owned after the call; caller aggregate graph untouched by
the call (S4-PARAM-COPY-01: the only Position records are the frozen
construction-temp + Copy-destination pair — the call mints nothing);
no caller cleanup transfer; no concrete callee V at the call site
(Model B confirmed: the witness lives only in the callee's analysis).
No assignment into a fake parameter binding exists anywhere.

## 5. Explicit Consume nominal law

For a canonical contract explicitly carrying
`BoundaryOwnership::OwnershipTransferred` with a nominal parameter
type (host-injected declared contract — the frozen contract category):
exact nominal type match; current Initialized source; Owned argument +
definite value/root + unique active cleanup responsibility
(cleanup-requiring types); the whole application validates BEFORE any
consumption commits. On Phase-B commit: `q` becomes
Uninitialized/MovedFrom (lastMovedValue, cause MovedFrom), the caller's
external obligation deactivates exactly once, historical aggregate
records stay registry-live (never fabricated, never destroyed), no
Copy of the Move aggregate, no concrete callee binding fabricated
(ownershipTransfers carry caller identities only)
(S4-PARAM-CONSUME-01, S4-PARAM-NO-CALLER-ID-01).

## 6. Proof: no Consume inference added

- `SourceParameterSyntax` is untouched: no Borrow/Consume/ownership
  spelling exists (firewall intact).
- The Consume disposition still comes ONLY from the resolved contract
  (`prepareFrame` -> `ownContract` boundaryOwnership;
  seedDeclarationEvidence hardcodes Borrow for every ordinary
  parameter). Nothing reads assignmentMode/requiresCleanup/name/body
  to upgrade a parameter.
- S4-PARAM-CONSUME-SPELLING-01: a source-only Move-semantic nominal
  parameter (`f(s: State)` with a read-only body) forms a
  `CallerRetains` + `Read` contract; a body that tries to move the
  caller-retained parameter out fails closed
  (AssignmentTransferUnavailable) and the record never becomes
  OwnershipTransferred.
- The Consume nominal lane is exercised exclusively through explicit
  declared canonical contracts.

## 7. Parameter representative graph law

`registerParameter` is the ONE parameter-witness authority. For a
nominal parameter it births a coherent analysis-world graph through
`instantiateAggregateResultValue` (fresh parent + recursively fresh
children + ValueRecords + AggregateValueRecords + parent-anchored
child obligations, all-or-none) and commits the delta atomically.
Provenance is `parameterRoot(parent, index)` ONLY — never LocalRoot,
never result provenance, never a caller concrete identity; witness
children carry no provenance entries (borrowed child escapes fail
closed). A caller-retained witness NEVER gains an external cleanup
obligation, even for cleanup-requiring Move nominals (internal
parent-anchored child metadata exists solely for graph
well-formedness) (S4-PARAM-WITNESS-01). A Consume witness gains
exactly one body-owned external obligation under the parameter carrier
IFF `requiresCleanup` (S4-PARAM-CONSUME-CLEANUP-01).
Value-category rule replacing the narrow scalar adapter: Borrow +
Copy-and-cleanup-free -> readable-by-value body model (scalar
precedent); everything else -> caller-retained Read-only; unknown
semantics never a permission.

## 8. Proof: parameter witness != S3 result instantiation

- Parameter witnesses: ONE authority = `registerParameter`,
  authorized by the resolved parameter boundary (Borrow/Consume).
- SemanticallyIndependent call results: ONE authority =
  `Analyzer::instantiateOwnedResult` (frozen S3), authorized by the
  validated callable result application.
- Both share only the pure topology primitive
  `instantiateAggregateResultValue`: it mints identities from the
  authoritative schema, validates the prospective world, and returns a
  delta carrying NO provenance, NO external obligation, and NO
  ownership semantics — the primitive owns neither existence nor
  ownership authority (§21). S4 never calls the S3 result operation to
  create parameters; the S3 operation was not redesigned.

## 9. TypeSemantics authority

Every S4-path query resolves through the SAME
`SourceProgramTypeContext::typeSemantics` (TypeUniverse: builtin
intrinsic + finalized derived nominal semantics):
`authoritativeTypeSemantics` (evaluator),
`FunctionAnalyzer::typeSemantics` (flow),
`authoritativeSemanticsFor` (flow well-formedness/join), the supplied
`EvaluatedCallArgument::authoritativeSemantics` at the Step-236
gate, and the abstract snapshot fidelity path. No nominal Copy/Move
rules are duplicated; the low-level semantics kernels were not taught
about Struct declarations.

## 10. Cleanup law

Consume cleanup follows `requiresCleanup`, never "Move type =>
cleanup" (S4-PARAM-CONSUME-CLEANUP-01: consuming a cleanup-free Copy
nominal fabricates ZERO obligations on both sides of the boundary;
consuming a cleanup-requiring nominal transfers exactly one caller
external carrier and creates exactly one callee witness carrier).
Retained lanes transfer nothing. Caller-side transfer/deactivation
follows the existing caller Consume law byte-for-byte; historical
parent-anchored child records remain registry-live.

## 11. Step-236 atomicity boundary

Distinction A vs B is implemented and certified:
- A (argument expressions): left-to-right evaluation with committed
  expression effects — S4-ARG-ORDER-01 (`pair(1.0, eat(q))`: the
  nested Consume commits during argument evaluation, before the outer
  boundary).
- B (parameter consumption): the WHOLE canonical call application
  validates before any boundary consumption commits —
  S4-CALL-ATOMIC-01 (alias conflict and resolution-level type mismatch
  with a Consume argument 1 both leave q current, owned, and
  obligation-bearing). No expression rollback was invented.

## 12. Field-read composition

`inspect(a.x)` / `read_inner(o.inner)` compose through the
ordinary FieldAccess -> TypedValue -> call-argument lane with no
field-specific invocation logic (S4-ARG-FIELD-COPY-01). Move-terminal
field reads stay Borrowed SameValue with NO MoveOut (S2 frozen) and
fail closed at an OwnershipTransferred boundary with zero activation
and zero mutation (S4-ARG-FIELD-MOVE-REJECT-01). No field MoveOut was
added.

## 13. Nominal result annotation

`function make(...) -> Position` resolves through the same shared
resolver and forms the SAME resultType/result contract/transfer as the
inferred nominal return (S4-RETURN-ANNOTATION-01 asserts contract
equality). Typed variable annotations closed through the same
authority (S4-TYPE-NOMINAL-01).

## 14. SameValue / ViewOf composition

- SameValue: the existing provenance projection produces
  `SameValueInstanceAs(parameter i)` for a caller-retained nominal
  tail; the caller substitutes the argument's EXACT aggregate parent V
  (asserted via the applied-call effect actualRoot == caller V) — no
  instantiation, no new V, no graph copy by the relation itself; the
  exact identity then feeds the frozen S1 Copy lane
  (S4-RELATION-SAMEVALUE-01).
- ViewOf: the root is NEVER promoted to an exact result identity — the
  S1-R1 adapter fails closed with zero activation, zero mutation, no
  HasPos record, no Vview (S4-RELATION-VIEWOF-01).
- No nominal-specific relation engine exists.

## 15. Malformed graph firewall

The firewall lives at the value/world birth authorities, NOT inside
Step-236: `instantiateAggregateResultValue` validates the complete
prospective world (well-formedness, type coherence, ValueRecord
coherence, authoritative schema consistency) before publishing
anything and fails all-or-none on hostile mints
(S4-ARG-MALFORMED-GRAPH-01); `registerOwnedValue` keeps the S3
naked-parent guard; construction/assignment/instantiation lanes emit
only complete recursive graphs. `applyCanonicalCallSite` performs NO
aggregate traversal (it touches IdentityState facts only), so a
malformed nominal can never reach the argument lane through production
paths — the global nominal-value invariant is enforced at the
authorities that create values.

## 16. intrinsicTypeSemantics production audit (§22)

Remaining production sites, classified:

- lib/DualJ/Source/SourceResultProducer.cpp:261 — iteration resolution
  (unrelated to S4).
- :732 / :760 — context-first fallback of
  `authoritativeTypeSemantics` and the builtin-only
  `registerOwnedValue` (nominal firewall precedes it) — intentionally
  builtin-only, correct.
- lib/DualJ/Source/SourceControlFlowAnalysis.cpp:18 — legacy
  intrinsic overload of the guard classifier (builtin-only callers);
  :237, :1686 — intrinsic FALLBACKS of the context-aware queries.
- lib/DualJ/Source/CallableInvocation.cpp:101 — intrinsic FALLBACK
  when the caller supplies no semantics (nominal fails closed).
- Frozen builtin-only kernels (nominal lanes route around them exactly
  as S2-R1/S3 arranged): SemanticState.h copy/move/cleanup kernels,
  DataflowTransfer.h legacy wrapper, OwnedFunctionResultStaging.h
  Step-230 kernels.

No silent nominal blocker remains on the supported S4 paths
(S4-FLOW-JOIN-01 proves the flow lattice no longer fails nominal
bindings at joins/well-formedness).

## 17. Exact S4 + regression results (clean build)

Clean `ninja clean` + full rebuild + full matrix, rc=0 everywhere:

| suite | result |
|---|---|
| S4 (new) | STRUCT_V0_S4_PASS assertions=170 |
| S3 | STRUCT_V0_S3_PASS assertions=93 (frozen) |
| S2 | STRUCT_V0_S2_PASS assertions=264 (frozen) |
| S1 | STRUCT_V0_S1_PASS assertions=332 (frozen) |
| Phase5A activation / authority | 216 / 395 |
| Phase5B.1 / 5B.1-A | 74 / 64 |
| Phase5B.2 publication / real construction | 384 / 124 |
| prototype (5B integration) | 166 |
| Phase4 / Phase4A | 226 / 132 |
| Phase3A / 3B / 3C | 84 / 69 / 80 |
| contract formation | 2393 |
| readiness | 667 |
| flow | 1856 |
| result | 307 |
| invocation | 1342 (+ stress loop_fixed_point_certificates=1, large_stress_calls=300) |
| quantity | 4068 |
| lexical | 1114 |
| syntax | 20 cases |
| type context | 161 |
| type universe | 122 |
| DataflowTransfer / MLIR adapter | rc=0 (silent-pass convention) |
| ContractProjection / Origin / ResultProjection / SemanticsRuntime | rc=0 |

## 18. Remaining deferred scope

- Consume SOURCE spelling: still unfrozen and absent (constitution:
  the category must be explicit in the resolved contract). The nominal
  Consume lane uses declared canonical contracts.
- Nominal ViewOf body producers: no producer emits a nominal ViewOf
  TypedValue yet (S1-R1 BORROW-VIEW-03); the relation machinery is
  proven representable and the firewall is certified.
- Borrowed child escapes from parameter witnesses (e.g. returning
  `p.inner` of a retained parameter as a borrowed tail) fail closed
  (no child provenance) — no new provenance law was invented.
- The pre-existing flow/evaluator representation split for
  by-value-readable parameters (flow Borrowed vs evaluator owned
  readable model) is the frozen scalar precedent, extended to Copy
  nominals — no new law.

## Stop conditions

None triggered: no parameter-as-assignment, no nominal-specific
DataflowTransfer transitions, no implicit Consume inference, no new
Consume syntax, no Struct-specific invocation engine, no structural
type equality, no caller V imported into callee analysis, no S3
authority reused as a parameter authority, no child-by-child argument
transfer, no S2 MoveOut widening, no S3 law change, no SameValue/ViewOf
weakening, no global expression rollback, no layout/ABI, no field
mutation, no CFG redesign.

## Final status

Struct v0 Closure S4:
    IMPLEMENTED — READY FOR INDEPENDENT AUDIT

Do not begin S5. Do not self-declare PASS/FROZEN.
Do not commit/push/reset/rebase/stash.
