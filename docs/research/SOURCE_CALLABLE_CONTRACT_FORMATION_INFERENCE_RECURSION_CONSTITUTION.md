# Step 237 — Source Callable Contract Formation, Declaration/Inference Boundary, and Provisional Recursive Contract Constitution

Status: RESEARCH ONLY. No production code changed by this document.
Scope question: when the compiler first sees a source-defined `.duj` function, what exactly entitles it to create a `CanonicalCallableContract` — and what is it forbidden to guess?

## 1. Repository reality

- Working tree: `/home/mingqi-zhang/dev/projects/DualJ`, branch `feat/duj-dialect-bootstrap`.
- Starting HEAD: `3cb9cc80b49027f04d1f3df8bf1bd1e4f28c4544` ("finalize Step 236 callable contract and pre-freeze schema rules") — matches the expected frozen baseline.
- Six user-owned untracked documents under `docs/` remain untouched, unstaged, uncommitted (user-file firewall).
- Baselines before research: `check-dualj-callable-invocation`, `check-dualj-source-control-flow`, `check-dualj-source-results`, `check-dualj-semantics` — all PASS (assertion counts recorded in the final report).

## 2. Prior authority inventory

Tracked research records read in full: Step 231 (result discipline), Step 232 (source result producer), Step 233 research + implementation (lexical resolution), Step 234 (quantity symbols, skimmed), Step 235 research + implementation (control-flow abstract state), Step 236 constitution + production record, Step 236-B (pre-freeze schema finalization). Steps 225–230 have no tracked standalone documents in this repository; their frozen content survives only as (a) the headers under `include/DualJ/Semantics/`, and (b) citations inside Steps 231–236-B. Where this document needs Step 225/227/229/230 content it cites the surviving artifact, never a reconstructed memory. Step 236 §3 already marks the missing standalone documents YELLOW (traceability, not semantics); this document inherits that YELLOW and adds nothing to it.

Real source read in full: `PublicContract.h`, `CanonicalCallableContract.h`, `ContractProjection.h`, `ContractProjectionReadiness.h`, `ContractProjectionOrigin.h`, `PublicContractOrigin.h`, `PublicContractSerialization.h`, `PublicContractExplain.h`, `FunctionSemantics.h`, `FunctionBoundaryAnalysis.h`, `FunctionBoundaryAccessAnalysis.h`, `FunctionBodySummary.h`, `ParameterAccessAnalysis.h`, `CallerVisibleParameterAttribution.h`, `FunctionCompletionAnalysis.h`, `FunctionResultEvidence.h`, `FunctionResultLifetimeProvenance.h`, `FunctionResultProjectionBridge.h`, `FunctionResultTypeChecking.h`, `FunctionNumericContractComposition.h`, `NumericContractAnalysis.h`, `OwnedFunctionResultStaging.h`, `ResultAnalysis.h`, and the full Source layer (`SourceSyntax`, `SourceLexicalResolution`, `SourceControlFlowAnalysis`, `SourceResultProducer`, `CallableInvocation`) including how tests inject contracts.

## 3. Current local-call contract gap (verified against source, not memory)

Today a source-level internal call obtains its callee contract exactly one way: a test or embedder hand-builds a `semantics::CanonicalCallableContract`, looks up the callee's `CallableSymbolId` from lexical resolution, and injects the pair into `SourceSemanticAuthorities::canonicalInternalCallables` (`include/DualJ/Source/SourceResultProducer.h:241`). `SourceCanonicalCallableAuthority::resolveInternal` (`lib/DualJ/Source/SourceResultProducer.cpp:55`) and `ResultProducerFlowAuthority::resolveInternal` (same file, line 116) look up that table; on a miss the call is `CallableResolutionStatus::EffectUnavailable` with the message "internal callable has no complete provisional contract". No production pass derives a contract from a source declaration or body. Concretely verified gaps:

1. `SourceResultProducer` computes a complete `semantics::FunctionResultEvidence` per function (ownership, relation, lifetime, completion observations) but never assembles a contract from it and never feeds it back into call resolution.
2. Nothing in the body-analysis pipeline ever produces `BoundaryOwnership::OwnershipTransferred` or `AccessPermission::Mutate` for a parameter; the parser emits `FunctionParameterEntryDisposition::Borrow` only. Those axes exist only in hand-written injected contracts.
3. `analyzeSourceControlFlow` iterates only top-level root functions; nested callables get lexical and result analysis but no control-flow facts, so nested-function contract formation currently lacks flow evidence.
4. There is no public/private/export visibility notion anywhere in the source layer; there is no module system; there is no contract table owned by the pipeline — the "registry" is caller-supplied spans.
5. There is no recursion handling, cycle detection, provisional-contract type, or in-progress marker anywhere. Direct self-calls resolve lexically (Step 233 declares the `FunctionSymbol` before visiting the body) and then fail with `EffectUnavailable`.
6. The source lexer has no `!` suffix: a bare `!` is `SourceTokenKind::Unknown` plus an `UnknownCharacter` diagnostic. Julia-style `normalize!` is currently a syntax error, and remains a naming-convention question only.
7. The result-bearing projection bridge (`FunctionResultProjectionBridge.h`) maps AllDiverging to `ContractProjectionFailureKind::NotRepresentable` even though canonical CCIR can name `AlwaysDiverges` — a representational boundary of that bridge, not a semantic gap in CCIR.

## 4. Canonical authority decision

FROZEN (reaffirmed, not redesigned): `semantics::CanonicalCallableContract` is the sole callable semantic authority. Step 237 adds no `SourceFunctionEffectSummary`, `LocalCallEffect`, `InferredCallContract`, `RecursiveContract`, `PublicContract`, or `LocalContract` species. Formation is a function from declaration evidence and body evidence into the existing projection machinery (`FunctionContractProjectionInputView` → `projectInferredCanonicalFunctionContract` / `projectCanonicalFunctionContractWithResultEvidence`) followed by assembly of the typed bridge facts (`parameterTypes`, `resultType`, `resultTransfer`) into the owning `CanonicalCallableContract`. Any intermediate summary is evidence only and must validate/project into the canonical contract before any call site may consume it. `ContractOrigin { Explicit, Inferred, TypeDerived, ExternalAsserted }` already exists as the provenance vocabulary and remains diagnostic-only: it must never enter serialization, fingerprint, caller legality, compatibility, or backend authorization.

## 5. Contract formation model

Notation reuses existing repository objects; only three formation-level names are new (justified in §21):

- `D(f)` — declaration evidence: the source signature facts. In existing types: `FunctionSignatureSemantic` (parameter types, `FunctionParameterEntryDisposition`, `FunctionResultExpectation`) plus the future explicit contract clause (§27).
- `B(f)` — body-derived evidence: existing types only. `FunctionBoundaryAccessAnalysis` (boundary + access), `FunctionResultEvidence` (completion/ownership/relation/lifetime), `ValueLifetimeProvenance` registry, observable/numeric facts via `NumericSemanticMode`, retention/callable-use sets (currently always known-empty for source functions, §19).
- `C(f)` — the `CanonicalCallableContract`. The only callable semantic value.
- `P(f)` — provisional contract: a complete `CanonicalCallableContract` installed before body analysis of a direct-recursive function. Not a new species; a `C(f)` with a formation-state marker (§21).

Formation:

```
F(D(f), B(f)) -> Complete(C(f)) | Incomplete(gap) | Invalid(reason) | Unavailable(reason)
```

Conformance for declared/provisional axes:

```
for every declared axis a:  B(f).a ⊑ D(f).a        (body evidence within declared ceiling)
final C(f) == D(f) on every declared axis           (declared facts are never rewritten by body)
final C(f) == projected(B(f)) on every inferred axis
```

`⊑` is axis-specific, not a single lattice: access `Read ⊑ Mutate` (ceiling); completion set-inclusion via `callableCompletionAllowsNormal/AllowsDivergence`; boundary ownership is exact (no ordering); result ownership/relation exact on normal exits; shape/storage permission ceilings. Guaranteed transitions (Consume) are entry facts, not body obligations.

## 6. Per-axis declaration/inference table

Callable classes: **P** = private nonrecursive, **X** = public/exported, **R** = direct recursive, **M** = mutual recursive (deferred), **E** = external. "Infer?" means body evidence may produce the canonical fact; "Declare?" means a stable explicit source fact is required; "Body validates?" means body evidence is conformance-checked against the declaration.

| Axis | P | X | R | M | E | Evidence source | Infer? | Must declare? | Body validates? | Unknown behavior |
|---|---|---|---|---|---|---|---|---|---|---|
| Parameter type | declaration | declaration | declaration | n/a | declaration | `FunctionSignatureSemantic` / `name : Type` | no (v0) | yes | n/a | formation Incomplete |
| Boundary ownership (Borrow/Consume) | declaration (default Borrow) | declaration | declaration | n/a | declaration | `FunctionParameterEntryDisposition` → `boundaryOwnershipForFunctionEntry` | **never** | Consume yes; Borrow may default | conformance only (§14) | never defaulted to Consume; missing = Borrow |
| Access (Read/Mutate) | body inference | declaration | provisional declaration | n/a | declaration | `ParameterAccessEvidence` → `FunctionBoundaryAccessAnalysis` | P: yes | X/R: yes | yes | Incomplete, never Read |
| Shape permission | body inference (evidence slot exists) | declaration | provisional | n/a | declaration | `ParameterBodySummary::shape` | P: yes (producer future) | X/R: yes | yes | Incomplete (fact stays Unknown) |
| Storage permission | body inference (evidence slot exists) | declaration | provisional | n/a | declaration | `ParameterBodySummary::storage` | P: yes (producer future) | X/R: yes | yes | Incomplete |
| Retention (escape channel) | body inference (known-empty unless callee retains) | declaration | provisional | n/a | declaration | `CapabilityRetention` set in `FunctionBodySummaryView` | P: yes | X/R: yes | yes | Unknown set ⇒ Incomplete, never NoEscape |
| Result type | body evidence or `-> T` | declaration + evidence | provisional | n/a | declaration | Step 230/232 `FunctionResultEvidence` + expectation check | P: yes | X: yes (`-> T`) | yes | Incomplete |
| Result ownership | body evidence | declaration | provisional | n/a | declaration | `FunctionResultOwnershipAnalysis` → bridge | P: yes | X/R: yes | yes | Incomplete; ProvenConflict ⇒ NotRepresentable |
| Result relation | body evidence | declaration | provisional | n/a | declaration | `FunctionResultRelationAnalysis` + lifetime provenance → bridge | P: yes | X/R: yes | yes | Incomplete; ProvenNonUniform ⇒ public `Unspecified` |
| Lifetime dependency | derived from relation/provenance | declaration (must match evidence) | provisional | n/a | declaration | `resolveBorrowedResultLifetime` → bridge | P: yes | X/R: yes | yes | `UnknownIncomplete` ⇒ Incomplete |
| Completion | body evidence | declaration (envelope) | provisional | n/a | declaration | `FunctionCompletionAnalysis` → `projectCallableCompletion` (sole authority) | P: yes | X/R: yes | yes | Incomplete, **never NormalOnly** (Step 236-B §9) |
| Numeric contract | semantic mode | semantic mode | semantic mode | n/a | declaration | `NumericSemanticMode` → `analyzeNumericContractFromSemanticMode` | n/a (Strict only) | mode authority yes | yes | Incomplete if mode unavailable |
| Callable use | known-empty (no closure syntax v0) | declaration | provisional | n/a | declaration | `CallableUseContract` set | P: known-empty | X/R: yes | yes | Unknown set ⇒ Incomplete |
| Observable IO/Panic | body evidence (NoIO/NoPanic unless evidence) | declaration | provisional | n/a | declaration | `ObservableBodySummary` | P: yes | X/R: yes | yes | Incomplete, never NoIO/NoPanic |

This table is the per-axis constitution: there is deliberately no `inferEverything` switch. Type, boundary ownership, and public/stable axes are declaration facts; access, result, completion, and observable axes are body-evidence facts for private callables and declaration ceilings for public/recursive callables.

## 7. Private nonrecursive rule (FROZEN candidate, GREEN)

A private nonrecursive source function forms its contract as:

1. `D(f)` = parsed signature: parameter types (required in v0; untyped parameter ⇒ formation Incomplete, not guessed), entry dispositions (Borrow by default; Consume only via the explicit marker of §27), result expectation (`-> T` or `Infer`).
2. `B(f)` = existing producers over the body: boundary/access analysis, result evidence via Step 230/232, completion via `FunctionCompletionAnalysis`, observable/numeric facts, known-empty retention/callable-use sets unless a callee contract contributes retentions.
3. Projection through `projectCanonicalFunctionContractWithResultEvidence`; knowledge-incomplete ⇒ the function's contract is **Unavailable**, never defaulted. Contradictory evidence ⇒ **Invalid**. Success ⇒ `Complete(C(f))` with origin metadata `Inferred` on body axes and `Explicit`/`TypeDerived` on signature axes (diagnostic only).
4. `C(f)` is registered by `CallableSymbolId` before any caller's body is analyzed (demand-driven memoization, §21), so callers consume the canonical contract through the existing `CanonicalCallableAuthority` interface.

Physics-First Ergonomics is preserved entirely on this path: `function energy(H, \\psi) expectation(H, \\psi) end` needs zero annotations. Soundness is preserved because every inferred axis comes from `AnalysisFact`-graded evidence and Unknown never converts into a permission.

## 8. Public/exported rule (FROZEN candidate, GREEN; surface YELLOW)

Step 236 §27 froze: public/exported callables require an explicit stable contract for ownership, escape, result/lifetime, topology, and the completion envelope; inference may verify or fill only dimensions authorized by the (untracked, YELLOW-traceability) Step 227 policy; accidental body behavior cannot silently become the public promise. This constitution resolves the open choice (§11 of the mission, options A–D) as **option A**: every stable caller-visible axis of a public function must be explicit in source. Body inference for a public function is a conformance check only; it fills nothing caller-visible.

Rationale: result ownership compatibility is exact both directions, boundary ownership is exact both directions, relation precision loss is Breaking, and completion widening is Breaking. Any body-inferred public axis makes a body edit a silent API change. Option B (infer-once-then-freeze) was rejected: the frozen contract would depend on compilation history and cache state, violating order independence and separate compilation. Option C (mixed) was rejected for v0: it reintroduces a per-axis policy table whose authority (Step 227) is not in the tracked tree; a future step may relax specific axes to C only with an explicit audit.

API evolution chain (frozen): source edit of the public contract clause → re-formation produces `C_new` → `classifyCanonicalFunctionContractCompatibility(C_old, C_new)` decides Compatible/Breaking/Unknown → Breaking or Unknown surfaces as a deliberate, diagnosed API change. Body-only edits that keep the explicit clause unchanged either conform (no contract change, no compatibility event) or violate (`ContractViolation`, rejected). Body inference can never drive a public transition.

Public API evolution matrix (compatibility class per existing classifiers; all such transitions on public functions require an explicit declaration edit — none can arise from body drift):

| Transition | Compatibility (existing classifier) | Exposure mechanism |
|---|---|---|
| Read → Mutate | Breaking | explicit clause edit → diagnosed |
| Mutate → Read | Compatible | explicit clause edit |
| Borrow → Consume | Breaking (ownership exact) | explicit clause edit |
| Consume → Borrow | Breaking (ownership exact) | explicit clause edit |
| NoEscape → MayEscape (retention added) | Breaking | explicit clause edit |
| MayEscape → NoEscape (retention removed) | Compatible | explicit clause edit |
| NormalOnly → MayDiverge | Breaking | explicit clause edit |
| MayDiverge → NormalOnly | Compatible | explicit clause edit |
| IndependentOwned → BorrowedFromArg | Breaking (ownership exact + relation switch) | explicit clause edit |
| BorrowedFromArg → IndependentOwned | Breaking (ownership exact + relation switch) | explicit clause edit |

Note the v0 repository reality: the source layer has no export/public syntax and no modules. The public rule above is semantically frozen now so that the future export surface lands on a settled constitution; v0 production only needs the explicit-clause machinery that recursion and Consume already require (§27).

## 9. Access inference (FROZEN candidate, GREEN)

Private access inference reuses `ParameterAccessEvidence`/`analyzeParameterAccess` and `CallerVisibleParameterAttribution` exactly as built: mutation observed ⇒ Mutate (saturates even under incomplete coverage); complete coverage with no caller-visible mutation ⇒ Read; otherwise Unknown ⇒ Incomplete. Transitivity flows through callee canonical contracts at call sites (Step 236 application), not through syntax: a body that only calls `g(x)` where `C(g).P0 = Mutate` contributes caller-visible mutation evidence on the argument's provenance roots. `!` in a name is never evidence (and currently does not lex); absence of `!` is never evidence of Read. Conditional mutation under a branch joins to Mutate via the existing Step 235 join (`Read join Mutate = Mutate`); there is no path enumerator beyond the existing fixed point.

## 10. Boundary ownership and the Consume decision (FROZEN candidate, GREEN)

Boundary ownership is a declaration fact, structurally independent of access. The mission's Consume alternatives (§22) were compared:

- **Alternative A (Consume always explicit, private and public alike)**: sound, predictable, separate-compilation-safe, recursion-safe (provisional declares it), API-stable, zero inference machinery. Ergonomic cost: a private helper that genuinely takes ownership writes one marker.
- **Alternative B (private inference, public/recursive explicit)**: rejected. Body consumption evidence ("some path moves x into a Consume callee") is exactly the conditional-consume pattern Step 236 §15/§16 froze as not-a-contract-category; inferring a guaranteed entry transition from a body path conflates "observed body behavior" with "guaranteed boundary transition" (§57's distinct lattices). It also makes a private body's edit silently change caller-visible legality (callers' alias-expiry behavior changes), which is the same API-stability hazard one level down.
- **Alternative C (infer everything, export the inferred result)**: rejected for the same reason plus separate compilation: an exported contract whose ownership axis depends on body analysis forces importers to trust body drift.
- **Alternative D (no source Consume in v0)**: rejected as insufficient: Step 236 already consumes Consume contracts, external declarations already carry them, and the self-host pressure cases (buffer-taking helpers) need a source path.

**V0 freeze: Alternative A.** Consume is always an explicit source declaration fact, for every callable class. It is never inferred from body, name, `!`, type, assignment mode, result ownership, backend, or policy. Borrow remains the parser default entry disposition. This reaffirms Step 236 §16 and the `FunctionBodySummary.h` comment ("must never be inferred") rather than reopening them.

Consequences:

- Conditional body consume (`if condition g_consume(x) end`) with a Borrowed parameter: **Invalid** — a Borrow contract whose body transfers caller ownership is already a frozen violation (Step 236 §16). There is no MaybeConsumed.
- Declared Consume with a body that never moves the value: **Valid** — ownership crossed at entry; the callee holds the cleanup responsibility. The body checker must not demand a "proof of move" (mission §24).
- Borrowed parameter passed to a Consume callee (mission §131 core certificate): prevented by the existing call application, not by a new rule. `applyCanonicalCallSite` Phase A requires a definite owned `ValueInstanceId` with unique cleanup responsibility and root==value for every Consume argument; a borrowed parameter's flow fact carries `SourceOwnershipFlowState::Borrowed`, so validation fails (`OwnershipTransferUnavailable`/`InvalidCall`) before any transfer. At formation time, f's body analysis runs the same application against the canonical contract of g, so f is rejected at the violating call site with a secondary reference to f's signature (Borrow). Ownership cannot appear out of thin air because caller-side ownership state — not spelling, not the callee's demand — is the sole transfer authority.

## 11. Escape/retention (FROZEN candidate, GREEN)

v0 has no flat `Escape` enum; escape is exactly two channels (Step 236 §18): result-carried borrowing (`ResultRelation` + `LifetimeDependency`) and callee retention (`CapabilityRetention` + `RetirementAnchor`). A source function's retention set is known-empty unless a callee's canonical contract retains an argument rooted in the caller's parameter; that retention composes transitively with actual-root substitution (unknown roots never treated as distinct). Closures/captures: capture is recognized lexically and rejected as `CaptureSemanticsUnavailable` (Step 233); a function whose body contains an unavailable capture has formation **Unavailable** — never "assume no effects". Globals: no global mutable storage exists in the source layer; any future global channel enters through observable/retention axes, not through optimism.

## 12. Result ownership/relation and relation composition (FROZEN candidate, GREEN)

Result facts come solely from Step 230/231/232 evidence: `SourceResultProducer` emits per-exit `FunctionResultExitObservation`s with internal `ValueInstanceId`-keyed relations; the bridge (`bridgeFunctionResultEvidenceToBodySummary`) resolves borrowed lifetimes through `ValueLifetimeProvenance` and projects internal identities to `ContractParameterIndex`. Formation must not re-derive any of this.

Identity function pressure: `function id(x) x end` with a Copy-semantic scalar yields Owned Copy, `SemanticallyIndependent` (Copy severs attribution per `lifetimeProvenanceForCopy`); with a Move-semantic vector and Borrow entry, returning the parameter binding yields Borrowed `SameValueInstanceAsParameter(P0)` plus a `result depends_on P0` lifetime dependency — through provenance, not spelling.

Relation composition (mission §132 core certificate): given `C(g).result = Borrowed ViewOf(g.P0)` and f's body calls `g(y)` where y's provenance root is `FunctionParameterIndex(1)` of f:

1. `applyCanonicalCallSite` performs actual-root substitution: the result relation `ViewOf(P0)` is re-expressed against the actual argument root, producing an internal result relation `ViewOf(ValueInstanceId v)` where `ValueLifetimeProvenance(v) = ParameterRoot(f.P1)` (provenance attached to the value survives moves; `CallerVisibleParameterRoots` tracks the same fact at binding level).
2. f's result evidence records the uniform relation with lifetime source `v`.
3. The bridge resolves `v`'s provenance chain to `ParameterRoot(f.P1)`, classifies it `CallerRetainedParameter` (P1 is Borrow), and projects `FunctionParameterIndex(1) → ContractParameterIndex(1)` via `toContractParameter`.
4. `C(f).result = Borrowed ViewOf(f.P1)` with `LifetimeDependency{result, P1}`. Parameter **position**, never spelling: renaming `x` to `\\psi` cannot change contract identity (`ContractParameterIndex` is positional by construction).

Rebind discipline (mission §83–85) is inherited from Step 233/235 BindingId/ValueInstance tracking: `x = new_value(); x` yields a result independent of the original parameter; `mutate!(x); x = fresh(); x` yields parameter access Mutate with an independent result; `x = fresh(); mutate!(x); x` yields original-parameter access Read (the mutation lands on the locally-owned replacement, provenance roots are empty for the parameter set). Spelling never decides.

Local-temporary borrowed results are invalid exactly as Step 230 rules: `BorrowedResultLifetimeOutcomeKind::InvalidLocalSource` ⇒ formation Invalid, not Owned-by-default; path-dependent Borrowed/Owned stays unavailable (`ResultTransferUnavailable`), never laundered into Owned.

## 13. Completion (FROZEN candidate, GREEN)

Completion formation reuses `FunctionCompletionAnalysis` → `projectCallableCompletion` as the single authority; Step 237 adds no algorithm. Private: inferred from complete exit observations. Public/recursive: declared envelope; body evidence must be within it (declared `NormalOnly` + observed divergence ⇒ Invalid; declared `MayDiverge` + proven `NormalOnly` body ⇒ Valid, envelope stands). Unknown evidence ⇒ Incomplete, never `NormalOnly` (Step 236-B §9). `MayDiverge` ≠ must diverge; `NormalOnly` is a proven promise; `AlwaysDiverges` requires complete coverage with no normal exit.

Unit vs divergence: a normal Unit-returning function carries `resultType = Unit` and a normal-capable completion; `AlwaysDiverges` carries no result type (`isCanonicalCallableContractWellFormed` enforces the correspondence). `discard` is result discipline (Step 231), not an effect annotation.

All-diverging formation path (mission §62, resolved as YELLOW engineering note): the result-bearing bridge's `NotRepresentable` on AllDiverging is a legitimate boundary of *that* bridge (it exists to produce result contracts). Formation of a no-normal-exit function must route around the bridge: build the canonical contract directly with `resultType` absent, `resultTransfer` absent, completion `AlwaysDiverges`, and result axes at their no-result values, validated by `isCanonicalCallableContractWellFormed`. This is one bounded production path, not a semantic change; it does not modify the bridge.

## 14. Body conformance (FROZEN candidate, GREEN)

The conceptual checker is:

```
DeclaredOrProvisional(D or P) + BodyEvidence(B)
  -> per-axis: B.a ⊑ D.a (ceiling axes) | B.a == D.a (exact axes)
  -> guaranteed entry facts (Consume transfer) assumed at entry, cleanup responsibility checked
  -> result facts, completion, retention/lifetime, numeric facts compatible
  => Conform | ContractViolation(axis, bodySpan, declarationSpan)
```

Read ceiling: declared Read + body mutation ⇒ `ContractViolation` (primary span on the violating body operation; secondary on the declaration, subject to existing diagnostic plumbing). Mutate ceiling: declared Mutate + Read-only body ⇒ Valid (permission ceiling, not obligation). Three distinct lattices stay distinct (mission §57): permission ceilings (access/shape/storage), possible-effect envelopes (completion, IO/panic), guaranteed boundary transitions (Consume). No unified effect set is introduced (mission §58 honored).

## 15. Contract formation state machine (FROZEN candidate, GREEN)

New formation-level state per `CallableSymbolId` (the only genuinely new type family this constitution requires; justified because no existing type models formation lifecycle — `ContractOrigin` is provenance, `AnalysisFact` is per-axis knowledge, `CallableResolutionStatus` is call-site outcome):

```
Unanalyzed
  -> Declared(signature facts parsed)                       [always reachable from parse]
  -> Analyzing                                              [body analysis in progress; on active stack]
  -> AnalyzingWithProvisional(P(f))                         [direct recursion: P installed before body]
  -> Complete(C(f))                                         [canonical contract registered]
  -> Incomplete(gap)                                        [evidence missing; callers see EffectUnavailable]
  -> Invalid(violation)                                     [contradiction; callers see InvalidCall-class diagnostic]
  -> Unavailable(reason)                                    [e.g. capture, recursive-without-provisional]
```

Rules: (1) the active-analysis stack detects re-entry; re-entry into `Analyzing` without a provisional ⇒ the self-call resolves to `Unavailable(RecursiveContractRequired)` — never a guessed contract. (2) Re-entry into `AnalyzingWithProvisional` resolves against `P(f)` through the ordinary canonical path. (3) `Complete` is terminal per compilation unit. (4) Transitions are demand-driven and memoized; for lexically visible nonrecursive callees the callee is always analyzed before the caller needs it (Step 233 declaration-before-use), so formation order is deterministic and independent of container iteration (mission §71). (5) "If missing, temporarily assume Read" is structurally impossible: the only states a caller can observe are `Complete` (consume contract), `Incomplete`/`Unavailable` (call effect unavailable), `Invalid` (diagnostic).

## 16. Direct recursion and the provisional contract (FROZEN candidate, GREEN)

The working hypothesis (mission §35) is confirmed with one sharpening. Alternatives compared (mission §34):

- **A. Full explicit contract required for recursion**: sound, bounded, trivially deterministic; cost is annotation weight on recursive helpers.
- **B. Partial provisional axes + inference of the rest**: rejected for v0. A partially-known provisional reintroduces per-axis completion logic *during* recursive analysis; self-call sites would consume a contract whose unfilled axes are Unknown, which the frozen rules type as EffectUnavailable anyway — so B collapses to A in every case where the self-call's effects matter.
- **C. Monotone interprocedural fixed point**: rejected for v0 (mission §73: no whole-program solver by default). Step 236 §27 already froze "no v0 interprocedural fixed point" and noted a future fixed point may be added "as an inference optimization without changing caller-visible semantics".
- **D. Recursion forbidden**: rejected; self-host pressure (recursive parsers/traversals) is a core DualJ workload.

**V0 freeze: A, with the provisional contract being exactly the same declaration surface and the same `CanonicalCallableContract` species as the public rule.** Semantics of provisional (mission §36, each answered):

- Axes given: all caller-visible axes — `P(f)` is complete, or it is not installed (incomplete provisional ⇒ `EffectUnavailable`, matching the existing diagnostic string).
- During body analysis, self-calls see `P(f)` via ordinary `resolveInternal`; no special self-call semantics.
- After body analysis, conformance checks `B(f) ⊑ P(f)` per axis (§14).
- Body evidence weaker than provisional (e.g. declared Mutate, body reads): Valid; the declared contract stands (ceiling semantics).
- Body evidence stronger than provisional (declared Read, body mutates): `RecursiveContractMismatch` (a `ContractViolation` at the body operation, secondary at the provisional declaration).
- Final canonical contract **must equal** the provisional exactly. No silent upgrade, no silent narrowing: recursive call sites inside the body were analyzed against `P(f)`, and republishing a different contract would invalidate that analysis. This is the precise sense in which "provisional" never means "guess now, fix later" (mission §37, §130).
- Mismatch diagnostics are produced at the conformance layer (formation), not at call sites.

The provisional contract is therefore not a third contract species (mission §38 honored): it is a declaration-formed `CanonicalCallableContract` consumed early, with one formation-state marker.

## 17. Mutual recursion (FROZEN candidate v0 boundary, GREEN as deferred)

V0: mutual recursion is **Unavailable/deferred**. Two independent authorities already force this: Step 233 froze sequential declaration-before-use with no hoisting ("mutual recursion needs an explicit future declaration-group or module policy and is deferred"), so `even` cannot even name `odd`; and the formation state machine has no simultaneous-group state. Options (mission §39): explicit-contract pairs still fail lexical visibility in v0; SCC simultaneous inference is a whole-program solver (mission §73 forbids by default; also no `CallableSymbolId` exists for the not-yet-declared callee). The future path is a declaration-group surface feeding simultaneous provisional installation; its complexity and self-host impact stay out of v0. Diagnostics: the later-declared callee resolves `Unresolved` lexically and falls to the external path by spelling, surfacing as `UnknownCallable` — acceptable for v0, listed as a diagnostics-improvement YELLOW.

## 18. Forward references, nested functions, captures

- Forward reference: a call to a later-declared function is lexically `Unresolved` (Step 233, test-pinned). Contract formation therefore never sees a resolved internal callee without a declaration point; contract availability obeys lexical visibility strictly. No change.
- Nested functions: structurally supported by the parser and lexical layer; each nested callable has its own `LexicalCallableId`/`CallableSymbolId` and independent formation entry. Verified gap (§3 item 3): `analyzeSourceControlFlow` skips non-root functions, so nested bodies currently lack flow facts. Formation for nested callables is therefore Incomplete in v0 unless their evidence needs are met without flow facts — a bounded production gap (YELLOW, listed in §33), not a semantic hole: Incomplete never becomes a permission.
- Captures: `CaptureSemanticsUnavailable` ⇒ formation Unavailable. Step 237 does not implement closure semantics (mission §42).

## 19. Unknown/incomplete semantics (FROZEN candidate, GREEN)

Unknown callee or incomplete callee evidence per axis: any caller axis whose proof depends on the unknown call inherits Unknown at that call's join point; projection then reports the corresponding `ContractProjectionKnowledgeGapKind` and the caller's contract is Incomplete/Unavailable. Unknown is never washed into Read, NoEscape, NoIO, NoPanic, Independent, or NormalOnly — this is already the behavior of `AnalysisFact`, `FunctionBoundaryAccessAnalysis`, and the projection readiness layer, and formation inherits it unchanged. External callables with incomplete canonical declarations wash out identically (Step 236 §27 external row: "missing dimension is unavailable, never pure"). Missing evidence (Incomplete) and contradictory evidence (Invalid) remain distinct outcomes with distinct diagnostics (mission §90).

## 20. Transitive effects, public callers of private functions, numeric/callable-use

- Transitive access/consume/escape compose only through canonical callee contracts at `applyCanonicalCallSite` (mission §77–79): a Read-looking f that calls a Mutate callee on its parameter gets Mutate evidence via caller-visible-root attribution; a retention in the callee's contract composes into f's retention set after actual-root substitution; a Consume demand against a borrowed root is rejected (§10).
- Public f calling private g: formation requires `Complete(C(g))` first (demand-driven); f's conformance check consumes `C(g)` as evidence. g's spelling and body never enter f's public contract — only canonical facts do (positions, not identities). g's `CallableSymbolId` is compilation-unit-local and is never serialized.
- Numeric: v0 `NumericContract::Strict` only, sourced from `NumericSemanticMode` authority via the existing composition function; private helpers compose it identically; public contracts carry it explicitly. No strict/reproducible/fast redesign (mission §88).
- Callable use: source v0 has no first-class function values or closure syntax, so the callable-use set for source-defined functions is known-empty; external declarations may carry `CallableUseContract`. Formation must still thread the known/unknown set distinction (unknown set ⇒ Incomplete) so the axis is not silently dropped (mission §89).

## 21. Source surface alternatives and the recommended v0 direction

Semantics first (mission §45): the information model above is frozen independently of spelling. Surface categories evaluated (mission §19, §96):

- **Style A — signature-local concise annotations** (conceptual: ownership/access markers on parameters, completion/result clauses on the signature line). Julia-like, local, machine-parseable; noisy when a function declares many axes; poor home for set-valued facts (retentions, lifetime dependencies).
- **Style B — function-level contract clause/block** (conceptual: a `contract ... end`-adjacent clause or signature-adjacent block listing axes). Handles set-valued facts and future generics cleanly; heavier for the common case.
- **Style C — inference-first private + explicit boundary only where required** (exported functions, direct recursion, Consume). Minimal visual noise for ordinary scientific code; explicit exactly where stability or the recursion cycle demands it.

**Recommended v0 direction: C, with the explicit surface being a hybrid: a parameter-level ownership marker for Consume (category A of mission §19) plus a compact signature-level contract clause (category B) for the public/recursive envelope.** Exact punctuation is YELLOW. The parser must be able to express, per parameter: ownership marker; per function: access ceilings, shape/storage ceilings, result ownership/relation/lifetime, completion envelope, observable envelope — all keyed by parameter **position**, with quantity identifiers (`\\psi`) behaving as ordinary identifiers throughout (a quantity parameter name never changes contract semantics; quantity symbols remain illegal as function names per Step 234). Rust spellings (`&`, `&mut`, `move`) and C++ spellings (`const T&`, `T&&`, `noexcept`) are rejected as surface (mission §20–21); semantics stay strict regardless of spelling. `!` remains a naming convention with zero authority; whether the lexer grows a `!` suffix is a separate surface decision (currently `UnknownCharacter`) and is not required by this constitution.

Pressure: `function kinetic_energy(p, m) dot(p, p) / (2m) end` and `function energy(H, \\psi) expectation(H, \\psi) end` carry no annotations under C. `normalize!`/`sort!` (Mutate, not Consume) are inferred for private use and need one access clause only when exported or recursive. `take_buffer(v)` (Consume) needs one ownership marker. No Level-1 scientific function inherits Level-4 annotation burden (mission §13).

## 22. Pressure tests

Physics (semantics neutral core, physics only as workload — mission §113): `expectation(H, \\psi)` — private: Read/Read inferred, Borrow, NoEscape (known-empty retention), NormalOnly if `expectation` is NormalOnly, IndependentOwned result; public: same facts declared explicitly, body checked. `normalize!(\\psi)` — private: Mutate inferred from the in-place update's caller-visible mutation on P0; `!` contributes nothing. `evolve_state(\\psi, H, t)` returning a fresh state — IndependentOwned via staging. `apply_operator(H, \\psi)` returning a view — Borrowed ViewOf composition per §12. `build_hamiltonian(...)` — IndependentOwned; IO/panic envelopes from evidence. Recursive tensor/tree traversal — requires the provisional clause; annotation weight is one signature-level clause, acceptable for compiler-grade code, not required of Level-1 code.

Compiler self-host: `parse_expression(tokens, cursor)` — private inference: Mutate on `cursor` (if it advances it), Read on `tokens`, borrowed or owned result per evidence. `append_diagnostic!(diagnostics, diagnostic)` — Mutate on P0, Consume only if it takes ownership of `diagnostic` (explicit marker). `lower_node(context, node)` — Mutate on context, Read on node, owned result. `parse_recursive_type(...)` — direct recursion: one provisional clause; body checked against it. None of these requires a "page of contract"; the only mandatory annotations are Consume markers and recursive/public envelopes.

Adversarial matrix (mission §109; outcomes cite the authority that decides them):

| # | Case | Expected outcome | Authority |
|---|---|---|---|
| 1 | private simple Read | Complete, inferred Read | §7, `analyzeParameterAccess` |
| 2 | private inferred Mutate | Complete, Mutate ceiling from evidence | §9 |
| 3 | `!` name, body Read | Read; `!` irrelevant (and currently unlexable) | Step 236 §16; §21 |
| 4 | no `!`, body Mutate | Mutate inferred | §9 |
| 5 | Move-semantic arg, Read | Borrow + Read inferred; no ownership transfer | §10 |
| 6 | parameter local rebind | result relation follows new ValueInstance | §12, Step 233/235 |
| 7 | mutate then rebind | param Mutate; result Independent | §12 |
| 8 | rebind then mutate | original param Read; mutation on local | §12 |
| 9 | branch conditional mutate | Mutate (join) | §9, Step 235 join |
| 10 | branch conditional consume (borrowed param) | Invalid | §10, Step 236 §15 |
| 11 | public declared Read, body Mutate | ContractViolation | §14 |
| 12 | public declared Mutate, body Read | Valid (ceiling) | §14 |
| 13 | private caller → Mutate callee | caller access inherits Mutate | §20 |
| 14 | private caller → Consume callee, owned local arg | Valid; alias expiry per Step 236 | Step 236 application |
| 15 | caller borrow passed to Consume callee | Invalid at the call (ownership cannot appear) | §10 core certificate |
| 16 | borrowed result pass-through | relation composes by position | §12 |
| 17 | view result relation composition | `ViewOf(g.P0)` + actual f.P1 ⇒ `ViewOf(f.P1)` | §12 core certificate |
| 18 | independent result | SemanticallyIndependent Owned | §12 |
| 19 | local temporary borrowed result | Invalid (`InvalidLocalSource`) | §12, Step 230 |
| 20 | normal completion | NormalOnly when proven | §13 |
| 21 | may diverge | MayDiverge envelope | §13 |
| 22 | all diverging | AlwaysDiverges via no-result path (§13), not bridge | §13 YELLOW |
| 23 | unknown callee effect | caller axis Unknown ⇒ Incomplete | §19 |
| 24 | external incomplete contract | unavailable, never pure | §19, Step 236 §27 |
| 25 | direct recursion, no provisional | Unavailable(RecursiveContractRequired) | §16 |
| 26 | direct recursion, valid provisional | Complete; final == provisional | §16 |
| 27 | direct recursion, mismatch | RecursiveContractMismatch | §16 |
| 28 | mutual recursion, no declarations | Unavailable (lexical Unresolved) | §17 |
| 29 | mutual recursion, explicit contracts | still Unavailable in v0 (no declaration-group) | §17 |
| 30 | forward function reference | lexically Unresolved; formation never engaged | §18 |
| 31 | quantity identifier parameter (`\\psi`) | ordinary positional parameter; identical semantics | §21, Step 234 |
| 32 | same runtime alias in two params | legal; Mutate ≠ noalias; alias matrix per Step 236 §21 | Step 236; §9 |
| 33 | public parameter rename | contract unchanged (positional identity) | §12 |
| 34 | numeric composition | Strict via mode authority, not body guessing | §20 |
| 35 | callable use composition | known-empty for source v0; unknown set ⇒ Incomplete | §20 |
| 36 | policy attempts to alter contract | no effect (HOW never becomes WHAT) | §24 |
| 37 | backend `readonly` tries to become authority | rejected; lowering may only consume proofs | §24 |
| 38 | result type tries to influence dispatch | no dispatch authority (Step 236 §10) | Step 236 |
| 39 | incomplete completion defaults NormalOnly | forbidden; Incomplete | §13, Step 236-B §9 |
| 40 | fixed-point analysis allocates ValueInstance | forbidden; flow analysis allocates none (verified `valueInstanceAllocations = 0`) | Step 235 impl |

Finite sanity certificate (mission §108): a temporary enumerator (`/tmp/step237_sanity.py`, not committed) checked the declared×inferred access matrix, declared×required ownership matrix, declared×body completion matrix, recursion state outcomes, and ran an exhaustive sweep proving no combination strengthens evidence (mutation or divergence is never washed out). Result: `SANITY_PASS cases=18`.

## 23. Firewalls (all FROZEN, reaffirmed)

- `.policy` changes HOW, never contract inference results, ownership, access, escape, relation, or completion (mission §100).
- Backend/LLVM attributes (`readonly`, `nocapture`, `noalias`, `noreturn`) are never source contract authority; future lowering may only consume proven source facts (mission §101).
- Representation lanes (TT/sparse/GPU/classical) never change callable semantics (mission §102).
- MVM type rules unchanged; no type-system expansion (mission §103); no HM/generic inference designed here (§65: parameter types are declaration facts in v0; anything beyond is YELLOW/deferred).
- Generics: contract binds to the resolved declaration; specialization-bound contracts are deferred (no repo authority exists; YELLOW).
- Overload/dispatch: return type never dispatches (Step 236 §10); no multiple-dispatch redesign.
- Callable identity: contracts hang on `CallableSymbolId` (internal) / `ExternalCallableId` (external), never spelling (Step 236 frozen).
- Contract Core V0 schema/encoding remain PRE-FREEZE; this constitution adds **no** canonical field. Origin metadata already covers declared-vs-inferred provenance for every axis except completion (a diagnostic-only gap, YELLOW; extending the origin schema for completion provenance is a pre-freeze audit item for production, not a silent add). No exact-byte goldens (mission §95).
- Compatibility continues through `classifyCanonicalFunctionContractCompatibility` only (mission §93).

## 24. Diagnostic taxonomy (FROZEN candidate names, semantics fixed)

`MissingPublicContract` (exported callable without a complete explicit clause), `IncompletePrivateInference` (knowledge gaps remain; carries the first `ContractProjectionKnowledgeGapKind`), `RecursiveContractRequired` (re-entry without provisional), `RecursiveContractMismatch` (body exceeds provisional), `ContractViolation` (body exceeds declared ceiling; primary span at the body operation, secondary at the declaration), `UnknownCalleeEffect` (call to Incomplete/Unavailable callable), `ResultRelationUnavailable` (existing call-site kind reused at formation), `LifetimeViolation` (existing kind reused). Names may be adjusted in production; the semantic distinctions (missing vs contradictory vs unavailable) may not.

## 25. Answers to the central questions

1. **What entitles contract creation?** Either a complete declaration (public/recursive/external), or complete body evidence projected through the existing readiness-checked projection (private nonrecursive), or the combination of both under conformance. Never a default guess: every axis carries `AnalysisFact`-graded knowledge, projection refuses knowledge-incomplete input, and formation has no "assume Read" state.
2. **Why do private helpers stay annotation-free while public APIs stay stable?** Because inference authority is scoped to compilation-unit-local callables whose every caller is re-analyzed in the same unit, while exported callables require explicit declarations that body edits cannot rewrite; any public change travels through the explicit clause and the existing compatibility classifier.
3. **Where does the first recursive self-call's contract come from?** From the provisional contract: a complete declaration-formed `CanonicalCallableContract` installed in state `AnalyzingWithProvisional` before the body is analyzed; the final contract must equal it exactly. Not from a guess.
4. **Who stops a borrowed parameter from feeding a Consume callee?** The caller-side ownership fact plus Step 236's atomic Consume validation: transfer requires a definite owned value with unique cleanup responsibility; a borrowed parameter fails Phase-A validation before any state changes, and formation surfaces it as a violation at the call site inside f's body.
5. **How does `ViewOf(g.P0)` become `ViewOf(f.P1)`?** By actual-root substitution at the call boundary mapping the positional relation onto the argument's value, whose `ValueLifetimeProvenance` chain resolves to `ParameterRoot(f.P1)`, projected by the bridge to `ContractParameterIndex(1)`. Positions and provenance registries, never names.
6. **Is Consume declaration or inference?** Declaration only, for every callable class in v0 (Alternative A). Body evidence never creates `OwnershipTransferred`; Borrow remains the default entry disposition.

## 26. Frozen candidate rules (gate summary)

GREEN (frozen by this constitution, consistent with all tracked prior authority):

1. Canonical authority: `CanonicalCallableContract` only; no parallel truth source.
2. Per-axis declaration/inference boundary as in the §6 table; no `inferEverything` switch.
3. Private nonrecursive: full body inference via existing evidence + projection; Unknown ⇒ Unavailable.
4. Public/exported: all stable caller-visible axes explicit; inference verifies only; changes flow through the existing compatibility classifier.
5. Consume: explicit declaration only, all classes; Borrow default; conditional body consume on a borrow is Invalid; declared Consume needs no body "proof of move".
6. Completion: `FunctionCompletionAnalysis` → `projectCallableCompletion` only; unknown ⇒ Incomplete.
7. Result ownership/relation/lifetime: Step 230 evidence + bridge only; positional composition via provenance.
8. Direct recursion: complete provisional contract before body; final == provisional; mismatch rejected.
9. Mutual recursion: v0 deferred (lexical + formation agree).
10. Unknown/incomplete: never laundered into any permission, per axis.
11. Body conformance: ceilings vs exact axes distinguished; Consume is an entry guarantee, not a body obligation.
12. Firewalls: policy/backend/representation never semantic authority; spelling never identity; Step 230/231/236 ownerships untouched.

YELLOW (open, non-blocking; semantics already constrained):

1. Exact punctuation of the contract clause and the Consume ownership marker (category frozen: parameter-level marker + signature-level clause).
2. Completion provenance in origin metadata (diagnostic-only schema gap).
3. All-diverging formation path routing around the result-bearing bridge (bounded engineering).
4. Nested-function flow facts (production gap; formation stays Incomplete until supplied).
5. Mutual-recursion declaration-group surface; SCC inference (future optimization only).
6. Export/public surface and module/interface format (semantics frozen; syntax deferred with modules).
7. Generic specialization binding of contracts; FFI; closure capture; general IO/global effects; backend lowering.
8. `!` lexer suffix as pure naming convention.
9. `PublicContractExplain` completion rendering and future declared/inferred display (metadata need identified; no UI now).
10. Steps 225–230 standalone document traceability (inherited).

RED (would block; none present — each checked against the constitution): assignment-Move ordinary args (rejected, §10); `!` as Mutate authority (rejected, §9); Mutate ⇒ Exclusive/NoAlias (rejected; Step 236 §21); conditional Consume ⇒ caller MaybeMoved (rejected, §10); missing evidence ⇒ Read/NoEscape/NormalOnly (rejected structurally, §15/§19); public contract silently following body (rejected, §8); recursive provisional guessing (rejected, §16); spelling as identity (rejected, §23); Step 230/236 duplication (avoided, §4/§12); policy/backend authority (rejected, §23); flat effect set (rejected, §14); quantity syntax regression (scan clean, §28).

## 27. Future production blueprint (if GO)

Bounded architecture, names subject to repo reality:

```
.duj bytes → SourceSyntax → SourceLexicalResolution (CallableSymbolId)
    → SourceContractDeclaration  (new: parses the explicit clause + Consume marker into D(f))
    → existing body evidence (SourceControlFlowAnalysis, SourceResultProducer, completion producer)
    → SourceCallableContractFormation (new: state machine of §15; conformance of §14;
        projection via existing projectCanonicalFunctionContractWithResultEvidence;
        typed bridge assembly into CanonicalCallableContract)
    → CallableContractTable[CallableSymbolId] (new owning table; replaces test injection spans)
    → existing CanonicalCallableAuthority::resolveInternal / applyCanonicalCallSite (unchanged)
```

New types genuinely needed: a declaration-syntax node set for the contract clause; a formation-state machine; an owning contract table; a typed-bridge assembler (parameterTypes/resultType/resultTransfer currently have no producer); a no-result formation path for AlwaysDiverges; a completion-observation producer wiring flow analysis into `FunctionCompletionAnalysis` (today the caller must supply observations and coverage). Reused unchanged: every projection, bridge, readiness, compatibility, serialization, staging, provenance, access-attribution, and call-application type. Removed: test-side hand construction of internal canonical contracts for source-defined functions (kept only for external/negative tests). CMake/tests: new formation unit-test target plus integration through `analyzeDualJSourceResults`; existing targets untouched. Contract Core schema: no canonical field added; completion-provenance origin extension, if taken, goes through the pre-freeze audit with an explicit record (Step 236-B §6).

## 28. Future test blueprint

A. Formation unit tests (state machine transitions, memoization, re-entry detection). B. Body-conformance tests (ceiling/exact axes, violation spans). C. Private inference tests (adversarial matrix rows 1–9, 13–24, 31–35). D. Public stability tests (declaration edits → compatibility classes; body-only edits → conform-or-violate). E. Recursive provisional tests (rows 25–27: required/valid/mismatch; self-call consumes provisional). F. Relation composition tests (rows 16–19, positional renames, rebind variants 6–8). G. Completion tests (rows 20–22, 39; all-diverging no-result path; Unit ≠ diverging). H. Source end-to-end fixtures: real `.duj` text → contract table → call application with zero test-side contract injection for internal callees. I. Compiler-like pressure fixtures (§22). J. Physics-like pressure fixtures with `\\psi` spellings. K. Generated finite cases sweeping declared×inferred axes (extend the §22 certificate into the unit-test generator pattern already used by Step 235/236 test suites).

## 29. Baselines after research

Re-run after writing this document: `check-dualj-callable-invocation`, `check-dualj-source-control-flow`, `check-dualj-source-results`, `check-dualj-semantics` — all PASS, assertion counts unchanged from §1 (research doc touches no production code).

## 30. Gate verdict

Every GO criterion of mission §124 is met: single canonical authority; per-axis boundary fixed; private, public, Consume, conformance, provisional-recursion, mutual-recursion, unknown, transitive-composition, relation-composition, and completion rules all fixed; no optimistic defaults; no name-based effects; firewalls intact; physics and self-host pressure pass; production architecture bounded; no production code changed; baselines unchanged.

**Step 237 Research: PASS / FROZEN. Step 237 Production Gate: OPEN.**
