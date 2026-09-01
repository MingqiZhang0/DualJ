# DualJ 0.0.3 — DLR ↔ Implementation Conformance Audit

Status: **COMPLETE**
Candidate base: `e5e3b5f5b409cdd233580ece09ca3bd835563aca` ("RM-R4: close runtime memory campaign")
Date: 2026-09-01
Scope: every normative claim of the DualJ Language Reference under
`language-reference/source/docs/` (38 pages) against the actual 0.0.3
implementation, grounded in parser/semantics/readiness/runtime source,
unit + lit tests, and live CLI probes. Evidence classes: PROVEN (executed
test/live run), MEASURED, INFERRED, NOT PROVEN.

Verdict: **no unexplained DLR overclaim remains; no unexplained
implementation-vs-reference contradiction remains; no unresolved release
blocker.**

## Method

Six area audits were executed against the working tree; every claim below
is backed by named source locations and named tests that were actually run
(build `build-gate-g-on` / `build-gate-g-off`, Debug; CLI probes with
`build-release-f73i1`, Release). Nothing was inferred from documentation
alone.

Classification vocabulary per claim:

- IMPLEMENTED + VERIFIED — implementation matches the DLR and a named
  test or live run proves it.
- IMPLEMENTED, UNDER-DOCUMENTED — implementation is correct; the DLR
  understated it. Corrected where the behavior is intended 0.0.3 contract.
- PARTIAL / RESTRICTED — implemented with a deliberate restriction.
- DLR OVERCLAIM — the DLR claimed more than the implementation. Corrected.
- STALE / SUPERSEDED — the DLR text lagged a deliberate authority.
  Corrected.
- DEFERRED / NOT 0.0.3 — confirmed absent or rejected, as documented.

## Totals

| Area audit | Claims | I+V | Corrected / flagged |
|---|---:|---:|---|
| lexical / types / statements / expressions / output | 137 | 135 | 2 mismatches (fixed: discard domain, operator matrix), 3 under-documentation (fixed) |
| ownership / Copy / Move / cleanup / bindings | 30 | 29 | 1 partial-evidence note (EO-0 abrupt RHS; holds vacuously at runtime) |
| functions / parameters / result alternatives | 65 | 64 | 1 implemented-but-under-tested note (entry contract gate) |
| Struct v0 | 14 | 14 | 1 contradiction (fixed), 1 under-documentation (fixed) |
| exact model / typestate / CLI / standard env | 65 | 63 | 2 overclaims (fixed), 1 stale example (fixed), 1 doc gap (fixed) |
| reserved/deferred boundary map | 40 | 38 | 2 contradictions (fixed by implementation correction), 1 grammar nit (fixed) |
| **Total** | **351** | **343** | see below |

Minor overlap between area audits (typestate-observation and
quantity-symbols were cross-checked by two audits) is included in the
per-area counts; totals are the sum of audited claims.

- Audited features/claims: **351**
- Implemented + verified: **343**
- Partial / restricted: see "Deliberate restrictions" (all documented;
  none are contradictions)
- Corrected overclaims: **2** (exact-classification.md ×2)
- Under-documented corrections: **8** (incl. 1 stale example pair, 1
  stale domain table, 1 internal contradiction alignment)
- Deferred / Not 0.0.3 confirmed: **40** boundary-map claims (38 verified
  absent/rejected, 2 were contradictions and are now fixed)
- Unresolved blockers: **0** (one release blocker was found and fixed;
  see "Release-blocking fixes")

## Release-blocking fixes (made during this audit; both closed)

1. **RB-1 — parameter rebinding retirement fault (fixed).**
   `dualj run` exited 6 ("RM-R2 retirement invariant failed") for any
   function that rebinds a parameter (`a = 5`, `a += 1`, gcd-shaped
   loops); `examples/gcd.duj` was affected. Root cause:
   `ReferenceExecutor.cpp` `retireSlotIfPresent` retired a
   `PresentBorrowed` parameter slot as if owned (wrong carrier). RM-R2
   turned this latent pre-RM-R1 leak into a hard fault. Minimal fix: end
   the borrow pin without owner release on rebinding; regression test
   `parameterRebindingRetiresBorrowExactlyOnce` in
   `unittests/DualJ/Runtime/ReferenceExecutionTest.cpp`. Verified in all
   three build configurations; gcd(48,18)=6.
2. **RB-2 — Float32/TypeInfo comparison over-acceptance (fixed).**
   Both binary-operator analysis lanes accepted comparisons for any
   same-type non-String Mvm operands, so `Float32 == Float32` and
   `x.type() == x.type()` passed `check` (Valid, NotExec at run) although
   the DLR operator matrix deliberately authorizes comparisons only for
   Int64/Float64/Bool/VectorFloat64/nominal Struct and states TypeInfo
   has no equality or dispatch. This acceptance was incidental
   fallthrough, not a stable contract, so it was not promoted into the
   DLR; the implementation was corrected instead:
   `SourceControlFlowAnalysis.cpp` and `SourceResultProducer.cpp` now
   reject Float32/TypeInfo comparisons as Invalid (exit 4), mirroring
   the String arm. Regression coverage:
   `test/DualJ/cli-comparison-operand-domain.mlir` (+3 fixtures).
   Bool/VectorFloat64/nominal comparisons remain Valid + NotExec;
   Int64/Float64 comparisons remain executable.

## Corrected DLR overclaims

1. `types/exact-classification.md` — "sqrt accepts a non-negative Int64"
   overstated the v0 contract; the intrinsic accepts exactly one
   non-negative Int64 **literal** (`include/DualJ/Source/ExactSqrtIntrinsic.h`).
   Page corrected.
2. `types/exact-classification.md` — "`A ? B` never appears in … a result
   annotation" contradicted the working exact classification fork result
   annotation (`-> Irrational ? Rational`, `ExactExecutionTest`) and the
   result-contract grammar. Page corrected to scope the exclusion to
   ordinary TypeExpr positions.

## Under-documentation / staleness corrections

1. `types/structs.md` — nominal Struct comparison set aligned to the
   canonical operator matrix and the implementation: `==`, `!=`, `<`,
   `<=`, `>`, `>=` (all language-valid, NotExec). Resolves the internal
   contradiction with `expressions/operators.md`. (The 4-operator wording
   survives only in the historical DLR0 research inventory, which stays
   version-labeled 0.0.1 — intentionally unchanged.)
2. `types/structs.md` — documented that `consuming` parameters are also
   accepted for Copy Structs (same-instance transfer; S5 chainB,
   `ParamBoundarySurfaceTest` COPYTYPE-01).
3. `statements/discard-statements.md` — discardable domain aligned to
   the deliberate production authority
   (`ProductionSourceDiscardabilityAuthority.cpp`): Owned + independent +
   {Int64, Float64, Bool, Rational, Irrational, TypeInfo}; Float32,
   String, VectorFloat64, nominal Struct, Unit, borrowed/non-independent
   explicitly not discardable.
4. `tool-reference/dualj-cli.md` — stale terminal/log examples updated:
   the execution-time line always carries `| total run time: …`
   (pinned by `cli-output-run.mlir`, `cli-etu.mlir`, `cli-log.mlir`).
5. `tool-reference/dualj-cli.md` — documented that `dualj create`
   requires a `.duj` target (exit 2 otherwise; verified live).
6. `functions/result-alternatives.md` — added the pointer to the
   `discard … end` block form in `statements/discard-statements.md`
   (the block form is implemented and certified by
   `cli-c1-discard-block-tail.mlir`).
7. `foundations/lexical-structure.md` — documented the uppercase `E`
   exponent marker (implemented + tested); corrected the `{`/`}` token
   role line (interpolation-hole delimiters, not quantity suffixes).
8. `types/string.md` — documented `{{`/`}}` literal-brace escapes and the
   lone-`}` diagnostic (implemented + tested,
   `InterpolatedStringSyntaxTest`).
9. `appendices/grammar-summary.md` — assignment-target production now
   records quantity-variable targets and the grammar-recognized (but
   Not-0.0.3) quantity element/iteration targets.

## Feature matrix (condensed; per-claim evidence in audit notes)

### Lexical / source basics — IMPLEMENTED + VERIFIED (24/24 claims)
Whitespace/newline/`;` rules; `#` comments; identifier regex; lone `_`;
exactly 18 reserved keywords; `for`/`in` reserved without semantics;
`consuming` contextual-only; number tokens (integer `_` separators,
float forms, `e`/`E` exponents, decimal-only); String token rules
(escapes `\n \t \" \\`, UTF-8 validated, single line); `$"…"`
interpolation tokens; quantity symbol forms; longest-match compound
tokens; `:` removed-syntax diagnostic; `?`/`!` restricted positions;
`&& || % & |` absent; multiline/trailing-comma layout.
Evidence: `SourceSyntax.cpp` (lexer/parser read in full),
`SourceSyntaxTest`, `StringLiteralSyntaxTest`,
`InterpolatedStringSyntaxTest`, `QuantitySymbolTest` (catalog=41),
lit `cli-syntax-primary-cascade.mlir`, `cli-type-first-old-syntax.mlir`.

### Declarations / literals — IMPLEMENTED + VERIFIED
Type-first declarations, optional initializer, multi-declarator
left-to-right, duplicate rejection; literal families Int64/Float64/Bool/
String/Unit; out-of-range Int64 literal = Valid + NotExec
(`ReferenceProgramPreparation.cpp:1371-1375`); no Float32/exact literals;
fresh String instance per evaluation. Evidence: `SourceSyntaxTest`,
`SourceResultProducerTest`, `StringExecutionTest`.

### Primitive type universe — IMPLEMENTED + VERIFIED
Exactly {Int64, Float64, Float32, Bool, String, VectorFloat64, Rational,
Irrational, TypeInfo} builtins + nominal structs (+ Unit as non-value).
`BuiltinTypeKind` enum (`SemanticTypes.h:20-49`), `TypeUniverseTest` (122
assertions), `SemanticTypesTest`. No additional scalar families exist;
VectorFloat64 has no source constructor/literal (type-level only).

### Rational / Irrational exact model — IMPLEMENTED + VERIFIED (16/18 claims; 2 overclaims corrected)
Exact values; no exact literals; `sqrt` literal-only construction
(corrected); value-dependent result class; closed exact `+ - *`;
`Irrational * Irrational` classification fork `Irrational ? Rational`;
exact division/comparisons invalid; persistent `Rational ? Irrational x`
declaration with canonicalization; slot states U/Q/I; transactional
assignment matrix; target-domain fork absorption; `handle` elimination on
declared domain; observation while Empty. Evidence:
`ExactSqrtClassificationTest`, `NumericClassificationAuthorityTest`,
`ExactClassDomainExecutionTest` (six-transition matrix),
`ExactExecutionTest`, `ExactValueRuntimeIntegrationTest`, lit
`cli-exact-class-*.mlir`, `cli-numeric-classification-fork-v0.mlir`.

### Float64 / Float32 / approximation — IMPLEMENTED + VERIFIED
Float64 arithmetic/comparisons executable; shortest round-trip
presentation; Float32 only via `approx.float32`, no literal, no
operators (RB-2 fix); `approx.float32/64` the only exact→approximate
crossing, approximate argument invalid. Evidence:
`ApproximationExecutionTest`, `ApproximationBitsTest`, lit
`cli-approx-v0.mlir`, `ReferencePresentationTest`.

### String — IMPLEMENTED + VERIFIED (12/12)
Immutable UTF-8, Move, reinitialization, fresh instances, interpolation
(EO-0 holes, printable domain = print domain), parameter
borrow/`consuming`, no binary operators, Struct-with-String-field = Move
(NotExec for cleanup-bearing aggregates). Evidence:
`StringExecutionTest`, `StringStorageLifetimeTest`,
`InterpolationExecutionTest`, lit `cli-string-errors.mlir`,
`cli-interpolation-v0.mlir`.

### Assignment / reinitialization — IMPLEMENTED + VERIFIED (14 claims; 1 partial-evidence note)
Existing-binding assignment, fixed type, mismatch invalid; compound
assignment family + `++`/`--` (statement-only, Int64-only, no prefix/
chaining, no `\=`); reinitialization of uninitialized/moved-from
bindings; EO-0 destination-first, RHS-once, no-write-on-abrupt (runtime
holds vacuously — executor halts on error); quantity element/iteration
targets grammar-recognized but Not-0.0.3. Parameter rebinding fixed
(RB-1). Evidence: `MutationSugarSemanticsTest`,
`StringStorageLifetimeTest`, `SemanticTypesTest` reinit asserts,
`WhileInitializerExecutionTest` CERT-W4.

### Copy / Move / Consume / ownership boundaries — IMPLEMENTED + VERIFIED (13/13)
Copy types {Int64, Float64, Float32, Bool, Rational, Irrational,
TypeInfo, all-Copy structs}; Move types {String, VectorFloat64,
structs with ≥1 Move field}; Move = same-instance carrier transfer,
source moved-from until reinitialized; default parameter borrow
(caller-retains); `consuming` parameter transfer + call-site
acknowledgement (also for Copy types — same instance, no Copy);
borrowed Move values cannot escape as owned results; use-after-move
invalid; general consume expressions do not exist (contextual marker
only). Evidence: `Phase4AggregateOwnershipTest` (226),
`ParamBoundarySurfaceTest` (181), `CallableContractFormationTest`,
`FunctionResultLifetimeProvenanceTest`, `StringExecutionTest` S13–S15.

### Cleanup — IMPLEMENTED + VERIFIED
Owned values discharged exactly once at end of ownership lifetime;
loop-local discharge at back-edge/continue/break/return; ledger empty at
termination (engine fault otherwise); RuntimeValueRootAccounting shadow
model proves retained == addressable at every observation (110
assertions); OccupiedSlotGuard fail-closed. Evidence:
`StringStorageLifetimeTest` (125), `LoopLocalLifetimeExecutionTest`
CERT-L1–L9, `RuntimeValueRootAccountingTest`, `OccupiedSlotGuardTest`,
`CleanupDomainSemanticsTest`. Frozen large-workload certificate: RM-R3
(see RC document).

### Functions / parameters / results — IMPLEMENTED + VERIFIED (32/32 normative claims)
Declaration shape, type-first params, required result annotation, exact
arity/type matching, EO-0 call order, tail-result rules, `return`/bare
`return`, declaration-before-use, nested functions (capture unavailable),
recursion detected and fail-closed (`RecursiveContractRequired` → exit
9), main entry policy (tool policy, not a language rule). Evidence:
`FunctionSemanticsTest`, `FunctionResultTypeCheckingTest` (162-cell
certificate), `SourceProgramReadinessTest` (695), lit
`cli-check-first.mlir`, `cli-run-first.mlir`.

### Result alternatives — IMPLEMENTED + VERIFIED (32/33; 1 under-tested note)
Contract grammar `A ? B!`, NORMAL/ERROR roles, canonical-payload
uniqueness, source order as metadata only, ordinary production, direct
forwarding, `try` (exactly one invocation, exactly one NORMAL, no
widening/conversion), exhaustive `handle` (per-alternative exactly once,
payload+role dispatch, binderless cleanup exactly once, Unit/Unit!
selectors), `discard f()` / `discard try f()`, `handle` over
classification bindings, no escape of unresolved contracts past the
entrypoint (gate exists; the specific `main() -> Int64 ? String!`
ineligibility fixture is under-tested — code path shared and reviewed,
NOT a contradiction), EO-0 interaction, excluded forms all absent.
Evidence: `ResultAlternativesV0Test` (199), lit
`cli-result-alternatives-v0.mlir`, `cli-handle-*.mlir`,
`cli-c1-discard-block-tail.mlir`.

### if / while / break / continue / loop locals — IMPLEMENTED + VERIFIED
Bool-only conditions, branch scopes, value-position conditionals;
plain/initialized/typed `while` (7 execution rules certified W1–W6);
break/continue innermost-loop targeting; loop-local redeclaration per
iteration with exact discharge; Move bindings across back-edge; istype
narrowing fixed-point in loops. Evidence: `WhileInitializerExecutionTest`,
`LoopLocalLifetimeExecutionTest`, `TypeObservationExecutionTest`,
lit `cli-loop.mlir`, `cli-typed-while.mlir`,
`cli-fibonacci-loop-local.mlir`.

### Type observation / typestate — IMPLEMENTED + VERIFIED (12/12)
`x.type()` / `x.istype(...)` dedicated forms on stable binding receivers
only; TypeInfo presentations; Unclarified pattern family; direct-guard
narrowing with exact set intersection/difference; loop fixed-point;
no `!`/`&&`/`||` provenance (impossible by construction — not lexed);
`handle` stays declared-domain-based. TypeInfo has no equality/dispatch
(enforced by RB-2). Evidence: `TypeObservationExecutionTest` (43), lit
`cli-type-observation.mlir` / `-not-executable.mlir`.

### print / println / interpolation — IMPLEMENTED + VERIFIED (10/10)
Compiler-owned intrinsics, byte laws (print appends nothing, println one
LF), Unit results, non-consuming, printable domain exactly
{String, Int64, Bool, Float64, Float32, Rational, Irrational, TypeInfo},
exact presentation never approximates, user shadowing law, empty
production host-callable set. Evidence: `PrintExecutionTest` (87),
`InterpolationExecutionTest`, lit `cli-print-println-v0.mlir`,
`cli-print-exact-v0.mlir` (backend ON), `cli-output-*.mlir`.

### Struct v0 — IMPLEMENTED + VERIFIED (10/10 positive claims)
Nominal identity; named-field construction (every field exactly once,
declaration order); nested structs as field types; declaration-order RHS
evaluation, each initializer exactly once; construction atomicity;
zero-field `Empty()`; whole Copy (recursive, fresh identities); whole
Move (carrier transfer, old root dead); field-path read (chain flattens
to one FieldPath); nominal params/results; consuming params/calls;
cleanup semantics (discharge exactly once; cleanup-bearing Struct =
Valid + NotExec). Evidence: `StructV0ClosureS1–S5Test`,
`Phase3A/3B/3C/4/5A/5B*`, `Phase4AggregateOwnershipTest`, lit
`cli-repair-a/b/c/d-*.mlir`,
`cli-cleanup-bearing-case-binder-field-read.mlir`, examples
`struct_rectangle.duj`, `result_pipeline_psi_struct.duj` (run green).

### Reference execution — IMPLEMENTED + VERIFIED
ReferenceRuntimeValue model (Copy fresh identity / Move carrier
transfer), ReferenceExecution engine, presentation, wrapping Int64,
deterministic EO-0 execution. Evidence: `ReferenceExecutionTest` (537
assertions incl. RB-1 regression), `ReferenceRuntimeValueTest`,
`ReferencePresentationTest`, lit run suites.

### Exact backend ON/OFF — IMPLEMENTED + VERIFIED
`DUALJ_EXACT_ALGEBRAIC_BACKEND` (CMakeLists.txt:15-17) gates EXECUTION
capability only, never source semantics; FLINT/GMP/MPFR linked PRIVATE
into the runtime only; Source/Semantics never link the backend. ON adds
exact construction/U-Q-I slot execution/fork absorption/exact
presentation/approximation/type-observation execution, certified by 6
backend-ON-only check targets + 6 backend-gated lit tests. OFF: the same
programs remain Valid and become NotExecutable (exit 5,
`UnsupportedRuntimeType`), intentional and pinned by the
`*-not-executable.mlir` lit lane (UNSUPPORTED under ON, PASS under OFF —
the gating is symmetric). Lit aggregate: ON 57 pass / 4 unsupported /
0 fail; OFF 54 pass / 7 unsupported / 0 fail (post-fix numbers; the
unsupported sets are exactly the complementary backend-gated lanes plus
`python/smoketest.py`).

### CLI — IMPLEMENTED + VERIFIED (~30 claims)
check/run/create/c alias/--help/-h/--version/--where, fixed option
order, etu units (incl. `us`→`μs`, adaptive, 3 fractional digits),
-log (sibling/append/custom path, exit 10 fail-closed, N/A for check),
exit codes 0–11 (7/8 embedder paths), terse unknown-command diagnostic,
informational-args exit 2, create .duj requirement + exit 11
no-overwrite, byte-exact welcome/version blocks (pinned by
`cli-help-version.mlir` + `cli_informational_contract.py`), diagnostic
hygiene. Evidence: live probes (Release binary) + named lit tests +
`DualJToolLoggerTest`, `AdaptiveExecutionTimeFormatTest`.

### Source / policy / machine boundary — IMPLEMENTED + VERIFIED
"Tool behavior is not language semantics" split holds: CLI, logging, and
ETU are tool-layer (`DualJToolDriver.cpp`); the exact backend changes
execution capability only; policy/machine layers (`.policy`/`.target`)
are absent from 0.0.3 source and the DLR says so. Consistent with
`docs/architecture/IMPLEMENTATION_POLICY.md` and the DLR's own
front-matter separation. The DLR makes no normative policy/machine claim
that the implementation contradicts.

## Deferred / Not 0.0.3 — all confirmed absent or rejected (PROVEN)

- Array: no syntax, no type, no runtime. (Absence verified across
  parser/semantics/type universe.)
- Field mutation (`p.x = v`): parse-level rejection (assignment gate
  excludes FieldAccess); semantic firewall `Phase3CFieldReadTest` C3C-12.
- Field MoveOut: `FieldReadSemantics.h` deliberately has no MoveOut
  realization; C3C-08/09, P4-08.
- Methods / consuming receivers: no grammar; struct bodies accept field
  lines only.
- General consume expressions: `consuming` is a contextual marker in
  exactly two positions; all other positions parse-error.
- Full generics: `typeReference()` is exactly one identifier.
- Finalized layout/ABI: compile-time firewalls + header disclaimers;
  `FieldOrdinal` is not an offset; no ABI identity.
- Additional primitive scalar families: type universe closed (above).
- Also confirmed: for-loop semantics (grammar-recognized, authority
  returns unknown), recursion (detected, fail-closed exit 9), quantity
  element/iteration semantics (recognized, Not-0.0.3), `A | B`, wildcard
  /guard/or-pattern cases, `Never`, throw/catch, async, FFI, modules,
  overloads, String operators, `\=`, prefix/chained `++`, old colon
  syntax (dedicated diagnostic).

## Residual notes (not contradictions; no action in 0.0.3)

- User-facing diagnostics saying "in v0" (e.g. "String has no binary
  operators in v0") use the feature-version moniker; DLR-1 §20 does not
  freeze diagnostic English. Cosmetic.
- Parser message "handle requires one callable invocation" lags the
  grammar (binding-name subjects are legal). Cosmetic.
- Test comment "DualJ 0.0.1 has no implicit numeric conversion"
  (`ResultAlternativesV0Test.cpp:978`) is stale provenance; the rule is
  current. Cosmetic.
- `language-reference/tools/dlr_conformance.py` header comment says
  "(0.0.1)". Cosmetic tooling comment.
- Value-returning `return` from a loop body is accepted by source
  semantics under established cases but has no runtime execution
  certificate (bare loop returns are certified: CERT-L7/L8/L9/L18);
  `examples/mandelbrot_ascii.duj` executes the shape. The DLR
  deliberately does not generalize this case — consistent.
- Entry-gate fixture gap for `main` with a nontrivial result contract
  (gate code reviewed, shares the tested failure enum). Under-tested,
  not contradicted.
- Legacy MLIR-dialect lit tests (`binding-assignment*.mlir`,
  `guard-distinct-backing-storage*.mlir`) exercise dialect ops, not
  source-level semantics; source-level evidence lives in unit tests.

## Final C2 verdict

- Unexplained DLR OVERCLAIM: **none** (2 found, both corrected).
- Unexplained implementation-vs-reference contradiction: **none** (3
  found: Struct comparison set — DLR corrected; Float32/TypeInfo
  comparisons — implementation corrected).
- Unresolved release blocker: **none** (1 found — parameter rebinding
  retirement fault — fixed and certified).

**C2 = PASS.**
