# Step 238 — Whole-Source Program Semantic Closure, Program Entry Contract, and Execution-Readiness Constitution

> **Historical research record — Historical Syntax Epoch: pre-0.0.1.**
> Code examples in this document may use pre-0.0.1 surface syntax (for
> example colon-typed `name : Type` declarations or the `result`-era
> handler spelling) and are **not** current executable DualJ authority.
> The current 0.0.1 language surface is defined by the DLR under
> `language-reference/source/docs/`.

Status: RESEARCH ONLY. No production code changed by this document.
Scope question: when may the compiler formally judge a real on-disk `.duj`
program SEMANTICALLY CLOSED, and when EXECUTION READY?

## 1. Repository reality

- Working tree `/home/mingqi-zhang/dev/projects/DualJ`, branch
  `feat/duj-dialect-bootstrap`, starting HEAD
  `b897c4772639d27b5c2a9a564f770811801e06c5` ("implement source callable
  contract formation") — matches the expected frozen baseline.
- Six user-owned untracked docs under `docs/` untouched throughout.
- Baselines before research (all PASS): formation 2393 assertions /
  7 fixtures; callable-invocation 1342; lexical 1114; quantity 4068;
  control-flow 1856; source-results (syntax 12 + lexical + quantity +
  control-flow + result-producer 307 + invocation); semantics
  `RESULT_PROJECTION_INTEGRATION_PASS`.

## 2. Existing source-program pipeline (verified)

Production chain after Step 237: `.duj bytes (in-memory string_view) →
parseDualJSource → resolveSourceSyntaxLexically →
formSourceCallableContracts → CanonicalCallableContract table keyed by
CallableSymbolId → analyzeDualJSourceResults → Step 236
applyCanonicalCallSite`. `analyzeDualJSourceProgram`
(`include/DualJ/Source/SourceCallableContractFormation.h`) bundles formation
+ whole-program analysis and returns `SourceProgramContractAnalysis
{formation, program}`. Despite the name, no program-level closure, entry, or
readiness concept exists in that result today: it is a bundle of
per-function analyses plus a contract table, not a program verdict.

## 3. Loader audit (verified: ABSENT in production)

- No production code path reads a `.duj` file from disk. The only filesystem
  reads of DualJ source are five identical unittest `fixture()` helpers
  gated on the compile definition `DUALJ_SOURCE_FIXTURE_DIR`
  (e.g. `unittests/DualJ/Source/CallableContractFormationTest.cpp:65`).
  `lib/` has zero `fstream`/`filesystem` usage.
- All shipped tools (`standalone-opt`, `standalone-translate`,
  `standalone-plugin`) consume MLIR text via stock MLIR drivers; none accept
  `.duj`. Python bindings expose only the template Standalone dialect.
- `SourcePosition`/`SourceSpan` (`SourceSyntax.h:16-29`) carry
  offset/line/column only — no filename, no source-buffer id; no diagnostic
  type carries a filename.
- Lexer byte reality (`SourceSyntax.cpp`): CR is skipped as whitespace
  (CRLF tolerated, with a one-column skew after each CR — YELLOW); no BOM
  handling (a UTF-8 BOM yields three `UnknownCharacter` diagnostics); no
  UTF-8 validation — any byte ≥ 0x80 is one `UnknownCharacter` diagnostic
  per byte; embedded NUL is consumed and diagnosed as unknown.
- `docs/architecture/IMPLEMENTATION_POLICY.md` defines no execution-mode
  taxonomy. `duj run file.duj` appears only as aspiration in user-owned
  blueprint docs (not tracked authority).

## 4. Execution-engine audit (verified: ABSENT)

- No evaluator, interpreter, JIT, runtime library, or source-to-executable
  lowering exists. Zero hits for executor/interpreter/jit in `include/`,
  `lib/`, `standalone-*`; zero executor-related commits in all 44 commits.
- There is **no concrete value representation anywhere**: literals remain
  `std::string` in `SourceSyntaxNode` ("Fields are syntax-only",
  `SourceSyntax.h:157`); `ValueRecord` is `{ValueInstanceId, MvmTypeKind,
  optional<StorageObjectId>}` — identity tokens only; zero `double`/
  `int64_t` payloads in `include/DualJ/Semantics/`.
- The Conversion layer is one pattern (`duj.runtime.distinct_backing_storage`
  → `LLVM::ICmpOp`, `lib/DualJ/Conversion/DualJToLLVM.cpp`) with no producer
  from source and no consumer (no JIT/runner wiring). The MLIR dataflow
  adapter computes lattice facts only. The four dialect ops are
  compiler-internal handles; their own docs disclaim runtime values.
- The `*RuntimeTests` unittest binaries test contract/semantic subject
  matter, not program execution; no test ever computes a value from a
  `.duj` program.
- The Step 237 real-source fixtures are test-driven frontend fixtures, not
  runnable programs (mission §109 acknowledged explicitly).

## 5. CLI/driver audit (verified: ABSENT)

No DualJ driver binary, no `main()` dispatching on a `.duj` argument, no
run/check/build command. The C++ `main()`s that exist belong to MLIR
template tools and test binaries.

## 6. Entry authority audit (verified: ABSENT)

No frozen program-entry authority exists in code or prior research: every
prior "entry" is parameter-entry disposition, call-entry transfer, or
dataflow entry state. Step 233 froze "module/top-level function discovery
and hoisting are deferred". Step 238 therefore establishes the program-entry
constitution from scratch, constrained by Step 233/236/237.

## 7. Program status model (FROZEN candidate, GREEN)

Three independent typed layers, deliberately not collapsed into one bool:

- **Compilation-unit validity** — every declaration in the file is
  structurally and semantically legal: parse complete, lexical resolution
  clean, and no formation record is `Invalid` anywhere (including
  unreachable functions). A type error or ownership violation in an unused
  function still invalidates the unit. This is the layer a future
  `duj check` certifies.
- **Semantic closure (entry-relative)** — the least fixed point of resolved
  call edges from a selected entry contains only `Complete` formation
  records and complete external canonical declarations. `Incomplete` or
  `Unavailable` records do not invalidate the unit, but they break closure
  when reachable.
- **Execution readiness (entry + engine-relative)** — unit valid ∧ closure
  complete ∧ entry requirements satisfied ∧ every reachable callable has an
  execution binding for the chosen engine (§12). Unknown never issues a
  readiness certificate (§19).

Rationale for the split: "Invalid" means the source contradicts frozen
semantics (a real defect, unit-wide); "Incomplete/Unavailable" means the
compiler cannot currently prove or support something (a capability boundary,
entry-relative); "NotExecutable" is not "Invalid" — a library-like file of
valid functions with no entry is a valid unit that is not executable
(mission §15/§41/§90 honored).

Formal model (reusing ordinary set/fixpoint notation):

```
P        = finite set of resolved callable identities (CallableSymbolId)
E ⊆ P×P  = resolved call edges from applied-call evidence (+ external edge set X)
e ∈ P    = selected entry identity
Reach(e) = least fixed point of E from e                     (self-edges included)
UnitValid   ⇔ parse/lexical clean ∧ ∀f ∈ P: state(f) ≠ Invalid
Closed(e)   ⇔ ∀f ∈ Reach(e): ContractComplete(f) ∧ ∀x ∈ X ∩ Reach(e): ExternalContractComplete(x)
EntryOk(e)  ⇔ isValidProgramEntry(C(e))                      (§10 predicate)
Ready(e, G) ⇔ UnitValid ∧ Closed(e) ∧ EntryOk(e) ∧
              ∀f ∈ Reach(e): ImplementationAvailable(f, G)   (engine G)
```

## 8. Program analysis state machine (FROZEN candidate, GREEN)

```
Parsed → LexicallyResolved → ContractsFormed → UnitValidityKnown
     → (entry resolution) → NoEntry | UniqueEntry | AmbiguousEntry
     → (closure)          → SemanticallyClosed | ClosureIncomplete | UnitInvalid
     → (readiness, per engine) → ExecutionReady | NotExecutable(reason)
```

Failure classification stays typed: `Invalid` (contradiction),
`Incomplete` (evidence gap), `Unavailable` (unsupported structure),
`NotExecutable` (valid semantics, missing entry/binding/engine support).
These never collapse into one `Failed`, and no transition upgrades on
missing evidence.

## 9. Entry selection alternatives (evaluated)

- **A. Conventional `main`**: zero new surface; Julia/C-familiar; ambiguity
  resolvable through Step 233 (top-level duplicate declarations are already
  rejected; a nested `main` is a different `CallableSymbolId` and not a
  candidate). Risk: "string magic" — neutralized by routing the spelling
  through ordinary lexical resolution to a resolved identity (§10).
- **B. Explicit entry annotation**: no annotation syntax exists; inventing
  one is a surface change this research must not smuggle in.
- **C. Command-selected callable** (`duj run file.duj --entry=f`): useful
  later for libraries and tests; requires CLI and selection plumbing; the
  selection still resolves lexically. Good future complement, poor v0-only
  rule (a file alone is then not self-describing).
- **D. Configured package entry**: no package/module system; deferred by
  Step 233.
- **E. Script top-level**: the grammar has no top-level executable
  statements; inventing them pulls in global scope, initialization order,
  top-level cleanup, and module semantics — an explicit scope explosion the
  mission warns against (§27).

**Recommended v0 direction: A now, C as a compatible later addition.**
The v0 program entry is the unique top-level function declaration whose
ordinary lexical name is `main`, resolved by Step 233 to a
`CallableSymbolId`. The string `"main"` is a *language naming convention
fed through declaration resolution*, never a semantic key: entry identity
is the resolved symbol; diagnostics and the execution plan carry the
symbol; nested or shadowed spellings are distinct symbols and never
candidates. Exactly-zero candidates → `NoEntry` (NotExecutable, unit may
still be valid); exactly one → UniqueEntry; more than one top-level
candidate is already impossible (Step 233 duplicate-declaration rejection),
so `AmbiguousEntry` can only arise from future selection channels (C/D) —
the category is reserved, not "pick the first".

## 10. Entry contract requirements (FROZEN candidate, GREEN)

The entry is an ordinary callable with an ordinary
`CanonicalCallableContract`; readiness adds a *predicate*, not a new
contract type (mission §117/§118):

```
isValidProgramEntry(C) ⇔
    parameters(C) is empty                      (no runtime argument provider exists)
  ∧ resultType(C) ∈ {Unit, Mvm scalar}          (v0 boundary projection, §11)
  ∧ result.ownership(C) = Owned                 (no caller-retained root exists at
                                                 the program boundary; a Borrowed
                                                 entry result is Invalid entry)
  ∧ completion(C) ∈ {NormalOnly, MayDiverge, AlwaysDiverges}  (all executable)
```

- Zero parameters: no argument-injection authority exists; command-line
  args are deferred (no Text/String subsystem). A parameterized "entry" is
  `EntrySignatureInvalid`, not a guessed empty argument list.
- `AlwaysDiverges` entry: executable but never terminates normally —
  classified as ready-with-divergent-completion, never Invalid, never
  faked as Unit (mission §32). `MayDiverge` does not block readiness (§33).
- Borrowed result: `EntrySignatureInvalid` — there is no caller-retained
  root for the result to borrow from (§34). Owned result: the program
  boundary adopts the staging handoff and owns final disposition (§11).
- Nested callables may not be entries (capture semantics are unavailable;
  entry candidates are top-level declarations only) — §71/§72 resolved by
  construction of the selection rule.

## 11. Program completion and the program-boundary cleanup order (FROZEN candidate, GREEN)

```
ProgramCompletion = Normal(result) | Diverged
```

(RuntimeError is NOT introduced: no runtime-error/panic unwinding semantics
exists in the source layer; divergence today means exactly what Step 236
froze — no normal continuation. A future runtime-error channel needs its
own step.)

Frozen semantic order for a normal entry return:

1. entry's owned result completes the Step 230 staging handoff to the
   program boundary (the boundary plays "caller");
2. the boundary adopts the result and its cleanup responsibility;
3. result disposition: the host tool may render a supported scalar result
   (CLI rendering is **tool behavior**, not language semantics — mission
   §133/§135); a Unit result needs no rendering; any adopted Mvm value is
   then cleaned exactly once by the boundary;
4. all remaining entry-frame cleanup obligations drain in source-semantic
   order before runtime teardown;
5. only then does the process end. OS teardown is never a substitute for
   cleanup semantics (§37/§85/§171).

For a diverging entry there is no termination and therefore no cleanup
event — stated precisely, not patched over (§86).

## 12. Runtime implementation bindings (FROZEN candidate, GREEN)

**`CanonicalCallableContract` does not imply an executable implementation
exists.** Contract answers WHAT; binding answers "can engine G execute it".
Typed concept (future production):

```
ExecutionBinding(f, G) =
    SourceDefined(FeatureSupport(f, G))     body exists; engine must support every used feature
  | ExternalRuntime(ExternalCallableId, G)  host-provided implementation, keyed by resolved
                                            external identity, never re-resolved by spelling
  | Unavailable
```

Mandatory certificates: reachable external with complete contract but no
runtime binding ⇒ `Closed = yes, Ready = no` (§67); unreachable external
without binding ⇒ unit valid, readiness unaffected (§68). Source-defined
bodies do not automatically have implementations either: binding exists
only relative to an engine that supports the body's feature set (§55).

## 13. Reachability graph (FROZEN candidate, GREEN)

Nodes are `CallableSymbolId` (+ resolved `ExternalCallableId` for external
edges). Edges come from the recorded applied-call evidence
(`SourceAppliedCallEffect.callable` in each function's final result
analysis) — resolved identities produced by Step 233/236/237, never
spelling scans. v0 has no first-class callables (calling a binding is a
`NotCallable` error), so the graph is statically closed: reachability is a
least fixed point over a finite identity set, self-edges and cycles
terminate trivially, and no dynamic-target lattice is built (§66/§114).
Graph traversal never feeds back into contract solving: mutual recursion
remains `Unavailable` from Step 237 regardless of what the graph sees
(§25).

## 14. Unit-wide invalidity vs reachable completeness (FROZEN candidate, GREEN)

- `Invalid` anywhere ⇒ unit Invalid. Unused broken code still breaks the
  unit (§19/§64).
- `Incomplete`/`Unavailable` unreachable ⇒ unit stays valid; closure and
  readiness unaffected (§20/§40). Reachable ⇒ closure fails (`Closed =
  no`) with the blocking record's diagnostic.
- Execution-unsupported feature in an unreachable function: unit valid,
  readiness unaffected. In a reachable function: `Ready = no` for that
  engine (`EntryExecutionUnavailable`-class), never a silent no-op
  (§63/§120).

## 15. Check vs Run vs Build (FROZEN candidate, GREEN)

Program modes select a readiness threshold, never language semantics
(§91–§93): `check` requires unit validity (and reports per-callable
Incomplete/Unavailable); `run` requires the full readiness certificate for
the chosen engine; `build` (future) reuses the same closure with a
lowering-engine binding set. The same source yields the same contracts
under every mode.

## 16. Single-file scope (FROZEN candidate, GREEN)

v0 execution readiness is defined for a **single source file** plus frozen
external declarations. Multi-file programs, imports, module graphs, and
package entries are deferred (Step 233 already defers top-level discovery/
hoisting across modules). No module system is built to run one file
(§49/§160).

## 17. Source loader contract (FROZEN candidate, GREEN + marked YELLOWs)

For the future production loader:

- Exact bytes: the loader must not Unicode-normalize, slash-normalize,
  render-transform, or otherwise rewrite source bytes; quantity spelling
  (`\\psi` as two ASCII backslashes) is semantic (§45).
- Encoding: NEW Step 238 candidate rule — v0 source encoding is UTF-8;
  non-UTF-8 input is a loader-level `InvalidSourceEncoding` error (this is
  a new rule, not retrofitted authority — §46). A UTF-8 BOM is rejected at
  the loader with the same error instead of decaying into three
  unknown-character diagnostics.
- CRLF: already tolerated by the lexer; the post-CR column skew is a
  YELLOW diagnostics-fidelity item, not a semantics issue.
- Extension: `.duj` is a tool convention; the parser is
  extension-independent (§48).
- Single buffer → `parseDualJSource(std::string_view)` as today. Size
  limits: optional YELLOW.
- Loader error taxonomy (minimal): `FileNotFound`, `ReadFailed`,
  `InvalidSourceEncoding`, then ordinary parse diagnostics (§139).
- Filename identity: spans currently carry offset/line/column only;
  threading a source-file identity into diagnostics is a loader-gate
  production item (§43/§138), YELLOW, no semantic impact.

## 18. Feature matrix (verified against parser/analyzers/tests)

Parse/Lexical/Semantic columns are evidenced by SourceSyntax.cpp,
SourceLexicalResolution.cpp, SourceControlFlowAnalysis.cpp,
SourceResultProducer.cpp, SourceCallableContractFormation.cpp and the test
suites. The Execution column is uniformly "no" today because no execution
engine exists (§4); "FR" = required for the First Runnable subset (§19).

| Feature | Parse | Lexical | Semantic | Execute | FR? |
|---|---|---|---|---|---|
| function decl `function f(x : T) -> T ... end` | yes | yes | yes | no | yes |
| typed parameters (`Int64/Float64/Bool/VectorFloat64`) | yes | yes | yes | no | yes (scalars) |
| `-> Type` result annotation | yes | yes | yes | no | yes |
| Integer/Float/Bool/Unit literals | yes | yes | yes | no (strings only) | yes |
| binary `+ - * /` | yes | yes | yes | no | yes |
| comparisons `< <= == !=` | yes | yes | yes | no | yes |
| unary/binary `-` | yes | yes | yes | no | yes |
| `\` LeftDivide | yes | yes | no (not in result producer's binary set) | no | no |
| variable declaration / assignment (Copy & Move) | yes | yes | yes | no | yes (Copy types) |
| `if / else` | yes | yes | yes (join) | no | yes |
| `while` | yes | yes | yes (fixed point) | no | yes |
| `for x in it` | yes | yes | gated on iteration authority (conservative default: unavailable) | no | no |
| `break / continue` | yes | yes | yes | no | yes (with while) |
| `return` | yes | yes | yes | no | yes |
| `discard expr` | yes | yes | yes (discardability authority) | no | yes |
| function calls (internal) | yes | yes | yes (canonical contracts) | no | yes |
| external canonical calls | yes | yes | yes | no | no |
| direct recursion | yes | yes | yes (provisional typed API) | no | no (needs contract surface) |
| mutual recursion | yes | partial (no hoist) | Unavailable | no | no |
| nested capture-free functions | yes | yes | yes (formation) | no | optional |
| capture | yes | recognized | Unavailable | no | no |
| quantity identifier `\\psi` (variable) | yes | yes | yes (= ordinary binding) | no | yes |
| quantity element `_[n]` / iteration `_(n)` | yes | yes | Unavailable | no | no |
| quantity function names | rejected | n/a | n/a | no | no |
| VectorFloat64 pass/return/identity | yes | yes | yes | no | no (no builtin vector ops) |
| vector element access / `.=`-mutation | no token | n/a | n/a | no | no |
| `!` name suffix | lexer error | n/a | n/a | no | no |
| string/text/args | absent | n/a | n/a | no | no |
| modules/imports | absent | n/a | n/a | no | no |
| first-class functions/closures | absent | n/a | n/a | no | no |
| IO / print builtin | absent | n/a | n/a | no | no (host renders result) |

## 19. First Runnable Source Subset (FROZEN candidate, GREEN)

A true subset of existing semantics — no `.duj`-lite, no special dialect
(§61/§62):

- one `.duj` file; typed function declarations; one conventional zero-arg
  `main` entry;
- scalar types (`Int64/Float64/Bool/Unit`), literals, arithmetic and
  comparison binary ops, local variables and Copy assignment;
- `if/else`, `while`, `break/continue`, `return`, `discard`;
- internal function calls (private, caller-retained, contracts formed by
  Step 237), including nested capture-free helpers;
- quantity identifiers as ordinary variables;
- result observability via host rendering of the entry's scalar result
  (tool behavior).

Excluded (reachable use ⇒ `Ready = no` today): externals (no runtime
bindings), vectors (no builtin operations), `for` (iteration authority is
conservative), direct recursion (provisional contract has no source
spelling yet), `\`, quantity element/iteration forms, `!` names, strings,
modules, IO. Each exclusion is a named gate, not a silent failure.

Minimal demo candidates (all parse-legal today; planning artifacts, not
executed):

```duj
function square(x : Float64) -> Float64
    x * x
end

function main() -> Float64
    square(3.0) + square(4.0)
end
```

```duj
function kinetic_energy(p : Float64, m : Float64) -> Float64
    p * p / (2.0 * m)
end

function main() -> Float64
    kinetic_energy(3.0, 2.0)
end
```

```duj
function sum_to(n : Int64) -> Int64
    total : Int64
    total = 0
    i : Int64
    i = 1
    while i <= n
        total = total + i
        i = i + 1
    end
    total
end

function main() -> Int64
    sum_to(10)
end
```

## 20. Production blueprint (Step 238 Production, if GO)

Bounded, no God object, everything derived from existing artifacts:

```
analyzeDualJSourceProgram (exists)
   ↓
SourceProgramClosureAnalysis        (new; consumes formation records +
                                     program result analyses; builds the
                                     resolved-identity call graph)
   ├─ unit validity verdict (any Invalid → Invalid)
   ├─ entry resolution (top-level `main` → CallableSymbolId; 0/1/ambiguous)
   ├─ reachable closure (least fixed point over recorded edges)
   └─ diagnostics (typed, source-order deterministic)
   ↓
ProgramExecutionReadiness           (new; per engine descriptor)
   ├─ isValidProgramEntry(CanonicalCallableContract)
   ├─ ExecutionBinding lookup per reachable callable
   └─ readiness certificate (only when every fact is proven)
```

New types: program-status enums, closure/readiness result structs, entry
diagnostic kinds (`NoProgramEntry`, `EntrySignatureInvalid`,
`ReachableCallableIncomplete`, `ReachableRuntimeBindingMissing`, ...), an
engine-descriptor interface. Reused unchanged: every Step 233/235/236/237
artifact. NOT in Step 238 Production: the executor, the loader, the CLI —
the gap map (§21) shows they are separate subsystems; Step 238 Production
should land closure/entry/readiness only (mission §143), with one
structural addition: a minimal engine-descriptor seam so readiness can be
evaluated against "no engine" honestly.

## 21. Gap map to `dualj run file.duj` (verified)

| Capability | Status | Class | Candidate owner |
|---|---|---|---|
| File loader (bytes→string_view, encoding checks) | absent | YELLOW (small) | Step 241 |
| Filename/span identity in diagnostics | absent | YELLOW | Step 241 |
| Parser | production | GREEN | — |
| Lexical resolution | production | GREEN | — |
| Type evidence | production (explicit annotations) | GREEN | — |
| Control-flow analysis | production | GREEN | — |
| Callable contracts (formation) | production | GREEN | — |
| Program semantic closure | researched here | YELLOW (small, designed) | Step 238 Prod |
| Entry selection + predicate | researched here | YELLOW (small) | Step 238 Prod |
| Reachability | researched here | YELLOW (small) | Step 238 Prod |
| Readiness certificate | researched here | YELLOW | Step 238 Prod |
| **Value representation (concrete scalars/vectors)** | **absent** | **RED** | Step 239/240 |
| **Reference execution engine (evaluator)** | **absent** | **RED (major)** | Step 239 research → Step 240 production |
| Primitive arithmetic/comparison execution | absent (no evaluator) | RED (part of engine) | Step 240 |
| Call/branch/loop/assignment/cleanup execution | absent | RED (part of engine) | Step 240 |
| Runtime external bindings | absent | YELLOW-RED (avoidable for v0) | later |
| CLI `run`/`check` commands | absent | YELLOW (thin once above exist) | Step 241 |
| Diagnostics → file:line:col | partial (spans exist; no filename) | YELLOW | Step 241 |

## 22. Revised runnable-step estimate (evidence-based)

- Step 238 Production: program closure + entry + readiness (no executor).
- Step 239: reference execution research (value representation, evaluator
  architecture, cleanup runtime, differential-oracle role per
  IMPLEMENTATION_POLICY.md).
- Step 240: reference executor production.
- Step 241: loader + CLI integration → `dualj run file.duj`.

Estimate for FIRST RUNNABLE (mission §107 definition): **best Step 240,
likely Step 241, conservative Step 242.** A FREELY-WRITABLE core subset
(vectors, iteration, externals, richer diagnostics) is a later, separate
milestone (§155) — plausibly Step 243+. These are planning estimates, not
semantic freezes.

## 23. Finite sanity certificate

A temporary enumerator (`/tmp/step238_sanity.py`, not committed) modeled
unit validity, entry reachability (self-edges and cycles terminate),
closure, and readiness over the proposed rules, including an exhaustive
sweep proving no combination of Incomplete/Invalid/Unavailable/unbound
states upgrades to ready. Result: `SANITY_PASS cases=15`.

## 24. Adversarial matrix (mission §150)

| # | Case | Expected outcome | Authority |
|---|---|---|---|
| 1 | valid library unit, no entry | unit Valid; NotExecutable(NoEntry) | §7/§9 |
| 2 | zero entries in run mode | NoProgramEntry, not Invalid | §9 |
| 3 | exactly one valid entry | UniqueEntry; readiness proceeds | §9 |
| 4 | ambiguous entries | AmbiguousProgramEntry; never "first" | §9 (reserved) |
| 5 | invalid entry signature (params/borrowed result) | EntrySignatureInvalid | §10 |
| 6 | entry contract incomplete | ClosureIncomplete | §7 |
| 7 | entry AlwaysDiverges | executable; never-terminates classification | §10 |
| 8 | entry MayDiverge | readiness unaffected | §10 |
| 9 | entry borrowed result | EntrySignatureInvalid (no boundary root) | §10 |
| 10 | entry owned result | boundary adopts + disposes + cleans once | §11 |
| 11 | reachable helper complete | closure holds | §13 |
| 12 | reachable helper incomplete | Ready = no | §14 |
| 13 | unreachable helper incomplete | unit valid, readiness unaffected | §14 |
| 14 | unreachable helper invalid | unit Invalid | §14 |
| 15 | reachable external, contract only | Closed=yes, Ready=no | §12 |
| 16 | unreachable external, no binding | unaffected | §12 |
| 17 | direct recursion reachable | closure ok (self-edge); execution needs engine support | §13 |
| 18 | mutual recursion | Unavailable; graph never solves it | §13 |
| 19 | forward reference | lexically unresolved; Incomplete, unit not Invalid per se | Step 233/§14 |
| 20 | unknown callable reachable | Incomplete → Ready = no | §14 |
| 21 | unknown callable unreachable | unit valid | §14 |
| 22 | duplicate spelling, nested scopes | distinct symbols; no merge | Step 233/237 |
| 23 | entry selected by raw string | forbidden; resolution only | §9 |
| 24 | no entry → choose first function | forbidden | §9 |
| 25 | loader rewrites `\\psi` | forbidden; exact bytes | §17 |
| 26 | invalid UTF-8 | loader InvalidSourceEncoding | §17 |
| 27 | CRLF source | tolerated (column skew YELLOW) | §17 |
| 28 | non-`.duj` extension | tool convention only; parser independent | §17 |
| 29 | file not found | loader FileNotFound | §17 |
| 30 | semantically valid, executor absent | Closed=yes, Ready=no | §12/§4 |
| 31 | engine supports subset only | per-feature binding gate | §12 |
| 32 | unsupported feature unreachable | readiness unaffected | §14 |
| 33 | unsupported feature reachable | Ready = no, named gate | §14 |
| 34 | policy changes entry | forbidden | §25 |
| 35 | backend changes contract | forbidden | §25 |
| 36 | result discarded without cleanup | forbidden; disposition order §11 | §11 |
| 37 | teardown bypasses cleanup | forbidden | §11 |
| 38 | diagnostics order from hash order | forbidden; source/span order | §26 |
| 39 | fixtures counted as runnable | forbidden | §4 |
| 40 | contract confused with implementation | forbidden | §12 |

## 25. Firewalls reaffirmed

Policy never selects entries, alters contracts, or skips reachable invalid
functions; backends never feed source semantics; representation lanes never
change closure/readiness; execution modes never change language semantics;
the interpreter (when it exists) is an implementation of semantics, never
their authority (§58); program layer never duplicates function-level
authorities (no MainFunctionContract, no second call graph semantics);
Contract Core V0 schema/encoding untouched and still PRE-FREEZE — program
facts live in the program layer, not in callable contracts (§145).

## 26. Diagnostic aggregation and ordering

Aggregation reuses existing per-phase diagnostics plus typed program-level
kinds (§89 list adopted with repo-style naming). Ordering: existing
phase-then-source-order behavior is inherited; the closure/readiness layer
emits in CallableSymbolId order (sequential, deterministic) and never in
hash/traversal order (§87/§103). Collection, not fail-fast, matches current
frontend behavior (§88).

## 27. Answers to the central questions

1. **Valid vs executable**: validity is unit-wide legality (no contradiction
   anywhere); executability additionally requires a selected valid entry, a
   complete reachable semantic closure, and an execution binding for every
   reachable callable on a chosen engine (§7).
2. **Entry authority**: the entry is the unique top-level function resolved
   by ordinary Step 233 lexical resolution under the language naming
   convention `main`; the authority fact is the resolved `CallableSymbolId`
   plus the formation-complete canonical contract — never a raw string, a
   first-function fallback, or a harness choice (§9).
3. **Closure completeness**: when the least fixed point of resolved call
   edges from the entry contains only Complete formation records and
   complete external declarations (§7/§13).
4. **Contract ≠ executable**: a contract certifies WHAT a callable does;
   execution needs an implementation binding for a chosen engine —
   source-defined bodies need engine feature support, externals need a
   runtime binding keyed by resolved external identity; neither exists
   today (§4/§12).
5. **Unused unsupported features**: semantic invalidity is unit-wide and
   blocks everything; execution incapability is entry-relative and blocks
   only readiness when reachable (§14).
6. **Final disposition**: the program boundary adopts the entry's owned
   result through the ordinary Step 230 handoff, disposes of it (host
   rendering for supported scalars), drains all cleanup in semantic order,
   and only then terminates — the OS is never the cleanup authority (§11).
7. **Remaining subsystems to `dualj run file.duj`**: program closure/entry/
   readiness (Step 238 Production), value representation + reference
   evaluator (Step 239 research, Step 240 production), loader + CLI
   (Step 241). Best Step 240, likely Step 241, conservative Step 242 (§22).

## 28. Frozen candidate rules (gate summary)

GREEN: three-layer status model; entry convention + resolved identity;
entry predicate (zero-arg, Owned Unit/scalar result, any completion);
program-boundary disposition order; static closed call graph over resolved
identities; unit-wide invalidity vs entry-relative incapability;
contract≠implementation; single-file v0 scope; exact-byte loader rule;
first runnable subset; check/run threshold separation; no optimistic
execution anywhere; no schema change.

YELLOW (allowed, bounded): exact CLI spellings (`duj run` vs alternatives);
exact entry-surface evolution (command-selected entry, package entry);
UTF-8/BOM as a newly-introduced loader rule (candidate, not retrofit);
CRLF column fidelity; filename-in-diagnostics plumbing; loader size limits;
`for`/vectors/recursion-surface timing; module system; args/Text; FFI;
GPU/native backends; full process exit-code semantics; `!` lexer suffix;
public/Consume source punctuation.

RED (checked, none present): parser-success = readiness; contract =
implementation; string/first-function entry; unchecked unreachable code;
silent no-op of unsupported features; OS-teardown cleanup; policy/backend
authority; fixtures-as-runnable; fake print; fake Unit for divergence;
module system for one file; top-level execution semantics; optimistic
runtime bindings.

## 29. Baselines after research

Re-run after writing this document: all seven targets PASS with identical
counts (formation 2393, invocation 1342, lexical 1114, quantity 4068,
control-flow 1856, result-producer 307, semantics pass). Research doc
touches no production code.

## 30. Gate verdict

Every §161 criterion is frozen: validity/closure/readiness split; entry
identity and selection direction; entry contract predicate; reachable
closure; unit-wide invalidity; unreachable unsupported-feature rule;
implementation-availability distinction; external binding distinction;
program completion and cleanup boundary; loader spelling rule; single-file
scope; first runnable subset; full feature matrix; execution reality audit;
production architecture; runnable milestone definition; revised estimate;
no production changes; baselines unchanged.

**Step 238 Research: PASS / FROZEN. Step 238 Production Gate: OPEN**
(for closure/entry/readiness only — the executor is Step 239/240 scope).
