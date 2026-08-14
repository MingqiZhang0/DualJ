# DualJ Struct Production Phase 1A — Nominal Identity Scope Hardening

Implementation record. Status: **PASS / PRODUCTION** (all completion
gates evaluated below).

This slice changes zero user-visible behavior. It closes the nominal
identity scope question left open by Phase 1: a nominal semantic identity
is now unique within an explicitly named semantic identity domain, and a
local integer payload alone is never sufficient to identify a nominal
type across independent domains. No Struct syntax, schema, aggregate
runtime, or representation work is implemented.

## 1. Starting HEAD / branch

- Branch: `feat/duj-dialect-bootstrap`
- HEAD: `dd7b3b1741ac9b60a8a13ae65a73b052f0421ad0` ("harden provenance
  issuance exhaustion")
- Working tree at slice start: the Phase 1 (Semantic Type Universe
  Bridge) changes, uncommitted, plus several pre-existing untracked
  `docs/*.md` research/blueprint documents. Untouched by this slice.

## 2. Baseline results (recorded before any modification)

In `build-linux` (ninja, `ninja` = no work to do):

- All 15 test binaries exit 0, including DualJTypeUniverseTests
  (51 assertions).
- lit (`ninja check-standalone`): 11 discovered, 10 passed,
  1 unsupported.
- `git diff --check`: PASS.
- `grep -rn "MvmTypeKind::Struct"` over include/lib/unittests/test: 0.

## 3. Exact bug/risk statement

Phase 1 defined `TypeDeclarationId` / `NominalTypeInstanceId` as plain
`StrongId` (a single `uint64_t`) allocated from per-universe counters
starting at 0, and `SemanticType` equality as defaulted value equality
over `variant<BuiltinTypeKind, NominalTypeInstanceId>`. Therefore two
independently constructed TypeUniverses both mint local payload 0 first,
and:

```
SemanticType::nominal(A.instance{0}) == SemanticType::nominal(B.instance{0})
```

evaluated **true** even though the two nominal types belong to unrelated
identity domains. `SemanticType` is a plain value type stored by value in
nine production structures and compared far away from any TypeUniverse,
so the equality was silently wrong, not just unenforced ("comparing
across universes is a caller bug" was a comment, not an invariant).

No user-visible bug exists today (source cannot declare nominal types
yet), but Phase 2 (root-level nominal declarations, two-phase formation,
forward references, field schemas, derived TypeSemantics) would
propagate this into FieldSchema, FieldId, signatures, Place, ownership,
and dependency structures. It had to be closed first.

## 4. Existing identity model (pre-change, code-verified)

1. `TypeUniverse.h:177-178`: `nextDeclaration_`/`nextInstance_` are
   per-object counters starting at 0 — genuinely per-instance local.
2. Two universes can produce numerically identical `TypeDeclarationId`
   and `NominalTypeInstanceId`. Confirmed.
3. `SemanticType` equality compared only variant tag + numeric payload.
   Confirmed (`SemanticTypes.h`, defaulted `==` on the variant).
4. `SemanticType` propagates without any TypeUniverse: plain constexpr
   value type. Confirmed.
5. Production structures storing `SemanticType` by value:
   `DataflowBindingFact.type`, `BindingFact.type`, `ValueRecord.type`
   (SemanticState.h / DataflowState.h), `FunctionParameterSemantic.type`,
   `FunctionResultValueType.mvmType` (FunctionSemantics.h),
   `CallCallerBindingState.type` (CallableInvocation.h),
   `SourceBindingStateSnapshot.type` (SourceResultProducer.h),
   `SourceFlowValueType.mvmType`,
   `SourceFlowIterationResolution.elementType`
   (SourceControlFlowAnalysis.h).
6. No `CompilationContext` / `SemanticContext` / program-identity object
   exists in the tree. `SourceProgramReadiness` etc. are analysis
   artifacts, not semantic identity owners.
7. TypeUniverse is instantiated only in `TypeUniverseTest.cpp`; the
   three production-file mentions are comments. No single-universe
   invariant existed even informally, and none was type-enforced.
8. No serialization/cache path detaches nominal IDs from a universe:
   `PublicContractSerialization.h` does not touch `SemanticType` or the
   nominal ID families; no `std::hash`/map/set usage of identity types
   exists; all `.value()` call sites are contract parameter indices.

## 5. Chosen identity domain

The semantic identity domain is the **TypeUniverse itself, named by an
explicit `TypeUniverseId` supplied at construction** (option A of the
brief: the owning-context identity is part of the identity payload).

```
TypeDeclarationId        = DomainScopedId<TypeDeclarationIdTag>
                         = { TypeUniverseId universe; uint64_t local }
NominalTypeInstanceId    = DomainScopedId<NominalTypeInstanceIdTag>
                         = { TypeUniverseId universe; uint64_t local }
```

- **Who creates the domain id**: the owner of the TypeUniverse. Long
  term that is the compilation/semantic context that owns one universe
  per compiled program (Phase 2 prerequisite, see §24). In v0 only tests
  construct universes, so tests name their domains explicitly.
- **Who owns it**: exactly one TypeUniverse per `TypeUniverseId`, for
  the universe's whole lifetime. Naming the same domain twice is an
  explicit, greppable statement that both objects share one identity
  domain — only coherent if they also share one counter authority, so
  production must never do it. This residual cannot be machine-enforced
  without a global allocator (rejected, §7) and is documented in
  `TypeUniverse.h`.
- **Equality**: same domain id ⇔ same identity domain. Two identities
  are equal iff domain and local payload both are.
- **Lifetime**: the owning compilation's semantic lifetime; internal
  only.
- **Serialization**: none. This is internal compiler semantic identity,
  not a stable cross-build/cross-process/module-ABI/FFI encoding. Any
  future public encoding is separate research and must not be frozen
  into this representation (§7 of the task; roadmap §54).
- **ABI confusion**: prevented structurally — the payload carries no
  spelling, layout, MLIR/LLVM type, or stable external numbering; there
  is nothing an ABI could key on.

## 6. Alternatives considered

- **Process-global atomic nominal/domain counter** — rejected as the
  design center (see §7).
- **Random UUID domains** — rejected: over-designs v0, poisons equality
  determinism, tests, debugging, and any future deterministic build.
- **Option C (unique context + convention, payload unchanged)** —
  rejected: C++ cannot make `operator==` on a value type "structurally
  impossible" across contexts; the Phase 1 state was exactly this and it
  failed silently. The domain must be in the compared payload.
- **Domain id packed into the existing `uint64_t` StrongId payload** —
  rejected: requires a global partition allocator and weakens the
  StrongId family firewall.
- **Full CompilationContext framework** — rejected as oversized for this
  slice; `TypeUniverseId` is the minimal typed domain token such a
  context will later own and allocate.

## 7. Why process-global ID was rejected

A process-global counter would make domain allocation implicit and
order-dependent: identity values would depend on construction order
within a process, harming reproducibility reasoning, deterministic tests
(identities could not be written as literals), parallel compilation
(would require an atomic and still couple unrelated compilations through
hidden shared state), and any future serialization (a process-local
number is trivially mistaken for a stable one). The chosen design has
zero global state: domain ids are explicit literals/parameters, local
counters stay per-universe, and `repeatedConstructionIsDeterministic`
pins replay determinism. No hidden global authority exists anywhere in
the identity path.

## 8. Final type/ID representation

`SemanticTypes.h`:

- `TypeUniverseId = StrongId<TypeUniverseIdTag>` — new family in the
  existing StrongId firewall.
- `template <typename Tag> class DomainScopedId` — `{TypeUniverseId
  universe; uint64_t local}`, constexpr, defaulted `==` and `<=>`,
  `universe()` / `local()` accessors. Same template idiom as `StrongId`.
- `TypeDeclarationId = DomainScopedId<TypeDeclarationIdTag>`,
  `NominalTypeInstanceId = DomainScopedId<NominalTypeInstanceIdTag>`.
- `SemanticType` unchanged in shape:
  `variant<BuiltinTypeKind, NominalTypeInstanceId>`; the nominal
  alternative is now domain-scoped.

`TypeUniverse.h`: `explicit TypeUniverse(TypeUniverseId)`, `identity()`
accessor, allocation mints `{identity_, counter++}`, `findInstance`
short-circuits on domain mismatch before the membership scan.

## 9. Equality semantics

- `TypeUniverseId`: value equality over the StrongId payload.
- `TypeDeclarationId` / `NominalTypeInstanceId`: value equality over
  (domain, local). Different domain ⇒ never equal, any local payload.
- `SemanticType`: variant-tag equality, then payload equality. Nominal
  vs builtin can never be equal regardless of any numeric coincidence
  (variant tag; Test F pins the local-0/Float64-0 coincidence case).
- No pointer identity anywhere; copied values compare by value (pinned
  by `semanticTypeEqualityIsValueBased` and
  `crossDomainInstanceCollisionIsNotEqual`).

## 10. Hash/order semantics

No `std::hash` specialization exists for any identity type and nothing
in the tree hashes them (grep-verified); none was added. Ordering is the
defaulted total lexicographic order over (domain, local) — domain first
— pinned by `orderingIsDomainThenLocal`. Ordering is deterministic and
process-independent.

## 11. TypeUniverse ownership semantics

Unchanged in shape, strengthened in contract: explicit construction with
a domain id, non-copyable, non-movable, never a global singleton, never
an MLIRContext. v0: tests own universes; no production code path
allocates nominal types. Phase 2 prerequisite (§24): the root-level
nominal declaration work must introduce the production owner (a
compilation/semantic context owning one TypeUniverse and allocating its
TypeUniverseId); this slice deliberately does not build that framework.

## 12. Cross-universe behavior

Two universes with different domain ids: all declarations/instances with
colliding local payloads compare unequal; `SemanticType`s built from
them compare unequal at any distance from either universe (value
copies included). Same-context interning is untouched:
`canonicalInstance(d)` is stable per declaration per universe
(`canonicalInstanceIsStablePerDeclaration`).

## 13. Foreign-ID behavior

An identity minted by domain A presented to universe B — including when
B has minted the same local payloads itself — is rejected by every
entry point: `isDeclared`, `canonicalInstance`, `isKnownInstance`,
`declarationOf`, `nominalSemanticsOf`, `typeSemantics`,
`recordSemantics` all return false/nullopt; no mis-hit on B's own
colliding-local records (`foreignDomainIdsAreRejectedEverywhere`,
both directions). Bogus same-domain local payloads are likewise
rejected (`unknownInstanceIsDetectedNotUndefined`,
`foreignDeclarationCannotInstantiate`). Foreign/unknown never grants a
permission.

## 14. recordSemantics audit

`recordSemantics(instance, TypeSemantics)` is retained as a public
transitional internal commit hook. Audit result: no production caller
exists (only tests); its signature admits no policy/target/device/
layout input, so no backend can smuggle authority through it. The
comment now states the authority contract explicitly: the only
legitimate caller is the semantic schema-resolution layer deriving
semantics from a resolved source field schema; it is not a second
"declare this nominal Copy" authority; Phase 2 must revisit visibility
(restrict to the schema resolver) once that caller exists. No automatic
field-derived TypeSemantics was implemented (out of scope).

## 15. isKnown audit

Pre-change `function_semantics_validation_detail::isKnown(SemanticType)`
answered "structurally valid variant" but its name suggested
universe-membership proof. Minimal fix applied: the overload is renamed
to `isWellFormed(SemanticType)` with a comment stating it is a
structural check only and that domain membership is validated by
analyses against the owning TypeUniverse. Both call sites
(FunctionSemantics.h) updated. The enum overloads keep the `isKnown`
name, where "known enumerator" is the accurate meaning. The true
membership checks are `TypeUniverse::isKnownInstance` / `isDeclared`,
now domain-aware. No semantics API rewrite was needed.

## 16. Files changed (this slice)

- `include/DualJ/Semantics/SemanticTypes.h` — `TypeUniverseId`,
  `DomainScopedId<Tag>`, scoped `TypeDeclarationId` /
  `NominalTypeInstanceId`, SemanticType comment.
- `include/DualJ/Semantics/TypeUniverse.h` — domain-id constructor,
  `identity()`, scoped allocation, domain short-circuit in
  `findInstance`, identity-domain ownership contract, recordSemantics
  authority contract.
- `include/DualJ/Semantics/FunctionSemantics.h` —
  `isKnown(SemanticType)` → `isWellFormed(SemanticType)` + 2 call sites.
- `lib/DualJ/Semantics/SemanticTypes.cpp` — firewall static_asserts
  extended (domain family disjointness; no raw-integer or cross-family
  construction/conversion).
- `unittests/DualJ/Semantics/SemanticTypesTest.cpp` — scoped ID
  constructions; constexpr proof that same-local/different-domain
  SemanticTypes differ.
- `unittests/DualJ/Semantics/TypeUniverseTest.cpp` — updated to scoped
  API; new adversarial tests (§17). 51 → 96 assertions.
- This document (new).

No production `.cpp` logic changed; no diagnostic, fixture, or legality
class changed.

## 17. Tests added

- `crossDomainDeclarationCollisionIsNotEqual` (Test A)
- `crossDomainInstanceCollisionIsNotEqual` (Tests B + D, incl.
  copied-value comparison far from any universe)
- `foreignDomainIdsAreRejectedEverywhere` (Test H, both directions,
  with colliding local payloads on both sides)
- `builtinIdentityIsDomainIndependent` (Test E)
- `nominalWrapperIsNotBuiltinFloat64` extended (Test F: local payload 0
  vs Float64 underlying 0)
- `collidingNumericPayloadsStayDistinct` extended (Test G: domain
  family disjointness asserts)
- `sameDomainIdMeansSameIdentityDomain` (pins domain-id contract)
- `repeatedConstructionIsDeterministic` (adversarial 13)
- `orderingIsDomainThenLocal` (order semantics)
- Same-context stability retained:
  `canonicalInstanceIsStablePerDeclaration` (Test C).
- Compile-time: `SemanticTypesTest.cpp` constexpr cross-domain
  inequality; `SemanticTypes.cpp` family-firewall asserts.

## 18. Adversarial matrix (task §18)

1. Two universes, same declaration local id → unequal (Test A). ✓
2. Two universes, same instance local id → SemanticTypes unequal
   (Test B). ✓
3. Same universe, same declaration → stable identity (Test C). ✓
4. Same universe, two declarations → distinct (pre-existing
   `distinctEmptyDeclarationsAreDistinctTypes`,
   `declarationAllocationIsUnique`). ✓
5. Foreign declaration queried in other universe → rejected (Test H). ✓
6. Foreign instance queried in other universe → rejected (Test H). ✓
7. Bogus/unknown local ID → rejected, never UB, never permission
   (`unknownInstanceIsDetectedNotUndefined`,
   `foreignDeclarationCannotInstantiate`). ✓
8. Builtin vs nominal → never equal, builtin semantics unchanged
   (Tests E/F). ✓
9. Nominal equality copied by value → value semantics hold (Test B,
   `semanticTypeEqualityIsValueBased`). ✓
10. Hash/map/set: no hash support exists or was added; ordering pinned
    (`orderingIsDomainThenLocal`). ✓
11. Empty nominal declarations → still distinct
    (`distinctEmptyDeclarationsAreDistinctTypes`). ✓
12. Generic seam intact: instance identity remains a single
    `NominalTypeInstanceId`; the declaration/instance split and intern
    key are unchanged in shape. ✓
13. Deterministic repeated construction → pinned
    (`repeatedConstructionIsDeterministic`). ✓
14. No pointer-address equality → value equality over (domain, local);
    pinned by Test B and `semanticTypeEqualityIsValueBased`. ✓
15. No process-global nondeterministic identity → zero global state in
    the identity path (§7). ✓

## 19. Regression results (post-change)

- `build-linux`: full `ninja` clean; all 15 test binaries exit 0.
  DualJTypeUniverseTests: 96 assertions PASS. DualJSemanticsTests
  recompiled with the new constexpr asserts.
- `build` (second configured tree): full `ninja` clean; its 13
  configured test binaries exit 0 (its CMake configuration predates the
  Phase 1 test-target additions, so DualJTypeUniverseTests /
  DualJMLIRDataflowAdapterTests have no targets there).

## 20. lit results

`ninja check-standalone` in `build-linux`: 11 discovered, 10 passed,
1 unsupported — identical to baseline.

## 21. git diff --check

PASS (no whitespace errors).

## 22. Remaining MvmTypeKind classification

Unchanged from Phase 1: the `using MvmTypeKind = BuiltinTypeKind;`
compatibility alias (SemanticTypes.h) plus builtin-literal uses in
tests/source construction sites. No `MvmTypeKind` field or parameter
acts as a complete semantic type authority; no `MvmTypeKind::Struct`
exists (grep: 0). No new raw builtin-only authority was introduced.

## 23. Representation/policy firewall audit

- Identity path includes only `<compare> <cstdint> <cstdlib> <optional>
  <variant> <vector>` and SemanticTypes.h. No policy, target, device,
  layout, size, MLIR, or LLVM header or parameter enters
  SemanticTypes.h / TypeUniverse.h.
- `TypeDeclarationId`/`NominalTypeInstanceId`/`SemanticType` carry no
  offset/size/alignment/TypeID/StructType/layout-hash/AoS-SoA/address
  field. Distinct nominal types with identical future representations
  remain distinct; representation change cannot alter identity.
- `builtinTypeSemantics` / `intrinsicTypeSemantics` /
  `TypeUniverse::typeSemantics` signatures unchanged: builtin kind or
  SemanticType in, optional<TypeSemantics> out. No policy input exists.
- `.policy` untouched; the `.duj` owns WHAT / `.policy` owns HOW rule
  is intact: nominal identity and TypeSemantics derive only from source
  semantic authority.

## 24. Deferred Phase 2 items (explicitly not this slice)

- Production owner for TypeUniverse: a compilation/semantic context
  that allocates one TypeUniverseId and owns one universe per compiled
  program. Prerequisite for root-level nominal declarations.
- Root-level nominal declarations, two-phase formation wiring, forward
  nominal references, field schema resolution, recursive by-value SCC
  rejection, derived nominal TypeSemantics (the `recordSemantics` hook
  consumer), and `recordSemantics` visibility tightening to the schema
  resolver.
- FieldId/FieldSchema/Place/aggregate ownership, constructor syntax,
  generic arguments, RepresentationPlan, AoS/SoA, ABI/repr/FFI, public
  stable identity encoding, nominal MLIR lowering, policy integration.
- `MvmTypeKind` alias removal (mechanical rename, future cleanup).

## 25. Working-tree status

HEAD `dd7b3b1` (Phase 1 + this slice uncommitted on
`feat/duj-dialect-bootstrap`). This slice modifies the six files listed
in §16 and adds this document. Pre-existing untracked `docs/*.md`
research files were not modified. No unrelated modifications.

## 26. Final gate evaluation

- G1 baseline known: §2. PASS
- G2 no existing regression: §19–20 (15/15 binaries, lit identical).
  PASS
- G3 identity domain explicitly defined: §5 — the TypeUniverse, named by
  an explicit TypeUniverseId. PASS
- G4 cross-domain local numeric collision cannot create type equality:
  Tests A/B/D + constexpr static_assert; domain is inside the compared
  payload. PASS
- G5 same-context canonical identity stable: Test C
  (`canonicalInstanceIsStablePerDeclaration`). PASS
- G6 different nominal declarations remain distinct: adversarial 4/11.
  PASS
- G7 builtin behavior unchanged: Test E + frozen-table tests + full
  regression; builtin identity is domain-independent. PASS
- G8 no process-global hidden semantic authority: §7 — rejected, zero
  global state. PASS
- G9 unknown/foreign identity never grants permission: Test H,
  `unknownTypeSemanticsAreUnavailableNotGuessed`,
  `unknownInstanceIsDetectedNotUndefined`. PASS
- G10 TypeDeclarationIdentity ≠ SemanticType ≠ RepresentationPlan:
  scoped declaration ids are not SemanticTypes (static_asserts);
  representation has no presence in the semantic layer. PASS
- G11 no policy/device/layout in identity: §23. PASS
- G12 recordSemantics authority audited: §14. PASS
- G13 isKnown/membership audited: §15 (renamed `isWellFormed`; true
  membership checks are domain-aware TypeUniverse queries). PASS
- G14 new adversarial tests PASS: §17 (96 assertions). PASS
- G15 previous unit tests PASS: §19. PASS
- G16 lit baseline preserved: §20. PASS
- G17 git diff --check PASS: §21. PASS
- G18 no MvmTypeKind::Struct: §22 (grep 0). PASS
- G19 no Struct syntax/Field/aggregate runtime work: §16, §24. PASS
- G20 no Step 240 work: PASS

**DualJ Struct Production Phase 1A: PASS / PRODUCTION.**
**Nominal Identity Scope: CLOSED.**
**Semantic Type Universe Bridge (Phase 1): PASS / FROZEN.**

Next mainline slice: Struct Production Phase 2 — root-level nominal
declaration, two-phase formation, forward references, by-value
recursive SCC rejection, derived nominal TypeSemantics (with the
TypeUniverse production owner from §24 as its prerequisite).
