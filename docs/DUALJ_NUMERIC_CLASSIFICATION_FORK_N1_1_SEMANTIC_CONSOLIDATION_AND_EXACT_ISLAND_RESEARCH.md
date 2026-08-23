# DualJ Numeric Classification Fork N1.1 — Semantic Consolidation and Exact-Real Executable Island Research

Status: semantic consolidation implemented; exact execution remains HELD.
Supersedes nothing; extends
[docs/DUALJ_NUMERIC_CLASSIFICATION_FORK_V0_IMPLEMENTATION.md](DUALJ_NUMERIC_CLASSIFICATION_FORK_V0_IMPLEMENTATION.md)
(N1), whose decisions are preserved.

Constitutional statements retained verbatim:

- **`?` marks a semantic fork, not uncertainty.**
- **DualJ does not expose general union types.**
- **Numeric Classification Fork v0 is exactly two NORMAL alternatives.**
- **Mathematical fork validity != runtime classifier availability.**
- **Float64 must not serve as exact Irrational representation** — and,
  generalized for N1.1: approximation of ANY kind (epsilon, rounding,
  decimal appearance, precision escalation without a terminating
  certificate) is never classification authority.

## 1. N1 authority map (A)

| Layer | Artifact | Role |
|---|---|---|
| Source semantic classes | `BuiltinTypeKind::Rational / Irrational` | compiler-owned mathematical classes of exact reals; NOT representations |
| Static operation authority | `include/DualJ/Semantics/NumericClassificationAuthority.h` | sole mint of `Ordinary(T)` / `Fork{Q,I}` verdicts for `+ - *` |
| Fork transport | `Effect::UnresolvedResult`, `FunctionResultAlternative` (identity = payloadType + role, set-like) | producer-kind-agnostic outcome transport |
| Elimination | tail/return forwarding, `try`, `handle`/`case`, `discard` | unchanged from v0.0.1 |
| Execution gate | `supportedSemanticsOf` → nullopt → `UnsupportedRuntimeType` → `ReachableExecutionBindingMissing` | Valid but NotExecutable |

## 2. Completion Contract != Classification Contract (B, C-decision)

N1.1 formalizes that the shared fork kernel carries TWO distinct contract
kinds. Neither kind's formation law may be imposed on the other.

**Completion Contract** (function result alternatives, v0.0.1): the finite
closed set of outcomes a callable is *permitted* to expose. Conservative
over-approximation is legal:

    ObservedOutcomes(f)  ⊆  DeclaredOutcomes(f)

The declared signature is the caller-visible authority. A declared
alternative without body evidence is tolerated — e.g.

    function f() -> Int64 ? String!
        42
    end

remains Valid. This behavior is frozen and pinned by an explicit N1.1
test in `unittests/DualJ/Source/NumericClassificationForkV0Test.cpp`.

**Classification Contract** (numeric authority verdict): the *exact*
mathematical classification of one compiler-owned operation. The verdict
itself must satisfy Coverage, Disjointness, and Genuine Fork/minimality:
the authority must never mint `Fork{Q, I}` for the closed `Q * Q` row.
But this minimality binds the AUTHORITY, not function signatures: a
function contract `-> Rational ? Irrational` is a Completion Contract and
is not rejected merely because its current body only produces `Rational`.

**Vocabulary decision:** no `SemanticForkKind` / origin metadata was added
to the transport. Alternative identity remains exactly
`(payloadType, role)`; the same `Rational NORMAL` alternative is the same
identity regardless of which producer produced it, and no validation,
readiness, diagnostic, or future runtime-classification consumer requires
knowing the introduction authority — evidence validation (below) needs
only the authorized alternative set. The two contract kinds differ in
*formation authority*, which lives in the respective formation sites
(callable contract formation vs. the numeric authority), not in the
transport. Adding metadata with no consumer would be aesthetics, not
semantics.

## 3. Classification Evidence (C, D-model)

Once execution exists, a concrete result must enter exactly one active
branch, and the physical carrier must not be what chooses it. The
commit pipeline is:

    exact computation
      -> candidate exact value
      -> exact classifier
      -> Classification Evidence
      -> validate evidence against the authority's verdict
      -> commit branch-typed semantic value
      -> publish unresolved outcome

Definitions and requirements:

- **Classification Evidence** is an exact witness that one concrete
  computed value belongs to one classification class. Valid forms:
  output of a trusted exact algorithm (e.g. FLINT `qqbar` arithmetic
  maintaining minimal polynomials), a canonical-representation invariant
  (reduced minimal polynomial of degree 1 ⇔ rational), an algebraic
  certificate. Evidence may be *transient* (computed and checked at
  commit time, not stored); it need not be a permanent theorem object.
- Evidence refers to a concrete computed exact value; it never redefines
  the legal fork contract; commit must verify the evidenced branch
  belongs to the statically authorized alternatives; representation
  details must not leak into source semantic authority; impossible or
  unsupported classification fails closed.
- **The authority chain is one-directional**: NumericClassificationAuthority
  (legal result domain) ≠ Runtime Representation (physical mechanism) ≠
  Classification Evidence (exact witness) ≠ Active Alternative Commit
  (publication of an already-authorized branch). Possession of a
  representation is never authority to mint mathematical truth; a runtime
  tag is not mathematical authority.
- **Unknown is not a third branch.** Classifier inability is an
  execution-readiness fact (NotExecutable / NotReady / preparation-
  unsupported / pre-commit execution inability), never a semantic
  alternative. The semantic result stays `Fork{Rational, Irrational}`.

**Failure taxonomy** (kept distinct):

- A. Source Invalid — malformed static classification contract,
  unauthorized operation (`InvalidOperandType`,
  `UnresolvedResultAlternatives`, `DirectResultForwardingMismatch`, …).
- B. Valid but NotExecutable — no runtime representation / no exact
  classifier (`UnsupportedRuntimeType` → `ReachableExecutionBindingMissing`).
- C. EngineFault — internal invariant broken, e.g. runtime evidence
  contradicting the static contract, impossible carrier state.
  B is never collapsed into A, and never faked into success.

**Code status:** the evidence model is DOCUMENTED ONLY — no evidence API
was implemented, because no exact runtime exists to produce or consume it
(dead interfaces would be speculation, not architecture). The authority
chain is frozen in comments in `NumericClassificationAuthority.h`.
NOT IMPLEMENTED.

## 4. Exact-real executable island candidates (D, E)

| Candidate | Domain | Can execute I-involving forks? | Honest classification? | Verdict |
|---|---|---|---|---|
| A — exact rationals only (e.g. GMP `mpq`) | ℚ | **No** — cannot construct any Irrational value; no fork branch reachable | trivial (all values rational) | foundation only, NOT sufficient |
| B — exact real algebraic numbers (minimal polynomial + isolating interval) | Q̄ | **Yes** — √2·√2 → 2 (Rational), √2·√3 → √6 (Irrational), closed under `+ - * /` | exact, decidable (`qqbar_is_rational` ⇔ minpoly degree 1) | **recommended island** |
| C — symbolic expression DAG | syntactic | partially | equality/rationality rapidly incomplete; simplifier becomes shadow semantic authority; equivalence undecidable in general | REJECTED (incomplete by construction) |

Candidate B is the smallest mathematically honest domain that can execute
at least some classification forks and prove BOTH branches with no
tolerance and no approximation.

## 5. External dependency research (F)

Primary-source survey (project documentation; N1.1 session, 2026-08):

| Library | Exact domain | Exact rationality test | Canonical form | License | Deps | Platforms | Exact authority? |
|---|---|---|---|---|---|---|---|
| GMP `mpq` | ℚ | trivial | yes (unique reduced) | LGPLv3 / GPLv2 dual | none | Linux/mac/Win(MinGW; MSVC unofficial) | for ℚ only |
| MPFR | rounded floats (approximation BY DESIGN) | impossible | no | LGPLv3+ | GMP | Linux/mac/Win | **NO** — approximation; honest role: isolating-interval numerics |
| **FLINT 3 `qqbar`** | Q̄ (algebraic) | **`qqbar_is_rational` ⇔ minpoly degree 1 — a proof, not a heuristic** | yes (unique reduced minimal polynomial + `qqbar_equal`) | LGPLv3+ | GMP ≥6.2.1, MPFR ≥4.1.0, pthread | Linux/mac; Windows via CMake (MSVC UNVERIFIED) | **YES** |
| Calcium (`ca`, merged into FLINT 3; standalone archived) | Q̄ + transcendental extensions | `ca_check_is_rational`, three-valued (T_UNKNOWN possible) | not canonical in general | LGPLv3+ (in FLINT) | FLINT | as FLINT | yes but heavier; may answer Unknown — wrong shape for a first island |
| CGAL Algebraic_kernel_d / Sqrt_extension | real algebraic roots | none documented; `Algebraic_kernel_d` provides NO arithmetic on its roots; Sqrt_extension is single-extension only (√2·√3 unrepresentable) and non-canonical | no | LGPLv3+ (verified per-package) | GMP, MPFR, Boost | header-only, all | exact but wrong shape (geometric predicates, not a closed field) |
| Arb (merged into FLINT) | real balls (validated numerics) | cannot prove equality of inexact balls; no rationality predicate | no | LGPLv2.1+ | FLINT/GMP/MPFR | as FLINT | **NO** — certified enclosures, not representation |

Key distinctions confirmed from primary docs:

- **MPFR != exact-real semantics.** Arbitrary-precision floating point is
  still approximation. "Increase precision until it looks rational" is
  not a classifier; any precision-escalation design must state the finite
  certificate that terminates classification. MPFR's honest role is the
  enclosure layer underneath `qqbar` (FLINT uses it internally).
- **FLINT `qqbar` is the smallest honest fit** for the §14 demonstration:
  `qqbar_sqrt(2)*qqbar_sqrt(2)` is real with minimal polynomial x−2
  (rational predicate true → provably Rational, `qqbar_get_fmpq` extracts
  2/1); `qqbar_sqrt(2)*qqbar_sqrt(3)` is real with minimal polynomial
  x²−6 (rational predicate false → provably Irrational). Both directions
  are proofs. **Correction (N1.2 §27):** the evidence law is NOT
  "degree > 1 ⇒ Irrational": `qqbar_t` is complex-capable, and a
  non-real algebraic value (e.g. i, degree 2) belongs to NEITHER DualJ
  Rational nor DualJ Irrational. The law is: `Real(x) ∧ Rational(x)` →
  Rational; `Real(x) ∧ ¬Rational(x)` → Irrational; `¬Real(x)` → not a
  legal value of either class. Also: DualJ `Irrational` means ℝ ∖ ℚ;
  the qqbar island represents only the algebraic subset of it — the
  island is a REPRESENTATION DOMAIN, never the definition of the source
  semantic class.
- Minimal dependency chain for exact algebraic reals:
  GMP → MPFR → FLINT 3 (`-lflint -lmpfr -lgmp -lpthread`), pure C ABI,
  no C++ ABI surface, RAII-wraps cleanly (`qqbar_init`/`qqbar_clear`).
- Packaging: GMP/MPFR/FLINT available via apt/homebrew/vcpkg (vcpkg flint
  MSVC support UNVERIFIED). LGPLv3+ requires project ratification.
- Local machine check (informational only): runtime `libgmp`/`libmpfr`
  shared objects present, no dev headers, **no FLINT installed**.

## 6. Copy vs cleanup (G) — boundary placed, not redesigned

Question: can Rational/Irrational remain semantic **Copy** types even if a
future runtime representation needs dynamic finalization?

Answer: yes, conceptually — source semantic ownership behavior and runtime
representation finalization are different axes, and DualJ currently
derives both from the single `TypeSemantics{assignmentMode,
requiresCleanup}` table (`builtinTypeSemantics`). Decision for N1.1
(option A of the mission): keep `{Copy, false}` but RELABEL it **N1
provisional** in `SemanticTypes.h`:

- **Copy** is the genuine semantic claim: mathematical values are freely
  duplicable; it asserts nothing about storage.
- **no-cleanup** is provisional: with no runtime representation there is
  nothing to finalize. A future exact representation (arbitrary-precision
  limbs, polynomials, intervals, certificates) may own dynamic resources
  requiring runtime finalization — a representation property, NOT a
  semantic ownership category. When a representation lands, the
  semantic-ownership/runtime-finalization boundary must be re-examined
  (likely a split of "requiresCleanup" into source-lifetime vs
  payload-finalizer axes). No lifetime redesign was done in this patch.

## 7. ValueInstance / StorageObject impact (H)

No exact payload exists yet, so nothing pressures the runtime value model
today. Forward analysis for the island: a `qqbar`-backed payload owns
dynamic resources (GMP limbs, polynomial, enclosure); it can be held
behind the existing `shared_ptr<const ...>` payload pattern in
`RuntimeValueStore` (same shape as strings/aggregates), with `copyValue`
minting fresh ValueInstances that SHARE the immutable mathematical
payload — preserving the law that mathematical equality ≠ ValueInstance
identity (two copies of exact 2 are equal values, distinct instances).
The deferred ValueInstance/StorageObject distinction is NOT a blocker for
the narrow island and no redesign was launched. NOT PROVEN in code —
analysis only, to be validated when the island lands.

## 8. Valid / Executable / Ready implications (I)

The N1 gate is unchanged and sufficient: classification classes fail
`supportedSemanticsOf` → per-callable `UnsupportedRuntimeType` →
reachability-gated `ReachableExecutionBindingMissing`. When the island
lands, `supportedSemanticsOf` becomes representation-aware and the
readiness chain needs no new diagnostic kinds. Classifier inability for a
CONCRETE value (not currently reachable in v0) must map to the same B
category (NotExecutable/pre-commit inability), never to a third branch.

## 9. Diagnostic terminology consolidation (§5 executed)

The unresolved-outcome machinery is producer-independent since N1, but
five rejection messages still said "unresolved result call …" — wrong for
`Irrational z = x * y`, where no call exists. Audit found the text
surface is internal: exactly one FileCheck (the N1 lit test) matched the
old wording; no unit test, doc, or language-reference page depends on it.
The messages were therefore generalized in place to
"unresolved result computation cannot …" (same diagnostic KINDS, same
sites, producer-neutral wording). The producer-specific message at the
`analyzeCall` site ("call has unresolved result alternatives …") remains
accurate and unchanged, as does the N1 fork message
("numeric classification fork has unresolved result alternatives …").

## 10. Recommended minimum executable island (J) and decision

**Recommendation (architecture):** FLINT 3 `fmpq` + `qqbar` as the exact
domain and exact classifier. The DualJ evidence law over an exact
algebraic candidate is: `qqbar_is_real(x) ∧ qqbar_is_rational(x)` →
Rational evidence; `qqbar_is_real(x) ∧ ¬qqbar_is_rational(x)` →
Irrational evidence; `¬qqbar_is_real(x)` → rejected as an invalid
runtime-domain state (never classified as Irrational). Classification
evidence = the unique reduced minimal polynomial plus the realness
predicate (transient, checked at commit); commit validates the evidenced
branch against the statically authorized fork before publishing. MPFR/Arb
remain internal enclosure layers, never semantic authority. The qqbar
island is a REPRESENTATION subset of the source classes (algebraic
reals), not their definition.

**NO-GO alternatives (K):** MPFR/Arb as classifier (approximation);
symbolic DAG (incomplete); CGAL kernels (no closed field arithmetic);
hand-rolled algebraic-number engine (a multi-month CAS project, not a
minimal patch); Rational-only island (cannot exercise any fork);
Float64/double anywhere in the classification path (forbidden).

**Decision: PATH A — N1.1 semantic consolidation only; execution HOLD.**

Reasons:

1. The island requires GMP + MPFR + FLINT — the project's FIRST
   third-party runtime dependency beyond LLVM/MLIR. Licensing (LGPLv3+),
   vendoring/packaging, platform (Windows/MSVC), and build-integration
   policy are project-level decisions. Per the dependency policy this
   gate STOPS at architecture recommendation:
   **HOLD — dependency decision required.**
2. Even with the libraries, no source-level constructor for exact values
   exists (no literals, no `sqrt` syntax); execution would be API-level
   only, and new syntax is a dedicated gate (§15 of the mission).
3. Correctness beats feature count: the semantic/compiler slice is fully
   green; nothing is blocked by the HOLD except actual execution.

When the dependency decision is ratified, the implementation order is:
(1) source-constructor gate (dedicated syntax/semantic decision);
(2) `qqbar` payload island behind `RuntimeValueStore`;
(3) transient classification evidence + commit validation;
(4) `supportedSemanticsOf` becomes representation-aware;
(5) the §14 two-branch demonstration.

## 11. Verification of N1.1

- New pinning test: Completion Contract over-approximation for a call
  producer (`-> Int64 ? String!` with body `42` → Valid, two declared
  alternatives) — numeric fork test binary now 61 assertions.
- Approximation audit: the classification path contains no epsilon,
  tolerance, rounding, floor/fabs, or double conversion (grep-verified;
  the only arithmetic on the new path is the constexpr authority table).
- Full Debug regression green, including all N1 and v0.0.1 suites.
