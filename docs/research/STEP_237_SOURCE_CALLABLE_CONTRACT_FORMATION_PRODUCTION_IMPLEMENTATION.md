# Step 237 Production — Source Callable Contract Formation Implementation Record

Status: PASS / FROZEN. Implements the frozen Step 237 research constitution
(`STEP_237_SOURCE_CALLABLE_CONTRACT_FORMATION_INFERENCE_RECURSION_CONSTITUTION.md`)
without reopening any frozen semantics.

## 1. Repository reality and baselines

- Starting HEAD: `26ab02a0df49c2149d0e73825b6289bb59d57ee3` ("document source
  callable contract formation constitution"), branch `feat/duj-dialect-bootstrap`.
- Baselines before and after (identical counts): callable-invocation 1342,
  source-control-flow 1856, source-results 307, quantity 4068, lexical 1114,
  semantics `RESULT_PROJECTION_INTEGRATION_PASS`.
- New target: `check-dualj-callable-contract-formation`.

## 2. Authority inventory

Read in full before writing code: the Step 237 constitution, Step 236
constitution + production record, Step 236-B, Step 235/233 records, and the
production authorities listed in the mission (`CanonicalCallableContract.h`,
`PublicContract.h`, `ContractProjection.h`, `ContractProjectionReadiness.h`,
`FunctionBoundaryAccessAnalysis.h`, `FunctionCompletionAnalysis.h`,
`FunctionNumericContractComposition.h`, `FunctionResultProjectionBridge.h`,
`FunctionSemantics.h`, `CallableInvocation.*`, `SourceLexicalResolution.*`,
`SourceControlFlowAnalysis.*`, `SourceResultProducer.*`).

## 3. Pre-implementation contradiction audit (mission §4, §47, §48)

**A/B. Parameter type evidence — CLOSED, no contradiction.**
`SourceResultProducer.cpp` already diagnoses an untyped parameter with
`SourceDiagnosticKind::MissingParameterType` ("source result analysis
requires a parameter type") and marks the signature incomplete. Type evidence
is the explicit `name : Type` source declaration resolved through the closed
v0 type authority (`resolveSourceSemanticType`, formerly the file-local
`resolveSemanticType`, publicized unchanged): `Unit`, `Int64`, `Float64`,
`Bool`, `VectorFloat64`, else `UnresolvedSourceType`. The constitution's
"zero extra annotation" ergonomics claim covers *contract* annotations;
parameter type annotations were already mandatory v0 declaration syntax.
No Any, no HM inference, no first-call guessing.

**C. CallerRetains — CLOSED as declaration semantics.**
The frozen language rule (Step 231 identity-function rule, reaffirmed by
Step 236 §16 and the constitution §10): ordinary source parameter passing IS
a Borrow boundary; Consume requires explicit declaration authority. The
formation's declaration-evidence builder
(`ContractFormer::seedDeclarationEvidence`) writes a non-optional
`FunctionParameterEntryDisposition::Borrow` into every parameter's
declaration record — a language-semantics production site — which projects
to `BoundaryOwnership::CallerRetains` through the existing
`boundaryOwnershipForFunctionEntry`. There is no optional ownership field
anywhere that could "fall back" to CallerRetains; the only way to get
`OwnershipTransferred` is an installed declared contract (typed API).

**D. Consume/public source spelling — YELLOW preserved.**
No new keywords, punctuation, or parser surface were added. Consume and
public/recursive contracts enter formation only through the typed
declaration-evidence API (`declaredContracts` span keyed by
`CallableSymbolId`). Real-source fixtures use only parser-legal v0 syntax.

## 4. Architecture

New component: `include/DualJ/Source/SourceCallableContractFormation.h` +
`lib/DualJ/Source/SourceCallableContractFormation.cpp`.

```
.duj bytes → parseDualJSource → resolveSourceSyntaxLexically
  → formSourceCallableContracts          (this step)
       declaration evidence (signature, Borrow dispositions, expectation)
       + per-function body evidence (flow + result analysis, raw applied-call
         boundary effects, lifetime provenance registry)
       → existing projection (projectCanonicalFunctionContractWithResultEvidence)
       → typed assembly → isCanonicalCallableContractWellFormed
       → SourceCallableContractFormationResult
         (records by CallableSymbolId + completeContracts owning view)
  → analyzeDualJSourceResults(parsed, lexical, effective authorities)
       internal callables served by the formation table
       → Step 236 applyCanonicalCallSite (unchanged)
```

`analyzeDualJSourceProgram` is the end-to-end entry. On this path
`canonicalInternalCallables` is populated from the formation table, never
from host hand-built contracts (injection retired for real local calls; the
legacy entry keeps old behavior for existing tests and external adapters).

Supporting changes:

- `SourceControlFlowAnalysis`: public per-function entry
  `analyzeSourceFunctionControlFlow`; both drivers accept declared contracts
  so a declared Consume parameter enters the body as `Owned` (entry transfer
  semantics) instead of the Borrow default.
- `SourceResultProducer`: `Analyzer` refactored to take lexical/control-flow/
  output channels directly (enabling per-function analysis without copying
  whole-program state); new public `analyzeDualJSourceFunctionResult`;
  publicized `SourceResultProducerFlowAuthority` (thin delegation, no logic
  duplication); publicized `resolveSourceSemanticType`;
  `SourceFunctionResultAnalysis` now exports the lifetime-provenance
  registry and raw applied-call boundary effects
  (`SourceAppliedCallEffect`, recorded from `CallSiteApplication` output in
  `analyzeCall` — observation of Step 236, not reinterpretation);
  `registerParameter` honors a declared Consume disposition (owned value +
  cleanup obligation, the frozen "callee holds cleanup responsibility"
  rule); the whole-program parsed-input overload was added.
- `FunctionResultProjectionBridge.h`: one explicit semantic-mapping addition
  — an Owned `SameValueInstanceAs` result whose provenance root is a callee
  local now projects to public `SemanticallyIndependent` instead of
  `ProjectedContractInvalid`. Justification: the Step 231 tail table blesses
  "owned local Move aggregate → Owned Move through result staging" as a
  legal result, and mission §23 requires independent results to compose as
  independent; a callee-local identity cannot name a contract parameter, so
  independence is the truthful public relation. No canonical field, tag, or
  encoding changed (schema audit: clean, PRE-FREEZE untouched). This bridge
  path had never been exercised from real source before formation.

## 5. Formation state machine

`Unanalyzed → Declared → Analyzing → Complete`; recursive declared path
`Declared → AnalyzingWithProvisional → Complete`; failure states
`Incomplete` (missing evidence), `Invalid` (contradictory evidence),
`Unavailable` (unsupported structure: recursion without provisional). The
active-analysis stack detects cyclic contract demands by `CallableSymbolId`;
re-entry into `Analyzing` flags the record and resolves the self-call as
`EffectUnavailable`, yielding `Unavailable(RecursiveContractRequired)` —
no guessing, no depth limits, no string matching. Only `Complete` records
enter `completeContracts`; publication is atomic at the end of formation.

## 6. Private nonrecursive inference

Axis-specific, reusing existing authorities: access via
`ParameterAccessEvidence`/`analyzeParameterAccess`; boundary via
`analyzeFunctionBoundary`; result ownership/relation/lifetime/completion via
the Step 230 evidence + bridge; numerics via
`analyzeNumericContractFromSemanticMode(Strict)`; callable-use set
known-empty (v0 source has no first-class callables — calling a binding is a
`NotCallable` error, so the empty set is a language fact, not a default).
Unknown evidence keeps the contract Incomplete; nothing defaults to Read /
NoEscape / NormalOnly.

## 7. Transitive composition

- Access/shape/storage: a callee contract demand is attributed to an
  enclosing parameter only when the argument travels the caller-retained
  borrow channel (`CallArgumentOwnership::Borrowed`) and its lifetime
  provenance resolves to that parameter position. Owned arguments absorb
  effects locally; unknown roots downgrade coverage to Incomplete instead of
  inventing per-parameter facts (the `attributeCallerVisibleMutation`
  discipline).
- Result relation: composed by Step 236 actual-root substitution plus the
  provenance registry and bridge — verified positionally by 195 generated
  cases (4-parameter permutations × SameValue/ViewOf × related slot),
  including `ViewOf(callee.P_i)` → `ViewOf(caller.P_π(i))`.
- Retention: callee retentions compose through the same provenance walk with
  retirement-anchor remapping; unrepresentable mappings make the set Unknown
  (Incomplete), never NoEscape.

## 8. Declared/provisional conformance

`checkConformance` implements the frozen per-axis semantics: access/shape/
storage/observable are ceilings (declared Mutate + body Read is valid and
the final contract keeps Mutate); boundary ownership, result
ownership/relation, lifetime dependencies, result type/transfer are exact;
completion is an allowed-behavior envelope; Consume is a guaranteed entry
transition needing no body "move proof". On conformance the published
contract is the declared contract exactly (final == provisional); on
violation the record is Invalid and never published. Body-level
contradictions under a consumed provisional are diagnosed
`RecursiveContractMismatch`.

## 9. Direct recursion

A complete declared contract installed through the typed API makes formation
enter `AnalyzingWithProvisional`; the self-call resolves the same
`CallableSymbolId` through the ordinary authority and consumes the immutable
provisional; the final contract must equal it exactly. Without a
provisional: `Unavailable(RecursiveContractRequired)`. Mutual recursion
(nested `f`/`g`) terminates as Unavailable/Incomplete — no SCC solver, no
hang. Forward references stay lexically unresolved (Step 233 untouched).

## 10. Legacy injection retirement

`rg "canonicalInternalCallables" include lib`: three production uses remain,
all keyed by `CallableSymbolId`: the flow-authority internal resolver, the
own-declared-contract lookup, and the final-pass feed. On the
`analyzeDualJSourceProgram` path the span is always the formation table.
String lookups in production exist only for (a) the frozen external
declaration-spelling resolution and (b) the closed type-name authority; no
internal callable semantics consult a string. Mission §101/§102 closed.

## 11. Tests

New target `check-dualj-callable-contract-formation`
(`unittests/DualJ/Source/CallableContractFormationTest.cpp`) plus seven real
`.duj` fixtures (`private_read`, `private_mutate`, `private_nested_call`,
`private_result_passthrough`, `private_may_diverge`, `private_rebind`,
`private_quantity_parameter` — the last carries raw `\\psi` with two ASCII
backslashes, verified by byte scan).

Final counts: `assertions=2393 fixtures=7 state_transition_cases=6
private_inference_cases=12 transitive_access_cases=98
transitive_result_cases=195 conformance_cases=14 ownership_cases=6
recursive_cases=6`.

Coverage: formation state machine (all six terminal/transition paths, no
Invalid→Complete, no partial publication); private Read/Mutate inference;
branch-conditional Mutate via join; local rebind / mutate-then-rebind /
rebind-then-mutate certificates (expressed with legal v0 bodies — the
current result authority rejects Move-overwrite of a caller-borrowed
parameter, so vector-parameter rebinding bodies are expressed with a fresh
tail value or a scalar parameter instead; the BindingId/ValueInstance
distinction is fully exercised); nested Read/Mutate callee propagation;
unknown and incomplete external callees; normal/borrowed/view/independent
results; MayDiverge and AllDiverging (no-result path: no resultType, no
fake Unit); ownership rules (caller-retained → Consume callee invalid;
conditional nested Consume invalid; declared Consume chain legal; declared
Consume without body move valid; no auto-Consume, no auto-Move for vector
reads); declared conformance matrix (2 bodies × 2 access ceilings × 2
completion envelopes, plus result-relation mismatch and exact-match cases);
recursion (provisional required/valid/mismatch, divergence mismatch, table
non-poisoning); mutual recursion unavailable; forward reference; nested
same-spelling table identity; parameter rename byte-invariance;
quantity/plain parameter byte-equality; 300-function stress chain with
two-run byte-identical determinism.

## 12. Static analysis and warnings

- Forced rebuild of all new/modified targets: 0 warnings (one
  unused-variable warning found and fixed during the cycle).
- `clang++ --analyze` (clang 22.1.6, exact Ninja compile flags, `set -o
  pipefail`, exit status captured per TU):
  `SourceCallableContractFormation.cpp`, `SourceResultProducer.cpp`,
  `SourceControlFlowAnalysis.cpp` — exit 0, 0 findings. Analyzer `.plist`
  droppings were removed and never staged.

## 13. Adversarial review (mission §126)

All 40 attacks checked: PASS. Notable: missing type → `MissingParameterType`
+ Incomplete (1); CallerRetains is a written declaration fact (2); vector
Read stays CallerRetains (3, 5); `!` does not lex and plays no semantic role
(4 — YELLOW surface only); rebind semantics verified via fixture
certificates (6–8); nested Mutate propagation (9); caller-retained →
Consume callee Invalid (10, 11); no inferred Consume (12); unknown callee →
Incomplete for every axis (13–15); local/temp borrowed result Invalid (16,
20); positional relation composition under renames (17–19); declared/body
conformance (21–22); recursion rules (23–26); lexical visibility preserved
(27); symbol-keyed identity (28); atomic publication (29); injection retired
(30); call sites consume only CanonicalCallableContract (31); Step 236
application untouched (32); AllDiverging via the canonical no-result path
(33); quantity bytes two-backslash (34); policy/backend/representation not
consulted anywhere in formation (35–36); flow solver allocates no
ValueInstanceIds (37); no serializer/schema change (38); user docs
untouched (39); static analysis used real exit status (40).

## 14. Limitations / remaining YELLOWs

- Exact source punctuation for Consume markers and public/recursive contract
  clauses (typed declaration-evidence API only).
- `!` remains a lexer error (no frozen syntax authority to change it); it is
  semantically inert by construction.
- Nested-function formation works for capture-free bodies through the
  per-function entries; capture remains `CaptureSemanticsUnavailable` →
  formation Unavailable.
- Mutual-recursion declaration groups, SCC inference, modules/exports,
  generics specialization binding, FFI, general effects, backend lowering:
  deferred as frozen.
- `PublicContractExplain` completion rendering unchanged (diagnostic-only
  YELLOW from Step 236-B).

## 15. Gate verdict

All mission §135 PASS criteria are met. Step 237 Production: PASS / FROZEN.
Contract Core V0 schema/encoding remain PRE-FREEZE (no field, tag, or byte
change in this step).
