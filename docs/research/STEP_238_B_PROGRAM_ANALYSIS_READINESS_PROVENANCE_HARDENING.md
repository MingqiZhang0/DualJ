# Step 238-B — Program Analysis / Readiness Certificate Provenance Hardening

Status: PRODUCTION HARDENING RECORD. Implements the provenance fix that
Step 239 Research (`STEP_239_REFERENCE_EXECUTION_RUNTIME_VALUE_MODEL_CONSTITUTION.md`
§56/§57) classified as required before Step 240. No executor, no
preparation, no runtime code — program-layer provenance seam only.

## 1. Repository reality

- Working tree `/home/mingqi-zhang/dev/projects/DualJ`, branch
  `feat/duj-dialect-bootstrap`, starting HEAD
  `cf4dc37432ae171dc7c8e3ccec1709accff9bcc7` ("document reference execution
  runtime constitution") — matches the expected frozen baseline.
- Six user-owned untracked docs under `docs/` untouched throughout.

## 2. Starting HEAD

`cf4dc37432ae171dc7c8e3ccec1709accff9bcc7`.

## 3. Baselines before

All eight targets PASS with the Step 238 counts: readiness 500 assertions /
20 fixtures / 79 classification certificates / 16+41+28 matrix cases /
4 external / 6 graph / 3 determinism / 451 stress functions; formation
2393/7; invocation 1342; lexical 1114; quantity 4068; control-flow 1856;
source-results (syntax 12 + result-producer 307 + invocation); semantics
`RESULT_PROJECTION_INTEGRATION_PASS`.

## 4. Gap statement

`SourceExecutionReadinessCertificate` carried only `entry` +
`reachableInternal` + `reachableExternal`. A `CallableSymbolId` is
meaningful only inside the one program analysis that allocated it: every
fresh `analyzeDualJSourceProgramSemantics` restarts the same lexical id
sequence, so `CallableSymbolId{1}` recurs across unrelated analyses.
Nothing bound a certificate to the analysis lineage that issued it.

## 5. Cross-program adversary

Program A: `function main() -> Unit ...` → main = `CallableSymbolId{N}`.
Program B: a different program whose main is also `CallableSymbolId{N}`
(trivially arrangeable — even the *same* source re-analyzed). A future
prepared image of B presented with A's certificate would see a
numeric-equal entry id and reachable ids and could accept the pairing.
This must be impossible before any program is ever executed.

## 6. Authority boundary

Provenance is owned by the analysis artifact, flowing in one direction:

```
SourceProgramSemanticAnalysis  (owns a freshly issued instance id)
        ↓  analyzeProgramExecutionReadiness copies it verbatim
SourceExecutionReadinessCertificate
        ↓  Step 240 (future): ReferenceProgramPreparation binds the same id
execute only when provenance matches
```

The execution capability authority never supplies the id (engine support
and analysis lineage are orthogonal dimensions). A mismatch is an
engine/API usage fault (the caller combined artifacts from different
analyses), never a source diagnostic.

## 7. ProgramAnalysisInstanceId definition

`dualj::source::ProgramAnalysisInstanceId`
(`include/DualJ/Source/SourceProgramReadiness.h`): a strong opaque class
wrapping one `std::uint64_t`, default value 0 = unissued. Equality only
(`operator==` defaulted); no ordering, no hashing, no serialization, no
conversion to or from any integer or semantic id type. It is explicitly
NOT: a CallableSymbolId, compilation-unit id, source hash, program
fingerprint, contract fingerprint, serialization id, session id, or
user-visible id. It is an in-process artifact-pairing guard — not a
cryptographic capability, not tamper-proof, not a security boundary.

## 8. Generation mechanism

`issueProgramAnalysisInstanceId()`
(`lib/DualJ/Source/SourceProgramReadiness.cpp`): a process-local
`static std::atomic<std::uint64_t>` monotone counter starting at 1;
`fetch_add(1, std::memory_order_relaxed)`. Thread-safe by construction.
No timestamp, no PID, no thread id, no pointer address, no source hash,
no randomness, no UUID string. Exhaustion: the 64-bit space cannot wrap
in any reachable uptime (one billion issuances/second → ~585 years); if
`fetch_add` ever returned 0 the process aborts — issuance fails closed
rather than silently reusing a live token.

## 9. Fresh-analysis semantics

The canonical factory `analyzeDualJSourceProgramSemantics` issues exactly
one fresh id per call, before running the pipeline. Two analyses of
byte-identical source receive different ids: the id is analysis-instance
provenance, not content identity. Reanalyzing is a new lineage; copying
an artifact is not (§10).

## 10. Copy/move lineage

`SourceProgramSemanticAnalysis` remains a plain copyable/movable
aggregate; the id field copies and moves with the object. No copy or
move constructor re-issues. `copyOfA.instanceId == A.instanceId`;
`movedA.instanceId == originalA.instanceId` (tested, including
certificate-issuance transitivity across a moved lineage).

## 11. Certificate propagation

`analyzeProgramExecutionReadiness` constructs the certificate (only on
full success, unchanged) with `program.instanceId` copied verbatim —
never regenerated, never per-call. Repeated readiness calls on one
analysis yield certificates with identical provenance.

## 12. Invalid/default semantics

Aggregate-constructing `SourceProgramSemanticAnalysis` outside the
factory leaves the id unissued (0). The canonical comparison seam
`isProgramAnalysisProvenanceMatch(a, b) = a.issued() && a == b` fails
closed: an unissued token matches nothing, not even itself or another
unissued token; a fabricated certificate carrying one matches no real
analysis. An invalid-source analysis still carries an issued id
(provenance belongs to the artifact, not to validity), but no
certificate is ever issued for it.

## 13. Provenance comparison seam

`isProgramAnalysisProvenanceMatch(ProgramAnalysisInstanceId,
ProgramAnalysisInstanceId)` — constexpr, strongly typed, no strings. It
compares provenance only: it re-checks no readiness semantics, and a
match is a necessary pairing condition, never an authorization. Step 240
uses it as `preparation.instanceId` vs `certificate.instanceId`; no
further certificate-format change will be needed.

## 14. Semantic-equality firewall

Verified: the program layer defines no `operator==` or `std::hash` for
`SourceProgramSemanticAnalysis` or its records (grep audit), so no
whole-object comparison exists that the nonce could poison. Tests
compare semantic projections (unit status, edge vectors, readiness
outcomes, reachable-id vectors) — all nonce-free. Two independent
analyses of one source are semantically identical and
provenance-distinct; both facts are asserted by the same test.

## 15. Determinism firewall

Existing two-pass determinism certificates (lexical, quantity,
control-flow, formation byte-identity, program readiness determinism
cases) all re-run green unchanged. The nonce never appears in any
diagnostic, sort key, or semantic projection: determinism tests compare
only nonce-free projections, and the same-source-reanalysis test asserts
projection equality alongside id inequality.

## 16. Diagnostic firewall

Zero new source-language diagnostics. The nonce appears in no diagnostic
kind, message, or ordering. Cross-program mismatch has no
`SourceDiagnosticKind` — it is not a source event.

## 17. Contract Core firewall

Untouched: `PublicContract.h`, `PublicContractSerialization.h`,
`CanonicalCallableContract.h`, `FunctionSemantics.h`, the compatibility
classifier, all schema/encoding/fingerprint paths. The id is a
program-layer boundary fact, never a contract field. Contract Core V0
remains PRE-FREEZE.

## 18. Persistence firewall

The id is never written to disk, never serialized, never embedded in any
fingerprint or cache format. Persistent program fingerprinting remains a
separate future question (Step 239 §56 YELLOW), deliberately unsolved
here.

## 19. Entry-selection independence

Tested: on one analysis, `ExplicitSymbol(solve)`, `DefaultRootMain`, and
`ExplicitSymbol(main)` produce certificates with different entries but
identical provenance. Entry resolution mode never participates in the
id; `main` lookup semantics are unchanged.

## 20. Engine-authority independence

Test authorities (`SyntheticExecutionCapabilityAuthority`) and the
production `AbsentExecutionCapabilityAuthority` neither hold nor issue
ids; certificates issued against a synthetic authority carry analysis
provenance exactly as before. Provenance comes from the analysis, not
from any engine.

## 21. Tests

Extended `check-dualj-source-program-readiness` (same binary, new
summary counters):

```
SOURCE_PROGRAM_READINESS_TESTS_PASS assertions=555 fixtures=24
classification_certificates=79 unit_status_matrix_cases=16
eligibility_matrix_cases=41 readiness_matrix_cases=28
external_binding_cases=4 graph_cases=6 determinism_cases=3
stress_functions=451 provenance_cases=12 cross_program_cases=6
same_source_reanalysis_cases=2 copy_move_lineage_cases=2
```

All 500 prior assertions remain green; 55 new assertions. Coverage maps
to the mission test matrix: fresh issuance (1), independent analyses (2),
identical-source reanalysis (3), copy/move lineage (4), certificate
copying (5), repeated readiness (6), entry-selection independence (7),
default/explicit main (8), same-numeric-symbol cross-program (9),
cross-program mismatch (10), same-source mismatch (11), invalid analysis
issues no certificate (12), no-entry (13), ineligible entry (14),
unissued fail-closed (22), compile-time type isolation (24/static).
Cases 15–21, 23, 25 are covered by the unchanged existing suites
(reachable/unreachable rules, external identities, call graph,
diagnostics, quantity, determinism projection, schema audit) which all
re-run green.

## 22. Same-source reanalysis certificate

Two analyses of byte-identical source (two distinct sources tested):
identical unit status, identical edge vectors, identical readiness
outcomes and diagnostic sequences, numeric-equal entries and reachable
ids — and distinct instance ids with both cross-directions rejected.
`same_source_reanalysis_cases=2`.

## 23. Same-symbol cross-program certificate

Program A (`main` only) and program B (`main` + extra function) both
give main the same `CallableSymbolId` value: entries numeric-equal,
certificates' provenance distinct, match matrix A+A / B+B accepted,
A+B / B+A rejected. `cross_program_cases=6`.

## 24. Strong-type isolation

Ten `static_assert`s: no conversion between `ProgramAnalysisInstanceId`
and `CallableSymbolId`, `BindingId`, `ValueInstanceId`,
`StorageObjectId`, `CleanupScopeId`, `StagingId`, `LexicalScopeId`, or
`std::uint64_t` (either direction); not an integral type. Accidental
domain mixing is a compile error.

## 25. Exhaustion/wrap behavior

64-bit monotone atomic space; wrap is physically unreachable; on a
hypothetical wrap `issueProgramAnalysisInstanceId` aborts (fail closed,
internal infrastructure failure — never a user diagnostic, no recovery
machinery).

## 26. Thread-safety

Issuance shared state is one `std::atomic<std::uint64_t>` with relaxed
fetch-add: data-race-free for concurrent independent analyses. Issuance
order under concurrency is unspecified and unobservable (the nonce
appears nowhere semantic).

## 27. Static analysis

Toolchain clang++ 22.1.6, real Ninja flags (`-D_DEBUG
-D_GLIBCXX_ASSERTIONS ... -std=gnu++20`): both touched TUs
(`SourceProgramReadiness.cpp`, `SourceProgramReadinessTest.cpp`)
`--analyze` exit 0, zero findings. Exit statuses captured directly, no
pipeline masking.

## 28. Warning audit

Forced recompile of both touched TUs with the real warning flag set
(`-Wall -Wextra -Wwrite-strings -Wcast-qual -Wcovered-switch-default
-Wsuggest-override ...`): 0 warnings. One transient
`-Wrange-loop-construct` warning during development was fixed (const
reference), not suppressed.

## 29. Baselines after

All eight targets re-run PASS: readiness 555 assertions (500 prior + 55
new) with the §21 counters; formation 2393/7; invocation 1342; lexical
1114; quantity 4068; control-flow 1856; source-results (syntax 12 +
result-producer 307 + invocation); semantics
`RESULT_PROJECTION_INTEGRATION_PASS`. No unrelated count moved.

## 30. Files changed

- `include/DualJ/Source/SourceProgramReadiness.h` (+53 lines: id type,
  issuance declaration, comparison seam, two fields)
- `lib/DualJ/Source/SourceProgramReadiness.cpp` (+24 lines: issuance,
  factory hook, certificate propagation)
- `unittests/DualJ/Source/SourceProgramReadinessTest.cpp` (+test suite,
  counters, summary)
- `docs/research/STEP_238_B_PROGRAM_ANALYSIS_READINESS_PROVENANCE_HARDENING.md`
  (this record)

No CMake changes (no new TUs). No other production file touched.

## 31. Adversarial review

40 mission items, all PASS: (1) cross-program equal-symbol pairing
rejected by provenance; (2) same-source analyses never share ids; (3)
copies/moves never re-issue; (4) readiness never re-issues; (5–6) entry
selection and resolution mode never affect provenance; (7) invalid
programs get no certificate; (8) default-zero never matches default-zero
(fail-closed seam); (9) wrap aborts, never silently reissues; (10)
atomic issuance, no data race; (11) no pointer-address identity (grep
audit: no reinterpret_cast/uintptr_t in the program layer); (12) no
source-hash identity; (13) no filename identity; (14) no
CallableSymbolId identity; (15) nonce absent from CanonicalCallableContract;
(16) fingerprints unchanged; (17) serialization untouched; (18) no
whole-object equality exists to poison; (19) all determinism suites
green; (20–21) nonce in no diagnostic text or ordering; (22) call-graph
keys unchanged (reachability keyed by CallableSymbolId only); (23) no
semantic-id retrofit; (24) readiness re-resolves nothing; (25)
comparison is typed, no strings; (26) no ReferencePreparation; (27) no
executor code; (28–29) user docs untouched, exact-path staging; (30)
Step 239 research unmodified; (31) Contract Core still PRE-FREEZE; (32)
no persistent fingerprint invented; (33) no UUID/dependency added; (34)
no test depends on a concrete nonce value (only same/different/issued);
(35) repeated readiness matches; (36) mismatch is not a source
diagnostic (no new diagnostic kind); (37) external identities unchanged;
(38) copy/move neither duplicates nor invalidates tokens; (39) failure
paths fabricate no certificate; (40) mismatch is detectable, never
silently ignored (canonical seam used by all tests).

## 32. Remaining YELLOW

Persistent content fingerprint (separate future question); Step 240
preparation binding of the id (designed, not implemented — by scope).

## 33. RED

None. Specifically: no Contract Core change was needed; lineage attaches
stably to `SourceProgramSemanticAnalysis`; the certificate carries
provenance with zero semantic regression; same-source analyses are
distinguished without hashes; no address/string identity; defaults fail
closed; no silent reuse; determinism is nonce-free; the cross-program
same-symbol adversary is closed; no executor was needed; no user docs or
frozen research touched.

## 34. Commit

`harden program readiness artifact provenance` — exact-path staging, no
amend, no push.

## 35. Repository safety

Tracked tree and index clean after commit; six user-owned docs
untouched/unstaged; frozen research documents unmodified; no
reset/restore/stash/rebase at any point.

## 36. Gate verdict

All §91 pass conditions hold: strong opaque id; fresh id per fresh
analysis; reanalysis distinction; copy/move lineage; verbatim certificate
propagation; repeated-readiness stability; entry independence;
cross-program rejection; fail-closed defaults; semantic-equality,
diagnostic, determinism, call-graph, entry, contract, schema,
serialization firewalls; thread-safe non-reusing issuance; no
pointer/hash/timestamp/PID identity; no executor or preparation code;
all suites green; static analysis clean; zero warnings.

**Step 238-B Provenance Hardening: PASS / FROZEN. Step 240 Reference
Executor Production Gate: OPEN. NOW SAFE TO IMPLEMENT STEP 240 REFERENCE
EXECUTOR.**
