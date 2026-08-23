# DualJ Numeric Classification Fork N1.2 — Exact Algebraic Runtime Substrate and Representation-Domain Gate

Status: internal substrate PASS (API level); source execution remains HELD.
Extends
[DUALJ_NUMERIC_CLASSIFICATION_FORK_V0_IMPLEMENTATION.md](DUALJ_NUMERIC_CLASSIFICATION_FORK_V0_IMPLEMENTATION.md)
(N1) and
[DUALJ_NUMERIC_CLASSIFICATION_FORK_N1_1_SEMANTIC_CONSOLIDATION_AND_EXACT_ISLAND_RESEARCH.md](DUALJ_NUMERIC_CLASSIFICATION_FORK_N1_1_SEMANTIC_CONSOLIDATION_AND_EXACT_ISLAND_RESEARCH.md)
(N1.1). No N1/N1.1 decision is undone. No source syntax was added.

Constitutional statements retained:

- `?` marks a semantic fork, not uncertainty.
- DualJ does not expose general union types.
- Float64 / approximate numerics are never Irrational authority.
- Unknown is never a third semantic branch.

## 1. Dependency ratification (E)

FLINT 3 is DualJ's first third-party dependency beyond LLVM/MLIR. The
repository has no LICENSE file, no documented dependency policy, and no
CI — so the policy question was escalated to the project owner rather
than guessed. **Owner ruling (this gate): FLINT is approved as an
OPTIONAL, default-OFF backend; provisioning is by source build into the
user's toolchain directory, never by vendoring, FetchContent, or system
package mutation.**

Facts (primary sources, verified fresh in N1.2):

- FLINT **3.6.0** (released 2026-06-29), license **LGPL-3.0-or-later**
  (upstream README + COPYING.LESSER; the vcpkg port's `GPL-3.0-only`
  metadata field contradicts upstream and is treated as a metadata
  error). Dependencies: **GMP ≥ 6.2.1** (LGPLv3/GPLv2 dual), **MPFR ≥
  4.1.0** (LGPLv3+), pthread.
- Build: autotools on Unix; upstream CMake exists **for Windows only**
  and contains explicit `MSVC` branches (AVX flags, PThreads4W,
  `WINDOWS_EXPORT_ALL_SYMBOLS`, static/shared handling). vcpkg ships
  flint 3.6.0 supporting x64-windows (excludes uwp and windows-arm64).
  So: upstream source contains genuine MSVC support logic — VERIFIED.
  DualJ has NOT personally verified FLINT+GMP+MPFR under its intended
  Windows toolchain — NOT PROVEN.
- LGPL obligations (facts, not legal advice): dynamic linking keeps the
  relink/substitution obligation with the user of the library; any
  redistribution of DualJ binaries linked against FLINT must document
  the LGPL components and license texts. Linkage mode (shared vs
  static) and packaging obligations are recorded here as a distribution
  decision still to be made — DEFERRED.
- Local provisioning: m4 1.4.20, GMP 6.3.0, MPFR 4.2.2, FLINT 3.6.0
  built from source into `~/dev/toolchains/flint-3.6.0` (script
  `build-flint-3.6.0.sh` beside it). Two environment findings recorded
  for future bootstrap docs: (a) GMP 6.3.0's K&R configure probes need
  `CFLAGS=-std=gnu17` under GCC 15 (C23 default); (b) m4 1.4.20's
  gnulib conflicts with glibc 2.43's C23 type-generic macros
  (`memchr`/`strchr`/…), patched via `#undef` in the `.in.h` templates.

## 2. FLINT primary-source verification (B)

All verified against https://flintlib.org/doc/qqbar.html,
/building.html, /threading.html, and upstream CMakeLists/README on
flintlib/flint @ main (N1.2 session):

- `qqbar_t` = "a real or complex algebraic number (an element of Q̄) by
  its unique reduced minimal polynomial in Z[x] and an isolating complex
  interval"; "the precision of isolating intervals is maintained
  automatically to ensure that all operations on qqbar_t instances are
  exact." — VERIFIED.
- Lifecycle `qqbar_init` / `qqbar_clear` — VERIFIED; RAII wrapping
  follows the documented lifecycle exactly (FLINT is a C library with a
  stable C ABI; no C++ ABI surface).
- Predicates/arithmetic all exist with documented semantics:
  `qqbar_is_real`, `qqbar_is_rational`, `qqbar_is_integer`,
  `qqbar_degree`, `qqbar_height_bits`, `qqbar_equal`,
  `qqbar_set_fmpq`, `_qqbar_get_fmpq` (aborts on non-rational — guarded
  in the wrapper), `qqbar_add/sub/mul`, `qqbar_sqrt_ui`, `qqbar_i`,
  `qqbar_within_limits`, `qqbar_binop_within_limits` — VERIFIED.
- Complex-capable: `qqbar_i` constructs i; `qqbar_is_real(i)` = 0 —
  VERIFIED (this is the N1.2 correction driver, §3).
- Cost model (documented upstream): an arithmetic op on degrees m and n
  computes and factors an annihilating polynomial of degree m·n;
  "useful for … moderate degree (up to 100, say)"; bits bounds are
  heuristic. Resource/capability gating (`qqbar_within_limits`,
  `qqbar_binop_within_limits`) is a future ENGINE resource policy —
  NOT source semantics, NOT implemented.
- Threading: FLINT uses TLS by default (`--disable-tls` switches to
  mutexes); no per-object concurrent-use guarantee is documented. The
  Reference Executor is single-threaded; concurrency is out of scope.

## 3. Corrected evidence law (C)

N1.1's "degree > 1 ⇒ Irrational" was incomplete: `qqbar_t` is
complex-capable, and i has algebraic degree 2 without being a real
irrational. The frozen DualJ evidence law over an exact algebraic
candidate is now:

    Real(x) ∧ Rational(x)   ->  Rational evidence
    Real(x) ∧ ¬Rational(x)  ->  Irrational evidence
    ¬Real(x)                ->  NOT a legal value of either class

`¬Real` is an engine/precondition state (`NonRealCandidate`), never a
semantic alternative. Degree remains explanatory evidence only. The
N1.1 document was corrected accordingly (its §5 and §10).

## 4. Representation domain: Irrational != algebraic irrational (D, J)

DualJ `Irrational` means ℝ ∖ ℚ — all exact reals not in ℚ, including
transcendentals. The qqbar island represents only exact **algebraic**
numbers. The island is therefore a REPRESENTATION subset of the source
classes, never their definition:

    source semantic class Irrational
      -> current engine representation capability
      -> supported subset: exact real algebraic (irrational part)

Readiness finding: `supportedSemanticsOf` is a pure type-level boolean
("this engine can represent values of this type") with no per-value or
provenance notion. The representation-domain question does NOT require
a readiness redesign: the island's closure is expressed at the
CONSTRUCTION/OPERATION boundary. Every source path that constructs or
transforms exact values in the island stays algebraic by construction
(algebraic +,-,* are field operations over Q̄); a future transcendental
constructor (e.g. `pi`) would be an unsupported callable under the
existing per-callable `UnsupportedRuntimeType` machinery — never a
per-value runtime tag. No readiness changes were made, and
`supportedSemanticsOf(Rational/Irrational)` still fails closed:
**source execution remains HOLD (§21 honored)**.

## 5. Runtime carrier architecture (G)

New optional backend (default OFF; CMake option
`DUALJ_EXACT_ALGEBRAIC_BACKEND`):

- `include/DualJ/Runtime/ExactAlgebraicValue.h` — backend-agnostic
  public carrier API. No FLINT headers; pImpl. The header documents the
  authority boundary and the real-only / representation-domain laws.
- `lib/DualJ/Runtime/ExactAlgebraicValue.cpp` — the ONLY translation
  unit that includes FLINT. RAII: `qqbar_init` in ctor, `qqbar_clear`
  in dtor, deep exact copy via `qqbar_set`, move via unique_ptr.
- ONE carrier backs BOTH semantic classes: there is no
  RationalRuntimePayload/IrrationalRuntimePayload split. A concrete
  value classifies as Rational or Irrational only through evidence;
  the carrier never mints a semantic type.
- Dependency direction is hard: `DualJExactAlgebraicBackend` links
  GMP/MPFR/FLINT PRIVATELY; Source/Semantics targets never see them.
  The default build (option OFF) is bit-for-bit unchanged.

## 6. Classification Evidence — now real (H)

Implemented in the backend:

- `classifyExactAlgebraic(candidate)` → `Rational | Irrational | NonReal`
  (NonReal = engine/precondition state, NOT a branch).
- `commitExactBranch(candidate, authorizedVerdict)` — evidence
  production, validation, and commit in ONE transaction: the evidence
  is transient and bound to THIS candidate by construction (no detached
  evidence object can be applied to another value). Validation is
  against the actual `NumericBinaryOperationVerdict` from the semantics
  layer — the static NumericClassificationAuthority stays superior:
  - `Committed(branch)` — branch authorized;
  - `NonRealCandidate` — invalid runtime-domain state;
  - `EvidenceOutsideAuthority` — e.g. an Irrational candidate under an
    `Ordinary(Rational)` verdict: invariant violation, to be mapped to
    EngineFault by the execution layer; the runtime NEVER widens a
    contract to fit evidence.

## 7. Copy / finalization finding (I)

The frozen invariant `Copy ⇒ !requiresCleanup` is load-bearing in the
executor (temporary discharge, ledger-empty termination, scalar
switches) and was NOT touched. Finding: a Copy-semantic exact value is
safe under the CURRENT architecture because `RuntimeValueStore` owns
every minted value for the duration of one execution and the store is
stack-scoped per `executeReferenceProgram` — a `shared_ptr<const>`
exact payload would be finalized exactly once (RAII) at store teardown
at the latest, with no leak and no double-clear. What that model does
NOT provide is ledger-grade deterministic finalization at language
semantic points — acceptable for immutable mathematical values with no
observable side effects, and consistent with `{Copy, false}` making no
cleanup promise. No lifetime redesign was done. ValueInstance-level
integration (store payload variant, Copy mint path, identity law
tests) is N1.3+ work — NOT IMPLEMENTED.

## 8. Trust boundary (§16 executed)

DualJ trusts: FLINT's qqbar arithmetic correctness, its minimal
polynomial maintenance, its exact predicates, GMP integer arithmetic,
and the MPFR/Arb enclosure machinery qqbar uses internally. The trusted
proposition is "the qqbar algorithm produces an exact algebraic result
with an exact certificate" — never "an approximation looked
convincing". FLINT does not define DualJ source types, operator
contracts, legal alternatives, or source semantics; replacing the
backend must leave `NumericClassificationAuthority` byte-identical.

## 9. Tests (L) — `unittests/DualJ/Runtime/ExactAlgebraicBackendTest.cpp`

Registered as `check-dualj-exact-algebraic-backend`, built only when
`DUALJ_EXACT_ALGEBRAIC_BACKEND=ON`. **1047 assertions, 0 failures.**
Coverage (mission §24 matrix):

1. RAII churn (1000× construct/move/copy-assign/destroy) — no
   double-clear, no use-after-clear.
2. 1/2 → real, rational, degree 1, exact extraction (1,2).
3. sqrt(2) → real, non-rational, Irrational evidence.
4. sqrt(2)·sqrt(2) → exactly 2 → Rational evidence (no tolerance).
5. sqrt(2)·sqrt(3) → exactly sqrt(6) → Irrational evidence.
6. i → NonReal; NEVER Irrational; commit rejected against both an
   Ordinary and a Fork verdict.
7. sqrt(2) under `Ordinary(Rational)` → EvidenceOutsideAuthority;
   under `Ordinary(Irrational)` → Committed(Irrational).
8. integer 2 under `Ordinary(Rational)` → Committed; under `Fork{Q,I}`
   both evidence branches commit to their respective classes;
   validation is against declared alternatives only.
9/10. Copy: mathematically equal, independent object; identity is not
   mathematical equality.
11/12. Lifecycle is RAII by construction (see 1).
13. No approximate classification: the backend contains no `double`,
    `float`, epsilon, tolerance, round, floor, or fabs (grep-pinned).

Also pinned: sqrt(2) + (1 − sqrt(2)) = exactly 1 (the authority's
I + I fork witness, closed through exact arithmetic).

## 10. Build integration (§25/§26 executed)

- Root option `DUALJ_EXACT_ALGEBRAIC_BACKEND` (default OFF).
- Backend lib + tests exist only when ON; dependency discovery via
  `find_path`/`find_library` with the standard `CMAKE_PREFIX_PATH`
  hint (e.g. `-DCMAKE_PREFIX_PATH=$HOME/dev/toolchains/flint-3.6.0`).
- The default DualJ build has no FLINT/GMP/MPFR anywhere: availability
  may change Executable/Ready in the future, never the meaning of
  Valid source — there are not two semantic languages.

## 11. What N1.2 deliberately did NOT do

- No source syntax: no `sqrt(...)`, no literals, no constructors, no
  `handle (x * y)`, no persistent `A ? B` bindings (N3), no N2.
- No change to `supportedSemanticsOf` — source execution stays HOLD.
- No RuntimeValueStore payload variant yet (N1.3+ integration point).
- No resource/capability gate (`qqbar_within_limits` documented only).
- No transcendental semantics (pi, e, exp, log, trig): outside the
  algebraic island by definition.
- No division classification (separate gate).
- No StorageObject redesign (not a blocker for the narrow island).

## 12. Next gate

**N1.3 — Exact Value Construction Surface**: source-level construction
of exact values (exact integer promotion, Rational construction,
algebraic roots) with construction provenance, RuntimeValueStore
payload integration, ValueInstance Copy law tests, and the readiness
lift from API-level substrate to source execution — each under its own
authority, in that order.
