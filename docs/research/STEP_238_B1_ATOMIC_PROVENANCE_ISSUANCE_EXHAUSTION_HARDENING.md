# Step 238-B1 — Atomic Provenance Issuance Exhaustion / Wraparound Hardening

Status: PRODUCTION HARDENING RECORD (very narrow scope). Corrects exactly
one defect: the `ProgramAnalysisInstanceId` issuance transition at the
uint64_t exhaustion boundary under concurrency. The Step 238-B provenance
architecture is retained in full. No executor, no preparation, no
semantics changes.

ERRATUM: Step 238-B's claim that "`fetch_add` returning 0 then abort
prevents silent reuse under concurrent exhaustion" (its §8/§25 wording:
"if it ever did, issuance fails closed by aborting rather than silently
reissuing a live token") is SUPERSEDED by this document. The failure
mode below shows the claim false at the boundary. Every other part of
the Step 238-B provenance constitution remains in force; the Step 238-B
record is intentionally left unedited to preserve the audit chain.

## 1. Repository reality

- Working tree `/home/mingqi-zhang/dev/projects/DualJ`, branch
  `feat/duj-dialect-bootstrap`, starting HEAD
  `9ea2aa367f76533fa3309fe6908e4780f4c0182a` ("harden program readiness
  artifact provenance") — matches the expected baseline.
- Six user-owned untracked docs under `docs/` untouched throughout.

## 2. Starting HEAD

`9ea2aa367f76533fa3309fe6908e4780f4c0182a`. Step 238-B is RETAINED, not
reverted: no reset/revert/restore/amend of `9ea2aa3` at any point.

## 3. Baselines before

All eight targets PASS with the Step 238-B counts: readiness 555
assertions / 24 fixtures / 79 classification certificates / 16+41+28
matrix cases / 4 external / 6 graph / 3 determinism / 451 stress /
provenance 12 / cross-program 6 / reanalysis 2 / copy-move 2; formation
2393/7; invocation 1342; lexical 1114; quantity 4068; control-flow 1856;
source-results (syntax 12 + result-producer 307 + invocation); semantics
`RESULT_PROJECTION_INTEGRATION_PASS`.

## 4. Original Step 238-B issuance implementation

```cpp
static std::atomic<std::uint64_t> next{1};
const std::uint64_t value = next.fetch_add(1, std::memory_order_relaxed);
if (value == 0)
  std::abort();
return ProgramAnalysisInstanceId{value};
```

The mutation (`fetch_add`) happens BEFORE the exhaustion check. The check
can therefore only ever react to an already-published illegal state.

## 5. Exact concurrency wrap bug

`std::atomic::fetch_add` is data-race-free but provides no pre-mutation
guard: the wrap transition `MAX → 0` is itself a legal atomic
modification. Detecting `old == 0` after the fact cannot un-publish the
wrap, and nothing prevents a third thread from claiming a wrapped value
before the detecting thread reaches `abort`.

## 6. Counterexample interleaving

```
shared counter = UINT64_MAX
A: fetch_add → old=MAX,     counter becomes 0      (A returns MAX)
B: fetch_add → old=0,       counter becomes 1      (B heads for abort)
C: fetch_add → old=1,       counter becomes 2      (C returns id 1)
```

C's id 1 was already issued at process start — a duplicate lineage token
returned from a "successful" issuance, even though every single
`fetch_add` was perfectly thread-safe. Atomicity of each step does not
imply correctness of the sequence.

## 7. Scope boundary

Changed: the issuance transition (now a compare-and-claim primitive) and
its boundary/concurrency tests. Unchanged: `ProgramAnalysisInstanceId`
type, its equality/fail-closed match semantics, analysis lineage
issuance, certificate shape and propagation, copy/move lineage,
entry/readiness semantics, diagnostics, contracts, schema, and every
other baseline behavior. No executor, no preparation, no runtime
numerics, no Struct, no Step 239 document edit, no Step 238-B record
edit.

## 8. Corrected issuance invariant

Let `N` be the atomic next-state. Initially `N = 1`. For every
successful claim `v`: `1 <= v <= UINT64_MAX - 1` and the transition is
`N = v → N = v + 1`. When `N = UINT64_MAX`, no successful transition
exists and `N` remains `UINT64_MAX` forever (sticky sentinel). Therefore
0 is unreachable from every production transition, and no value in the
issued range `1 .. UINT64_MAX - 1` is ever issued twice — by
construction, not by uptime estimates.

## 9. Chosen algorithm

Pre-check + CAS loop (`detail::tryClaimProgramAnalysisIssuanceValue`,
`include/DualJ/Source/SourceProgramReadiness.h`):

```
loop:
    current = next.load(relaxed)
    if current == 0 or current == UINT64_MAX: return Exhausted
    if compare_exchange_weak(current, current + 1, relaxed, relaxed):
        return Issued(current)
```

Exhaustion is checked BEFORE any mutation; the last successful claim is
`UINT64_MAX - 1` and the counter settles on the sentinel `UINT64_MAX`.
This is exactly the mission's preferred direction; the alternative
(mutex-protected precheck/increment) was not needed.

## 10. Linearization point

The successful `compare_exchange_weak` is the linearization point of one
claim. Two threads cannot claim the same value: only one CAS can
succeed against a given current state; every loser retries with the new
state and either claims a fresh value or observes the sentinel. This is
the direct uniqueness argument for the concurrent boundary.

## 11. Exhausted-state representation

`UINT64_MAX` is permanently reserved as the sticky exhaustion sentinel
and is never issued. The issued space is `1 .. UINT64_MAX - 1`. The
internal transition result is `std::optional<std::uint64_t>` (`nullopt`
= Exhausted) — never "0 means exhausted", because 0 is the
forbidden/unissued sentinel.

## 12. Why zero is unreachable

Initial state is 1. The only state transition is CAS `v → v + 1` with
`v <= UINT64_MAX - 1` enforced before the CAS, so `v + 1 <= UINT64_MAX`.
No transition targets 0, and the sentinel check rejects `current == 0`
before any mutation, so even a hypothetical zero-initialized counter
cannot be claimed from (tested).

## 13. Why duplicate issuance is impossible

Every claim is one CAS from state `v` to `v + 1`; modification order on
the atomic is total, so the sequence of claimed values is strictly
increasing with no repeats; once the sentinel is reached no further
claim succeeds. No wrap exists, so no value can recur.

## 14. Memory-order justification

`memory_order_relaxed` is retained. The issuer requires only atomic
modification-order consistency to serialize unique state transitions; the
token publishes no program-semantic payload, so there is no
acquire/release data-dependency to honor. Upgrading to seq_cst would buy
nothing and was not done. Relaxed here is not "thread-unsafe": the CAS
itself is the synchronization.

## 15. Production wrapper behavior

`issueProgramAnalysisInstanceId()` (unchanged signature): claims from the
process-global counter via the primitive; on Exhausted it calls
`std::abort()` — fail closed, internal infrastructure failure. Callers
never see an optional or an unissued "valid" analysis.

## 16. Internal exhaustion behavior

Exhaustion is an internal infrastructure boundary: `std::abort()`. No
`SourceDiagnosticKind`, no `CompilationUnitInvalid`, no user recovery
path, no id recycling, no live-set registry, no epoch design. The
mission's §8 choice (never issue the last slot) is adopted.

## 17. Test seam design

The transition lives in `detail::tryClaimProgramAnalysisIssuanceValue`,
a small inline primitive in the program-layer header operating on a
caller-supplied `std::atomic<std::uint64_t>&`. Boundary tests drive
LOCAL counters seeded near `UINT64_MAX` and therefore exercise the exact
production transition code — not a duplicated test model. The seam
returns raw counter values only: it cannot forge
`ProgramAnalysisInstanceId` tokens (token construction stays private to
the canonical issuer). There is no public raw-id constructor, no global
counter reset hook, no environment variable, no test-only production
semantics.

## 18. Sequential near-wrap certificate

Local counter at `UINT64_MAX - 2`: claims return `MAX-2` then `MAX-1`;
third and fourth attempts return Exhausted; state is `UINT64_MAX`
throughout exhaustion; never 0, never 1. `provenance_exhaustion_cases`
includes this case.

## 19. Concurrent near-wrap certificate

Local counter at `UINT64_MAX - 1`, 8 threads released by a deterministic
atomic start flag (no sleeps), repeated 50 rounds: exactly one success
per round (value `MAX-1`), all others Exhausted, final state the
sentinel, zero never published. `provenance_concurrency_cases=50`.

## 20. Normal concurrent uniqueness certificate

8 threads × 1000 claims on a local counter starting at 1: all 8000
claims successful, all nonzero, all distinct (set cardinality == total),
final counter `8001`. `provenance_concurrency_cases` includes this case.

## 21. Sticky-exhaustion certificate

From the sentinel, 100 further attempts: all Exhausted, state unchanged
(also directly protects against the old race shape). Plus: a
zero-initialized local counter fails closed and is never claimed from.

## 22. Existing provenance regression

All 555 prior readiness assertions remain green; the suite now totals
667 assertions (112 new). Every Step 238-B provenance semantic is
bit-preserved: fresh analysis → fresh id; same-source reanalysis →
distinct ids with equal semantic projections; copy/move lineage;
repeated-readiness stability; entry-selection independence; certificate
propagation; unissued fail-closed; cross-program same-symbol rejection.

## 23. Same-source reanalysis

Unchanged and green: two analyses of identical source have equal unit
status, equal edges, equal readiness outcomes, and distinct provenance.

## 24. Copy/move lineage

Unchanged and green: copies and moves preserve the token; no re-issuance
anywhere.

## 25. Cross-program adversary

Unchanged and green: A+A / B+B match, A+B / B+A mismatch, with
numeric-equal entry symbols across programs. The allocator change does
not touch the match seam.

## 26. Strong-type firewall

The ten compile-time isolation `static_assert`s are unchanged and green;
the primitive exposes raw counter values, not tokens.

## 27. Diagnostic firewall

Zero new diagnostics; the nonce appears in no diagnostic kind, message,
or ordering. Exhaustion has no source-level representation.

## 28. Contract Core firewall

`PublicContract*`, `CanonicalCallableContract.h`, `FunctionSemantics.h`,
serialization, fingerprints, compatibility classifier: untouched
(verified by diff). Contract Core V0 remains PRE-FREEZE.

## 29. No-persistence firewall

No disk writes, no serialization, no fingerprint embedding, no UUID, no
`random_device`, no `system_clock`, no PID/thread-id, no source hash, no
pointer identity (grep audit of the touched files).

## 30. No-executor firewall

The diff contains no `ReferenceProgramPreparation`, `ReferenceRuntime*`,
`executeReference*`, runtime frames, runtime ledgers, or numeric
execution. Step 240 scope remains untouched.

## 31. Static analysis

Toolchain clang++ 22.1.6, real Ninja flags: both touched TUs
(`SourceProgramReadiness.cpp`, `SourceProgramReadinessTest.cpp`)
`--analyze` exit 0, zero findings; exit statuses captured directly.

## 32. Warning audit

Forced recompile of both touched TUs with the full real warning set:
0 warnings. `std::thread` required no CMake/link change (host glibc
integrates pthread; verified by a clean build).

## 33. Repeat-test/flakiness audit

The complete readiness suite was executed 50 consecutive times: 0
intermittent failures. Concurrency assertions bind counts and set
properties (exactly-one-winner, uniqueness), never which thread won;
start coordination uses an atomic ready-count + start flag, no sleeps.

## 34. Full baselines after

All eight targets PASS: readiness 667 assertions / 24 fixtures /
79 classification certificates / 16+41+28 matrix cases / 4 external /
6 graph / 3 determinism / 451 stress / provenance 12 / cross-program 6 /
reanalysis 2 / copy-move 2 / provenance_issuance 1 /
provenance_exhaustion 3 / provenance_concurrency 51; formation 2393/7;
invocation 1342; lexical 1114; quantity 4068; control-flow 1856;
source-results (syntax 12 + result-producer 307 + invocation); semantics
`RESULT_PROJECTION_INTEGRATION_PASS`. No unrelated count moved.

## 35. Files changed

- `include/DualJ/Source/SourceProgramReadiness.h` (+`#include <atomic>`,
  +detail transition primitive)
- `lib/DualJ/Source/SourceProgramReadiness.cpp` (issuance rewritten onto
  the primitive)
- `unittests/DualJ/Source/SourceProgramReadinessTest.cpp` (+boundary /
  concurrency / stickiness suite, +3 counters)
- `docs/research/STEP_238_B1_ATOMIC_PROVENANCE_ISSUANCE_EXHAUSTION_HARDENING.md`
  (this record)

No CMake changes. No other production file touched.

## 36. Adversarial matrix

All 40 mission items PASS: (1–2) normal and concurrent issuance unique
(8000-claim uniqueness certificate); (3–4) zero never issued and never
published as next-state (initial-1 invariant + zero-counter test); (5)
MAX detected before mutation (pre-check CAS); (6) sentinel sticky
(100-attempt test); (7) MAX-1 claimed at most once (sequential
certificate); (8) concurrent MAX-1 race has exactly one winner (50
rounds); (9–10) exhaustion never returns 1 or any low id (sticky test);
(11) repeated exhausted attempts never mutate state; (12) no
fetch_add/post-wrap path remains (grep audit); (13–16) no pointer, no
source hash, no UUID, no timestamp; (17) no id recycling (monotone
non-reuse); (18) no global reset hook; (19) no public raw-id
constructor; (20) no test-only production semantics (tests drive local
counters); (21–25) fresh/reanalysis/copy/move/repeated-readiness
semantics green; (26) entry selection independent; (27) certificate
propagation unchanged; (28) invalid analysis issues no certificate; (29)
unissued still matches nothing; (30) cross-program same-symbol rejected;
(31) semantic equality nonce-free; (32) diagnostic ordering unchanged;
(33–34) Contract Core and schema untouched; (35–36) no executor or
preparation code; (37) user docs untouched; (38) Step 239 document
untouched; (39) Step 238-B record preserved unedited; (40) no flaky
concurrency test (50/50 clean runs, deterministic start coordination).

## 37. Remaining YELLOW

None new. (64-bit exhaustion remains practically unreachable, but
correctness no longer relies on that fact.)

## 38. RED

None. All §81 hard-red checks are negative: the shared counter can never
transition to 0; successful ids can never repeat; fail-closed precedes
any invalid transition; no correctness rests on "abort will probably
happen first"; boundary tests exercise the production primitive itself;
no forge/reset/recycling seams; no diagnostic, schema, or executor
changes; the provenance architecture is not rewritten; concurrency tests
are stable; the existing 555 assertions are green.

## 39. Commit

`harden provenance issuance exhaustion` — exact-path staging, no amend
of `9ea2aa3`, no push.

## 40. Repository safety

Tracked tree and index clean after commit; six user-owned docs
untouched/unstaged; frozen research documents unmodified; no
reset/restore/stash/rebase at any point.

## 41. Gate verdict

Every §82 pass condition holds: the issuer never publishes zero, never
wraps, issues process-unique ids, checks exhaustion before any invalid
transition, and sticks at the sentinel; concurrency edge, normal
uniqueness, and stickiness are directly certified against the production
primitive; every prior provenance semantic is unchanged; all eight
targets pass; static analysis and warnings are clean; staging was exact.

**Step 238-B1: PASS / FROZEN. Step 238-B: PASS / FROZEN (as hardened by
Step 238-B1). Step 240 Reference Executor Production Gate: OPEN. NOW
SAFE TO IMPLEMENT STEP 240 REFERENCE EXECUTOR.**
