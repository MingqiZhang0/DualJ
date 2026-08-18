# Step 238-A — Program Entry Authority, Compilation-Unit Validity Classification, and Entry Termination Contract Amendment

> **Historical research record — Historical Syntax Epoch: pre-0.0.1.**
> Code examples in this document may use pre-0.0.1 surface syntax (for
> example colon-typed `name : Type` declarations or the `result`-era
> handler spelling) and are **not** current executable DualJ authority.
> The current 0.0.1 language surface is defined by the DLR under
> `language-reference/source/docs/`.

Status: NORMATIVE AMENDMENT (research only; no production code changed).
This document normatively supersedes the identified statements of
`STEP_238_WHOLE_SOURCE_PROGRAM_SEMANTIC_CLOSURE_EXECUTION_READINESS_CONSTITUTION.md`
(commit `d0e07b7`). Where no conflict is listed below, Step 238 remains in
force. Step 238 + Step 238-A together form the frozen research baseline.

## 1. Repository reality and baselines

- Branch `feat/duj-dialect-bootstrap`, starting HEAD `d0e07b71...` ("document
  source program execution readiness constitution") — the Step 238 research
  commit exists and is preserved unedited for the audit chain.
- Six user-owned untracked docs untouched.
- Baselines before (all PASS): formation 2393/7 fixtures; invocation 1342;
  lexical 1114; quantity 4068; control-flow 1856; source-results
  (syntax 12, result-producer 307); semantics
  `RESULT_PROJECTION_INTEGRATION_PASS`.

## 2. Imported Step 223 authority

The mission imports the Step 223 Function Return / Tail Expression / Unit /
Never / Entry Point Constitution as valid prior authority even though no
tracked Step 223 document exists in this repository (tracked research
documents begin at Step 231; the pre-231 traceability gap is inherited
YELLOW, as in earlier steps). Authority order for this amendment: frozen
constitutional core > frozen normative research (Step 223) > blueprints >
syntax drafts > implementation details. Step 238 (commit `d0e07b7`) was
never finally accepted as frozen, so on every conflict below the earlier
frozen authority wins.

Imported rules (verbatim substance): executable entry is chosen by an
executable product/package configuration selecting an ordinary callable
(6A); `main` is only a tool default-selection convention and the final
authority is the resolved callable identity (6B); the entry is an ordinary
callable with an ordinary CanonicalCallableContract — no MainFunctionContract
(6C); a real boundary (extern/FFI/executable entry) requires an explicit
return contract — body-inferred result types do not qualify (6D); initial
MVM entry constraints: root-level, monomorphic, no capture, no source
parameters, OS ABI adaptation belongs to a future startup shim (6E); the
termination result is a small sealed runtime-controlled contract —
initially Unit and Never, future ExitCode/Result forms deferred to a
Process/Runtime gate (6F); panic/structured fatal termination is a distinct
channel from normal results and from divergence, and is never hardcoded to
exit(1) (6G); a Never-contracted entry that never returns normally is a
legal executable program (6H).

## 3. Retraction

Step 238 §6 claimed "no frozen program-entry authority exists". That claim
is RETRACTED / SUPERSEDED: Step 223 established entry authority; the Step
238 audit searched only the tracked repository and incorrectly generalized
from its absence. The audit's *repository* findings (no loader, no executor,
no CLI in code) remain accurate; its authority conclusion does not.

## 4. Correction table (mission §73)

| Original Step 238 statement | Conflict | Prior authority | Corrected rule | Production consequence |
|---|---|---|---|---|
| §9: v0 entry = unique top-level `main` by naming convention (option A) | Makes a spelling the language-level entry rule | Step 223 6A/6B | Entry authority is executable/tool selection; `main` is only a tool default-selection policy resolved through ordinary declaration resolution | Entry analysis takes a typed selection request; no `name == "main"` semantic test anywhere |
| §10: `isValidProgramEntry(contract)` accepts any Owned Unit-or-scalar result | Canonical contract lacks declaration provenance; arbitrary scalars are not termination values | Step 223 6D/6F | Entry eligibility reads selection + source declaration evidence + canonical contract + sealed termination acceptance | Eligibility predicate consumes `FunctionResultExpectation` provenance; scalar entry results rejected |
| §10/§18: `Int64/Float64/Bool` entry results allowed; host renders scalar | Implementation convenience leaking into the language boundary | Step 223 6F | Termination acceptance is sealed and runtime-controlled; v0 implemented minimum is Unit; Never reserved | No scalar termination results; host renders "completed successfully" style status, not values |
| §7/§14: `UnitValid ⇔ parse/lexical clean ∧ no formation record Invalid`; adversarial rows 19–21 call unreachable unresolved references "unit valid" | Internal contradiction: a formation state enum cannot classify source validity; closed single-file v0 unresolved names are source errors | Step 233 (declaration-before-use, no retroactive repair); Step 223 boundary discipline | Unit validity aggregates typed diagnostic *reasons*: source errors are Invalid anywhere; recognized-but-unimplemented semantics are AnalysisUnavailable | Program aggregation reads diagnostic provenance, not `FormationState` alone |
| §11: `ProgramCompletion = Normal | Diverged`, "no runtime error model" | Deletes the frozen fatal channel | Step 223 6G | Three channels: Normal / StructuredFatal / Diverged; fatal has its own cleanup path; OS exit mapping deferred | Termination model keeps a typed StructuredFatal channel even though current source/runtime support is ABSENT |

## 5. Entry authority correction (FROZEN candidate, GREEN)

Entry selection is a two-stage model:

```
EntrySelectionPolicy            (product config / explicit tool selection /
                                 DefaultRootMain tool policy)
        ↓ produces a selection candidate (a lexical path/root name)
EntryResolver                   (ordinary Step 233 declaration resolution)
        ↓
CallableSymbolId                (the only downstream entry identity)
```

- A function named `main` is not intrinsically an entry: entry-ness is a
  product/selection fact, not a callable-intrinsic property. The same
  ordinary function may be an entry in one product and a plain library
  function in another (mission §81).
- Tool default: when a run invocation carries no explicit selector, the tool
  may default-select the root-level name `main` and resolve it normally.
  This is tool policy; the language never special-cases the spelling
  (mission §46/§47/§98). Exact CLI spelling remains YELLOW.
- Multiple future product entries (`App.main`, `Compiler.main`) stay legal
  because the architecture never relies on a globally unique magic name
  (§48). The single-file v0 scope from Step 238 is unchanged; no package
  system is implemented or designed here — the analysis merely accepts a
  typed selection input (§8/§75).

## 6. Entry declaration provenance and eligibility (FROZEN candidate, GREEN)

Repository reality: explicit-return provenance already exists and is
preserved — `SourceSyntaxNode.resultType` (`std::optional`) becomes
`FunctionResultExpectation{Infer|Explicit}` (`FunctionSemantics.h:117-131`),
carried through `SourceFunctionResultAnalysis.expectation`. No new field is
needed; the eligibility validator reads this declaration evidence
(mission §12/§82).

```
EntryEligible(selection, declarationEvidence, canonicalContract) ⇔
    selection resolved to a CallableSymbolId
  ∧ root-level declaration
  ∧ monomorphic under current MVM
  ∧ no capture
  ∧ zero source parameters
  ∧ declarationEvidence.resultExpectation.kind == Explicit   (Step 223 6D)
  ∧ termination result accepted by the sealed runtime termination contract
  ∧ canonical contract complete
```

Mandatory consequences:

- `function main() \n () \n end` (inferred Unit) is a legal ordinary
  function but NOT an eligible executable entry:
  `ExplicitReturnContractRequired`. Inference, however complete, is not a
  boundary declaration.
- `function main() -> Unit ... end` with the current real spelling
  (`-> Unit`, verified parser-legal and used by Step 237 fixtures) is the
  first-runnable eligible form, all else passing.
- `-> Float64` / `-> Int64` / `-> Bool` entry declarations are rejected
  (`EntryTerminationContractUnsupported`) even though the CLI could print
  them easily: printability is not a termination contract (§100 answer).
- Never: the current type/result pipeline does not represent Never
  (`FunctionSemantics.h:76`: "Divergence / future Never is not represented
  here"). Semantic authority reserves Never as a valid termination contract
  (Step 223 6H); implementation availability is NO. A `-> Unit` entry whose
  body always diverges (completion AlwaysDiverges) and a future explicit
  `-> Never` entry share completion evidence but differ in declaration
  provenance and termination contract; they are not collapsed (§54).
- A Borrowed entry result remains ineligible (no caller-retained root at
  the program boundary — Step 238 §10 retained).

## 7. Termination contract correction (FROZEN candidate, GREEN)

```
ProgramTermination =
    Normal(TerminationValue)      value accepted by the sealed boundary
  | StructuredFatal               distinct typed channel; payload deferred
  | Diverged                      no termination event
```

- Sealed runtime-controlled acceptance: v0 implemented minimum = Unit;
  Never conceptually reserved per Step 223 with implementation availability
  NO. ExitCode / Result<(), E> / process-status mappings are deferred to a
  future Process/Runtime gate (6F, §76).
- StructuredFatal is neither a normal result nor divergence and is never
  equated with `exit(1)` (6G). Its program-boundary path requires active
  semantic cleanup before the runtime/process fatal boundary; OS teardown
  is not a cleanup substitute (§38/§63). Current implementation reality:
  no panic/fatal syntax or runtime exists in the source pipeline — the
  channel is preserved in the constitution with support status ABSENT
  (§37).
- Divergence: no termination event; not a fatal exit (§40/§85).
- Normal first-runnable order (refines Step 238 §11 only in the result
  rule): entry → boundary staging handoff → Unit termination acceptance →
  cleanup drains → tool observes success → teardown.

## 8. Unit-validity correction (FROZEN candidate, GREEN)

`FormationState::Incomplete` is not a program verdict. Program aggregation
reads typed diagnostic reasons:

```
CompilationUnitCheckStatus =
    Valid                  all declarations clean
  | Invalid                any source-level contradiction/error, anywhere,
                           reachability-blind
  | AnalysisUnavailable    no error found, but some semantics are
                           recognized-and-unimplemented
```

Diagnostic classification table (mission §56):

| Diagnostic / reason | Program class | Unit Valid? | Reachability-sensitive? | Execution-sensitive? | Why |
|---|---|---|---|---|---|
| ParseError | Invalid | no | no | no | structural source error |
| UnknownIdentifier | Invalid | no | no | no | closed single-file v0: no link-time resolution exists |
| UnknownCallable | Invalid | no | no | no | same; a typo is not a capability gap |
| ForwardReferenceUnresolved | Invalid | no | no | no | Step 233: no retroactive repair |
| DuplicateBinding | Invalid | no | no | no | lexical law |
| MissingParameterType | Invalid | no | no | no | mandatory v0 declaration evidence absent (Step 237 §3 audit) |
| InvalidOperandType | Invalid | no | no | no | semantic contradiction |
| ContractViolation | Invalid | no | no | no | body contradicts declaration |
| OwnershipViolation | Invalid | no | no | no | ownership cannot appear from thin air |
| CaptureSemanticsUnavailable | AnalysisUnavailable | no certificate | readiness-blocking if reachable | no | recognized, not implemented |
| MutualRecursionUnavailable | AnalysisUnavailable | no certificate | readiness-blocking if reachable | no | deferred solver, not user error |
| QuantityElementSemanticsUnavailable | AnalysisUnavailable | no certificate | readiness-blocking if reachable | no | recognized, not implemented |
| RuntimeBindingMissing (external) | (unit unaffected) | yes | yes | yes | contract ≠ implementation |
| EngineFeatureUnsupported | (unit unaffected) | yes | yes | yes | semantics complete, engine gap |
| NoEntrySelection | NotExecutable | yes (unit) | n/a | run only | valid library unit |
| EntrySelectionNotFound | NotExecutable | yes (unit) | n/a | run only | selector resolved to nothing |
| EntrySignatureInvalid | NotExecutable | yes (unit) | n/a | run only | entry predicate failure |
| ExplicitReturnRequired | NotExecutable | yes (unit) | n/a | run only | Step 223 6D |
| UnsupportedTerminationResult | NotExecutable | yes (unit) | n/a | run only | sealed boundary rejection |

Updated status interaction: `Ready(e, G)` requires `UnitCheckStatus ==
Valid` — AnalysisUnavailable never silently upgrades to ready (§29/§31),
and Invalid anywhere blocks the unit even when the broken function is
unreachable (§30/§58). Execution-engine gaps remain engine- and
reachability-relative (§27/§32/§60 retained from Step 238). Semantic
unavailability (compiler does not know the semantics) and execution
unavailability (engine does not implement known semantics) are two
different layers (§28/§103).

## 9. Updated formal model (mission §61)

```
UStatus(P) ∈ {Valid, Invalid, AnalysisUnavailable}      (reason-aggregated, §8)

S = EntrySelectionRequest                               (product/tool/default)
resolve(S, P) → NoSelection | UnresolvedSelection | EntrySymbol(e)

EntryEligible(e) ⇔ root-level ∧ monomorphic ∧ no capture ∧ zero params
                 ∧ ExplicitReturnProvenance(e)
                 ∧ TerminationAccepted(resultContract(e))
                 ∧ ContractComplete(e)

Reach(e)  = least fixed point of resolved call edges    (Step 238 §13 retained)
Closed(e) ⇔ all reachable contracts complete

Ready(e, G) ⇔ UStatus(P) = Valid ∧ EntrySymbol(e) ∧ EntryEligible(e)
            ∧ Closed(e) ∧ ∀f ∈ Reach(e): ImplementationAvailable(f, G)
```

## 10. Updated first runnable subset and demos (mission §64–66)

Subset itself unchanged from Step 238 §19 (single file, typed functions,
scalar computation, `if/while`, variables, `return/discard`, internal
calls, quantity identifiers). Changed: the entry is selected by tool policy
(default may try root `main`), must carry an explicit accepted termination
contract, and the first concrete normal termination result is Unit — never
an arbitrary scalar.

Verified parse-legal demo candidates (spelling checked against the current
parser; `-> Unit` is the real explicit Unit spelling used by Step 237
fixtures):

```duj
function main() -> Unit
    ()
end
```

```duj
function square(x : Float64) -> Float64
    x * x
end

function main() -> Unit
    discard square(5.0)
end
```

The second demo depends on the production discardability authority: the
current production default (`ConservativeSourceDiscardabilityAuthority`)
answers Unknown, so first-runnable production must define the real discard
authority for owned scalar results — recorded as a first-runnable gap
(YELLOW, small). Observability without a scalar result: the host tool
reports normal-completion success/status; no print builtin, no IO, no
scalar termination shortcut (§18/§66/§77/§78).

## 11. Step 238 section-by-section disposition (mission §87)

UNCHANGED: §1–§5 (reality, pipeline, loader/executor/CLI audits), §7's
three-layer framing (refined, see below), §12 (contract ≠ implementation),
§13 (resolved-identity reachability), §14's engine-gap rule only (rest
superseded), §15 (check/run/build thresholds), §16 (single-file), §17
(loader contract), §18 (feature matrix), §20 blueprint shape (extended with
selection input and reason aggregation), §21 gap map (one addition, §12
here), §22 estimate (unchanged, see §12 here), §23 sanity, §24 rows not
listed below, §25 firewalls, §26 diagnostic ordering, §28 GREEN items not
conflicting, §29–§30.

SUPERSEDED: §3's claim "no frozen program-entry authority" (retracted, §3
here); §9 entry selection (replaced by §5 here); §10 entry predicate
(replaced by §6 here); §11 `Normal|Diverged` completion and scalar-result
disposition (replaced by §7 here); §7/§8 formal model and status machine
(replaced by §8/§9 here); §14's Incomplete/Invalid aggregation (replaced by
§8 here); §18 "FR?" entry row and §19 subset's entry/result parts (replaced
by §10 here); §24 adversarial rows 2–5, 7–10, 19–21, 36 (superseded by §13
here); §27 answers #2, #5, #6 (replaced by §14 here); §28's
entry/termination GREEN items (restated here).

CLARIFIED: §7's three layers survive but the bottom layer is reason-based,
not enum-based; §13's graph is unchanged but edges feeding from an Invalid
unit cannot produce a Valid certificate; the reference-executor RED gap and
Step 241 estimate stand.

## 12. Updated gap map and roadmap (mission §67)

Gap map changes vs Step 238 §21: add "production discardability authority
for owned scalar results" (YELLOW, small, first-runnable blocker for
computing demos); entry resolution gains the selection-request input
(still YELLOW, small); termination acceptance boundary is a small runtime
contract (YELLOW). No gap becomes larger; the executor remains the RED
major gap. Roadmap unchanged: Step 238 Production (closure + selection +
eligibility + readiness) → Step 239 reference execution research → Step 240
executor production → Step 241 loader + CLI; likely first runnable remains
Step 241 (best 240, conservative 242). The amendment tightens definitions
without moving the estimate.

## 13. Adversarial matrix (mission §72)

| # | Case | Expected | Authority | Status |
|---|---|---|---|---|
| 1 | explicit product-selected non-`main` entry | eligible if predicate passes | Step 223 6A | GREEN |
| 2 | tool default root `main` | resolves via Step 233 → symbol | 6B/§5 | GREEN |
| 3 | `main` exists, no executable selection | ordinary function; NotExecutable(NoEntrySelection) | §5 | GREEN |
| 4 | explicit selector resolves non-`main` | entry = that symbol | §5 | GREEN |
| 5 | selector unresolved | UnresolvedSelection; never first-function fallback | §9 | GREEN |
| 6 | raw string as semantic identity | forbidden | §5 | GREEN |
| 7 | multiple future product entries | legal; symbols distinct | §5 | GREEN |
| 8 | nested `main` as entry | ineligible (root-level required) | 6E/§6 | GREEN |
| 9 | captured entry | ineligible (no capture) | 6E/§6 | GREEN |
| 10 | parameterized entry | ineligible (zero source parameters) | 6E/§6 | GREEN |
| 11 | inferred-Unit entry | ineligible (ExplicitReturnRequired) | 6D/§6 | GREEN |
| 12 | explicit Unit entry | eligible (first-runnable result) | §6/§7 | GREEN |
| 13 | explicit Float64 entry | UnsupportedTerminationResult | 6F/§7 | GREEN |
| 14 | explicit Int64 entry | UnsupportedTerminationResult | 6F/§7 | GREEN |
| 15 | explicit Bool entry | UnsupportedTerminationResult | 6F/§7 | GREEN |
| 16 | explicit Never entry | conceptually eligible; implementation ABSENT | 6H/§6 | GREEN (spec) / YELLOW (impl) |
| 17 | AlwaysDiverges, `-> Unit` declared | legal executable candidate (Unit contract) | §6/§54 | GREEN |
| 18 | AlwaysDiverges, `-> Never` declared | distinct provenance; not collapsed | §54 | GREEN |
| 19 | borrowed entry result | ineligible (no boundary root) | Step 238 §10 | GREEN |
| 20 | missing return declaration provenance | ineligible | 6D | GREEN |
| 21 | unknown callable reachable | unit Invalid | §8 | GREEN |
| 22 | unknown callable unreachable | unit Invalid | §8/§22 | GREEN |
| 23 | forward reference reachable | unit Invalid | §8/§23 | GREEN |
| 24 | forward reference unreachable | unit Invalid | §8/§23 | GREEN |
| 25 | unknown identifier in unused function | unit Invalid | §8/§24 | GREEN |
| 26 | missing parameter type in unused function | unit Invalid | §8/§25 | GREEN |
| 27 | contract violation in unused function | unit Invalid | §8 | GREEN |
| 28 | semantic capability gap reachable | AnalysisUnavailable → not ready | §8/§28 | GREEN |
| 29 | semantic capability gap unreachable | AnalysisUnavailable; no Valid certificate; not ready | §8/§31 | GREEN |
| 30 | engine-unsupported feature reachable | unit Valid; Ready = no | §27 | GREEN |
| 31 | engine-unsupported feature unreachable | unit Valid; readiness unaffected | §27/§32 | GREEN |
| 32 | external runtime binding missing reachable | Closed=yes, Ready=no | Step 238 §12 | GREEN |
| 33 | external runtime binding missing unreachable | unaffected | Step 238 §12 | GREEN |
| 34 | Normal Unit termination | Normal(Unit) channel | §7 | GREEN |
| 35 | StructuredFatal | own channel + fatal cleanup | 6G/§7 | GREEN |
| 36 | Divergence | no termination event | §7 | GREEN |
| 37 | panic collapsed into Divergence | forbidden | 6G | GREEN |
| 38 | panic mapped to exit(1) | forbidden | 6G | GREEN |
| 39 | OS teardown as fatal cleanup | forbidden | §7 | GREEN |
| 40 | host renders scalar to justify acceptance | forbidden | §7/§100 | GREEN |
| 41 | policy changes entry selection semantics | forbidden | Step 238 §25 | GREEN |
| 42 | backend changes entry semantics | forbidden | Step 238 §25 | GREEN |
| 43 | default `main` becomes language magic | forbidden | §5 | GREEN |
| 44 | formation Incomplete alone = Valid | forbidden (reason aggregation) | §8 | GREEN |
| 45 | AnalysisUnavailable = Valid | forbidden | §8 | GREEN |
| 46 | source Invalid as reachable-only | forbidden | §8/§30 | GREEN |
| 47 | Contract Core schema changed | forbidden; untouched | §80 | GREEN |
| 48 | original Step 238 silently edited | forbidden; this amendment instead | §4 mission | GREEN |

## 14. Answers to the central questions

1. A function named `main` is only a declaration with a conventional
   spelling; entry-ness is a selection fact owned by the executable
   product/tool layer, and the identity that matters downstream is the
   resolved `CallableSymbolId` (§5).
2. `dualj run file.duj` stays ergonomic because the *tool* default-selects
   the root name `main` and resolves it ordinarily; the language semantics
   never mention the spelling, and an explicit selector or product config
   can choose any other callable without changing language semantics (§5).
3. An inferred-Unit function lacks boundary declaration provenance: Step
   223 6D requires an explicit return contract at real boundaries, and the
   canonical contract deliberately does not record whether its result type
   was declared or inferred — that provenance lives in declaration evidence
   (`FunctionResultExpectation`) and the entry validator reads it there
   (§6).
4. `main() -> Float64` fails because termination acceptance is a sealed,
   runtime-controlled contract — not "whatever the CLI can print". Host
   rendering is tool UX; the language boundary accepts only registered
   termination values (v0: Unit; Never reserved) (§7).
5. `FormationState::Incomplete` records *that* evidence is missing, not
   *why*: `UnknownCallable` in closed single-file v0 is a source error
   (Invalid), while `CaptureSemanticsUnavailable` is a compiler capability
   boundary (AnalysisUnavailable). One enum cannot carry both; program
   aggregation reads typed reasons (§8).
6. An unused function's unresolved identifier is still a source error in
   the current closed single-file world: there is no import/link layer that
   could resolve it later, and Step 233 forbids retroactive repair.
   Reachability gates execution readiness, never source validity (§8).
7. Semantic-analysis unavailability means the compiler cannot certify the
   semantics at all (no Valid certificate); execution-engine
   unavailability means semantics are certified but a chosen engine cannot
   run them (unit Valid, readiness reachability-relative). Collapsing them
   would either condemn valid programs or certify unanalyzed ones (§8).
8. Normal Unit termination produces a boundary value with disposition and
   cleanup; divergence has no termination event at all; structured fatal is
   an abrupt terminating channel with its own cleanup path and a deferred
   OS mapping. Three different program-boundary behaviors, three typed
   channels (§7).

## 15. Finite sanity certificate

A temporary enumerator (`/tmp/step238a_sanity.py`, not committed) models
reason-aggregated unit status, entry eligibility with explicit-return
provenance, sealed termination acceptance (Unit accepted, Float64/Int64/
Bool rejected, Never reserved), readiness aggregation, and the three
termination channels, with an exhaustive sweep proving no missing fact
upgrades to ready. Result: `SANITY_PASS cases=25`.

## 16. GREEN / YELLOW / RED

GREEN (frozen by this amendment): entry authority = selection → resolution
→ symbol; `main` as tool default only; explicit-return provenance required
and already available (`FunctionResultExpectation`); sealed termination
boundary with v0 Unit minimum and Never reserved; scalar termination
rejected; three termination channels; reason-based unit classification;
AnalysisUnavailable vs Invalid vs engine-gap separation; readiness requires
Valid; no schema change; no new syntax; no package system.

YELLOW (allowed, bounded): exact CLI/selection surface; package/product
config format; ExitCode/Result termination extensions; fatal payload and OS
mapping; Never source representation; production discardability authority
for owned scalar results; Never entry execution support.

RED (checked, none present): magic main; scalar termination shortcut;
inferred-result entry; string identity; unreachable-error-is-valid;
AnalysisUnavailable-as-Valid; fatal-as-divergence; panic-as-exit(1);
OS-teardown cleanup; entry fields in callable contracts; package syntax;
production edits to paper over the conflict.

## 17. Baselines after

All seven targets re-run PASS with identical counts (formation 2393,
invocation 1342, lexical 1114, quantity 4068, control-flow 1856,
result-producer 307, semantics pass). No production code changed.

## 18. Gate verdict

All mission §92 GO criteria are met. **Step 238-A: PASS / FROZEN. Step 238
Research: PASS / FROZEN as amended. Step 238 Production Gate: OPEN.**
