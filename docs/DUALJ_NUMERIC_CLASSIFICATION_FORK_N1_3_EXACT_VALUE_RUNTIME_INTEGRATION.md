# DualJ Numeric Classification Fork N1.3 — Exact Value Runtime Integration and Construction Authority

Status: runtime integration PASS (PATH B); source execution remains HELD.
Extends
[DUALJ_NUMERIC_CLASSIFICATION_FORK_V0_IMPLEMENTATION.md](DUALJ_NUMERIC_CLASSIFICATION_FORK_V0_IMPLEMENTATION.md)
(N1),
[DUALJ_NUMERIC_CLASSIFICATION_FORK_N1_1_SEMANTIC_CONSOLIDATION_AND_EXACT_ISLAND_RESEARCH.md](DUALJ_NUMERIC_CLASSIFICATION_FORK_N1_1_SEMANTIC_CONSOLIDATION_AND_EXACT_ISLAND_RESEARCH.md)
(N1.1), and
[DUALJ_NUMERIC_CLASSIFICATION_FORK_N1_2_EXACT_ALGEBRAIC_RUNTIME_SUBSTRATE.md](DUALJ_NUMERIC_CLASSIFICATION_FORK_N1_2_EXACT_ALGEBRAIC_RUNTIME_SUBSTRATE.md)
(N1.2). No prior decision is undone. No source syntax was added.

Constitutional statements retained:

- `?` marks a semantic fork, not uncertainty.
- DualJ does not expose general union types.
- Float64 / approximate numerics are never Irrational authority.
- Unknown is never a third semantic branch.
- representation != semantic identity; expected type != construction
  authority; runtime tag != classification evidence; mathematical
  equality != ValueInstance identity.

## 1. Runtime value architecture audit (A, mission §1)

From the real code (`include/DualJ/Runtime/ReferenceRuntimeValue.h`,
`lib/DualJ/Runtime/ReferenceRuntimeValue.cpp`):

- **Who owns a dynamic payload?** `RuntimeValueStore::values_`
  (std::map) owns every value for the whole execution. Entries are
  never erased. The store is per-execution, stack-scoped inside the
  executor, so every payload is finalized at store teardown at the
  latest.
- **Payload release:** `releaseDynamicPayload` synchronously drops the
  `shared_ptr` (store is sole owner → immediate destruction), keeping
  the identity tombstone (id + SemanticType + released state). It is
  only ever invoked by the executor for `requiresCleanup` values.
- **Copy law:** fresh ValueInstance identity; scalars copy payload
  inline; aggregates re-mint recursively; String (Move) fails closed.
  "No identity is shared between source and copy" — identity =
  RuntimeValueInstanceId.
- **Copy ⇒ !requiresCleanup is load-bearing:** temporary discharge,
  ledger-empty termination, struct support gate, and scalar switches
  all assume it. Not touched.
- **Payload destructors run:** at `releaseDynamicPayload` (cleanup
  types) or at store teardown (everything else).

## 2. Exact payload ownership model (B, C, D)

Integration points (default-OFF-safe, no FLINT in the generic layer):

- `RuntimeExactRealPayload` — DualJ-owned ABSTRACT base declared in
  `ReferenceRuntimeValue.h`. It carries only
  `classification()`: a RECORD of the already-validated decision made
  at payload construction, never a live tag. The concrete
  `ExactAlgebraicPayload` (FLINT-backed, live-instance instrumentation)
  lives in the optional backend; the default build links zero
  FLINT/GMP/MPFR (ldd-verified).
- `RuntimeValueStore::StoredValue::payload` gained a
  `std::shared_ptr<const RuntimeExactRealPayload>` alternative.
- `mintExactReal(type, payload)` is the Construction-Authority gate at
  the store boundary, fail-closed: type must be builtin
  Rational/Irrational; payload present; payload record must EXACTLY
  match the claimed class. Mismatch → std::nullopt, never repair,
  never fabricate. (One real bug was caught by the test matrix during
  this gate: the first implementation fell through and minted when the
  claimed type was neither Rational nor Irrational — fixed and pinned.)
- `exactReal(id)` accessor; `copyValueRecursive` exact branch.

**Payload sharing decision (C):** a Copy of an exact value mints a
FRESH ValueInstance identity SHARING the same immutable payload object.
What is fresh: the identity. What is shared: the immutable exact
number. Sound because (1) payloads are never mutated (store contract),
(2) the store owns every value for the whole execution, so the shared
payload outlives every referencing identity, (3) proven adversarially:
releasing the source's payload reference leaves the copy fully valid,
and store teardown finalizes the shared payload exactly once
(live-instance counter proof, 2049 assertions).

**ValueInstance / StorageObject / payload decision (D):** exact values
slot into the EXISTING two-level model (identity + store-owned payload)
with no StorageObject redesign — the exact payload is a payload-level
object, like RuntimeStringPayload. Architectural debt recorded: the
frozen header note "no storage object exists for the Step-240 subset"
still holds; exact values did not force the deferred
ValueInstance/StorageObject distinction.

## 3. Copy / finalization ruling (E, mission §22 → outcome A)

`Rational/Irrational = {Copy, requiresCleanup=false}` **PASSES as-is**,
now proven against the real machinery (N1.3.1 recheck — see the N1.3.1
record for the authority-closure and runtime-lifetime hardening that
completed this ruling):

- **semantic Copy: VERIFIED.**
- **source requiresCleanup=false: VERIFIED** — it describes SOURCE
  cleanup obligations (the language promises no deterministic cleanup);
  it does NOT mean "no C++ destructor". The immutable payload is
  finalized by RAII through the store's shared ownership, exactly once.
- **exactly-once host destruction: VERIFIED.**
- **bounded runtime payload lifetime: was NOT PROVEN in N1.3** (dead
  payloads lived until store teardown) — **VERIFIED in N1.3.1**: the
  executor's real death points (temporary discharge, slot retirement,
  frame teardown) now reclaim exact payload references, and the
  bounded-churn discipline is pinned by tests.
- The frozen distinction is explicit: **source cleanup obligation !=
  host/runtime payload finalization != runtime reclamation point.**
- The load-bearing `Copy ⇒ !requiresCleanup` invariant is untouched;
  no executor/ledger/scalar-switch changes were needed.
- Copy != trivial bits; Copy != no C++ destructor. The implementation
  adapted to DualJ semantics; the semantics were NOT bent to qqbar
  (Rational/Irrational did NOT become Move).

## 4. Construction Authority (F, G)

New concept, implemented in the backend
(`include/DualJ/Runtime/ExactValueConstruction.h`,
`lib/DualJ/Runtime/ExactValueConstruction.cpp`):

- **ExactValueConstructionAuthority**: given ONE concrete exact
  candidate, it computes exact evidence (transient), and mints the
  ValueInstance whose StoredValue SemanticType IS the committed class.
  There is intentionally NO requested-type parameter: no caller can ask
  it to manufacture a class. Expected type validates compatibility
  downstream; it is never evidence.
- Distinct from **NumericClassificationAuthority** (static): operand
  classes + operator → legal result domain (`I * I → Fork{Q, I}`). The
  runtime classifier never bypasses either authority.
- Non-real candidates (`i`) are rejected as
  `NonRealCandidate` — an invalid runtime-domain state, never a third
  semantic real type.
- One value, one committed semantic class, known BEFORE publication;
  no post-hoc mutation path exists.

## 5. Runtime branch-commit integration (H)

`commitExactForkOutcome(store, candidate, authorizedVerdict)` runs the
full chain at runtime/API level:

    exact candidate -> exact evidence -> static contract validation
    (commitExactBranch vs the authority's verdict) -> Construction
    Authority mint -> ValueInstance published with the committed class

Proven for BOTH branches exactly: `sqrt(2)*sqrt(2) → exact 2 →
Rational` commit; `sqrt(2)*sqrt(3) → exact sqrt(6) → Irrational`
commit; `Ordinary(Q)` + irrational candidate →
`EvidenceOutsideAuthority` (nothing minted, static authority never
widened); non-real candidate → `NonRealCandidate`.

Executor-level outcome transport (ExecValue alternative tagging,
`handle` execution) is type-agnostic over ValueInstanceIds but has no
exact-arithmetic producer yet — NOT IMPLEMENTED (N1.4+), not blocked
by anything found in this gate.

## 6. Backend ON/OFF separation (I)

- OFF: `dualj` links zero FLINT/GMP/MPFR (ldd-verified); full Debug
  regression exit 0; the abstract base + store mint/accessor are
  backend-agnostic and behavior-neutral.
- ON: `DualJExactAlgebraicBackend` (now also linking
  `DualJReferenceRuntime` PRIVATELY — direction backend→runtime only)
  builds `ExactAlgebraicValue.cpp` + `ExactValueConstruction.cpp`;
  full Debug regression + 2 exact targets exit 0.
- ON without the dependency root fails at configure time via
  `find_path/find_library ... REQUIRED` — no silent disable, no
  Float64 fallback.

## 7. Readiness / source execution status (J)

UNCHANGED: `supportedSemanticsOf` still fails closed for
Rational/Irrational; source execution remains **HOLD**. Remaining
prerequisites for N1.4: authorized source construction paths
(construction provenance), operator execution integration in the
executor (exact binary ops producing committed outcomes), runtime
outcome forwarding through the executor, and the source surface
design itself.

## 8. Files changed (I)

- `include/DualJ/Runtime/ReferenceRuntimeValue.h` — abstract
  `RuntimeExactRealPayload`, variant alternative, `mintExactReal`,
  `exactReal`, Copy-law comment (fresh identity, shared immutable
  payload).
- `lib/DualJ/Runtime/ReferenceRuntimeValue.cpp` — mint gate
  (fail-closed, incl. the neither-Rational-nor-Irrational fallthrough
  fix), accessor, Copy branch.
- `include/DualJ/Runtime/ExactValueConstruction.h` + `lib/DualJ/Runtime/
  ExactValueConstruction.cpp` — `ExactAlgebraicPayload` (record +
  live-instance instrumentation), `constructExactRealValue`,
  `commitExactForkOutcome`.
- `lib/DualJ/Runtime/CMakeLists.txt` — backend TU + runtime link.
- `unittests/DualJ/Runtime/ExactValueRuntimeIntegrationTest.cpp` +
  registration (`check-dualj-exact-value-runtime`).

## 9. Tests (K, mission §37 matrix)

`check-dualj-exact-value-runtime`: **2049 assertions, 0 failures**.

- Rational/Irrational ValueInstance creation with committed class.
- NonReal construction rejection (nothing minted).
- Forged mint attempts: wrong-class payload, Int64 claim, null payload
  — all fail closed.
- Copy freshness: distinct identity, shared payload, mathematical
  equality, same semantic class; release-source-leaves-copy-valid;
  exactly-once finalization.
- Identity vs mathematical equality (independent sqrt(2)s).
- Fork commit both branches + Ordinary(Q) invariant violation +
  NonReal rejection.
- 1000× construct/copy churn + store teardown: live-instance counter
  returns to baseline — no leak, no double-clear.
- N1.2 substrate suite unchanged: 1047 assertions, 0 failures.

## 10. What N1.3 deliberately did NOT do

No source syntax (no sqrt/literals/constructors); no executor exact
arithmetic; no `handle (x * y)` (N2); no persistent `A ? B` bindings
(N3); no general `ExactReal` source type; no Int64→Rational implicit
conversion; no transcendental semantics; no resource/capability gate;
no StorageObject redesign; no readiness lift.

## 11. Next gate

**N1.4 — Exact Value Construction Surface**: source-level construction
of exact values (how exact integers enter Rational; whether Rational
construction exists; whether sqrt is intrinsic/library/compiler-owned;
when a sqrt result is Rational vs Irrational vs a fork; explicit
conversion syntax), then executor integration of exact operators and
outcome forwarding, each under its own authority.
