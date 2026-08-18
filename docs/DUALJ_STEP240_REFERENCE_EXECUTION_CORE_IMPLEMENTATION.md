# DualJ STEP 240 — Reference Execution Core v0 — Implementation Record

Status: IMPLEMENTED — READY FOR INDEPENDENT AUDIT. The earlier
certificate-D HOLD is SUPERSEDED: per the completion-round blocker
classification it was a PROMPT-ERRATUM (the acceptance criterion
contradicted frozen semantics; A == B == C, prompt != A). Section 17
records the classification, section 13 the corrected certificate. This is
the single Step 240 implementation record (not five research reports).


## 1. Preflight reality audit (one bounded audit, performed first)

Repository: `/home/mingqi-zhang/dev/projects/DualJ`, branch
`feat/duj-dialect-bootstrap` at HEAD `81e4653` (uncommitted frozen Step-239-era
working tree preserved; no commit/push/reset/rebase/stash performed).

- `SourceProgramSemanticAnalysis` (SourceProgramReadiness.h): owns
  `SourceProgramContractAnalysis` (shared `SourceProgramTypeContext` +
  `SourceCallableContractFormationResult` + `SourceProgramResultAnalysis`),
  `CompilationUnitCheckStatus`, `ProgramAnalysisInstanceId`, and the resolved
  call-graph edges. It did NOT retain the parse or construction artifacts,
  so Step 240 extended it (see section 2).
- `SourceExecutionReadinessCertificate`: `{instanceId, entry,
  reachableInternal, reachableExternal}` — the provenance pairing token for
  preparation (Step 238-B/B1 law, reused unchanged).
- `SourceExecutionCapabilityAuthority`: per-callable Supported/Unavailable
  seam; `analyzeProgramExecutionReadiness` queries every reachable callable.
- `CallableSymbolId` / `BindingId` / `SemanticType` / `TypeSemantics` /
  `FieldId` / `NominalTypeInstanceId` / `CleanupScopeId`: all verified
  present with the frozen shapes (domain-scoped nominal identities, dense
  declaration ordinals, builtin intrinsic semantics table).
- Source syntax: `SourceSyntaxNode` kinds Sequence/Function/If/While/For/
  Return/Discard/Assignment/VariableDeclaration/Break/Continue/literals/
  Binary/Call/FieldAccess/NominalConstruction; `Binary.text` is the operator
  spelling; `Call` carries per-argument `SourceCallArgumentIntentSyntax`
  (`consuming` markers); `FieldAccess` is outer-to-inner nesting;
  `NominalConstruction` carries name+initializer clauses.
- Step 236 canonical call authority: `CanonicalCallableContract` with
  `parameterTypes`, `ParameterContract.boundaryOwnership`, `resultType`,
  `ResultContract{ownership, relation}`, `resultTransfer` (Move=0, Copy=1),
  `completion`; formed per callable by the frozen formation pipeline.
- AFRESH: `ArgumentAuthorityWitness` (DirectSource / EvaluationOwned /
  BorrowedCapability); call-site acknowledgements recorded in
  `argumentIntents`; the canonical contract remains the sole boundary
  authority (PARAM-BOUNDARY-SURFACE).
- Struct v0: `SourceNominalTypeDescriptor` (finalized schema with FieldIds
  in declaration order), `deriveAuthoritativeAggregateSchema`,
  `resolveSourceFieldPath`, S1/S2/S3 frozen laws, S5 whole-chain
  certificates (182 assertions) and PARAM-SURFACE (181 assertions) — all
  green before and after this step.
- Build/test conventions: CMake+Ninja, `DualJSemantics` and
  `DualJSourceFrontend` static libraries, standalone EXCLUDE_FROM_ALL test
  executables + `check-dualj-*` custom targets; build dir `build-linux`.

Audit conclusion: preparation can project every execution-relevant fact
from the retained analysis WITHOUT re-parsing, re-resolving, or
re-inferring semantics.


## 2. Authority chain and provenance guard

`.duj source -> analyzeDualJSourceProgramSemantics ->
SourceProgramSemanticAnalysis -> prepareReferenceProgram ->
ReferenceProgramPreparation -> analyzeProgramExecutionReadiness ->
SourceExecutionReadinessCertificate -> executeReferenceProgram -> concrete
execution`. Never reversed.

- The canonical factory now retains the SAME parse and
  `SourceNominalConstructionResolution` artifacts the pipeline consumed
  (new `parsed` / `constructions` shared members on
  `SourceProgramSemanticAnalysis`, populated inside
  `analyzeDualJSourceProgramSemantics` with the identical stage order as
  `analyzeDualJSourceProgram`).
- `ReferenceProgramPreparation` binds `ProgramAnalysisInstanceId` verbatim.
- `executeReferenceProgram` requires
  `isProgramAnalysisProvenanceMatch(preparation, certificate.instanceId)`;
  a cross-analysis pairing is `EngineFault`, never a source diagnostic.
  Certified: preparation from analysis A + certificate from analysis B
  (same source, fresh lineage) -> EngineFault with the provenance message.


## 3. Prepared representation (240A)

`include/DualJ/Runtime/ReferenceProgramPreparation.h` +
`lib/DualJ/Runtime/ReferenceProgramPreparation.cpp`:

- `ReferencePreparedExpression`: immutable; authoritative produced type
  (`FunctionResultValueType`) + `TypeSemantics`; kinds Literal (inline
  payload), Read (dense slot), Binary (typed `ReferenceBinaryOpKind`,
  e.g. Int64/ cannot be prepared — UnsupportedPrimitiveOperation), Call
  (resolved `CallableSymbolId`, per-argument boundary ownership from the
  contract, result transfer/relation projection), Construct (struct index +
  per-field expressions in declaration order), FieldRead (binding-root base
  + dense field-slot segments, outer-to-inner, resolved through the
  authoritative `resolveSourceFieldPath`), Unit.
- `ReferencePreparedStatement`: Sequence/Expression/Assign/Discard/If/While/
  Return/Break/Continue with prepared loop targets; Assign carries the
  destination slot, the authoritative `TypeSemantics`, and the
  introduces-binding fact from lexical evidence.
- `ReferencePreparedCallable`: symbol, dense `BindingId -> slot` domain
  (parameters first, lexical mint order), per-slot types/semantics/names,
  prepared parameter table (slot, type, semantics, `BoundaryOwnership`),
  prepared body, and the result plan projected from the canonical contract
  (Unit / Mvm; transfer Copy for SemanticallyIndependent, Move for
  SameValueInstanceAsParameter(i); ViewOfParameter/Unspecified/Borrowed ->
  UnsupportedRuntimeOwnershipForm).
- `ReferencePreparedStruct`: finalized nominal descriptor with
  FieldId -> dense field-slot projection (declaration order, explicitly not
  ABI offsets); a struct is runtime-supported iff every field is a scalar
  or a recursively supported struct and the derived semantics are
  Copy/no-cleanup.
- Per-callable, non-transitive availability: every formation record yields
  either a prepared callable or an `UnsupportedCallable` with one of the
  typed reasons: UnsupportedRuntimeType / UnsupportedPrimitiveOperation /
  UnsupportedControlForm / UnsupportedIterationProtocol /
  ExternalBindingUnavailable / UnsupportedRuntimeStruct /
  UnsupportedRuntimeOwnershipForm. Reachability stays Step 238's authority.
- `ReferenceEngineCapabilityAuthority` answers Supported iff prepared; every
  external callable is Unavailable in Step 240 (no FFI/bindings).
- Preparation is deterministic and immutable; the frozen S() zero-clause
  classification is CONSUMED (never re-derived) for Call-shaped nodes.


## 4. Runtime entity model (240B/240C/240D)

Distinct entities, never collapsed:

- `RuntimeValueInstanceId` (executor-local mint, per execution).
- `RuntimeScalarPayload` (inline Int64/Float64/Bool) and
  `RuntimeAggregateValue` (nominal type + children in dense field-slot
  order) in `RuntimeValueStore`; Copy mints fresh identities recursively,
  Move/Consume never touches identity (carrier-only).
- `ReferenceRuntimeSlot` (Empty / PresentOwned / PresentBorrowed) — the
  Binding/parameter/staging CARRIER; authority attaches to the carrier,
  never to the value.
- `ReferenceFrame` — one activation: dense slots + result staging carrier.
- `ReferenceCleanupLedger` — the ONE cleanup authority: establish /
  transfer / retire with exactly-one invariants; the executor creates
  obligations ONLY when the prepared `TypeSemantics.requiresCleanup` says so
  (projected — never inferred from Copy/Move/Consume). The Step-240 subset
  is entirely cleanup-free, so the engine creates zero obligations; the
  ledger architecture is fully exercised by the unit tests (double
  establishment, wrong-carrier transfer/retirement, and the impossible
  double retirement all rejected).


## 5. Primitive execution (240B)

- Int64 `+ - *`: explicitly UB-free two's-complement wrapping via
  bit-preserving unsigned arithmetic (`std::bit_cast`); `< <= == !=` are
  ordinary signed comparisons. Certified: max+1 -> min, min-1 -> max,
  min*-1 -> min. Int64 `/` never reaches the runtime (preparation).
- Float64 `+ - * / < <= == !=`: host IEEE binary64, no fast-math, no NaN
  canonicalization, no epsilon. Certified: 0.0/0.0 is NaN, NaN == NaN is
  false, 0.1+0.2 != 0.3.
- Bool literals/`==`/`!=`; no ordering (preparation rejects Bool `< <=`).


## 6. Control / calls / returns (240C)

- if/else (branch value propagates; missing else yields Unit), while
  (condition each iteration, prepared backedge, nearest break/continue
  target; divergence just continues — Divergence is not an outcome),
  break/continue/return/bare return/tail. Explicit return and tail share
  one staging authority.
- Calls: all arguments evaluated left-to-right, then the validated
  boundary is applied atomically (Borrow -> borrowed carrier; Consume ->
  caller slot invalidation + callee-owned carrier; evaluation-owned
  temporaries transfer directly), then the callee frame executes.
  Dispatch is by `CallableSymbolId` only. AFRESH is not re-run: a runtime
  authority state contradicting the prepared direct-source assumption is
  an EngineFault.
- Staging order (frozen): result staged BEFORE callee local cleanup, then
  handed to the caller; Copy transfer adopts a fresh identity, Move
  SAME-V adopts the SAME identity.
- Assignments: RHS evaluated first (may read the destination); previous
  owned destination responsibility retired BEFORE committing the
  replacement; Copy from a binding source deep-copies (fresh), Move
  transfers the carrier (SAME-V, self-move = stage/reinstall),
  evaluation-owned values adopt as-is; reinitialization after Consume
  works (destination is simply Empty).
- Host budget/cancellation (test/debug only): ResourceExhaustion /
  HostCancellation — never language divergence, never StructuredFatal,
  never a source diagnostic; production semantics do not depend on it.


## 7. Struct runtime (240D)

- Construction: fields evaluated left-to-right; binding-source fields
  deep-copy (Copy semantics); the aggregate materializes with a fresh
  parent identity and fresh children.
- Field read: prepared FieldId/slot projection only (never source text);
  COPY-terminal fields produce independent values (deep copy);
  MOVE-semantic terminal fields are preparation-rejected (no field MoveOut
  is invented).
- Struct Copy: distinct aggregate runtime identity, recursively fresh
  children. Struct Move/Consume: SAME identity, different carrier.


## 8. SAME-V pass-through (frozen facts executed)

The frozen Step-236 boundary law (PARAM-SURFACE §13/I) transfers SAME V
for a Consume argument regardless of the type's assignment mode. The
frozen RESULT lane (Step 239 §6: "Owned+SameValue(Pi) only from a
consumed Pi (Move, same V)"; S5-CHAIN-D; PARAM-SURFACE-PASSTHROUGH-01) is
produced only for Move-typed values. The runtime executes exactly the
prepared facts for the Copy-typed Pair passthrough (certificate D):

- pre-call V == callee parameter V (boundary Consume, SAME V);
- callee stages SAME V (ResultStage carries V);
- the frozen Copy result handoff reinitializes p with a FRESH V'
  (traceable Copy from V; distinct identity per Struct v0 S3/§16);
- the old caller capability never resurrects (caller slot emptied at the
  boundary; only the result re-establishes it).

This is the CORRECT frozen chain (V0 -> SAME V0 in callee -> fresh V1 ->
caller adopts V1); the corrected certificate is STEP240-COPY-CONSUME-
RETURN-01 (section 13), and section 17 records the prompt-erratum
classification of the superseded acceptance criterion.


## 9. Entry execution (240E)

`executeReferenceProgram`: provenance check -> locate the certificate's
prepared entry (unsupported entry -> EngineFault) -> structural entry
verification (zero parameters; Unit or diverging result) -> empty-argument
entry frame -> execute -> discharge the Unit result -> verify the cleanup
ledger is empty -> Normal. No argc/argv/environment injection.

`invokeValidatedCallable` (TEST-ONLY observable seam, not a product entry,
not FFI, not a second invocation semantics): validates arity and
per-parameter types (scalars or recursively supported Structs) against the
PREPARED contract, mints fresh runtime arguments, executes, and reports a
deep payload snapshot. Mismatches are EngineFault.

Deterministic test-only trace: CallEnter/CallExit/BindingEstablished/Copy/
Consume/ResultStage/Cleanup; ids/order are engine artifacts, explicitly
not observable DualJ semantics.


## 10. Supported / excluded feature matrix

Supported (all exercised by real source through the production front
end): Unit/Int64/Float64/Bool; literals; binding reads; + - *; Float64 /;
< <= == != (Int64/Float64), == != (Bool); implicit first bind; explicit
typed declaration (with/without initializer); Copy assignment; overwrite;
reinitialization after Consume; if/else; while; break; continue; internal
calls; nested capture-free callables; return/bare return/tail/discard;
`consuming` parameter surface + caller invalidation; AFRESH-compatible
argument order (prepared, left-to-right, atomic boundary); recursively
Copy Structs (construction, field projection incl. nested, Copy/Move
carriers); quantity-symbol bindings where semantically valid (resolved as
ordinary binding reads); one readiness-certified zero-parameter
`main() -> Unit` entry. (Quantity identifiers: the frozen v0 pipeline
produces NO semantically-valid quantity-binding execution program
(quantity assignment targets and quantity parameters both fail closed
in the frozen analysis), so the subset clause is vacuously satisfied;
`MathematicalVariable` reads share the ordinary Identifier resolution
path in preparation and would execute the moment the analysis resolves
one.)

Excluded and fail-closed (semantically Valid source stays Valid;
preparation marks the exact callable Unsupported; readiness blocks the
entry; `executeReferenceProgram` is never legally entered): VectorFloat64
runtime, vector construction/indexing/equality; Int64 `/`; Bool ordering;
`for` iteration; external runtime bindings/FFI; String/Text/bytes; I/O;
modules/globals; field mutation/MoveOut; methods; closures/captures;
StructuredFatal/panic; LLVM/JIT/native/GPU/CUDA/policy/AUTO scheduling.


## 11. Negative capability certificates

- Int64 `/` (reachable): semantics Valid; callable Unsupported
  (UnsupportedPrimitiveOperation); readiness NOT ready with
  ReachableExecutionBindingMissing.
- `for` iteration (Int64 iterable -> fresh Float64 element): semantics
  Valid; UnsupportedIterationProtocol; readiness blocked.
- External callable (`read_byte`): semantics Valid;
  ExternalBindingUnavailable; readiness blocked.
- Struct with VectorFloat64 field (`id(h: Holder)`): semantics Valid;
  UnsupportedRuntimeStruct; and because it is UNREACHABLE from a clean
  main, the entry stays READY and executes Normal (per-callable,
  non-transitive answers).
- Vector-parameter callable reachable only through an external vector
  source: per-callable reasons UnsupportedRuntimeType (the callee) and
  ExternalBindingUnavailable (main); readiness blocked.


## 12. EngineFault certificates

- Provenance mismatch (preparation A vs certificate B): EngineFault.
- Direct invocation arity/type mismatch, unknown or unsupported callable:
  EngineFault (API misuse, never a source diagnostic).
- Hand-forged certificate with a supported-provenance but unsupported
  entry: EngineFault (readiness would have blocked; the executor never
  executes it).
- Cleanup ledger invariants (double establishment, double retirement,
  wrong-carrier transfer/retirement): rejected by the ledger unit tests.


## 13. Required source certificates

- A: add(20,22) -> 42 by direct invocation; main entry Normal; provenance
  pairing verified.
- B: sum_to(10) -> 55 by direct invocation; main entry Normal.
- C: Pair construction + FieldId projection + sum -> 42 by direct
  invocation; main entry Normal.
- D (corrected to STEP240-COPY-CONSUME-RETURN-01): Consume + Copy
  handle with the frozen identity facts — proofs A-J: V0 construction;
  SAME-V0 Consume boundary; caller authority over V0 ends; contract
  Owned+SemanticallyIndependent+Copy; result = FRESH V1; V1 != V0;
  payload copy per frozen Struct Copy laws; caller reinitialization
  adopts V1; V0 never resurrects; the runtime never overrides the
  prepared relation (see sections 8 and 17).
- H: bare return in a Unit callable (Step 231: bare `return` IS
  `return ()`); typed declaration without initializer; empty main entry.
- FROZEN-LANE-EVIDENCE (pinned INSIDE the suite, replacing the ad-hoc
  probe): the production contract of the Copy-typed pass-through is
  Owned+SemanticallyIndependent+Copy; the frozen concrete evaluator
  reinitializes the caller with a FRESH aggregate (S3); the reference
  runtime trace shows boundary SAME-V, staged SAME-V, and the fresh-copy
  handle handoff — the complete blocker evidence, reproducible by
  running `check-dualj-reference-execution`.
- Additional: nested capture-free callable; break/continue/early return/
  overwrite/reinit; scalar Copy self-assignment (the frozen I2-A law);
  Float64 IEEE; Bool; Int64 wrapping; comparisons; nested struct field
  projection; budget/cancellation outcomes; deterministic re-execution
  with deterministic trace numbering.


## 14. Module boundaries

`include/DualJ/Runtime/` + `lib/DualJ/Runtime/` (library
`DualJReferenceRuntime`, linking `DualJSourceFrontend`):
ReferenceRuntimeValue, ReferenceExecutionContext (slots/frames/ledger),
ReferenceProgramPreparation, ReferenceExecutor. Test targets
`DualJReferenceRuntimeValueTests` + `DualJReferenceExecutionTests` under
`check-dualj-reference-execution` (real source strings through the
production front end). No runtime code in SourceResultProducer.cpp; no
semantic analysis mutation from the runtime; analysis -> preparation ->
readiness -> execution direction is one-way.


## 15. Regression

True clean rebuild (`ninja -t clean`) of every frozen suite; all green
with unchanged assertion counts (log: `.step240_regression.log`):

- Struct S1 332 / S2 264 / S3 93 / S4 170 / S5 182
- STEP236-AFRESH 78; PARAM-SURFACE 181
- invocation 1342; control-flow 1856; source-results 307;
  contract-formation 2393; program-readiness 667; publication 384
- plus unchanged: semantics, type-universe 122, type-context 161,
  syntax, lexical 1114, quantity 4068, phase3a 84, phase3b 69,
  phase3c 80, phase4 226, phase4a 132, phase5a activation 216,
  phase5a authority 395, phase5b1 frontend 74, phase5b1a 64,
  phase5b2 real-source-construction 124, mlir-dataflow.
- New Step-240 suites: REFERENCE_RUNTIME_VALUE 45 assertions,
  REFERENCE_EXECUTION 188 assertions (both green; the count grew
  181 -> 188 with the corrected STEP240-COPY-CONSUME-RETURN-01
  certificate: +3 frozen-contract assertions, +1 fresh-identity
  assertion, +2 non-resurrection assertions, +1 adoption assertion).
- Standalone lit (frozen S5 baseline): `check-standalone` PASSES with
  10 passed / 1 unsupported — exactly the frozen baseline. The earlier
  failure citation was an INFRA-REGRESSION misdiagnosis: the
  `check-standalone-dualj/standalone/capi` sub-suite targets (generated
  by `add_lit_testsuites` over the SOURCE tree) pass source directories
  where no generated `lit.site.cfg.py` exists, while the correct
  `check-standalone` target (generated by `add_lit_testsuite` over the
  BINARY tree) discovers `build-linux/test/lit.site.cfg.py` and runs the
  suite. This target/config mismatch is pre-existing (test/CMakeLists.txt
  untouched by Step 240); the correctly configured invocation is the
  retained regression certificate.

The two Step-238/238-B/238-B1 provenance and readiness artifacts are
extended additively (retained parse/construction handles) and the
canonical factory now runs the identical stage order of
`analyzeDualJSourceProgram` while retaining the consumed artifacts.


## 16. Differential oracle contract (documented)

Observable reference semantics for future backend comparison: returned
payload/value semantics, termination category (Normal / EngineFault /
ResourceExhaustion / HostCancellation), numeric results (Int64 wrapping,
IEEE Float64), cleanup invariants (ledger empty at termination), and the
frozen identity laws (Copy fresh / Move same-V / boundary SAME-V).
Explicitly NOT observable: host pointer values, runtime-identity
numbering, allocation layout, trace event ids/order, storage capacity.


## 17. Superseded blocker: classification PROMPT-ERRATUM

BLOCKER CANDIDATE:
    the original acceptance criterion demanded, for the Copy-typed Pair
    consuming pass-through, the identity chain
    `pre-call V == callee V == staged V == reinitialized caller V`.

Classification: PROMPT-ERRATUM (superseded by the completion round).

Frozen authority (A == B == C, prompt != A):
    - production contract (measured at HEAD): Owned +
      SemanticallyIndependent + Copy;
    - Step 239 §6: "Owned+SemanticallyIndependent = fresh; Owned+
      SameValue(Pi) only from a consumed Pi (Move, same V)";
    - Struct v0 S3: the caller creates a FRESH caller-side semantic
      value; no callee concrete ValueInstance crosses the boundary;
    - mission §16: Copy MUST produce a distinct aggregate runtime
      identity.

Production behavior: the frozen concrete evaluator reinitializes q with
    a FRESH aggregate (construction parent 5, final binding 12).

Step240 behavior: the reference runtime executes the prepared facts —
    boundary SAME-V, staged SAME-V, fresh-Copy result handoff — and
    refused to override the prepared relation.

Minimal reproducer: the STEP240-COPY-CONSUME-RETURN-01 source (section
    13); the full evidence is pinned inside the suite as
    `frozenLaneEvidence()`.

Why this classification is correct: all three realizations (contract,
    concrete evaluator, reference runtime) agree; only the superseded
    acceptance criterion demanded SAME-V through the result boundary.
    The correct frozen chain is V0 -> SAME V0 in callee -> fresh V1 ->
    caller adopts V1; Consume and result transfer are separate semantic
    boundaries. No Step240 code was changed to satisfy the old criterion.

The true Move SAME-V result law (Owned + SameValueInstanceAs(Pi) +
    Move => SAME V from caller source through callee parameter and
    staging into the caller result authority) remains frozen and
    unimplemented-as-unreachable: the Step240 executable subset contains
    no source-reachable Move-typed runtime value (VectorFloat64 runtime
    is deferred). Architecture audit instead of a fabricated test: the
    runtime's ONLY result-handoff decision sites are prepared-fact driven
    — `stageResult` moves the SAME-V parameter carrier into staging when
    `resultTransfer == Move && sameValueParameter.has_value()`
    (ReferenceExecutor.cpp), and `executeCall` adopts the SAME staged
    identity for that lane; results are NEVER hardcoded to Copy/fresh.
    No fake Move struct, no forged contract, no special runtime path was
    added.


## 18. Final status

    DualJ STEP 240: IMPLEMENTED — READY FOR INDEPENDENT AUDIT

All four closeout jobs are done: (1) the Copy-typed consuming-pass-
through certificate is corrected to STEP240-COPY-CONSUME-RETURN-01 with
proofs A-J; (2) the real Move SAME-V law is preserved via the prepared-
fact architecture audit (no fabricated test); (3) the standalone/lit
regression is closed against the frozen S5 baseline (10 passed,
1 unsupported — INFRA-REGRESSION classification: the correct
`check-standalone` target passes; the previously cited failure came from
the source-dir sub-suite targets `check-standalone-dualj/standalone/capi`
whose CMake rules pass SOURCE directories where no generated
lit.site.cfg.py exists — a pre-existing target/config mismatch, now
documented precisely, with the correctly configured invocation retained
as the regression certificate); (4) the final runtime-authority audit and
full clean regression are complete (section 15).

No commit/push/reset/rebase/stash performed. Step 241 not started.