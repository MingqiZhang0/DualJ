# DualJ Numeric Classification Fork N1.5.1 — Representation Capability, External-Ingress Closure, and Readiness/Capability Provenance

Status: PASS — provenance/premise/capability closure established
(section 10); both build modes serial-validated green across three
audit rounds. This record covers THREE audit
rounds: the first pass established the representation/ingress closure
and repaired the capability-satisfaction gap; the second pass hardened
certificate requirement integrity, host-adapter honesty, and external
contract authority; the third pass closed semantic-premise mutability
under one provenance token.
Extends the N1.1/N1.2/N1.3/N1.3.1 records and the N1.4 exact-execution
work. N1.4 is COMPLETE before this record begins: compiler-owned exact
sqrt construction, Rational/Irrational exact runtime representation,
exact `+ - *`, the NumericClassificationAuthority, the
ExactValueConstructionAuthority, runtime exact fork commit, and the real
source -> prepare -> readiness -> execute -> result-transport ->
handle/case path all exist and are not re-implemented here. This record
does not undo any prior decision and adds no source syntax.

This milestone was NEVER the question "can FLINT represent Irrational".
It is the closure of three distinct layers:

  A. Semantic denotation      — what DualJ source means;
  B. Representation capability — what the backend can hold exactly;
  C. Execution/readiness capability — what this engine can run.

The load-bearing separations, kept throughout:

    Semantic class != Representation domain != Execution capability
        != Current runtime value provenance

## 1. Denotation vs representation (FROZEN)

DualJ `Irrational` denotes R \ Q. The optional exact algebraic backend
(FLINT qqbar) represents exactly the ALGEBRAIC numbers. Therefore

    algebraic irrational ⊂ Irrational      (proper subset)

The backend is a representation SUBSET, never a source semantic
authority. `Irrational` is not, and must never become, "algebraic
irrational". No semantic class mirrors backend representation details,
and TypeSemantics never answers backend questions. The authority
direction is fixed:

    source semantics
      -> construction/operation authority
      -> preparation representation capability
      -> readiness
      -> execution

never `runtime observation -> rewrite semantic truth`.

Consequence for `supportedSemanticsOf(Rational/Irrational)`
(lib/DualJ/Runtime/ReferenceProgramPreparation.cpp): with the backend ON,
"supported" asserts an EXECUTION-CLOSURE claim — the engine can execute
every value these programs can PRODUCE — not a total-representation
claim over R \ Q. That claim is sound only if the closure invariant of
section 2 holds.

## 2. Algebraic representation closure (PROVEN)

Invariant: every Rational/Irrational value that product execution can
produce or receive lies inside the backend's algebraic representation
domain.

Audited paths (evidence: file:line in the source as of this record):

- Exact construction ingress: `constructExactRealValue`
  (lib/DualJ/Runtime/ExactValueConstruction.cpp) takes ONLY an
  `ExactAlgebraicValue` candidate. There is intentionally NO
  requested-type parameter; the class is derived from the value by
  `classifyExactAlgebraic`. `NonReal` candidates are rejected before
  minting. `ExactAlgebraicPayload`'s constructor is private with the
  authority as sole friend (N1.3.1), so no caller can pair a value with
  a self-asserted class.
- Transformations: qqbar `add`/`subtract`/`multiply` and
  `sqrtOfUnsigned` are algebraically closed; division is not
  implemented and no transcendental constructor exists or is possible
  in qqbar. `copyValue` preserves the stored class.
- Executor paths (lib/DualJ/Runtime/ReferenceExecutor.cpp):
  `executeExactSqrt` cross-checks the minted class against the
  statically committed class and faults on disagreement;
  `executeExactBinary` validates fork evidence against the static
  NumericClassificationAuthority verdict via `commitExactForkOutcome`;
  `EvidenceOutsideAuthority` is an EngineFault. Runtime evidence can
  never widen a static verdict.
- Function parameters/results: argument values are existing store
  identities (minted only by the island); preparation enforces argument
  type == contract parameter type; result staging derives the active
  alternative from the value's own minted class and faults if no
  declared alternative matches — declared/expected types never relabel
  a value and never act as construction evidence.
- Structs carrying Rational/Irrational fields fail closed at
  preparation in BOTH build modes (aggregate transport of exact values
  is DEFERRED; see section 6).
- Host boundary: `ReferenceHostCallableBinding` has only the
  `(Int64) -> Unit` and `(String) -> Unit` shapes; host functions
  cannot return or inject any value, let alone an exact one.
- TEST-ONLY seams: `invokeValidatedCallable` has no Rational/Irrational
  argument kind and faults closed on them; its snapshot path cannot
  export an exact value either. No fixture-only ingress is reachable
  from production.

The eight closure questions resolve: (1) source-visible exact
construction originates only from the compiler-owned island; (2) every
allowed transformation preserves algebraicity; (3) no transcendental
constructor exists; (4) no product external/host boundary injects an
arbitrary Rational/Irrational; (5) no direct execution API injects an
unrepresentable value; (6) NonReal qqbar values cannot mint
Rational/Irrational (double-gated: authority classification + store
record match); (7) runtime classification evidence cannot widen static
authority; (8) expected/declared result types are checked against the
minted class, never consulted as construction evidence.

## 3. ON/OFF semantic firewall (PROVEN)

Every use of `DUALJ_EXACT_ALGEBRAIC_BACKEND` was enumerated. All uses
are build-system, test-gating, or runtime/preparation/execution layer.
`lib/DualJ/Source/**`, `lib/DualJ/Semantics/**`, and `include/DualJ/**`
contain NO functional branch on the flag. NumericClassificationAuthority
verdicts and exact-sqrt STATIC classification are computed
unconditionally; the flag only decides whether preparation keeps the
result or fails closed. Backend OFF and ON therefore agree on parsing,
lexical resolution, source validity, classification verdicts, result
contracts, diagnostics, semantic identities, and Copy/Move/cleanup
semantics; they differ only in representation availability, preparation
support, readiness, execution, and backend-gated tests.

## 4. Readiness/capability provenance — the defect found (FIXED)

Step 238-B binds a readiness certificate to its ANALYSIS lineage via
`ProgramAnalysisInstanceId`. N1.5.1 audited the next dimension: is a
Ready certificate bound to the EXECUTION CAPABILITY against which Ready
was proven?

Fact from current code: host runtime bindings are PREPARATION inputs
(`prepareReferenceProgram(analysis, hostCallables)`). Two preparations
of one analysis can therefore differ in execution capability while
sharing the analysis provenance token. Semantic equivalence does not
imply execution-capability equivalence. The historical Step 239/240
assumption ("two preparations of one analysis are semantically
identical artifacts") remains true semantically and is now insufficient
for execution.

### 4.1 Adversary A — same analysis, different host capabilities

Sequence: one Valid program (`main -> emit -> println_int(42)`, the
standard host callable declared); `preparation A` with the host binding
installed, `preparation B` without; `capability A =
ReferenceEngineCapabilityAuthority(preparation A)`; Ready certificate
issued through capability A; then intentionally
`executeReferenceProgram(preparation B, certificate-from-A)`.

Observed BEFORE the fix:

- A1 (unbacked call reached at runtime): analysis provenance matched,
  execution began, and the run degraded into a deep EngineFault at the
  point of use ("prepared call to a callable this preparation does not
  support").
- A2 (unbacked call behind a runtime-false condition; still statically
  reachable, so readiness legitimately required support): execution
  completed **Normal**. A certificate whose engine condition is FALSE
  for the preparation it ran against silently authorized a successful
  execution.

### 4.2 Adversary B — synthetic capability vs the Reference preparation

Sequence: one Valid program with a reachable internal callable the
Reference engine cannot prepare (Int64 division); the real capability
authority correctly refuses Ready; a synthetic TEST authority
(permitted by the Source layer) claims support for every callable and
obtains a genuine Ready certificate sharing the SAME analysis
provenance; replay against the real preparation.

Observed BEFORE the fix: identical to A — deep EngineFault when reached
(B1), silent **Normal** when not (B2).

### 4.3 Adversary C — capability-equivalent preparations (legitimate)

Two independently built preparations of one analysis with IDENTICAL
host bindings. A certificate proven against one must remain usable with
the other: the invariant is capability EQUIVALENCE, not artifact
identity. Observed: Normal before and after the fix.

### 4.4 Classification and fix

Which authority issued each fact: the Source layer issued the
certificate (reachability + support claims against ONE authority); the
Runtime layer issued the preparation (its own support facts). What was
replayed: the certificate's engine condition — "every reachable
callable is supported" — was treated as if it held of ANY
provenance-matching preparation. `ProgramAnalysisInstanceId` does not
cover this dimension because it certifies analysis lineage (semantic
identity), not capability; that is by design and stays unchanged.

The violated invariant belongs at the readiness/preparation boundary,
so the fix must not hide behind a point-of-use EngineFault. Design
families compared:

- (A) a new capability/preparation provenance token: rejected — a new
  identity system is unnecessary, and artifact-identity coupling would
  break the legitimate adversary-C case.
- (B) execution-time validation of the certificate's own reachable
  capability claims against the actual preparation: CHOSEN.
- (C) an explicit immutable capability record threaded through
  preparation/readiness/execution: rejected as heavier than the
  evidence requires; the certificate already carries
  `reachableInternal`/`reachableExternal`, which IS the complete
  capability claim.

Fix (family B, the smallest authority-correct change):
`executeReferenceProgram` now validates, immediately after the analysis
provenance check and BEFORE any execution step, that every
certificate-reachable internal callable is prepared in this preparation
and every certificate-reachable external callable carries a host
runtime binding here. Mismatch is a typed EngineFault / API misuse at
the boundary, never a source diagnostic, and cannot occur in the honest
prepare -> capability -> readiness -> execute chain. (The external-binding
arm is defense-in-depth: an unbound reachable external always makes its
internal caller unsupported, which the internal arm catches first.)

This changes no `.duj` semantics: source validity, readiness verdicts,
and honest executions are untouched; only API-misuse pairings that were
previously detected late (or never) are now rejected up front.
Capability-equivalent preparations remain interchangeable; synthetic
test authorities remain meaningful — their certificates are honored
exactly when the actual preparation satisfies the claims.

Regression evidence:
`unittests/DualJ/Runtime/ReadinessCapabilityProvenanceTest.cpp`
(check-dualj-readiness-capability-provenance) asserts boundary
rejection with empty trace for A1/A2/B1/B2 and Normal for C. BEFORE the
fix, A2/B2 failed these assertions (silent Normal); AFTER the fix all
assertions pass.

## 4bis. Second pass — requirement integrity, adapter honesty, contract authority

The first pass left three second-order questions, answered here. The
formal model in force:

    A            semantic analysis
    e            selected entry
    Reach_A(e)   authoritative resolved reachable-closure
    C            readiness certificate
    Req(C)       execution obligations carried by C  (= Reach_A(e))
    P            actual ReferenceProgramPreparation
    Cap(P)       actual executable capability set of P

Readiness issuance establishes Req(C) = Reach_A(e) with every
obligation Supported by the issuing authority. Execution establishes
Analysis(P) == Analysis(C) (Step 238-B) and Req(C) ⊆ Cap(P) — subset
satisfaction, never capability equality: extra capabilities are legal
and capability-equivalent preparations of one analysis remain
substitutable (adversary C, unchanged).

Distinct axes, never conflated: semantic provenance != requirement
integrity != capability satisfaction != implementation honesty.

### Adversary D — certificate requirement integrity (FIXED)

Pre-second-pass, `SourceExecutionReadinessCertificate` was a public
mutable aggregate. The bypass: copy an authentic certificate, shrink
`reachableInternal`/`reachableExternal` (keeping the valid instanceId
and entry), replay against a capability-poorer preparation — the
first-pass satisfaction check would then validate the SHRUNK set and
the uncovered obligation could slip through (silent Normal when the
unsupported callable is not reached at runtime). Hand-constructing a
certificate around `preparation.analysisInstanceId()` was equally
expressible.

Fix (implemented): the certificate is now a closed invariant-bearing
value type (`include/DualJ/Source/SourceProgramReadiness.h`). Only
`analyzeProgramExecutionReadiness` constructs one (private constructor,
friend issuance); state is private with const accessors returning spans;
copying an authentic certificate is legal; mutation and aggregate
forgery are not expressible. No cryptographic token, no authorization
semantics, no preparation-object coupling:
`ProgramAnalysisInstanceId` remains exactly its frozen meaning. The two
historical hand-forgery tests were converted to compile-time
non-forgeability assertions (`static_assert`: not an aggregate, not
default-constructible, copyable). Req(C) = Reach_A(e) is asserted at
issuance in the adversary suite, and verbatim-copy execution stays
Normal.

### Executor reuses the ONE capability authority (implemented)

The first-pass executor check called `findCallable`/`findHostCallable`
directly. It now constructs `ReferenceEngineCapabilityAuthority
actual{preparation}` and validates every certificate requirement through
`actual.queryExecutionAvailability(...)`: exactly one definition of
Supported, consumed by readiness issuance and executor revalidation
alike. No drift surface remains.

### Adversary E — host capability honesty (FIXED)

Pre-second-pass, capability admission was "a binding object exists":
`queryExecutionAvailability` answered Supported iff
`findHostCallable(...) != nullptr`, with no check that the required
callback was non-empty or the adapter shape executable; the executor
invoked `std::function` members unguarded (an empty callback would have
thrown `std::bad_function_call` OUT of the public API), and
`prepareHostCall` admitted any parameter type that matched the
binding's own contract copy (Bool, arity-2, or Irrational would prepare
and then fault deep in execution).

Fix (implemented): preparation validates each submitted binding
mechanically at ingestion (`validateHostBindingAdapter` in
lib/DualJ/Runtime/ReferenceProgramPreparation.cpp):

- the analysis-lineage retained contract exists and semantically EQUALS
  the binding's declaration copy;
- adapter shape is exactly the executable v0 shape: one CallerRetains
  Int64-or-String parameter, Unit normal result, no nontrivial result
  protocol;
- the required implementation callback is present;
- duplicate binding identities fail closed (callback equality is
  undecidable).

Only validated adapters enter the executable index;
`findHostCallable` returns validated adapters only; rejected bindings
are audit-listed with typed reasons
(`rejectedHostCallables()`/`rejectedHostCallableReason()`), and the
capability authority reports them Unavailable BEFORE Ready can issue.
Invalid adapters therefore degrade to honest NotExecutable, never to
Ready-then-fault. Additionally the executor maps any throwing host
callback to a typed EngineFault at the boundary (embedding behavioral
conformance remains a trusted-embedding property, not a proven one).

Evidence (adversary suite): E1 empty callback -> no validated adapter,
Unavailable, NotReady, no `std::bad_function_call`; E1b valid adapter
with throwing callback -> EngineFault "host callable implementation
threw an embedding exception"; E2 (Bool)->Unit and (Int64,Int64)->Unit
-> rejected, NotReady; E3 backend-ON sink_exact(Irrational) called with
sqrt(2): source Valid, adapter rejected ("not executable in v0"),
NotReady — representation support did NOT widen the host boundary.

### Adversary F — binding is not contract authority (FIXED)

Pre-second-pass, `prepareHostCall` consumed
`binding.declaration.contract` — a second semantic-contract authority:
a binding could carry a contract B differing from the contract A the
analysis resolved, and preparation would project B.

Fix (implemented, the section-8 join design): the semantic analysis
RETAINS the canonical external contract domain —
`SourceProgramSemanticAnalysis::externalDeclarations` is a copy of the
authorities' canonical declarations captured by the canonical factory
(aggregate-constructed analyses outside the factory leave it empty, so
their host bindings all fail validation closed). Preparation joins
implementations by ExternalCallableId and validates
`binding.declaration.contract == retained.contract` using
`CanonicalCallableContract`'s semantic equality — independent copies of
semantically equal contracts remain acceptable (no C++ object
identity), and `prepareHostCall` reads the retained contract, never the
binding's. The tool driver's fresh-declaration wiring is unaffected
(the lit CLI suite exercises it).

### External ID uniqueness (bounded fail-closed)

Within one authority domain, one ExternalCallableId must denote exactly
one canonical semantic callable. No analysis-side guard exists
(resolveExternal is spelling-keyed, first-match-wins) and legacy
positional identities (ordinal+1) can structurally collide with
canonical ids — recorded as a trusted-authority precondition. The
hardening lands at the join: conflicting retained declarations for one
identity poison it (every binding fails closed), a binding for an
identity with no retained contract fails closed, and duplicate runtime
bindings fail closed. Evidence: adversary-suite
`externalIdUniqueness`.

### Exact representation theorem — the precise claim (PROVEN)

Not "the entire runtime has only compiler-owned exact constructors"
(the C++ carrier exposes internal constructors). The N1.5.1 theorem:
every exact value reachable inside CURRENT PRODUCT .duj execution
belongs to the backend's algebraic representation subset — because
source-controlled exact sqrt + algebraically closed `+ - *` + Copy
preserving payload mathematics + no exact direct-invocation argument
form + no exact-returning host binding + exact struct fields failing
closed exhaust the current ingress contract. Any future exact FFI,
serialization ingress, transcendental constructor, or runtime plugin
REOPENS this theorem. DualJ Irrational remains R \ Q.

### Known boundary NOT overstated

Exact outcome transport, branch selection, and binder transport through
handle/case are proven. Arbitrary ResultCase-local declaration lifetime
under loop re-entry remains Known Bugs D3-D (IMPORTANT / DEFERRED):
loop-local collection does not descend through ResultHandler ordinary
case statements. This mission does not change that triage.

## 4ter. Third pass — semantic-premise (provenance) integrity

One layer above certificate integrity: `ProgramAnalysisInstanceId` pairs
artifacts of one analysis LINEAGE, which is sound only if every semantic
fact covered by the lineage is immutable after issuance. Pre-third-pass,
`SourceProgramSemanticAnalysis` was a public mutable aggregate, and the
following adversaries were OBSERVED (fail-before, captured against the
post-second-pass build):

- **G1 (mutated reachability)**: copy analysis A (same token), erase
  `callEdges`, run REAL readiness on the copy against a preparation
  lacking the host binding -> authentic Ready certificate for the
  weakened premise; execution against the preparation returns Normal
  (the real `helper -> println_int` dependency sits behind a
  runtime-false branch). Certificate integrity was closed; premise
  integrity was not.
- **G2 (mutated unit status)**: copy an Invalid-unit analysis, set
  `unitStatus = Valid` under the same token, obtain authentic Ready,
  execute Normal — the reachability-blind Invalid law was washable by
  caller mutation.
- **G3 (mutated retained contract)**: copy the analysis, mutate the
  retained external declaration's contract (MayIO -> NoIO) under the
  same token, install a binding carrying the mutated contract: the join
  validated, readiness signed, execution proceeded. The second semantic
  authority had not been removed; it had moved into the caller-mutable
  artifact.

Fix (implemented; design A — close the type, the smaller of the two
viable designs): `SourceProgramSemanticAnalysis` is now a closed
invariant-bearing value type. The canonical factory
(`analyzeDualJSourceProgramSemantics`) is the ONLY construction
authority; it builds every fact in locals and commits through the one
private constructor. Callers observe through const accessors returning
const references/spans; copies/moves preserve all facts AND the token.
The intended model holds exactly:

    copy of an immutable semantic snapshot -> same provenance

No fresh token per copy, no hashes, no epochs, no
PreparationInstanceId, no runtime re-analysis. Post-fix the G mutations
are NOT EXPRESSIBLE: proven by static_asserts (non-aggregate,
non-default-constructible, copyable; accessors yield const element
views) plus copy-lineage behavioral checks (a copy re-derives the SAME
NotReady/Invalid under the same token; the honest G3 join executes
Normal). The historical "aggregate-constructed outside the factory"
escape hatch is gone by construction.

### Legacy external retention audit (section 7 of the mission)

The legacy `SourceKnownCallable` -> canonical conversion exists exactly
ONCE, inline in the resolver (`ResultProducerFlowAuthority::resolveExternal`);
retention holds the authorities' CANONICAL declarations verbatim (no
second conversion to keep equal). Legacy-minted positional identities
have no retained canonical contract, so host bindings for them fail
closed at the join. Regression: `legacyRetentionEquivalence` asserts
the legacy call resolves and records its edge, the retention table
stays empty for a legacy-only domain, and a hand-built binding for the
legacy identity is rejected with "no analysis-lineage canonical
contract".

### External authority domain well-formedness (mission section 8)

Still NOT enforced at the source-authority input: duplicate
ExternalCallableId with differing contracts, duplicate spellings
(first-match-wins), canonical-vs-legacy positional ID collision. These
are authority-CONFIGURATION contradictions, never .duj source errors.
Execution is already fail-closed for every case (join rejection,
poisoned identities), so this does not block N1.5.1; the stronger
invariant — within one external semantic authority domain, one
ExternalCallableId denotes exactly one semantic callable — is recorded
as the eventual authority-input validation direction.

### Host exception edge (mission section 9)

The boundary catch is `catch (...)`: a non-std `throw 42` from an
embedding callback is contained as EngineFault "host callable
implementation threw an embedding exception" (regression:
`hostExceptionEdge`). abort/terminate/signals/memory corruption remain
outside the mechanically enforceable `std::function` boundary — trusted
embedding model, not claimed.



## 5. External ingress audit (PROVEN CLOSED)

Exhaustive in section 2's path list. The historically worded
direct-invocation comment claiming classification-class arguments have
"no runtime representation" was stale post-N1.4: an exact runtime
representation DOES exist when the backend is ON. What remains true is
narrower: the TEST-ONLY validated direct-invocation seam has no
authorized Rational/Irrational argument form. The comment was corrected
narrowly (lib/DualJ/Runtime/ReferenceExecutor.cpp); the seam was NOT
widened. Two further stale rationales were corrected narrowly without
behavior change: the struct-field gate comment and the defensive
classification-arithmetic arm comment (both in
lib/DualJ/Runtime/ReferenceProgramPreparation.cpp), plus the
N1-provisional TypeSemantics comment in
include/DualJ/Semantics/SemanticTypes.h — the {Copy, no-cleanup} entry
was re-examined as that comment demanded: backend-ON exact payloads are
immutable and reference-counted by the store
(`releaseExactRealPayload`), so no per-value semantic cleanup
obligation exists; the entry stands in BOTH build modes.

## 6. DEFERRED items (bounded)

- Aggregate (struct-field) transport of Rational/Irrational values:
  fails closed at preparation in both builds; needs aggregate
  Copy/Move/cleanup authority for exact values. Not required for N1.5.1
  closure.
- Exact division, transcendental constructors, pi/e/exp/log/trig:
  outside the algebraic island; out of scope.
- Persistent/serialized meaning for provenance tokens: none assigned;
  `ProgramAnalysisInstanceId` remains process-local.
- `mintScalar` is public and unvalidated; no reachable call site can
  pass a classification-class type, and the engine store is never
  exposed mutably. Noted, not a hole.
- ResultCase-local declaration lifetime under loop re-entry: Known Bugs
  D3-D, IMPORTANT / DEFERRED, triage unchanged by this mission
  (see 4bis).
- Analysis-side external-ID uniqueness (duplicate spellings/identities
  in the canonical declarations domain, legacy positional-ID
  collisions): no analysis-side guard exists; recorded as a bounded
  trusted-authority precondition. The preparation join fails closed on
  every conflicting or unretained identity (see 4bis).
- Legacy SourceKnownCallable host execution expansion: legacy-minted
  positional identities have no retained canonical contract and fail
  closed at the join; executing them would require retaining the
  resolver's canonicalization as an analysis artifact (4bis/4ter),
  which is future work, not a defect.
- Any NEW exact ingress (exact FFI, serialization ingress,
  transcendental constructor, runtime plugin) reopens the algebraic
  representation theorem (4bis) and must re-prove section 2 before
  admission.

## 7. OPEN questions

None blocking. If a future milestone adds an exact-value ingress
(external argument forms, host-returned exact values, struct fields),
the section-2 closure invariant must be re-proven against the new path
BEFORE `supportedSemanticsOf` may keep its current claim for it.

## 8. Validation matrix

Commands (all builds serial, `CMAKE_BUILD_PARALLEL_LEVEL=1`; the
interrupted earlier concurrent OFF/ON validation was
infrastructure-invalid and is not evidence either way):

OFF (build dir: dev/builds/DualJ-n151-off, fresh configure):

    cmake -S . -B dev/builds/DualJ-n151-off -G Ninja \
      -DCMAKE_BUILD_TYPE=Debug \
      -DMLIR_DIR=<llvm-22.1.6>/install/lib/cmake/mlir \
      -DLLVM_DIR=<llvm-22.1.6>/install/lib/cmake/llvm \
      -DDUALJ_EXACT_ALGEBRAIC_BACKEND=OFF \
      -DMLIR_INCLUDE_TESTS=ON -DLLVM_EXTERNAL_LIT=<lit.py>
    cmake --build dev/builds/DualJ-n151-off        # exit 0
    ninja -C <off> <each check-dualj-*>            # serial
    lit.py -j1 -sv <off>/test

ON (build dir: dev/builds/DualJ-debug-flint, existing valid tree,
incremental):

    cmake -S . -B dev/builds/DualJ-debug-flint -G Ninja \
      -DCMAKE_BUILD_TYPE=Debug \
      -DMLIR_DIR=<llvm-22.1.6>/install/lib/cmake/mlir \
      -DLLVM_DIR=<llvm-22.1.6>/install/lib/cmake/llvm \
      -DDUALJ_EXACT_ALGEBRAIC_BACKEND=ON \
      -DCMAKE_PREFIX_PATH=<flint-3.6.0 prefix>
    cmake --build dev/builds/DualJ-debug-flint     # exit 0
    ninja -C <on> <each check-dualj-*>             # serial
    lit.py -j1 -sv <on>/test

Results (THIRD PASS, post-closure; OFF fully completed before ON; all
serial with CMAKE_BUILD_PARALLEL_LEVEL=1):

- OFF: full build exit 0; 45/45 check-dualj-* unit suites PASS (the
  second-pass set plus check-dualj-readiness-premise-integrity).
  lit: 50 discovered, 48 PASS, 2 UNSUPPORTED (cli-exact-sqrt-v0.mlir —
  exact-backend gated; python/smoketest.py — Python bindings disabled),
  0 failed, exit 0.
- ON: full build exit 0; 48/48 check-dualj-* unit suites PASS (the OFF
  set plus the backend-gated check-dualj-exact-algebraic-backend,
  check-dualj-exact-value-runtime, check-dualj-exact-execution).
  lit: 50 discovered, 48 PASS, 2 UNSUPPORTED
  (cli-numeric-classification-fork-not-executable.mlir —
  no-exact-backend gated; python/smoketest.py), 0 failed, exit 0.
- Adversary evidence: ReadinessCapabilityProvenanceTest (73 assertions,
  A/B/C unchanged + D/E1/E1b/E2/E3/F + uniqueness) and
  ReadinessPremiseIntegrityTest (22 assertions: G1/G2/G3 compile-time
  closure + copy-lineage law + honest joins + legacy retention
  equivalence + host throw-42 containment). G fail-before witnesses
  (mutated reachability/validity/retained contract each produced
  authentic Ready + Normal execution) were captured against the
  post-second-pass build before closure; post-closure the mutations do
  not compile.
- OFF/ON semantic equivalence re-verified after closure: `dualj check`
  byte-identical for all 69 .duj fixtures (DIFFS=0); 34 examples `run`
  identical modulo the wall-clock timing line.
- First-pass validation additionally found and fixed two latent
  lit-harness defects in the new N1 test files: a prose comment in
  cli-numeric-classification-fork-v0.mlir containing the literal
  directive token (lit parsed it as a real, malformed directive), and
  FileCheck prefixes ending in `-RUN` in cli-exact-sqrt-v0.mlir (lit's
  `\bRUN:` matcher treated them as commands; renamed to `-EXEC`). No
  production source was touched for either.

## 9. Semantic-equivalence comparison

Semantic layer (parsing, lexical resolution, Valid/Invalid verdicts,
classification verdicts, contracts, diagnostics, TypeSemantics):
INVARIANT across OFF/ON. Direct evidence beyond the shared lit
assertions: `dualj check` output (stdout + stderr + exit status) is
byte-identical between the OFF and ON binaries for all 69 .duj files in
examples/ and test/DualJ/Inputs/ (DIFFS=0), and
NumericClassificationForkV0Test asserts unitStatus == Valid
unconditionally in both builds. Executable capability layer
(preparation support, readiness, execution): INTENTIONALLY DIFFERENT —
reachable exact programs are honestly NotExecutable OFF and execute ON
(cli-numeric-classification-fork-not-executable.mlir vs
cli-exact-sqrt-v0.mlir are the two gated halves of exactly this
distinction).

## 10. Verdict

PASS — provenance/premise/capability closure established. The full
chain now holds, each link evidenced:

    immutable/authentic semantic premises        (closed analysis type;
                                                  G1/G2/G3 not expressible)
      -> authentic immutable readiness certificate (closed certificate
                                                  type; adversary D)
      -> Req(C) exactly derived from those premises (issuance asserts
                                                  Req(C) = Reach_A(e))
      -> actual preparation satisfies Req(C)      (one canonical
                                                  capability authority;
                                                  adversaries A/B/C)
      -> capability authority advertises only     (validated adapters;
         executable adapters                       adversaries E1/E1b/E2/E3)
      -> runtime binding cannot redefine          (analysis-lineage
         semantic contracts                        retention + join;
                                                  adversaries F/G3)
      -> execution

Plus: current exact product execution remains inside the algebraic
representation closure (sections 2, 4bis) with Irrational = R \ Q
untouched; the OFF/ON semantic firewall remains green (section 9); host
embedding exceptions including non-std throws are contained as
EngineFault.

DEFERRED (bounded, out of scope, each fail-closed today): aggregate
struct-field transport of exact values; exact division; transcendental
construction; ResultCase-local lifetime under loop re-entry (Known
Bugs D3-D, triage unchanged); source-side external authority domain
uniqueness validation (trusted-authority precondition; the join already
fails closed on every conflicting identity). Any future exact ingress
reopens the representation theorem and must re-prove section 2 before
admission.
