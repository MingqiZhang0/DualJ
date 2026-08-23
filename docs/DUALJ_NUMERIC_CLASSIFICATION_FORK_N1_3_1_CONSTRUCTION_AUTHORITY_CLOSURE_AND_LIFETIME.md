# DualJ Numeric Classification Fork N1.3.1 — Construction Authority Closure and Exact Payload Runtime-Lifetime Hardening

Status: PASS (both issues closed); source execution remains HELD.
Extends
[DUALJ_NUMERIC_CLASSIFICATION_FORK_N1_3_EXACT_VALUE_RUNTIME_INTEGRATION.md](DUALJ_NUMERIC_CLASSIFICATION_FORK_N1_3_EXACT_VALUE_RUNTIME_INTEGRATION.md)
(N1.3). No prior decision is undone. No source syntax was added.

Retained distinctions: classification record != classification
evidence; backend convention != authority enforcement; source cleanup
!= host finalization != runtime reclamation point; ValueInstance
identity != payload lifetime.

## 1. Issue A — authority-hole audit (B, C)

N1.3 shipped two structural holes that made the Construction Authority
forgeable "in principle, but not by disciplined callers":

1. `ExactAlgebraicPayload` had a PUBLIC constructor
   `(ExactAlgebraicValue, ExactRealClassification)` — any backend code
   could pair `sqrt(2)` with a self-asserted `Rational` record.
2. `RuntimeValueStore::mintExactReal` was PUBLIC — any caller could
   mint through any payload, including a hostile
   `RuntimeExactRealPayload` subclass whose `classification()` lies
   (closing the FLINT concrete class alone would NOT have been enough).

The store's mint validated claim-vs-record only, never the mathematics,
so `lying record + matching claim` passed. Authority by convention is
not authority.

## 2. Final unforgeable construction design (D)

The boundary is now enforced by the type system — smallest design, no
capability framework, no tokens:

- `ExactAlgebraicPayload`: constructor and the `create` factory are
  **private**; `constructExactRealValue` is the sole friend and sole
  creator. The classification record is computed BY the classifier from
  the exact candidate (transient evidence) and recorded immutably —
  `record` is created by evidence, never supplied as evidence.
- `RuntimeValueStore::mintExactReal`: **private**; the two authority
  entry points (`constructExactRealValue`,
  `commitExactForkOutcome`) are its only friends and only callers.
  Because there is no public mint, even a lying subclass cannot enter
  the store — the whole chain is closed, not just the FLINT class.
- The public API surface takes ONLY an exact candidate value (plus, for
  fork commits, the static authority's verdict). There is no parameter
  through which any caller can assert a class.

Note: `create` uses `new` inside `shared_ptr` because `make_shared`
cannot reach a private constructor — same shared-ownership model.

## 3. Forged-record adversarial test (E)

`unittests/DualJ/Runtime/ExactValueRuntimeIntegrationTest.cpp`:

- Compile-time closure: `static_assert(!std::is_constructible_v<
  ExactAlgebraicPayload, ExactAlgebraicValue,
  ExactRealClassification>)` (and rvalue form) — the forged-record
  construction does not compile. (Mint privacy is not expressible as a
  passing static_assert — probing an inaccessible member is a hard
  error, not SFINAE — so it is enforced by the compiler at any attempt
  and documented; a `LyingPayload` attack type is included in the test
  file to document the threat model.)
- Runtime proof: the only expressible paths are the authority entry
  points, and they can never be talked into the wrong class: sqrt(2)
  ALWAYS mints Irrational, exact 2 ALWAYS mints Rational.
- All N1.3 happy paths (Rational/Irrational construction, both fork
  branch commits, Ordinary(Q) invariant violation, NonReal rejection)
  remain green.

## 4. Runtime-lifetime audit and reclamation mechanism (F, G)

N1.3 proved exactly-once destruction but left every dead exact payload
alive until store teardown — unbounded for long-running programs.
N1.3.1 distinguishes the third axis: **runtime reclamation point**.

Mechanism (no GC, no source cleanup, no requiresCleanup change):

- New store primitive `releaseExactRealPayload(id)`: drops the payload
  REFERENCE of a provably-dead exact value, keeping the identity
  tombstone (id + SemanticType + released state) — same tombstone law
  as `releaseDynamicPayload`. Shared payloads stay alive through
  remaining references; only the last live reference finalizes.
  Fail-closed false for unknown/released/non-exact values.
- Wired into the executor's REAL death points (additive; no behavioral
  change for any existing type — the primitive no-ops on non-exact
  payloads):
  - `consumeTemporaryOutcome` — temporary discharge (statement
    boundaries, loop back-edges, branch results, host-call and argument
    boundaries, caller-retained discharge);
  - `retireSlotIfPresent` — slot overwrite/retirement (covers
    loop-local re-initialization);
  - `retireFrameObligations` — frame teardown. Sound because staging
    runs FIRST: Copy results are staged as FRESH identities (the
    slot-resident original is genuinely dead) and Move results vacate
    their source slot during staging.

These call sites are reachable only once exact execution lands
(N1.4+); today they are dormant real machinery, and the discipline is
proven at the store level with the executor's own primitive.

## 5. Copy/shared-payload behavior after reclamation (H)

Pinned by tests: A and Copy(A) share one immutable payload; reclaiming
A's reference keeps B fully valid (identity, type, payload,
mathematics); reclaiming B's reference (the last) finalizes the
payload exactly once; double release fails closed. ValueInstance
identity lifetime is independent of payload lifetime.

## 6. Temporary/loop stress result (I)

5000 create/consume cycles: live exact payload count stays bounded by
the actual live set (1 during, 0 after each cycle), NOT by historical
value count; identity tombstones retained throughout. The N1.3
store-ownership proof (1000 live until teardown) remains as the
ownership/teardown proof. Total suite: **47062 assertions, 0
failures**.

## 7. Ruling recheck (mission §16)

- semantic Copy: VERIFIED.
- source requiresCleanup=false: VERIFIED.
- exactly-once host destruction: VERIFIED.
- bounded runtime payload lifetime: previously NOT PROVEN → now
  VERIFIED (mechanism + bounded-churn tests above).
- N1.3 documentation updated to match this recheck.

## 8. Files changed (J)

- `include/DualJ/Runtime/ExactValueConstruction.h` — private payload
  ctor/factory, friend authority, closure documentation.
- `lib/DualJ/Runtime/ExactValueConstruction.cpp` — `create` via
  `new`+`shared_ptr`, mint through the private gate.
- `include/DualJ/Runtime/ReferenceRuntimeValue.h` — `mintExactReal`
  moved private + friends; `releaseExactRealPayload` declaration.
- `lib/DualJ/Runtime/ReferenceRuntimeValue.cpp` —
  `releaseExactRealPayload` implementation.
- `lib/DualJ/Runtime/ReferenceExecutor.cpp` — three additive
  reclamation hooks (temporary discharge, slot retirement, frame
  teardown).
- `unittests/DualJ/Runtime/ExactValueRuntimeIntegrationTest.cpp` —
  closure proofs, forged-record removal, lifetime/reclamation matrix.
- `docs/DUALJ_NUMERIC_CLASSIFICATION_FORK_N1_3_*` — ruling recheck
  wording.

## 9. Regression (K–N)

- Targeted: `check-dualj-exact-value-runtime` 47062 assertions, 0
  failures; `check-dualj-exact-algebraic-backend` 1047 assertions, 0
  failures.
- OFF full Debug regression: ninja **exit 0** (build + all targets;
  in-progress Stream B executor tests green — the reclamation hooks are
  additive no-ops for existing types).
- ON full Debug regression: ninja **exit 0** (49 PASS banners, lit
  47/47).
- Linkage isolation: default `dualj` links zero FLINT/GMP/MPFR
  (ldd-verified); backend test binaries link exactly the three
  toolchain libraries.

## 10. Source execution status (O) and remaining blockers (P)

UNCHANGED — **HOLD**: no source syntax, no executor exact arithmetic,
no `supportedSemanticsOf` lift. Remaining prerequisites for N1.4:
source construction surface design (construction provenance), executor
exact-operator integration producing committed outcomes (the
reclamation hooks will then activate), runtime outcome forwarding.

No blockers remain from this gate: authority closure PASS, runtime
lifetime closure PASS.

## 11. Verdict (Q)

**PASS + SOURCE EXECUTION HOLD** — the Construction Authority is now
structurally unforgeable, and dead exact payloads are reclaimed at
runtime-death points with DualJ identity and Copy laws intact.
Cleared for N1.4 (Exact Value Construction Surface).
