# DualJ Struct Production Phase 2B — Final Mint Encapsulation

Addendum to `DUALJ_STRUCT_PHASE2B_GLOBAL_SEMANTIC_IDENTITY_CLOSURE.md`
and `DUALJ_STRUCT_PHASE2B_FINAL_TEST_CAPABILITY_ISOLATION.md`.
Status: **PASS / FROZEN**. This is the last identity-mainline patch: a
mechanical capability-encapsulation change. No identity model, no
formation behavior, no runtime behavior changed.

## 1. Baseline

- HEAD `dd7b3b1`, branch `feat/duj-dialect-bootstrap`; all Struct
  phases uncommitted; untracked research docs untouched.
- `build-linux`: 16/16 PASS (TypeUniverse 122, TypeContext 161
  assertions; Syntax 20 cases); lit 10/1; `git diff --check` PASS.
- Greps: `IdentityFixtureForge` 0, `SemanticDomainIssuer` 0,
  `MvmTypeKind::Struct` 0, `recordSemantics` 0.
- Mint surface pre-change: declaration
  `include/DualJ/Semantics/SemanticTypes.h:117`, definition
  `lib/DualJ/Semantics/SemanticTypes.cpp:10`, one call site
  (TypeUniverse constructor), one friend declaration on
  `TypeUniverseId`.

## 2. Exact residual

`identity_detail::mintFreshTypeUniverseId()` — a public-header-declared
free function returning a fresh `TypeUniverseId` — was callable from
any ordinary production TU. The returned id could not reconstruct any
authority or forge any local identity (all such constructors are
closed), so identity correctness was not at stake; the residual is a
capability-surface violation of the cleaner model: only TypeUniverse
should be able to acquire a fresh domain.

## 3. Pre-fix ordinary-TU reproduction

Scratch TU (public include path, no test flags, links only
DualJSemantics):

```cpp
auto id = dualj::semantics::identity_detail::mintFreshTypeUniverseId();
```

Compiled and printed `minted domain value=1`. **MINT CAPABILITY
EXPOSURE CONFIRMED.** Post-fix the identical TU fails:
`error: no member named 'mintFreshTypeUniverseId' in namespace
'dualj::semantics::identity_detail'`. Scratch removed after evidence.

## 4. Why friend != caller restriction

`friend` on the private constructor restricts who may CONSTRUCT the
id; it never restricts who may CALL the befriended function once that
function is visible. A public-visible friend mint therefore handed the
mint capability to every translation unit. The fix removes the
function from the visible surface entirely rather than renaming it
(renaming or re-namespacing would preserve the capability).

## 5. Severity classification

Capability encapsulation only. Pre-fix, the exposed mint produced only
a NEW, never-before-issued domain value: it could not forge an
existing nominal type, reconstruct a universe, create a same-domain
divergent authority, mint local nominal ids, or obtain TypeSemantics.
Invariants I–V held before this patch; this patch adds Invariant VI.

## 6. Chosen fix

- `TypeUniverseId`'s only friend is now `class TypeUniverse`.
- `DomainScopedId`'s only friend remains `class TypeUniverse`.
- The free mint function is deleted from the public header and from
  the library's visible surface. The process counter and claim logic
  moved into a translation-unit-private `freshTypeUniverseDomainValue()`
  in `SemanticTypes.cpp`.
- `TypeUniverse::TypeUniverse()` is defined out-of-line in
  `SemanticTypes.cpp`; it is the only code that turns a fresh raw
  value into a `TypeUniverseId`.
- No issuer/manager/registry abstraction was introduced.

Final authority graph:

```
TU-private process counter (SemanticTypes.cpp)
        |  fresh raw uint64 only
        v
TypeUniverse()          <- sole TypeUniverseId constructor access
        |
        +-> TypeDeclarationId     (declareNominalType only)
        +-> NominalTypeInstanceId (canonicalInstance only)
```

## 7. Final TypeUniverseId constructor authority

`friend class TypeUniverse;` — nothing else. static_asserts unchanged:
not constructible/convertible from `uint64_t`, not default
constructible.

## 8. Final TypeUniverse construction path

`TypeUniverse()` (out-of-line, mints internally). No
identity-accepting constructor exists. `SourceProgramTypeContext()`
just owns one; the analysis drivers take no identity parameters.

## 9. Process counter location

`lib/DualJ/Semantics/SemanticTypes.cpp`, anonymous namespace, single
`static std::atomic<std::uint64_t>` — exactly one per process image.
Unchanged algorithm: monotonic, relaxed CAS (uniqueness only), zero
never issued, settles on the UINT64_MAX sentinel, abort on exhaustion,
never wraps, never reuses.

## 10. Public API surface after fix

No callable `() -> TypeUniverseId` exists in any public header (grep
audit). Observation accessors (`identity()`, `universe()`, `local()`,
`value()`) remain read-only and capability-free.

## 11. tryClaim helper disposition

`identity_detail::tryClaimTypeUniverseDomainValue(atomic&)` remains in
`SemanticTypes.h`: it operates on raw counters, returns raw integers,
and cannot construct a `TypeUniverseId` (the constructor is closed and
befriended only by TypeUniverse). It is retained so the exhaustion and
concurrency tests keep exercising the exact production transition.
Recorded as accepted, non-blocking API-hygiene debt.

## 12. Exhaustion behavior retained

`claimPrimitiveExhaustionIsExplicit` passes unchanged (fixture
counters near the boundary; explicit failure, sentinel settle, no
wrap, zero never published).

## 13. Concurrency behavior retained

`concurrentClaimsNeverDuplicate` passes unchanged (8 threads × 500
claims, complete duplicate-free coverage).

## 14. All TypeUniverseId mint-capable sites

Exactly one: `TypeUniverse::TypeUniverse()` in SemanticTypes.cpp. No
factory, wrapper, friend function, or helper anywhere else (grep audit
over include/lib).

## 15. Authority reconstruction audit

`TypeUniverse(TypeUniverseId)` and
`SourceProgramTypeContext(TypeUniverseId)` do not exist;
non-constructibility static-asserted. No reconstruction surface.

## 16. Local nominal mint audit

`TypeDeclarationId`: `TypeUniverse::declareNominalType` only.
`NominalTypeInstanceId`: `TypeUniverse::canonicalInstance` only.

## 17–18. Fixture/issuer absence

`IdentityFixtureForge`: 0 references. `SemanticDomainIssuer`: 0
references. Neither was reintroduced in any form.

## 19. Future DSO constraint

Invariant V unchanged (document-only): every component producing
mutually comparable SemanticTypes in one runtime comparison scope must
share one identity mint. No plugin/DSO infrastructure implemented.

## 20. Test results

`build-linux`: full ninja clean, 16/16 binaries PASS (TypeUniverse 122,
TypeContext 161, Syntax 20). `build` (second tree): full build clean,
16/16 PASS.

## 21. lit

`ninja check-standalone`: 11 discovered, 10 passed, 1 unsupported —
baseline preserved.

## 22. git diff --check

PASS.

## 23. Final gate verdict

G1–G36: all PASS. Highlights: G2 direct mint capability reproduced
pre-fix and unexpressible post-fix (name absent from public headers);
G3–G5 ordinary callers cannot mint; TypeUniverse is the sole
domain-acquisition authority; G6–G8 one thread-safe,
exhaustion-explicit root retained; G9–G13 non-constructibility
static-asserted; G14–G15 forge/issuer absent; G16–G21 invariants and
semantics unchanged; G25–G30 concurrency, exhaustion, both build
trees, lit, diff-check green; G31–G36 no Phase 3 / runtime / Step 240
/ .policy / forbidden-enum work.

### Frozen invariants (final)

- **I — Comparison-Scope Injectivity.** Equal nominal identity in one
  runtime comparison scope implies the same TypeUniverse authority and
  the same local nominal allocation.
- **II — Authority Non-Reconstruction.** Observing/copying a
  TypeUniverseId cannot reconstruct a TypeUniverse.
- **III — Local Identity Non-Forgery.** TypeDeclarationId and
  NominalTypeInstanceId are minted only by TypeUniverse.
- **IV — Stable-Identity Separation.** Current ids are ephemeral
  process-local compiler identities; stable module/package/cache/ABI
  identity is separate future work.
- **V — Comparison-Scope Runtime Uniqueness** (document-only future
  integration constraint): one shared identity mint per runtime
  comparison scope.
- **VI — Domain Mint Encapsulation.** Ordinary compiler callers cannot
  mint TypeUniverseId directly; fresh semantic domains are acquired
  only through construction of their owning TypeUniverse authority.

**Struct Phase 1: FROZEN. Phase 1A: FROZEN. Phase 2: FROZEN.**
**Phase 2A: SUPERSEDED BY FINAL IDENTITY MODEL.**
**Phase 2B: PASS / FROZEN.**
**Nominal Identity: CLOSED. Nominal Type Formation: CLOSED.**
**Identity Capability Surface: CLOSED.**
**IDENTITY RESEARCH: STOP.**
**Struct Production Phase 3: CODE GO.**
