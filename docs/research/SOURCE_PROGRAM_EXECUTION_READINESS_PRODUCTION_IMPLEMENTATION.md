# Step 238 — Source Program Execution Readiness: Production Implementation

Status: PRODUCTION RECORD. Implements
`STEP_238_WHOLE_SOURCE_PROGRAM_SEMANTIC_CLOSURE_EXECUTION_READINESS_CONSTITUTION.md`
as normatively amended by
`STEP_238A_PROGRAM_ENTRY_AUTHORITY_VALIDITY_TERMINATION_AMENDMENT.md`.
Both documents together are the research authority; this document changes no
research text.

## 1. Starting HEAD

`fd42556f6f53f1a4b6d25cfc831691ed85a3cea2` ("amend source program entry and
termination constitution"), branch `feat/duj-dialect-bootstrap`, 25 ahead of
upstream. Repository reality matched the expected frozen baseline exactly;
six user-owned untracked docs present and untouched throughout.

## 2. Authority inventory

- Step 238 Research (PASS / FROZEN, as amended): three-layer status model,
  contract != implementation, resolved-identity reachability, single-file v0
  scope, check/run threshold separation, no optimistic readiness.
- Step 238-A (PASS / FROZEN, normative): entry = selection -> resolution ->
  CallableSymbolId; `main` is tool default policy only; explicit-return
  provenance required at the boundary; sealed termination acceptance (v0:
  Unit; Never reserved, unrepresented); reason-based unit classification
  (Invalid / AnalysisUnavailable / Valid); three termination channels
  (Normal / StructuredFatal / Diverged) with fatal support ABSENT.
- Imported Step 223 authority (via Step 238-A section 2): 6A-6H entry rules.
- Consumed production authorities: Step 233 lexical resolution, Step 235
  control-flow abstract state, Step 230/232 result flow/staging, Step 236
  callable invocation, Step 237 callable contract formation.

## 3. Program-layer architecture

New module `include/DualJ/Source/SourceProgramReadiness.h` +
`lib/DualJ/Source/SourceProgramReadiness.cpp` (in `DualJSourceFrontend`):

```
analyzeDualJSourceProgramSemantics(source, authorities, declaredContracts)
    = analyzeDualJSourceProgram (existing: parse -> lexical -> formation
      -> whole-program result analysis)
    + deriveCompilationUnitCheckStatus (typed reason aggregation)
    + call-edge extraction from applied-call evidence
    -> SourceProgramSemanticAnalysis { analysis, unitStatus, callEdges }

analyzeProgramExecutionReadiness(semanticAnalysis, selection, capability)
    = unit gate -> entry resolution -> entry eligibility -> semantic closure
      -> per-callable execution availability -> certificate | diagnostics
```

Semantic analysis has no engine and no entry selection as inputs: the same
source yields the same `SourceProgramSemanticAnalysis` under every tool mode
(check/run). Readiness is derived later, per selection and per engine.

Reused unchanged: every Step 233/235/236/237 artifact. No second frontend:
no re-parsing, no name re-resolution, no call re-inference, no contract
re-derivation. `analyzeDualJSourceProgram` keeps its exact prior signature
and behavior; the program layer composes on top of it.

## 4. Diagnostic inventory and classification

Four existing diagnostic families feed unit aggregation. Control-flow and
lexical diagnostics are already imported into per-function
`SourceDiagnostic` streams by the result producer; aggregation additionally
reads the lexical stream directly (root-scope lexical diagnostics have no
owning callable and are not imported). Formation record diagnostics are
classified on their own stream. Counts: 17 syntax + 4 lexical + 49
source/result + 9 formation = 79 kinds, each explicitly classified.

## 5. Diagnostic disposition table

`SourceProgramDiagnosticDisposition { SourceInvalid,
SemanticAnalysisUnavailable }`. Full mapping (implemented as exhaustive
no-default switches in `classifySourceProgramDiagnostic` overloads):

- Syntax (all 17 kinds: UnknownCharacter, Malformed*, MissingQuantityCommand,
  InvalidQuantitySymbol, LeadingZeroDecimalLabel,
  IllegalWhitespaceInQuantityOccurrence, UnsupportedSymbolicQuantityLabel,
  QuantityFunctionDeclarationUnsupported, UnexpectedToken, Expected*,
  MissingEnd, UnmatchedElse) -> SourceInvalid. These are structural/lexical
  source errors: the bytes contradict the frozen grammar or the frozen
  quantity-spelling rules ("unsupported" quantity spellings are *rejections*
  of the source, per the Step 234 feature matrix, not capability gaps).
- Lexical: DuplicateBindingInScope, AssignmentTargetResolutionError,
  UnknownQuantityBaseBinding -> SourceInvalid; CaptureSemanticsUnavailable ->
  SemanticAnalysisUnavailable.
- Source/result (49 kinds) -> SourceInvalid: structural placement
  (ReturnOutsideCallable, Break/ContinueOutsideLoop), absent mandatory
  declaration evidence (MissingParameterType, UnresolvedSourceType,
  UnsupportedSourceType), unresolved names in the closed single-file world
  (UnknownIdentifier, UnknownCallable, UnknownQuantityBaseBinding), semantic
  contradictions (CallArgumentMismatch, InvalidOperandType,
  UseOfUninitializedBinding, UseAfterMove, PossiblyUninitializedUse,
  PossiblyMovedUse, LoopCarriedMovedValue, AssignmentTypeMismatch,
  DuplicateBindingInScope, AssignmentTargetResolutionError, NotCallable,
  InvalidIterationSemantics, MixedExplicitReturnDiscard,
  MissingValueInDemandedIfBranch, ResultTypeConflict,
  ExplicitResultTypeMismatch, InvalidBorrowedResultEscape,
  ConsumedParameterBorrowedResult, LifetimeViolation, AliasConsumeConflict,
  UseAfterConsume, DiscardForbidden — the authority *proved* illegality).
- Source/result -> SemanticAnalysisUnavailable: *TransferUnavailable,
  AssignmentControlFlowUnsupported, ExpressionEffectUnavailable,
  IterableEffectUnavailable, CaptureSemanticsUnavailable, Element/Iteration*
  SemanticsUnavailable(+Unsupported), DiscardabilityUnknown (authority
  cannot prove; never assumed legal), InferenceUnavailableAllDiverging,
  BorrowedResultLifetimeUnknown, ResultRelationUnavailable,
  AnalysisIncomplete.
- Formation -> SourceInvalid: MissingDeclarationEvidence,
  ProjectedContractInvalid, ContractViolation, OwnershipRequirementViolation,
  RecursiveContractMismatch. Formation -> SemanticAnalysisUnavailable:
  IncompleteBodyEvidence, ContractNotRepresentable, RecursiveContractRequired,
  CallableStructureUnavailable. (IncompleteBodyEvidence restates a body-level
  gap whose root cause is classified on the body stream; when that root is
  Invalid, Invalid dominates at unit aggregation.)

No-default-to-valid certificate: none of the four enums has a Count/Sentinel
member, so classification is an exhaustive `switch` with no `default` clause
per family; any future diagnostic kind breaks `-Wswitch` (enabled via `-Wall`
in the real Ninja flags) at compile time. The dedicated test additionally
classifies all 79 kinds and asserts each expected disposition
(`classification_certificates=79`).

## 6. CompilationUnitCheckStatus

`Valid | Invalid | AnalysisUnavailable`, derived by
`deriveCompilationUnitCheckStatus` over all five diagnostic streams (syntax,
lexical, program, per-function, formation records). Valid means every
declaration was fully verified: no contradiction and no
recognized-but-unimplemented capability. AnalysisUnavailable is never
upgraded to Valid-with-warning.

## 7. Invalid aggregation

Any single SourceInvalid-classified diagnostic anywhere in the unit —
reachable or not — makes the unit Invalid. Verified by real fixtures:
`program_broken_unreachable.duj` (UnknownCallable in an uncalled function)
and `program_forward_ref.duj` (call-before-declaration in a function main
never reaches) both yield Invalid.

## 8. AnalysisUnavailable aggregation

No contradiction, but an unresolved capability: conservative discardability
(`program_discard_unknown.duj` with the production conservative authority)
and capture candidates (`program_capture_unavailable.duj`) yield
AnalysisUnavailable. The same discard source under an allowing authority is
Valid, proving the classification tracks the authority answer, not the
spelling.

## 9. Entry-selection representation

`SourceEntrySelectionRequest { None, ExplicitSymbol(CallableSymbolId),
DefaultRootMain }`. No raw strings enter the program layer; future CLI
`--entry=foo` resolution lives in the tool layer (Step 241) and hands over a
resolved CallableSymbolId.

## 10. DefaultRootMain tool policy

`resolveProgramEntry` implements DefaultRootMain by scanning Step 233
declarations for a `valid` FunctionSymbol whose scope kind is `ProgramRoot`
and whose name is `main`. This helper is the only production occurrence of
the `"main"` spelling (verified: `grep -rn '"main"' include/ lib/` hits only
`SourceProgramReadiness.{h,cpp}` — the policy helper and its doc comment).
Nested/shadowed spellings are different declarations and never candidates
(`program_nested_main.duj`: DefaultRootMain -> SelectionNotFound).

## 11. Explicit selection

`ExplicitSymbol(id)` resolves to Selected iff the unit has a formation record
for `id`; otherwise SelectionNotFound. `program_explicit_solve.duj` proves an
explicit non-main selection picks `solve`, not `main`. An unknown explicit
symbol yields EntrySelectionNotFound — never a source UnknownCallable.

## 12. CallableSymbolId authority

After resolution, every downstream fact — eligibility, graph nodes,
reachability, closure blocking sets, readiness diagnostics, certificate —
carries CallableSymbolId (internal) or ResolvedCallableIdentity (external).
No name participates downstream.

## 13. Entry declaration provenance

`evaluateSourceEntryEligibility` reads `SourceFunctionResultAnalysis
.expectation` (FunctionResultExpectation{Infer|Explicit}) via the shared
function span (formation record span == function node span == analysis
span). No new field was added anywhere; Contract Core is untouched.

## 14. Entry eligibility

Fixed-order typed failures: NotRootLevel (Step 233 scope evidence),
CapturedEntry (CaptureCandidate resolutions owned by the callable; never
defaults to capture-free on missing evidence), HasSourceParameters (Step 233
parameter declarations — no argc/argv authority exists),
ExplicitReturnRequired (expectation provenance),
UnsupportedTerminationResult (sealed acceptance), ContractIncomplete
(formation state != Complete), BorrowedEntryResult (normal Borrowed result —
no caller-retained root at the program boundary). Monomorphicity: the
current source grammar has no generic parameterization, so v0 functions are
monomorphic by construction; no fake generic machinery was created.

## 15. Unit termination boundary

Sealed acceptance is exactly: `expectation.kind == Explicit &&
expectation.valueType == Unit`. An always-diverging body with explicit
`-> Unit` (completion AlwaysDiverges, no result type in the contract) is
eligible — no ResultMismatch, no fake Unit, no fake Never
(external-binding test group, `panic()` external fixture path).

## 16. Never status

Never has no source/result representation (FunctionSemantics.h: "Divergence
/ future Never is not represented here"). The termination-acceptance rule
reserves it conceptually (Step 223 6H) and this implementation does not
represent it: no source program can form a Never entry today. AlwaysDiverges
(completion behavior) is never conflated with Never (result contract).

## 17. Call graph

Edges are `SourceProgramCallEdge { caller: CallableSymbolId, callee:
ResolvedCallableIdentity, span }`, extracted exclusively from
`SourceFunctionResultAnalysis.callEffects` — the records written only after
a successful Step 236 `applyCanonicalCallSite`. Unresolved calls,
failed applications, and operations on no-normal-flow paths leave no edge.
Caller identity comes from the formation record keyed by the shared function
span. No AST scans, no callee spellings, no second identity scheme.

## 18. Reachability

`computeProgramReachability`: iterative worklist + `std::set` visited,
self-edges and cycles terminate immediately, output vectors sorted by
identity value. No call paths are stored. External callees are collected
into `reachableExternal`, never traversed. Pure and public, so cycle/self
behavior is unit-tested directly (graph_cases=6, including shuffled edge
order invariance).

## 19. Semantic closure

`evaluateSourceSemanticClosure`: Closed iff every reachable internal symbol
has a Complete formation record. Reachable external edges resolved against
complete canonical declarations during analysis (the edge is the
completeness evidence). Blocking callables reported sorted by symbol value.
Graph traversal never feeds back into contract solving: mutual recursion
stays Unavailable per Step 237 regardless of graph shape.

## 20. Execution capability seam

`SourceExecutionCapabilityAuthority::queryExecutionAvailability(
ResolvedCallableIdentity) -> { Supported | Unavailable(reason) }` — one
question only. It supplies no types, ownership, effects, results, or entry
semantics, and no engine-name dispatch exists. Production ships only
`AbsentExecutionCapabilityAuthority` (the honest no-engine answer:
everything Unavailable). Tests use `SyntheticExecutionCapabilityAuthority`,
explicitly test-only. No reference executor, interpreter, JIT, runtime
value, or lowering engine was registered or faked.

## 21. External runtime bindings

Verified: reachable external with complete canonical contract but no binding
-> closure Closed, readiness blocked with ReachableExecutionBindingMissing
keyed by the resolved ExternalCallableId; unreachable external without
binding -> readiness unaffected (`program_external_call.duj` /
`program_external_unreachable.duj`).

## 22. Source-defined implementation availability

Source-defined bodies are queried through the same authority: an
everything-supported unit with no engine is NotExecutable (no optimistic
"body exists so executable" fallback). Engine gaps are reachability-relative:
`program_main_helpers.duj` proves reachable-gap blocks and unreachable-gap
does not, with the unit Valid throughout.

## 23. Readiness certificate

`SourceExecutionReadinessCertificate { entry, reachableInternal,
reachableExternal }` is created only when: unit Valid, entry Selected,
eligibility clean, closure Closed, and every reachable identity Supported.
There is no ready=false certificate representation; failures return typed
diagnostics in deterministic order (unit -> selection -> eligibility ->
closure -> engine bindings).

## 24. Check/run threshold separation

Check threshold = `unitStatus` (computable with no selection, no engine).
Run threshold = `analyzeProgramExecutionReadiness`. Both consume the same
`SourceProgramSemanticAnalysis`; mode never changes semantics.

## 25. Fatal/divergence preservation

No program-outcome type was created (readiness does not need one), so no
channel was collapsed: Normal / StructuredFatal / Diverged remain as frozen
in Step 238-A section 7, with fatal source/runtime support ABSENT. No panic
keyword, exit mapping, or executor cleanup was added. Program-boundary
cleanup remains the Step 230 staging/drain authority; no OS-teardown
semantics introduced.

## 26. Tests

New target `check-dualj-source-program-readiness`
(`unittests/DualJ/Source/SourceProgramReadinessTest.cpp` + 14 real `.duj`
fixtures, raw bytes fed to the parser; no normalization anywhere):

```
SOURCE_PROGRAM_READINESS_TESTS_PASS assertions=500 fixtures=20
classification_certificates=79 unit_status_matrix_cases=16
eligibility_matrix_cases=41 readiness_matrix_cases=28
external_binding_cases=4 graph_cases=6 determinism_cases=3
stress_functions=451
```

Fixture coverage: valid library without entry, explicit-Unit main, inferred
main, explicit non-main selection, unreachable unknown callable, forward
reference, parameterized main, scalar main, reachable/unreachable helpers,
capture-unavailable, discardability-unknown (both authorities), nested main,
reachable/unreachable external, quantity-identifier main, always-diverging
Unit entry (inline with a diverging external), real-source self-edge via the
Step 237 provisional-contract path.

## 27. Generated matrices

- Unit status: {no diagnostics, Invalid-only, Unavailable-only, Invalid +
  Unavailable} x {reachable, unreachable} x {engine all, engine none} = 16
  generated cases; expectations Valid/Invalid/AnalysisUnavailable/Invalid,
  readiness never issued unless Valid + supported.
- Entry eligibility: {root, nested} x {0, 1 params} x {Infer, Unit, Float64,
  Int64, Bool} x {clean, broken body} = 40 generated cases with exact
  expected failure vectors in fixed order, + 1 capture-evidence case = 41.
- Readiness: 3 unit states x 3 selection forms x 3 engine forms = 27
  generated cases + 1 ineligible-selection case = 28; the single legal
  combination (Valid + Selected + Eligible + Closed + Supported) is the only
  certificate. This is a finite exhaustive model check over the implemented
  algebra — a generated regression certificate, not a mechanized proof.

## 28. Stress

Generated 451-function unit (400-chain + fan-out at distance 200 + 50-strong
unreachable cluster + main): 649 recorded edges, reachable set exactly 401,
sorted, bit-identical across repeated analyses, iterative traversal (no
recursion overflow), no path storage. Absent-engine readiness reports
exactly 401 ReachableExecutionBindingMissing diagnostics in identity order.

## 29. Static analysis

Toolchain clang++ 22.1.6
(`/home/mingqi-zhang/dev/toolchains/llvm-22.1.6/install/bin/clang++`) with
the real Ninja compile flags (`-D_DEBUG -D_GLIBCXX_ASSERTIONS ... -Wall
-Wextra ... -std=gnu++20`, as emitted by `ninja -t commands`):

- `lib/DualJ/Source/SourceProgramReadiness.cpp --analyze` -> exit 0,
  0 findings.
- `unittests/DualJ/Source/SourceProgramReadinessTest.cpp --analyze` ->
  exit 0, 0 findings.

Exit statuses captured directly (`2> file; echo exit=$?`), no pipeline
masking.

## 30. Warnings

Forced recompile of both new TUs with the real warning flags (`-Wall -Wextra
-Wwrite-strings -Wcast-qual -Wmissing-field-initializers -Wimplicit-fallthrough
-Wcovered-switch-default -Wsuggest-override ...`): 0 warnings each. No
pre-existing warning was touched; the full regression rebuild showed no new
warnings.

## 31. Remaining YELLOW (allowed, bounded)

Reference executor absent; filesystem loader absent; CLI absent; Never
source representation absent; structured-fatal runtime absent; process
exit-code model absent; production discardability authority for owned scalar
results conservative (returns Unknown; first-runnable `discard` demo depends
on it); exact CLI `--entry` syntax; package/product config format; CRLF
column fidelity; filename-in-diagnostics plumbing; mutual-recursion
inference; modules/multi-file; FFI; GPU/native backends.

## 32. RED

None present. Checked: no magic main (presence of root `main` + no selection
= NoEntrySelection, unit still Valid); no raw-string identity downstream; no
inferred-result entry; no scalar termination; no Never faked as Unit; no
validity from FormationState alone; no unreachable-error washout; no
AnalysisUnavailable washout; engine never supplies semantics; contract never
implies implementation; no fake executor/runtime value; no schema change; no
executor/loader/CLI.

## 33. Git audit

Modified: `lib/DualJ/Source/CMakeLists.txt` (+1 line),
`unittests/CMakeLists.txt` (+22 lines). New: SourceProgramReadiness.{h,cpp},
SourceProgramReadinessTest.cpp, 14 fixtures, this record. Contract Core
headers (`PublicContract.h`, `PublicContractSerialization.h`,
`CanonicalCallableContract.h`, `FunctionSemantics.h`) untouched — no schema,
serialization, or fingerprint change. Six user-owned docs untouched and
unstaged. Frozen research documents unmodified.

## 34. Gate verdict

All Step 238 + Step 238-A production criteria hold: reason-aggregated
three-layer status, unit-wide Invalid, no Valid certificate on unavailable
semantics, external typed entry selection, isolated DefaultRootMain policy,
CallableSymbolId-only downstream identity, explicit-return provenance, sealed
Unit termination with scalar rejection, resolved-identity graph and closure,
bounded non-semantic capability seam, contract != implementation, reachable/
unreachable engine-gap asymmetry, certificate only on full proof, seven
baselines green, dedicated suite green, static analysis clean, no warnings
regression.

**Step 238 Production: PASS / FROZEN. Step 239: OPEN FOR RESEARCH.**
