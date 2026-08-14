# DualJ Struct Production Phase 2B — Final Hardening: Test Capability Isolation

Addendum to `DUALJ_STRUCT_PHASE2B_GLOBAL_SEMANTIC_IDENTITY_CLOSURE.md`.
Status: **PASS / FROZEN**. This is the last identity-mainline change.
It removes the one remaining production-visible test capability
(`identity_detail::IdentityFixtureForge`) and changes no identity model,
no formation behavior, and no runtime behavior.

## 1. Baseline (recorded before any modification)

- HEAD `dd7b3b1`, branch `feat/duj-dialect-bootstrap`; Phase 1/1A/2/2A/
  2B changes uncommitted; untracked research docs untouched.
- `build-linux`: 16/16 test binaries PASS (TypeUniverse 119,
  TypeContext 161 assertions; Syntax 20 cases); lit 10 passed /
  1 unsupported; `git diff --check` PASS.
- Greps: `MvmTypeKind::Struct` 0, `recordSemantics` 0,
  `SemanticDomainIssuer` 0.
- `IdentityFixtureForge`: 4 occurrences in
  `include/DualJ/Semantics/SemanticTypes.h` (forward declaration, two
  friend declarations, definition), 10 in SemanticTypesTest.cpp, 7 in
  TypeUniverseTest.cpp.

## 2. Exact residual

`IdentityFixtureForge` was defined in the production public header
`include/DualJ/Semantics/SemanticTypes.h` and held friend access to the
private constructors of `TypeUniverseId` and `DomainScopedId`. Its
safety argument was "production callers: 0" — caller discipline, not
structural isolation.

## 3. Pre-fix capability reproduction

A scratch ordinary production-shaped TU (public include path, no test
flags, links only DualJSemantics) called
`identity_detail::IdentityFixtureForge::universe(7)` and
`::instance(universe.identity(), realInstance->local())`. It compiled
and ran: the forged instance compared equal to the real nominal
identity AND passed `isKnownInstance`. **CAPABILITY LEAK CONFIRMED.**
Scratch removed after evidence capture. Post-fix, the same TU fails to
compile (no such name).

## 4. Why namespace/detail is not access control

`identity_detail` is a naming convention: every TU including
`SemanticTypes.h` could name and call the forge. "detail" communicates
intent to humans; it grants no type-system boundary. Combined with RED
C of Phase 2B (a forged value equal to a real one passes membership and
semantics queries), a production-visible forge meant TypeUniverse was
not the sole mint-capability holder — Invariant III held only by
discipline.

## 5. Forge call-site inventory (pre-fix)

- SemanticTypesTest.cpp: 2 constexpr domain fixtures + 8 forged
  `instance(...)` uses inside `static_assert`s (nominal intrinsic
  nullopt, builtin!=nominal, same-domain distinct, cross-domain
  same-local distinct, kind/asBuiltin).
- TypeUniverseTest.cpp: forged bogus-local instance
  (`unknownInstanceIsDetectedNotUndefined`), forged bogus-local
  declaration (`foreignDeclarationCannotInstantiate`), 5 forged values
  in `orderingIsDomainThenLocal`.

## 6. Test dependency inventory (why each needed forging)

- SemanticTypesTest static_asserts: **constexpr convenience only** —
  nominal identity VALUES were needed at compile time. Equivalent
  runtime coverage existed in TypeUniverseTest.
- Bogus-local fixtures: their sole purpose was constructing an
  architecturally impossible value (real domain + never-allocated
  local). Under the final model ordinary code cannot express that
  value at all — the compile-time non-constructibility proof is the
  stronger replacement.
- Ordering fixtures: deterministic absolute domains/locals. Replaced
  by contract-property testing on real allocations (§12).

## 7. Chosen fix

Delete the forge entirely — no rename, no deeper namespace, no `#ifdef`
test flag (which would risk production/test header divergence), no
replacement TestIssuer/FixtureAuthority hierarchy. Tests obtain every
nominal identity from real TypeUniverse allocation. This follows the
task's priority order and required no new mechanism.

## 8. Forge removal

`IdentityFixtureForge` definition, forward declaration, and both
friend declarations deleted from `SemanticTypes.h`. Final friend list:
`TypeUniverseId` is befriended only by
`identity_detail::mintFreshTypeUniverseId`; `DomainScopedId` only by
`TypeUniverse`. `grep IdentityFixtureForge include lib unittests` = 0.

## 9. Friend removal

See §8. No friend remains that grants a non-production capability.

## 10. Test migrations

- SemanticTypesTest.cpp: forged constexpr nominal asserts replaced by
  runtime checks in `main()` using a real `TypeUniverse` (nominal
  intrinsic semantics unavailable; nominal != builtin; kind/asBuiltin;
  same-domain distinct locals; cross-domain same-local inequality).
  Pure type-trait static_asserts retained; legitimate builtin constexpr
  tests untouched.
- TypeUniverseTest.cpp: `unknownInstanceIsDetectedNotUndefined` and
  `foreignDeclarationCannotInstantiate` now use REAL foreign identities
  minted by a second universe, plus compile-time non-constructibility
  proofs for the impossible same-domain-bogus-local values.
  `orderingIsDomainThenLocal` pins the ordering contract
  (irreflexivity, antisymmetry, totality for distinct values,
  transitivity) on real allocations without depending on absolute
  minted values.

## 11. Removed impossible-state tests

The forged (real domain, bogus local) memberships were deleted, not
weakened: the values they constructed are no longer expressible. Their
rejection behavior is covered more strongly by (a) the compile-time
non-forgery static_asserts and (b) real cross-domain foreign rejection
tests (`foreignDomainIdsAreRejectedEverywhere` and the rewritten
adversarial-11 pair).

## 12. Runtime identity coverage retained

Domain distinctness (64 universes), same-domain local distinctness,
cross-domain same-local inequality, nominal != builtin, canonical
instance stability, foreign rejection (both directions), authority
non-reconstruction, non-constructibility, claim-primitive exhaustion,
8×500 concurrent-claim uniqueness, ordering contract, artifact
lifetime, same-source fresh analysis, extracted-value safety — all
present and passing. TypeUniverse 119 -> 122 assertions;
SemanticTypesTest gained 10 runtime nominal checks; TypeContext 161
unchanged.

## 13. Compile-time non-forgery proof

static_asserted (SemanticTypes.cpp + TypeUniverseTest +
SourceProgramTypeContextTest): `TypeUniverseId` not constructible/
convertible from `uint64_t`, not default constructible; `TypeUniverse`
and `SourceProgramTypeContext` not constructible from `TypeUniverseId`;
`TypeDeclarationId`/`NominalTypeInstanceId` not constructible from
`(TypeUniverseId, uint64_t)`, `TypeUniverseId`, or `uint64_t`. No
alternative public factory exists (grep audit).

## 14. TypeUniverseId mint audit

Exactly one production mint:
`identity_detail::mintFreshTypeUniverseId` (single function-local
static atomic in SemanticTypes.cpp; exhaustion-checked claim; zero
never published; abort on exhaustion). Unchanged by this slice.

## 15. TypeDeclarationId mint audit

`TypeUniverse::declareNominalType` only (friend access to the closed
constructor). No other capability exists in any header.

## 16. NominalTypeInstanceId mint audit

`TypeUniverse::canonicalInstance` only.

## 17. Authority non-reconstruction audit

No identity-accepting constructor exists on `TypeUniverse` or
`SourceProgramTypeContext`; no factory/friend/wrapper re-exposes one.
Observing `identity()`/`universe()`/`local()`/`value()` remains
read-only and capability-free.

## 18. Process comparison-scope invariant

Unchanged: one process-local mint serves every TypeUniverse in the
SemanticType comparison scope; SemanticType equality remains
context-free value equality; fresh analysis = fresh domain; same
source does not imply same identity.

## 19. Future plugin/DSO boundary note (DOCUMENT ONLY)

The process-local mint assumes one semantic identity mint per
comparison scope. If a future architecture statically links independent
DualJSemantics copies into separate plugins/DSOs, each image would own
its own counter and comparison-scope uniqueness would break. Any such
future architecture must ensure every component capable of producing
mutually comparable SemanticTypes shares ONE host/runtime identity
mint (Invariant V). No plugin/DSO/IPC/registry infrastructure is
implemented or planned in this slice.

## 20–23. Regressions

- Phase 1A: cross-domain/foreign/interning/firewall tests PASS (119 ->
  122 assertions, stronger foreign coverage with real identities).
- Phase 2: formation untouched (parser, predeclaration, forward refs,
  SCC, Kahn finalization, derivation, diagnostics) — all PASS.
- Phase 2A: fresh-domain-per-analysis, artifact sharing/lifetime tests
  PASS unchanged (161 assertions).
- Phase 2B core: process mint, exhaustion, concurrency, ordering,
  ephemeral-vs-stable separation — all PASS.

## 24. Full build results

`build-linux`: full default ninja clean, 16/16 binaries PASS. `build`
(second configured tree): full build clean, 16/16 binaries PASS.

## 25. lit

`ninja check-standalone`: 11 discovered, 10 passed, 1 unsupported —
baseline preserved.

## 26. git diff --check

PASS.

## 27. Working-tree status

HEAD `dd7b3b1`; all Struct phases uncommitted on
`feat/duj-dialect-bootstrap`. This slice changed:
`include/DualJ/Semantics/SemanticTypes.h`,
`include/DualJ/Semantics/TypeUniverse.h` (stale comment only),
`unittests/DualJ/Semantics/SemanticTypesTest.cpp`,
`unittests/DualJ/Semantics/TypeUniverseTest.cpp`, plus this document.
No production `.cpp` logic changed. Untracked research docs untouched.

## 28. Final freeze verdict

Gates G1–G36: all PASS. Key items: G2 capability leak reproduced
pre-fix and unexpressible post-fix; G3 forge removed from the
production-visible API (0 occurrences, declarations included); G4/G5 no
forge friend remains; G6 tests use real authority-issued identities;
G7 no test convenience requires public forgery; G8–G12 static-asserted
non-constructibility; G13 TypeUniverse is the sole production local-ID
issuer; G14 process mint remains the sole domain root; G15
SemanticDomainIssuer absent; G16–G19 the four invariants preserved
(III now without any production-visible exception); G20–G25 behavior
preserved; G26 DSO condition documented only; G27–G32 no Phase 3 /
runtime / Step 240 / .policy / forbidden-enum work; G33–G36 full
regression green on both trees.

### Frozen invariants (final form)

- **Invariant I — Comparison-Scope Injectivity.** Equal nominal
  identity within one runtime comparison scope implies the same
  TypeUniverse authority and the same local nominal allocation.
- **Invariant II — Authority Non-Reconstruction.** Observing or copying
  a TypeUniverseId never grants authority to construct another
  TypeUniverse for that identity.
- **Invariant III — Local Identity Non-Forgery.** TypeDeclarationId and
  NominalTypeInstanceId are minted only by their owning TypeUniverse.
  No production-visible fixture exception exists.
- **Invariant IV — Stable-Identity Separation.** Current nominal
  identities are ephemeral process-local compiler identities;
  persistent/module/package/cache/ABI identity is future separate work.
- **Invariant V — Comparison-Scope Runtime Uniqueness** (future
  integration constraint, documented only): exactly one identity mint
  must serve every component that can produce mutually comparable
  SemanticTypes inside one runtime comparison scope.

**Struct Phase 1: FROZEN. Phase 1A: FROZEN. Phase 2: FROZEN.**
**Phase 2A: SUPERSEDED BY FINAL IDENTITY MODEL.**
**Phase 2B: PASS / FROZEN.**
**Nominal Identity: CLOSED. Nominal Type Formation: CLOSED.**
**Identity Test Capability: STRUCTURALLY ISOLATED.**
**IDENTITY RESEARCH: STOP.**

Next mainline: Struct Production Phase 3 — Generalized Place, field
projection, field read.
