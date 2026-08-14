# DualJ Struct Production Phase 2B — Global Semantic Identity Comparison-Scope Closure

Implementation record. Status: **PASS / FROZEN** (all completion gates
evaluated below).

This is the final nominal-identity hardening slice. It removes the last
independent identity namespace root (per-instance
`SemanticDomainIssuer` counters) and makes identity authority
non-forgeable. No Struct formation behavior changes; no Phase 3 work.

## 1. Starting HEAD / branch

- Branch: `feat/duj-dialect-bootstrap`
- HEAD: `dd7b3b1741ac9b60a8a13ae65a73b052f0421ad0`
- Working tree at slice start: Phase 1/1A/2/2A changes, uncommitted;
  pre-existing untracked `docs/*.md` research files. Nothing discarded.

## 2. Baseline (recorded before any modification)

- `build-linux`: `ninja` no work; all 16 test binaries exit 0.
  TypeUniverse 108 assertions; TypeContext 161 assertions; Syntax 20
  cases.
- lit: 11 discovered, 10 passed, 1 unsupported.
- `git diff --check` PASS; `MvmTypeKind::Struct` 0; `recordSemantics` 0.
- Construction-site inventory (pre-change): `SemanticDomainIssuer`
  publicly default-constructible with per-instance counter from 1;
  `TypeUniverse(TypeUniverseId)` public;
  `SourceProgramTypeContext(TypeUniverseId)` public;
  `DomainScopedId(TypeUniverseId, uint64_t)` public; identity readable
  via `identity()` / `universe()`.

## 3. Phase 2A residual statement

Phase 2A scoped uniqueness to one `SemanticDomainIssuer` instance, but
issuers were independently constructible, each starting its counter at
the same value. Since `SemanticType` is a context-free copyable value
whose equality never consults any context object, the real comparison
scope is larger than any one issuer: two issuers issuing colliding
domains reproduce accidental nominal equality.

## 4. RED A — cross-issuer reproduction (confirmed)

Scratch program (since removed): two independent issuers, two analyses
(`struct Position{x: Float64}` vs `struct Velocity{x: Float64}`). Both
first-issued domains equal; both first local payloads equal;
`SemanticType(Position) == SemanticType(Velocity)` evaluated **true**
across two fully independent authorities. REPRODUCED.

## 5. RED B — authority reconstruction (confirmed)

`const auto id = universe.identity(); TypeUniverse second{id};`
compiled: observing an identity reconstructed an independent authority
for the same domain, and the two universes immediately produced equal
declaration ids from divergent counters. REPRODUCED.

## 6. RED C — local id forgery (confirmed)

`NominalTypeInstanceId forged{universe.identity(), instance->local()}`
compiled; `SemanticType::nominal(forged)` compared equal to the real
nominal type, and — worse — the forged value passed
`isKnownInstance`, granting membership/semantics queries on a real
type from a fabricated identity. REPRODUCED.

## 7. Formal comparison scope

The comparison scope of `SemanticType` value equality is: **all
simultaneously meaningful in-memory SemanticType values created by one
running DualJ compiler process**. Within this scope every nominal
identity must be unique. Cross-process raw equality is undefined by
contract: these ids are never serialized, never ABI, never package
identity (§31).

## 8. Why a local issuer hierarchy is insufficient

Any hierarchy of independently constructible issuers (IssuerId +
DomainId, session issuers, ...) only relocates the collision one level
outward: the top of the hierarchy still needs a uniqueness root, and
each level invites a new "outside the model" boundary that the
context-free value equality of SemanticType does not respect. The
brief's trilemma plus the frozen value-equality model leave exactly
one minimal root: the process.

## 9. Alternatives considered

- Keep per-instance issuers + documentation: rejected (that was Phase
  2A; RED A).
- IssuerId + DomainId hierarchy: rejected (collision relocation).
- Context-qualified SemanticType equality: rejected (rewrites the
  frozen value-equality model, breaks maps/sets/signatures; Phase 2A
  already rejected it).
- Random UUID domains: rejected (nondeterminism, debug/test pollution;
  unnecessary — a monotonic uint64 has collision probability exactly 0,
  not "low").
- Pointer address identity: rejected (not value semantics; allocator
  reuse can recycle addresses).
- Source text hash / filepath / module name: rejected (source identity
  is not semantic identity; same source must get fresh identity).

## 10. Why the process-local ephemeral mint was selected

It is the minimal root matching the formal comparison scope: one
monotonic, thread-safe, exhaustion-checked counter per process.
Uniqueness is exact (zero collisions until 2^64-1 universes in one
process), deterministic within a thread's own allocation sequence, and
free of every forbidden input. It was selected over a hidden global
*authority* because it is not an authority at all (§11).

## 11. Why this is NOT a global semantic authority

The mint (`identity_detail::mintFreshTypeUniverseId`,
SemanticTypes.cpp) cannot inspect source, policy, device, or layout;
cannot derive TypeSemantics, Copy/Move, or cleanup; cannot resolve
names; its values never enter diagnostics, serialization, or any
source-visible behavior. It provides freshness only. All semantic
decisions remain in `.duj`-driven compiler semantic authority. This is
the same distinction the repo already makes for
`issueProgramAnalysisInstanceId` (process-local provenance atomic).

## 12. Final TypeUniverse identity model

`TypeUniverse()` takes no identity: it draws a fresh process-unique
`TypeUniverseId` at construction. `identity()` remains as read-only
observation. Equality of two TypeUniverseIds in one process now
implies they denote the SAME universe object.

## 13. Final TypeUniverse construction model

The only constructor is the default constructor. The
identity-accepting constructor is deleted (not merely made private):
`std::is_constructible_v<TypeUniverse, TypeUniverseId>` is false,
static-asserted. Copy/move remain deleted.

## 14. SourceProgramTypeContext construction model

`SourceProgramTypeContext()` takes no identity; its universe member
mints its own domain. The identity-accepting constructor is deleted;
non-constructibility from `TypeUniverseId` is static-asserted.
Artifact sharing via `shared_ptr<const>` is unchanged.

## 15. Analysis driver API

```cpp
analyzeDualJSourceProgram(source, authorities, declaredContracts = {});
analyzeDualJSourceProgramSemantics(source, authorities, ...);
```

No domain, issuer, or identity plumbing remains in the caller-visible
API. Identity allocation is an implementation detail.

## 16. SemanticDomainIssuer disposition

**Removed entirely** (0 references). Its per-instance counter was the
residual namespace root. Tests asserting "one issuer does not repeat"
were too weak and were replaced by tests of the actual invariant:
independent production domains cannot collide (§34–35).

## 17. TypeUniverseId mint authority

Sole production mint: `identity_detail::mintFreshTypeUniverseId()` —
one function-local `static std::atomic<std::uint64_t>` counter in
SemanticTypes.cpp, claimed through
`identity_detail::tryClaimTypeUniverseDomainValue`. The TypeUniverseId
constructor is private; friends are exactly the mint function and the
fixture-forge struct. No other construction site exists in any
translation unit (grep audit).

## 18. TypeUniverseId observation semantics

`identity()`, `universe()`, `local()`, `value()` remain public
read-only observations. Observation grants no capability: no
constructor accepts an observed identity (§13–14, §19).

## 19. Authority non-reconstruction proof

Compile-time: `!std::is_constructible_v<TypeUniverse, TypeUniverseId>`
and `!std::is_constructible_v<SourceProgramTypeContext,
TypeUniverseId>` (static_asserted in SemanticTypes.cpp-adjacent test
code and the T2B driver-level test). No factory, friend, or wrapper
re-exposes identity-accepting construction in production. RED B's
program no longer compiles.

## 20. TypeDeclarationId mint authority

Sole production mint: `TypeUniverse::declareNominalType`
(friend-granted access to the closed `DomainScopedId` constructor).

## 21. NominalTypeInstanceId mint authority

Sole production mint: `TypeUniverse::canonicalInstance`.

## 22. Local identity non-forgery proof

The `(TypeUniverseId, uint64_t)` constructor of `DomainScopedId` is
private; friends are `TypeUniverse` (production allocation) and
`identity_detail::IdentityFixtureForge` (test seam, §32).
static_asserts: not constructible from `(TypeUniverseId, uint64_t)`,
from `TypeUniverseId` alone, or from `uint64_t`. RED C's program no
longer compiles. Observation accessors remain for read-only use.

## 23. SemanticType equality proof (nominal identity theorem)

Within one process: `SemanticType::nominal(a) ==
SemanticType::nominal(b)` iff `a == b` iff `a.universe() ==
b.universe() && a.local() == b.local()`. By §12, equal universe
components denote the same TypeUniverse object; by per-universe
monotonic counters, equal local components within one universe denote
the same allocation. Hence equality implies same authority + same
instance: the same nominal semantic identity. The reverse is trivial.
No independent authorities can produce equal identities (the process
mint is the single domain root; local allocation is per-universe
unique).

## 24. Ordering/hash audit

No `std::hash` specialization exists for any identity type (grep);
none added. Ordering: defaulted `<=>` — domain first, then local.
Cross-domain numeric order may vary with thread scheduling; it never
feeds source-visible behavior: the only ordered container keyed by an
identity is the formation's per-universe `indexByDeclaration` map
(single domain; `.at()` lookups only, never iterated for output);
diagnostics are emitted in source/declaration order via vectors.
`orderingIsDomainThenLocal` pins the strict-weak-ordering shape with
fixture-forged values, independent of mint scheduling.

## 25. Concurrency behavior

Claims are linearizable at the successful compare_exchange; relaxed
ordering is used deliberately — only uniqueness of issued values
matters, and no semantic operation is ordered by the counter
(documented at the primitive). `concurrentClaimsNeverDuplicate`: 8
threads × 500 claims on the exact production transition produce
complete, duplicate-free coverage. TypeUniverse formation itself is
single-owner per analysis; concurrent compilation of independent
programs mints distinct domains without coordination.

## 26. Exhaustion behavior

The claimable range is 1..UINT64_MAX-1; on exhaustion the counter
settles on the UINT64_MAX sentinel and every later claim returns
nullopt; the mint then aborts (compiler-internal infrastructure
failure, same idiom as program-analysis issuance). Never wraps, never
reuses, zero never published. Tested with fixture counters near the
boundary (`claimPrimitiveExhaustionIsExplicit`) — no loop to
UINT64_MAX.

## 27. Determinism definition

Deterministic: formation structure, derived TypeSemantics, diagnostic
content and order, and the LOCAL identity sequence within each domain.
Not deterministic (and never observable): the absolute domain values,
which depend on process-wide mint history. No source-visible behavior
depends on raw domain numbers.

## 28. Same-source fresh-analysis semantics

Preserved from Phase 2A: re-analyzing the same source yields a fresh
domain — equivalent schema/semantics/diagnostics, distinct nominal
identity (`repeatedAnalysisMintsFreshDomain`). Same source text never
implies same ephemeral identity.

## 29. Artifact lifetime semantics

Unchanged and re-verified: a SemanticType extracted from a destroyed
artifact keeps its domain-qualified identity; equality against any
other authority's types stays correctly false; foreign semantics
queries reject. No authority can be reconstructed from the surviving
value (constructors closed).

## 30. Builtin cross-domain equality

Universe-independent by construction: `SemanticType::builtin(k)`
carries no domain; builtins from any analyses compare equal with
frozen semantics (T2B-09 via artifact-level builtin checks).

## 31. Ephemeral vs future stable identity

`TypeUniverseId` / `TypeDeclarationId` / `NominalTypeInstanceId` are
ephemeral in-memory compiler identities, meaningful only within the
current process. Future incremental compilation, package/module
identity, caches, compiler daemons, ABI, or public reflection require
a separate stable identity layer (name deliberately unfrozen). Nothing
in the ephemeral layer is serialized or content-derived.

## 32. Production vs test fixture capabilities

`identity_detail::IdentityFixtureForge` forges identity VALUES (no
authority, no membership) for adversarial tests: foreign identities,
bogus locals, ordering fixtures, constexpr asserts. It is the only
non-production construction capability; production callers: zero
(grep audit, kept at zero). Tests lost no expressive power and gained
explicitness.

## 33. Files changed

- `include/DualJ/Semantics/SemanticTypes.h` — `identity_detail`
  namespace (mint declaration, claim primitive, fixture forge);
  TypeUniverseId constructor closed; DomainScopedId constructor
  closed; friend declarations.
- `lib/DualJ/Semantics/SemanticTypes.cpp` — the process mint (single
  atomic counter); non-forgery static_asserts.
- `include/DualJ/Semantics/TypeUniverse.h` — SemanticDomainIssuer
  removed; default constructor mints; identity-accepting constructor
  deleted.
- `include/DualJ/Source/SourceProgramTypeContext.h` — identity-free
  default construction.
- `include/DualJ/Source/SourceCallableContractFormation.h` / `.cpp`,
  `include/DualJ/Source/SourceProgramReadiness.h` / `.cpp` — driver
  signatures drop all identity plumbing.
- Tests: SemanticTypesTest.cpp (constexpr forge fixtures),
  TypeUniverseTest.cpp (process-mint uniqueness/exhaustion/
  concurrency tests; forge seam for fixture ids),
  SourceProgramTypeContextTest.cpp (identity-free contexts/drivers;
  T2B static-assert firewall),
  CallableContractFormationTest.cpp + SourceProgramReadinessTest.cpp
  (call sites restored to identity-free form; helper removed).
- This document (new).

## 34. Tests added

TypeUniverseTest (108 -> 119 assertions):
`everyUniverseGetsUniqueProcessDomain` (T2B-01/05 universe half),
`manyUniversesStayUnique` (T2B-02, N=64),
`claimPrimitiveExhaustionIsExplicit` (T2B-15),
`concurrentClaimsNeverDuplicate` (T2B-14);
`orderingIsDomainThenLocal` and `freshDomainsReplayLocalSequenceNotIdentity`
rewritten to the final model.
SourceProgramTypeContextTest: T2B-05/06/07 compile-time firewall
static_asserts added to the driver-level adversarial test; all Phase
2A tests migrated to the identity-free API (161 assertions).

## 35. Adversarial matrix

| Case | Result |
|---|---|
| T2B-01 independent universes get unique domains | PASS |
| T2B-02 64 universes: all domains distinct | PASS |
| T2B-03 cross-analysis first-nominal collision attack: distinct domains/types (RED A green) | PASS |
| T2B-04 same source, fresh analysis: equivalent semantics, distinct identity | PASS |
| T2B-05 authority reconstruction: compile-time impossible (TypeUniverse + context) | PASS |
| T2B-06 declaration id forgery: compile-time impossible | PASS |
| T2B-07 instance id forgery: compile-time impossible | PASS |
| T2B-08 observation (`identity()`, `universe()`, `local()`) retained | PASS |
| T2B-09 builtin equality universe-independent | PASS |
| T2B-10 same spelling+schema+local across universes: not equal | PASS |
| T2B-11 same-universe canonical identity stable | PASS |
| T2B-12 foreign universe query rejects | PASS |
| T2B-13 Phase 1A/2/2A identity tests migrated and passing | PASS |
| T2B-14 concurrent claims: 8×500, no duplicates, full coverage | PASS |
| T2B-15 exhaustion: explicit failure, sentinel settle, no wrap/reuse, zero never published | PASS |

## 36. Phase 1A regression

DualJTypeUniverseTests 119 assertions PASS: cross-domain collision
inequality, foreign-domain rejection, same-domain interning, family
firewall, deterministic local replay, ordering. The forge seam
preserves every adversarial capability the closed constructors
provided.

## 37. Phase 2 regression

All formation behavior unchanged: predeclaration, forward references,
field schemas, duplicate/unknown diagnostics, Tarjan SCC cycle
rejection, Kahn finalization, derived semantics. No formation code was
touched.

## 38. Phase 2A regression

All Phase 2A tests pass migrated to the identity-free API (fresh
domain per analysis; artifact copies share one authority; extracted
SemanticTypes outlive artifacts safely; simultaneous artifacts stay
distinct). Issuer-specific tests were replaced by stronger
process-root tests (§16).

## 39. Policy firewall audit

The mint accepts and inspects nothing; no `.policy` artifact exists or
was touched; no policy/target/device/layout/profitability input exists
anywhere in the identity path. `.duj` remains the sole owner of
semantic truth.

## 40. Representation firewall audit

Identity payloads remain (domain, local) integers; no size/offset/
alignment/address/MLIR/LLVM/layout content. `TypeDeclarationIdentity
!= SemanticType != RepresentationPlan` preserved.

## 41. MLIR/LLVM firewall audit

MLIR adapter untouched; no MLIR/LLVM identity participates. lit MLIR
tests identical.

## 42. Contract Core untouched

No contract/projection/lifetime/staging/invocation change.

## 43. Deferred stable/module/package/ABI identity

Ephemeral identity is process-scoped only. Stable package/module/
cache/daemon/ABI identity is future work with a separate concept
(§31). A future persistent compiler daemon simply widens the
comparison scope to the daemon process; cross-process SemanticTypes
will require the stable layer.

## 44. Full build results

- `build-linux`: full default `ninja` clean; all 16 test binaries exit
  0 (TypeUniverse 119, TypeContext 161 assertions; Syntax 20 cases).
- `build` (second configured tree): full build clean; all 16 test
  binaries exit 0.

## 45. lit results

`ninja check-standalone`: 11 discovered, 10 passed, 1 unsupported —
identical to baseline.

## 46. git diff --check

PASS.

## 47. Working-tree status

HEAD `dd7b3b1`; Phase 1/1A/2/2A/2B uncommitted on
`feat/duj-dialect-bootstrap`. Phase 2B files: §33. Untracked research
docs untouched. RED scratch programs removed after evidence capture.

## 48. Final gate evaluation

- G1 baseline recorded: §2. PASS
- G2 cross-issuer collision reproduced: §4 (RED A). PASS
- G3 no independent identity namespace root in the comparison scope:
  issuer removed; single process mint (§8, §16–17). PASS
- G4 every TypeUniverse receives a unique ephemeral id: §12, T2B-01/02.
  PASS
- G5 no id reuse before process termination: monotonic claim, §26.
  PASS
- G6 exhaustion cannot wrap/reuse: §26. PASS
- G7 concurrency cannot duplicate: §25, T2B-14. PASS
- G8 TypeUniverseId cannot be caller-minted: private ctor, §17. PASS
- G9 observed id cannot reconstruct a TypeUniverse: §19. PASS
- G10 context cannot be built from a naked id: §14. PASS
- G11 TypeDeclarationId non-forgeable: §20/§22. PASS
- G12 NominalTypeInstanceId non-forgeable: §21/§22. PASS
- G13 TypeUniverse sole local nominal issuer: §20–21. PASS
- G14 SemanticType remains context-free value equality: unchanged.
  PASS
- G15 SemanticType safely outlives artifacts: §29. PASS
- G16 distinct universes imply distinct nominal identities: §23.
  PASS
- G17 same-universe canonical identity stable: T2B-11. PASS
- G18 builtin identity universe-independent: §30. PASS
- G19 same source fresh analysis gets fresh identity: §28. PASS
- G20 replay determinism structural, not raw numbers: §27. PASS
- G21 cross-domain numeric order affects nothing source-visible: §24.
  PASS
- G22 ephemeral ids not serialized/ABI/public: §31. PASS
- G23 future stable identity explicitly separate: §31/§43. PASS
- G24 recordSemantics absent: grep 0. PASS
- G25 finalizeNominalType sole semantics authority: unchanged. PASS
- G26 declaration != SemanticType != representation: §40. PASS
- G27 no policy/device/layout/backend input: §39. PASS
- G28 no pointer identity: §9. PASS
- G29 no source-hash identity: §9. PASS
- G30 no MvmTypeKind::Struct: grep 0. PASS
- G31 Phase 1A tests PASS: §36. PASS
- G32 Phase 2 tests PASS: §37. PASS
- G33 Phase 2A tests PASS (migrated): §38. PASS
- G34 new Phase 2B tests PASS: §34. PASS
- G35 full build PASS: §44. PASS
- G36 lit baseline preserved: §45. PASS
- G37 git diff --check PASS: §46. PASS
- G38 no Phase 3 work: none. PASS
- G39 no aggregate runtime: none. PASS
- G40 no .policy implementation: none. PASS
- G41 no Step 240 work: none. PASS

### Frozen invariants

**Invariant I — Comparison-Scope Injectivity.** For all nominal
SemanticTypes that can coexist and be compared in one DualJ process:
equal nominal identity implies the same TypeUniverse authority and the
same local nominal instance. (Proof sketch: §23.)

**Invariant II — Authority Non-Reconstruction.** Observing or copying a
TypeUniverseId does not grant authority to construct another
TypeUniverse for that identity (no identity-accepting constructor
exists; static-asserted).

**Invariant III — Local Identity Non-Forgery.** TypeDeclarationId and
NominalTypeInstanceId are minted only by their owning TypeUniverse
(the two-argument constructor is closed; the only other constructor is
the zero-authority test fixture seam).

**Invariant IV — Stable-Identity Separation.** TypeUniverseId /
TypeDeclarationId / NominalTypeInstanceId are ephemeral in-memory
compiler identities. Stable package/module/cache/ABI identity is a
separate future concept.

**DualJ Struct Production Phase 2B: PASS / FROZEN.**
**Nominal Identity: CLOSED.**
**Nominal Type Formation: CLOSED.**

Phase status: Phase 1 FROZEN; Phase 1A FROZEN; Phase 2 FROZEN; Phase
2A superseded by the final model (its issuer is removed; its
fresh-domain-per-analysis semantics are preserved); Phase 2B FROZEN.

Next mainline slice: Struct Production Phase 3 — Generalized Place,
field projection, field read. Not started here.
