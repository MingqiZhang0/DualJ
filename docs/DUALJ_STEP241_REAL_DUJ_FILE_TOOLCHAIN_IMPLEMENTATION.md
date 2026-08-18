# DUALJ STEP 241: REAL .duj FILE TOOLCHAIN + CLI IMPLEMENTATION

> **Historical research record — Historical Syntax Epoch: pre-0.0.1.**
> Code examples in this document may use pre-0.0.1 surface syntax (for
> example colon-typed `name : Type` declarations or the `result`-era
> handler spelling) and are **not** current executable DualJ authority.
> The current 0.0.1 language surface is defined by the DLR under
> `language-reference/source/docs/`.

Status: DualJ 0.0.1 STRING STORAGE LIFETIME - READY FOR INDEPENDENT AUDIT
  (rounds: real program stdout via println_int, executor-only timing,
  adaptive ns/\xCE\xBCs/ms/s display, while initializer; condition,
  String v0: immutable UTF-8 Move value + println(String),
  storage-lifetime closeout: payload reclamation + bounded ledger)

This is the Step 241 implementation record: one document, no research
constitution. It records what was built, the exact chains, the certificates,
and the full clean regression.

## 1. Preflight (one bounded audit, then continuous implementation)

Audited before writing code:

- STEP240 Reference Executor public entrypoints:
  `prepareReferenceProgram(analysis)` (ReferenceProgramPreparation.h),
  `ReferenceEngineCapabilityAuthority` (implements
  `SourceExecutionCapabilityAuthority` from a preparation), and
  `executeReferenceProgram(preparation, certificate, controls)`
  (ReferenceExecutor.h) - the ONE production execution entry.
  `invokeValidatedCallable` is the TEST-ONLY seam and is not used by the tool.
- SourceProgramSemanticAnalysis: `analyzeDualJSourceProgramSemantics(source,
  authorities, declaredContracts)` - the canonical factory; issues the
  provenance `ProgramAnalysisInstanceId`, retains the parse and
  nominal-construction artifacts, derives unit check status and call edges.
- Program readiness: `analyzeProgramExecutionReadiness(program, selection,
  capability)`; `SourceEntrySelectionRequest::defaultRootMain()` is the
  frozen tool default policy (root-level `main`, resolved through Step 233
  declaration evidence, never a spelling scan in the CLI).
- Parser/analyzer entrypoints: `parseDualJSource` / `lexDualJSource`;
  `SourceSpan` already carries line/column/offset, so path:line:column
  rendering needs no line table.
- Diagnostic spans: every source diagnostic family (syntax, nominal
  formation, lexical, whole-program result, per-function, contract
  formation) carries an authoritative `SourceSpan` + message; these are
  exactly the streams that feed `deriveCompilationUnitCheckStatus`.
  Readiness diagnostics carry no span; the related callable's formation
  record span is the best existing authoritative location.
- Executable/tool CMake conventions: per-tool directories with
  `add_llvm_executable`, static libraries with `cxx_std_20`; the DualJ
  library chain (DualJSemantics -> DualJSourceFrontend ->
  DualJReferenceRuntime) is MLIR-free.
- Standalone test conventions: llvm-lit suite (STANDALONE), suffix .mlir,
  `check-standalone` target; unittest executables are EXCLUDE_FROM_ALL.
- Existing tool names: standalone-opt / standalone-translate /
  standalone-plugin. No frozen name `dualj` exists, so `dualj` is the
  product executable.

## 2. Source file model and loader

`include/DualJ/Tool/LoadedSourceFile.h` + `lib/DualJ/Tool/LoadedSourceFile.cpp`:

- `LoadedSourceFile { path, text }` - the requested path verbatim and the
  exact file bytes, owned. No normalization, no encoding conversion, no
  line table, no import system. Future multi-file origin architecture is
  deferred.
- `loadDualJSourceFile(path)` - real filesystem loading:
  `std::filesystem::status` classification (NotFound / NotRegularFile /
  Unreadable), a 1 GiB tool-policy size bound, then one exact binary read
  with a size re-check (a file that changed mid-read reports an honest
  read error instead of fabricated bytes).
- Failure kinds are clean tool facts: no crash, no semantic diagnostic
  fabrication for missing/unreadable files.
- Platform note: an earlier stream-seek draft crashed on a directory
  because this platform's `tellg()` on a directory reports INT64_MAX; the
  `std::filesystem` classification makes the loader immune to seek
  semantics (IMPLEMENTATION-RED, fixed locally).

## 3. Source buffer lifetime

`checkDualJFile`/`runDualJFile` keep the owning `LoadedSourceFile` (and its
`text` buffer) in a scope that encloses analysis, preparation, readiness,
and execution; destruction order is execution -> readiness -> preparation
-> analysis -> buffer. A header audit found no retained `std::string_view`
members in the analysis lineage (only function parameters and lookup
keys); parse artifacts own their strings and spans are offsets. Both the
scope structure and the artifact ownership satisfy the requirement
independently.

## 4. Driver architecture

`include/DualJ/Tool/DualJToolDriver.h` + `lib/DualJ/Tool/DualJToolDriver.cpp`
(library `DualJToolDriver`, links `DualJReferenceRuntime`):

- `checkDualJFile(path)` and `runDualJFile(path)` own orchestration only:
  load, analyze, prepare, readiness, execute. The driver owns no type/
  ownership/Copy/Move/Struct/result/entry semantics.
- Discardability: the driver INSTANTIATES and QUERIES the canonical
  production authority
  (`dualj::source::ProductionSourceDiscardabilityAuthority`, see
  `include/DualJ/Source/ProductionSourceDiscardabilityAuthority.h`); it
  does not define any discard/validity rule of its own. See the
  PRE-PUSH CLOSEOUT section for the exact frozen scope.
- Authorities for a self-contained unit: no host callables, no canonical
  external declarations, the canonical production discard authority,
  and `ConservativeSourceIterationAuthority` (for-loops recognized but
  not certifiable in v0 -> AnalysisUnavailable, never Valid). `check`
  and `run` build the SAME authority set through the same
  `analyzeLoadedUnit` path: identical language rule in both modes.

## 5. Check pipeline

```
loadDualJSourceFile -> analyzeDualJSourceProgramSemantics ->
  unitStatus == Valid ? check OK (exit 0) : render source diagnostics
  (exit 4 SourceInvalid / exit 9 SemanticAnalysisUnavailable)
```

Check answers only "is this semantically valid DualJ source?". It never
queries runtime capability, never prepares, never executes. Reference
Executor capability is not required for check success.

## 6. Run pipeline

```
loadDualJSourceFile -> analyzeDualJSourceProgramSemantics ->
  (unitStatus != Valid -> same rendering as check, executor NOT entered)
  prepareReferenceProgram -> ReferenceEngineCapabilityAuthority ->
  analyzeProgramExecutionReadiness(defaultRootMain) ->
  (!ready -> NotExecutableByReferenceEngine, exit 5)
  executeReferenceProgram(preparation, certificate) ->
  Normal (exit 0) / EngineFault (6) / ResourceExhaustion (7) /
  HostCancellation (8)
```

There is ONE reference executor. No second CLI interpreter, no
test-only invocation seam, no hand-built prepared program, no filename
special-casing, no embedded source.

## 7. Diagnostic rendering

- Source diagnostics render as `path:line:column: error: <message>` using
  the diagnostic's own authoritative span and the compiler's own message
  wording, sorted deterministically by (offset, line, column). Exact
  (location, message) duplicates across analysis streams are collapsed;
  no wording is re-interpreted.
- Readiness facts render as tool-level lines ("not executable by
  reference engine"), using the related callable's formation-record span
  when one exists and a file-level prefix otherwise - no fabricated
  location.
- Tool status lines (`check OK`, `execution Normal`, `valid source, but
  reference engine cannot execute this entry`) are host tool UI and are
  never presented as .duj program output.

## 8. Process exit mapping (documented tool convention)

| code | outcome |
|------|---------|
| 0 | success (check OK / execution Normal) |
| 2 | usage error |
| 3 | file load failure |
| 4 | source invalid |
| 5 | valid source, not executable by reference engine |
| 6 | reference engine fault |
| 7 | resource exhaustion |
| 8 | host cancellation |
| 9 | semantic analysis unavailable |

Numeric choices are tool policy, not DualJ semantics. Documented in
`dualj --help`.

## 9. Real executable target

- `tools/dualj/dualj.cpp` + `tools/dualj/CMakeLists.txt`:
  `add_llvm_executable(dualj)` linking `DualJToolDriver`; output
  `build-linux/bin/dualj`.
- CLI parses only: `dualj check <file.duj>`, `dualj run <file.duj>`,
  `dualj --help`, `dualj --version`. No project generator, no package
  manager, no manifest, no REPL, no plugin system, no debugger, no LSP.
- The CLI contains NO language semantics: it only calls
  `checkDualJFile`/`runDualJFile` and maps the tool outcome to an exit
  code.

## 10. examples/first.duj

```
struct Pair
    x: Int64
    y: Int64
end

function sum(p:Pair) -> Int64
    p.x + p.y
end

function passthrough(consuming p:Pair) -> Pair
    p
end

function main() -> Unit
    p = Pair(x=20, y=22)
    p = passthrough(consuming p)
    discard sum(p)
end
```

Genuinely exercises: source parsing, nominal Struct, Struct construction,
fields, function parameters, field reads, Int64 arithmetic, explicit
consuming boundary, Copy-typed consuming pass-through, function result,
assignment/reinitialization, discard, main entry, and the STEP240
Reference Executor. Spelling is the frozen CERT-C/CERT-D shape, not
weakened.

## 11. Actual check command (recorded)

```
$ ./build-linux/bin/dualj check examples/first.duj
examples/first.duj: check OK
$ echo $?
0
```

## 12. Actual run command (recorded)

```
$ ./build-linux/bin/dualj run examples/first.duj
examples/first.duj: execution Normal
$ echo $?
0
```

## 13. Other real-file certificates

- `examples/sum_to.duj` (while/assignment/overwrite loop): check OK,
  execution Normal, exit 0.
- `examples/invalid.duj` (signature mismatch at the call site):
  `check` exit 4 with
  `examples/invalid.duj:11:13: error: canonical callable signature mismatch`;
  `run` exit 4, executor not entered (no engine output).
- Missing file: `dualj check/run examples/does-not-exist.duj` -> exit 3,
  `error: cannot load source file: no such file: ...`, no crash, no
  fabricated semantic diagnostic. Directory path -> exit 3, "not a
  regular file".
- `examples/unsupported.duj` (reachable Int64 division, semantically
  Valid per frozen CERT-H): check OK (exit 0); run exit 5 with
  "valid source, but reference engine cannot execute this entry" and
  `examples/unsupported.duj:1:1: error: not executable by reference
  engine: UnsupportedPrimitiveOperation: Int64 division is not
  runtime-supported in Step 240`.
- `examples/unreachable_unsupported.duj` (same unsupported helper,
  unreachable from main): check OK AND execution Normal (exit 0) -
  certifies the source-validity / execution-capability split and
  Step 238 reachability semantics.
- Valid library without main: check OK; run exit 5 (entry selection
  resolves to no callable - no invented entry).

## 14. Provenance

`dualj run` binds one analysis lineage end to end: the readiness
certificate copies the analysis token issued by the canonical factory,
and `executeReferenceProgram` verifies preparation.analysisInstanceId ==
certificate.instanceId. The driver passes the SAME `program` object to
preparation, readiness, and execution, so ordinary orchestration cannot
mix artifacts from unrelated analyses.

## 15. Process-level tests

Nine new lit tests in `test/DualJ/cli-*.mlir`, all executing the
real `build-linux/bin/dualj` binary via lit tool substitution
(`dualj` added to `test/lit.cfg.py` and `STANDALONE_TEST_DEPENDS`):

- A check-first.duj exit 0
- B run-first.duj exit 0
- C check-invalid.duj nonzero + diagnostic lines
- D run-invalid.duj nonzero + executor not entered (CHECK-NOT)
- E missing file nonzero + clean load failure
- F valid-but-unsupported: check 0 / run nonzero with the split reported
- unreachable-unsupported: check 0 AND run 0
- loop (sum_to): check 0 AND run 0
- --help / --version / usage error

## 16. Full clean regression

Clean rebuild from scratch (`rm -rf build-linux`, fresh configure with
Ninja/Debug/MLIR_INCLUDE_TESTS=ON, full default build, explicit build of
all 36 EXCLUDE_FROM_ALL unittest targets, fresh target execution, lit).
Results recorded in `.step241_final_regression.log`.

FROZEN BASELINE COMPARISON:

```
STRUCT_V0_S1_PASS assertions=332  (frozen 332)
STRUCT_V0_S2_PASS assertions=264  (frozen 264)
STRUCT_V0_S3_PASS assertions=93   (frozen 93)
STRUCT_V0_S4_PASS assertions=170  (frozen 170)
STRUCT_V0_S5_PASS assertions=182  (frozen 182)
STEP236_AFRESH_PASS assertions=78        (frozen 78)
PARAM_SURFACE_PASS assertions=181        (frozen 181)
CALLABLE_INVOCATION_TESTS_PASS assertions=1342      (frozen 1342)
SOURCE_CONTROL_FLOW_ANALYSIS_TESTS_PASS assertions=1856 (frozen 1856)
SOURCE_RESULT_PRODUCER_TESTS_PASS assertions=307    (frozen 307)
CALLABLE_CONTRACT_FORMATION_TESTS_PASS assertions=2393 (frozen 2393)
SOURCE_PROGRAM_READINESS_TESTS_PASS assertions=667  (frozen 667)
PHASE5B2_PUBLICATION_PASS assertions=384   (frozen 384)
REFERENCE_RUNTIME_VALUE_PASS assertions=45 (frozen 45)
REFERENCE_EXECUTION_PASS assertions=188    (frozen 188)
plus all remaining frozen targets unchanged:
  TYPE_UNIVERSE_PASS 122, SOURCE_SYNTAX_TESTS_PASS cases=20,
  SOURCE_LEXICAL_RESOLUTION_TESTS_PASS 1114,
  QUANTITY_SYMBOL_TESTS_PASS 4068, TYPE_CONTEXT_PASS 161,
  PHASE3A 84 / PHASE3B 69 / PHASE3C 80 / PHASE4 226 / PHASE4A 132 /
  PHASE5A_ACTIVATION 216 / PHASE5A_AUTHORITY 395 / PHASE5B1 74 /
  PHASE5B1A 64 / PHASE5B2_REAL_SOURCE 124, RESULT_PROJECTION_PASS
standalone lit: 19 passed, 1 unsupported
  (frozen 10 passed + 9 new cli dualj process tests)
dualj certificates on the fresh binary: check OK / execution Normal
```

All frozen assertion counts match the Step 240 baselines exactly on a
true clean rebuild (rerun at pre-push closeout; see the PRE-PUSH
CLOSEOUT section).

## PRE-PUSH CLOSEOUT (two implementation-quality issues resolved)

### A. Canonical production discardability authority (ownership/scope)

- WHERE IT LIVES NOW: `dualj::source::ProductionSourceDiscardabilityAuthority`
  in `include/DualJ/Source/ProductionSourceDiscardabilityAuthority.h` +
  `lib/DualJ/Source/ProductionSourceDiscardabilityAuthority.cpp`, compiled
  into `DualJSourceFrontend` - the canonical Source layer, beside the
  `SourceDiscardabilityAuthority` interface it implements. The earlier
  `V0ObligationDiscardabilityAuthority` was REMOVED from
  `DualJToolDriver.h/.cpp`.
- EXACT FROZEN SCOPE (Step 238 section 31 deferred gap: owned scalar
  results, nothing more):
  Allowed iff ownership == Owned AND relation == SemanticallyIndependent
  AND the result type is a scalar builtin (Int64, Float64, Bool).
  Unknown otherwise (Borrowed, SameValueInstanceAs/ViewOf, nominal
  struct results, Unit, VectorFloat64, every future kind - fail closed).
  Forbidden is NEVER fabricated (no frozen v0 obligation kind exists).
  Verified empirically: `discard make()` of a Pair result -> exit 9 with
  "discardability authority has incomplete knowledge"; `discard f()` of
  an owned Float64 -> check OK / Normal.
- WHY TOOL/CLI DOES NOT OWN SOURCE SEMANTICS: the authority is a language
  validity rule, so it lives where the frozen authority interface lives
  (Source layer). The Step 241 tool driver only instantiates it and
  queries it through the ordinary interface; `dualj.cpp` performs
  argument parsing and report printing only. check and run build the
  SAME authority set through the same `analyzeLoadedUnit`, so the
  language rule is identical in both modes and `discard sum(p)` in
  first.duj is accepted by the production authority - no AllowDiscard,
  no allow-all, no CLI-local special case.

### B. SemanticTypes static_assert (restored at compile time)

- REAL CAUSE: `SemanticType::asBuiltin()` / `asNominal()` were declared
  constexpr but implemented with `std::get_if`, which is NOT a constant
  expression until C++23 (P2231R1, "Missing constexpr in <optional> and
  <variant>"). Under the project's C++20 standard the frozen
  `static_assert(asBuiltin() == Bool)` therefore failed constant
  evaluation on a clean build (the frozen incremental log never
  recompiled that TU, so it was masked).
- RESOLUTION (Decision Law Case A): compile-time usability IS part of
  the contract - the accessors are declared constexpr and the frozen
  test asserts the property at compile time. The implementation was
  fixed, not the test: `asBuiltin`/`asNominal` now use
  `std::holds_alternative` + `std::get`, constexpr since C++17. The
  static_assert in `unittests/DualJ/Semantics/SemanticTypesTest.cpp`
  was restored VERBATIM (file is byte-identical to frozen HEAD); my
  earlier runtime relocation was reverted. Representation, runtime
  semantics, and public behavior unchanged; verified by a standalone
  probe under -std=gnu++20 before touching the header.

### F/G. Closeout regression and final certificates

Rerun after the fixes (see `.step241_closeout_*.log`): all frozen
counts identical, lit 19 passed + 1 unsupported, and from a normal
shell:

```
$ ./build-linux/bin/dualj check examples/first.duj
examples/first.duj: check OK     (exit 0)
$ ./build-linux/bin/dualj run examples/first.duj
examples/first.duj: execution Normal  (exit 0)
```

## 17. Boundary compliance

- STEP240 semantic authority unchanged: no STEP240 file modified.
- No new features: no String, no print/I/O, no Vector/for runtime, no
  modules/packages/manifest/REPL/plugins/debugger/LSP/LLVM/JIT/GPU/
  policy/AUTO/FFI.
- No editor work.
- No GitHub push. Ready for independent audit.

## 18. PRE-PUBLISH 0.0.1: program stdout + execution timing

### Chosen source spelling

`println_int(Int64) -> Unit` - the deliberately narrow provisional builtin.
`println` would have required an overload-resolution architecture the
frozen callable-formation layer does not have; `println_int` slots into
the existing canonical-callable mechanism with zero new machinery.

### Semantic authority location (source-level meaning + recognition)

`include/DualJ/Source/StandardHostCallables.h` + `lib/DualJ/Source/StandardHostCallables.cpp`
(compiled into `DualJSourceFrontend`):

- fixed external identity (`ExternalCallableId{1}`) and spelling
  `println_int`;
- the complete canonical declaration consumed by semantic analysis:
  parameter Int64 (CallerRetains / Read / ShapeStable / StorageStable),
  handle Unit (Owned / SemanticallyIndependent), completion NormalOnly,
  and ObservableSemantics with IoPermission::MayIO (println_int genuinely
  performs host I/O);
- `standardHostCallableDeclarations()` is the single source of truth both
  for semantic recognition (canonical callable resolution in check AND
  run) and for the runtime binding signature, so the two can never
  disagree.

### Prepared / runtime representation

`ReferenceHostCallableBinding { declaration, int64ToUnit }` in
`include/DualJ/Runtime/ReferenceProgramPreparation.h`. Preparation now
accepts an optional host-binding span (defaulted to empty, so every
frozen call site and the frozen no-binding behavior are unchanged):

- an external call with a binding prepares as a Call expression carrying
  `externalCallee`, with argument count/types verified against the
  binding's canonical declaration; an external call without a binding
  keeps the frozen `ExternalBindingUnavailable` failure;
- the Step-238 capability authority answers Supported for bound external
  callables and keeps the frozen Unavailable answer otherwise;
- the STEP240 Reference Executor executes the bound call: evaluates the
  argument, validates the prepared (Int64) -> Unit shape, invokes the host
  function with the runtime Int64 payload, produces Unit. The host effect
  happens DURING execution, so program output naturally precedes tool
  status. No second interpreter, no parser/CLI print, no trace change.

### stdout host-capability boundary

`include/DualJ/Runtime/RuntimeOutputSink.h` - the generic host stdout
primitive (`writeInt64`). The tool driver supplies the concrete host sink
(one newline-terminated decimal line on process stdout); the sink knows
nothing about source, callables, or tool status.

### Execution timing measurement boundary

In `runDualJFile` only: `std::chrono::steady_clock` started immediately
before `executeReferenceProgram(...)` and stopped immediately after.
Load, parse, semantic analysis, preparation, and readiness are OUTSIDE
the boundary. The timing line is printed after the status line for
EVERY run that actually invoked the executor (Normal, EngineFault,
ResourceExhaustion, HostCancellation) and never otherwise (missing
file, invalid source, not-executable). The timer is host
instrumentation around the engine; the .duj program cannot observe it
and it affects no value, control flow, ownership, or determinism
contract. Timing is observational (not a benchmark, not source-
observable).

### Execution-time DISPLAY (adaptive, pre-publish 0.0.1)

`include/DualJ/Tool/AdaptiveExecutionTimeFormat.h` +
`lib/DualJ/Tool/AdaptiveExecutionTimeFormat.cpp` (Tool layer, isolated
formatter; registered in `DualJToolDriver`):

- supported units: `ns`, `\xCE\xBCs` (UTF-8 micro), `ms`, `s`;
- preferred display interval [0.9, 999) with NO gaps; exact nanosecond
  thresholds: < 900 -> ns; < 900'000 -> micro; < 900'000'000 -> ms;
  >= 900'000'000 -> s (seconds indefinitely, best-effort beyond the
  interval);
- fixed precision: exactly 3 digits after the decimal point for every
  unit (integer arithmetic over the nanosecond count - no float, no
  locale, deterministic UTF-8 bytes; zero renders as `0.000 ns`);
- internal representation: `std::chrono::steady_clock` difference cast
  to `std::chrono::nanoseconds` (highest practical resolution; never an
  intermediate millisecond conversion);
- the measurement boundary is UNCHANGED (executor-only); the formatter
  consumes the already-measured host duration, measures nothing, and
  lives in no parser/semantic/runtime/println_int code;
- deterministic unit tests:
  `unittests/DualJ/Tool/AdaptiveExecutionTimeFormatTest.cpp`
  (`DualJAdaptiveExecutionTimeFormatTests`, 25 assertions) covering 0/
  1/20/400/428/899/900/901/20'000/700'000/899'999/900'000/20'000'000/
  899'000'000/899'999'999/900'000'000/1'200'000'000/87'241'000'000/
  1'000'000'000'000 ns plus the no-gap boundary-neighborhood checks.
  Real process tests never assert the numeric value; they match
  `<decimal> (ns|\xCE\xBCs|ms|s)` with exactly 3 decimal digits.

### examples/output.duj

```
function sum_to(n:Int64) -> Int64
    i = 0
    total = 0
    while i < n
        i = i + 1
        total = total + i
    end
    total
end

function main() -> Unit
    println_int(sum_to(10))
end
```

### Exact observed output (fresh build)

```
$ ./build-linux/bin/dualj --version
dualj 0.0.1
$ ./build-linux/bin/dualj check examples/output.duj
examples/output.duj: check OK
$ ./build-linux/bin/dualj run examples/output.duj
55
examples/output.duj: execution Normal
execution time: 70.969 μs
```

(adaptive display; the numeric value and the chosen unit vary naturally
between runs)

(exit 0 on all three; the timing value is never asserted anywhere.)

### Tests

Two new lit tests (`cli-output-check.mlir`,
`cli-output-run.mlir`) plus timing coverage in
`cli-run-first.mlir` and CHECK-NOT `execution time:` in the
invalid / missing-file / valid-but-unsupported tests. Lit total: 21
passed, 1 unsupported.

### Regression

Full clean rebuild after this round (see `.step241_prepublish_*.log`):
all 36 frozen unittest executables pass with the Step 240 baseline counts
unchanged; lit 21 passed + 1 unsupported.

## 19. WHILE INITIALIZER + CONDITION (DualJ 0.0.1)

### Syntax and structure

```
while <initializer>; <Bool-condition>
    BODY
end
```

The initializer is a dedicated AST field (`SourceSyntaxNode::whileInitializer`)
holding an ordinary Assignment node parsed with the SAME statement-level
recognition as parseStatement; the condition stays children[0] and the body
children[1] in BOTH forms, so no stage re-derives the form from source text.
The ordinary single-clause while is unchanged. Without a semicolon, an
assignment-shaped header IS the condition and is rejected by ordinary
Bool-condition analysis - no initializer-only meaning was invented.

### Layer changes (all frozen machinery reused)

- Parser: two-clause recognition + malformed-header rejection via ordinary
  expression diagnostics (`while i = 0;` / `while ; i < 10` /
  `while i = 0; ; i < 10` all fail with "expected source expression";
  no silent recovery).
- Lexical: a fresh `WhileHeader` scope (new SourceLexicalScopeKind) holds the
  initializer and the condition; the body is its child. The initializer is
  visited BEFORE the condition, so a first binding declares before the
  condition resolves it, and the body resolves the same BindingId. The
  existing-binding case resolves through the parent chain with ordinary
  recordAssignment semantics (reinitialization - no shadowing, no invented
  collision rule). Header bindings obey normal loop-scope lifetime.
- Control flow: the initializer is analyzed ONCE, entirely outside the
  fixed point (zero back-edges to it; `continue` reaches the condition
  only). The loop-header join runs over the post-initializer environment;
  false-exit and `break` environments project onto the PRE-loop scope so
  header bindings die at every loop exit while outer bindings keep their
  final loop state.
- Result producer: the initializer is evaluated once before the condition
  through the ordinary analyzeAssignment path (TypeSemantics, Copy/Move,
  ownership, cleanup - no new binding semantics).
- Preparation: `ReferencePreparedStatement::loopInitializer` (optional)
  projects the already-proven structure; the initializer is also registered
  as a binding introducer in the slot domain.
- Executor: executes the optional initializer exactly once before the first
  condition evaluation; the loop body/continue/break logic is untouched.

### Certificates

`unittests/DualJ/Runtime/WhileInitializerExecutionTest.cpp`
(`DualJWhileInitializerExecutionTests`, budget-capped so misimplementations
fail instead of hanging):

- W1 initializer runs exactly ONCE: correct 10, a back-edge initializer
  would return 11;
- W2 `continue` reaches the condition: 1+2+3+4 = 10 (a continue-to-
  initializer implementation diverges and hits the budget);
- W3 condition-false-first: initializer executed, body zero times, 0;
- W4 existing-binding: the header initializer reinitializes the OUTER
  binding (2); shadowing would leave 42;
- W5 first-binding: header binding visible to condition and body,
  3+2+1 = 6;
- W6 ordinary single-clause while regression: 3.

CLI-level: `test/DualJ/cli-while-header-errors.mlir` (strict-Bool
rejection "while condition must normally produce Bool" + three malformed
headers, all `not dualj check` with deterministic diagnostics; fixtures in
`test/DualJ/Inputs/`). `examples/output.duj` now uses the two-clause form
and still prints 55.

### Regression

Full clean rebuild after this round (see `.step241_while_*.log`): all
frozen Step 240 counts unchanged; new suites
`WHILE_INITIALIZER_EXECUTION_PASS assertions=10`;
lit 22 passed + 1 unsupported.
## 20. STRING V0 (DualJ 0.0.1)

### Source grammar and escapes

- `String` is a BUILTIN source type registered in the existing builtin
  spelling table (`resolveBuiltinTypeSpelling("String")`); it is NOT a
  keyword - same mechanism as Int64/Float64/Bool.
- String literal: `"..."` with the minimal escape set `\n`, `\t`,
  `\"`, `\\`. The LEXER owns the quoted region (operators, keywords,
  semicolons, and `#` comment markers inside are payload bytes, never
  re-lexed), decodes escapes, and validates strict UTF-8; the token
  carries the DECODED payload. Unknown escapes, unterminated literals,
  raw physical newlines, dangling backslashes, and invalid UTF-8 are
  source diagnostics (SourceInvalid) with precise spans - never
  deferred to the executor.
- No multiline strings, no raw strings, no extra escapes, no interning
  (each literal evaluation mints a FRESH owned value).

### TypeSemantics = Move

`builtinTypeSemantics(String) = {AssignmentMode::Move, requiresCleanup
= true}` - the same frozen entry pattern as VectorFloat64. String is a
storage-backed Move value, NOT a Copy scalar; host std::string
copyability is a host detail, never a language claim. Assignment
(`b = a`) transfers the SAME ValueInstance and invalidates the source
under the frozen UseAfterMove law - no String-specific move rule, no
copy(), no copy-on-write.

### Runtime representation and storage

- `RuntimeStringPayload { bytes }` in the EXISTING RuntimeValueStore
  variant (one RuntimeValueInstanceId space, one store - no second
  identity system). Bytes are runtime-owned, immutable, length-aware.
- `RuntimeValueStore::copyValue` fails closed on String sources (the
  frozen Copy law has no String copy).
- Prepared representation: `ReferencePreparedExpression::StringLiteral`
  carries the decoded validated payload; the executor mints per
  evaluation, never re-parses spelling.

### println(String)

- Canonical Source-layer declaration in StandardHostCallables:
  `println`, stable `ExternalCallableId{2}` (println_int keeps {1}),
  parameter String with CallerRetains/Read (print does NOT consume),
  handle Unit Owned/Independent, IoPermission::MayIO, NormalOnly.
- Host boundary: `RuntimeOutputSink::writeUtf8Line(std::string_view)` -
  length-aware exact bytes + one newline; the sink knows nothing about
  source spelling. The host binding `stringToUnit` executes DURING the
  one Reference Executor.

### Cleanup law (first live obligations in the engine)

String is the first requiresCleanup=true value to run: the frozen
cleanup-ledger carrier protocol was completed (latent
IMPLEMENTATION-REDs, fixed locally; no frozen count changed):
- consume at a call boundary TRANSFERS the carrier duty to the callee
  parameter slot;
- SAME-V result staging TRANSFERS it to the staging carrier
  (kTemporaryCarrier);
- the caller ADOPTS a staged duty instead of re-establishing;
- binding-to-binding Move TRANSFERS the duty to the destination slot;
- `ReferenceCleanupLedger::empty()` = no OUTSTANDING duty (retired
  entries are discharged history, kept for exactly-one-retirement
  detection).
Frozen struct behavior is untouched (structs derive no cleanup).

### Discardability / operators / fields (fail closed)

- `discard` of a String result -> Unknown (exit 9); the canonical
  scalar discard authority is not widened.
- No String operators: `+ - * / < <= == !=` on String operands are
  source-Invalid ("String has no binary operators in v0").
- String struct FIELDS are deferred: the struct fails closed as
  runtime-unsupported (check OK / run NotExecutable).

### Certificates

- `DualJStringLiteralSyntaxTests` (16 assertions): S1-S9, invalid
  UTF-8, dangling backslash, quoted-region protection,
  parse-level decoded node text.
- `DualJStringExecutionTests` (40 assertions): S10-S19 - real stdout
  via captured host sink, println-twice no-consume, reinit cleanup
  exactly once per value, Move SAME-V identity across a consuming
  boundary, UseAfterMove rejection, CallerRetains parameter flow,
  while-header false-first/break/continue/return cleanup exactly once,
  byte-exact UTF-8 stdout.
- CLI: `examples/hello.duj` ("Hello from DualJ"),
  `examples/message.duj` (binding + println twice); lit
  `cli-hello-{check,run}`, `cli-message-run`,
  `cli-string-errors` (unknown escape / unterminated / type
  mismatch / concat / raw newline / invalid UTF-8, all `not dualj
  check`).
- `examples/output.duj` numeric/while workload unchanged (55).

### Deferred String features

mutation, indexing/slicing/substring, concatenation, interpolation,
formatting, StringBuilder, regex, Unicode code-point/grapheme
operations, `.length`/`.bytes`, number<->String, comparison/hashing,
stdin/file I/O, overload resolution, methods, String library.

### Regression

Full clean rebuild after this round (see `.step241_string_*.log`): all
frozen counts unchanged; new suites
`STRING_LITERAL_SYNTAX_PASS assertions=16`,
`STRING_EXECUTION_PASS assertions=40`; lit 26 passed + 1 unsupported.## 21. STRING STORAGE LIFETIME CLOSEOUT

### Audit result (before the fix)

The RuntimeValueStore retained every StoredValue (including the dynamic
std::string bytes of RuntimeStringPayload) until whole-engine
teardown: cleanup obligation retirement released NO memory. Classified
IMPLEMENTATION-RED and fixed.

### Four distinct objects, now explicit

- ValueInstance identity retention: a lightweight tombstone
  (id + SemanticType + released state) survives forever; historical
  trace references stay valid and identities are never re-minted.
- Dynamic payload reclamation: `RuntimeValueStore::releaseDynamicPayload`
  drops the String bytes (the payload variant becomes std::monostate);
  called by the executor exactly once, immediately after the FINAL
  owner's cleanup obligation retirement (reinit overwrite and frame
  exit). Double release returns false and the engine faults.
- Active cleanup obligation: bounded by live duties; retirement erases
  duties beyond a BOUNDED tombstone window
  (`ReferenceCleanupLedger::kRetiredTombstoneWindow = 256`) kept only
  for in-flight exactly-one-retirement detection - no linear metadata
  growth; later retire/transfer on evicted duties still fails closed.
- Historical cleanup trace: the execution trace event history is
  untouched (certificates keep their event evidence).

### Invariants preserved

Move transfers the carrier duty and NEVER releases (SAME V, SAME live
payload); println is CallerRetains/Read and never releases or
transfers; staging transfers the duty to the staging carrier; the
caller adopts staged duties; binding-to-binding Move transfers the
duty to the destination (the commit tail now skips re-establishment
when the duty already travels at the destination slot).

### Test-only introspection (never .duj source)

`ReferenceExecutionControls::hostCallObserver` (after every host
callable execution) and `finalInspector` (after entry-frame cleanup,
engine alive), plus store introspection `liveStringPayloadCount()`,
`retainedIdentityCount()`, `payloadReleased()` and ledger
`entryCount()`/`retiredCount()`. All C++ engine APIs; absent controls
mean unchanged production behavior.

### Certificates (DualJStringStorageLifetimeTests, 60 assertions)

A literal -> live payload 1 / B Move -> 1, SAME V / C println twice ->
unchanged / D reinit -> old released, new live / E nested-frame exit ->
released / F break / G continue (no accumulation) / H early return /
I condition-false-first / J double release fails closed (tombstone
kept) / K stress: 5000 iterations x 2 temporaries -> mid-loop live
payload 1, final live payload 0, final active duties 0, ledger
entries <= 257, retained identities >= 10000 (intentional history
growth).

### Regression

Full clean rebuild after this round (see `.step241_lifetime_*.log`):
all frozen counts unchanged; `STRING_STORAGE_LIFETIME_PASS
assertions=60`; lit 26 passed + 1 unsupported.




