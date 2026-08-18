# DualJ Struct Production Phase 2A — Persistent Semantic Identity Domain Ownership

> **Historical research record — Historical Syntax Epoch: pre-0.0.1.**
> Code examples in this document may use pre-0.0.1 surface syntax (for
> example colon-typed `name : Type` declarations or the `result`-era
> handler spelling) and are **not** current executable DualJ authority.
> The current 0.0.1 language surface is defined by the DLR under
> `language-reference/source/docs/`.

Implementation record. Status: **PASS / PRODUCTION** (all completion
gates evaluated below).

This slice closes exactly one residual: the same numeric
`TypeUniverseId` could name two independent, simultaneously-live
nominal allocation authorities. It re-implements nothing from Phase 2
and enters no Phase 3 territory.

## 1. Starting HEAD / branch

- Branch: `feat/duj-dialect-bootstrap`
- HEAD: `dd7b3b1741ac9b60a8a13ae65a73b052f0421ad0`
- Working tree at slice start: Phase 1 + 1A + 2 changes, uncommitted;
  pre-existing untracked `docs/*.md` research files. Nothing discarded.

## 2. Baseline (recorded before any modification)

- `build-linux`: `ninja` no work; all 16 test binaries exit 0.
  DualJTypeUniverseTests 104 assertions; DualJSourceProgramTypeContextTests
  118 assertions; DualJSourceSyntaxTests 20 cases.
- lit: 11 discovered, 10 passed, 1 unsupported.
- `git diff --check` PASS; `MvmTypeKind::Struct` grep 0;
  `recordSemantics` grep 0.

## 3. Exact residual bug statement

Phase 2's analysis entry points took a naked `TypeUniverseId
typeDomain` value parameter and constructed a fresh
`SourceProgramTypeContext` (hence a fresh `TypeUniverse` with fresh
local counters) per call. Two calls with the same externally supplied
domain value therefore produced two independent allocation authorities
whose identities are numerically identical: `DomainScopedId` equality
is (domain, local), so the first nominal declaration/instance of
analysis A equals the first of analysis B.

## 4. Reproduction result BEFORE fix

Reproduced as RED (scratch program, since removed). Two simultaneously
live artifacts:

```cpp
analyzeDualJSourceProgram(TypeUniverseId{7},
                          "struct Position\n  x: Float64\nend\n", ...);
analyzeDualJSourceProgram(TypeUniverseId{7},
                          "struct Velocity\n  x: Float64\nend\n", ...);
```

Output: both declarations `(domain=7, local=0)`;
`SemanticType::nominal(Position.instance) ==
SemanticType::nominal(Velocity.instance)` evaluated **true** across two
independent authorities (exit=1 marker printed). The ten
pre-implementation questions were answered from code: independent
contexts per call (yes), independent universes (yes), independent
counters (yes), identical ids under same domain + local position
(yes), SemanticType equality true (yes), no API invariant against
reuse (yes), caller-supplied ids make "no production literal"
irrelevant (yes), artifacts simultaneously live and SemanticTypes
extractable/comparable (yes), and the Phase 2 T19 replay expectation
did effectively bless numeric replay across independent authorities
(yes).

## 5. Why Phase 2 G3 was previously too weak

Phase 2 G3 proved "one analysis invocation = one context = one
authority". It did not constrain the coexistence scope: the uniqueness
of a domain across simultaneously-live analyses rested entirely on the
caller passing distinct integers — exactly the caller-discipline state
the task forbids.

## 6. Existing domain/authority model (pre-change)

- `TypeUniverseId`: public-constructible StrongId value.
- `TypeUniverse(TypeUniverseId)`: public.
- `SourceProgramTypeContext(TypeUniverseId)`: public; owns the
  universe; formed per analysis inside the drivers.
- Drivers minted nothing; the caller named the domain.

## 7. Chosen semantic identity coexistence scope

One `SemanticDomainIssuer` instance. All simultaneously meaningful
SemanticTypes must trace back to issuances of the same issuer (in
practice: one driver/session/test process). Cross-issuer (like
cross-process) comparisons are outside the model: internal identity is
never serialized and never crosses such boundaries in any code path.
This is the trilemma's option C realized with the bounded explicit
scope of option B — without a process-global singleton and without
context-qualified comparison (option C of the brief was rejected as a
SemanticType rewrite; the frozen value-equality model is preserved).

## 8. Chosen persistent ownership model

Repeated-analysis model (brief §10): **option B — every analysis is a
fresh semantic domain**. The analysis API no longer accepts a domain
identity at all:

```cpp
analyzeDualJSourceProgram(SemanticDomainIssuer& domains, source, ...);
analyzeDualJSourceProgramSemantics(SemanticDomainIssuer& domains, ...);
```

Each driver invocation mints `domains.issue()` and builds the one
`SourceProgramTypeContext` for that domain. "Same domain" can now only
mean "the same single authority object" (shared via artifact copies);
it can never mean "another authority with the same number".

## 9. Why same domain cannot own divergent counters anymore

- `TypeUniverseId` has no public constructor (private; the only friend
  is `SemanticDomainIssuer`). static_asserted:
  not constructible/convertible from `uint64_t`, not default
  constructible.
- `SemanticDomainIssuer::issue()` is strictly increasing per issuer
  and the issuer is non-copyable/non-movable, so one issuer can never
  mint the same value twice.
- The analysis API accepts no domain value, so two analyses can never
  be given the same domain through the production path.
- Residual, stated honestly: the id is a copyable value and every
  `DomainScopedId` exposes `.universe()`, so code can still extract an
  issued id and hand it to the public `TypeUniverse` /
  `SourceProgramTypeContext` constructors (the fixture seam, §18).
  That is a deliberate multi-step, greppable act — not an invisible
  integer through an analysis call — and no production code does it
  (§19–21 audits).

## 10. Why different domains cannot accidentally alias

Domain identity is inside every compared payload (Phase 1A
`DomainScopedId`); distinct issued domains differ numerically by
issuer monotonicity; equality is value equality over (domain, local).
Two analyses through one issuer therefore cannot alias even when local
payloads collide (T2A-01/02 assert the colliding-local precondition
explicitly).

## 11. TypeUniverseId issuance model after fix

Sole mint: `SemanticDomainIssuer::issue()` (constexpr, deterministic,
strictly increasing from 1; no atomic, no randomness, no pointer, no
clock, no process-global state). Production `issue()` call sites:
exactly one — the pipeline driver
(`SourceCallableContractFormation.cpp`). Test issuers: one file-static
issuer per driver-heavy test binary (`analysisDomains()`), or
function-local issuers in fixture tests. The issued values are
internal-only: never serialized, never in diagnostics, never an ABI.

## 12. SourceProgramTypeContext ownership after fix

Unchanged in shape (owns the universe; non-copyable/non-movable;
shared read-only through artifacts via `shared_ptr<const>`). The
change is provenance: its constructor input can now only originate
from an issuer issuance.

## 13. Analysis API changes

- `analyzeDualJSourceProgram(TypeUniverseId, ...)` →
  `(SemanticDomainIssuer& domains, ...)`.
- `analyzeDualJSourceProgramSemantics(TypeUniverseId, ...)` →
  `(SemanticDomainIssuer& domains, ...)`.
- 37 test call sites updated (`analysisDomains()` helper in the two
  driver-heavy test files; function-local issuers elsewhere). No test
  logic changed except the T19 correction (§17).
- The pre-fix RED scratch program no longer compiles (5 errors): the
  attack surface is gone at the type level.

## 14. SemanticType equality/hash/order audit

- Equality: unchanged structure — variant tag + domain-scoped payload;
  value equality. Now backed by unforgeable, issuer-unique domains.
- Hash: no `std::hash` specialization exists for any identity type
  (grep-verified); none added. The equality/hash contract is vacuously
  satisfied and remains so.
- Order: defaulted `<=>` on `TypeUniverseId` (monotone issuance order)
  and `DomainScopedId` (domain, then local); strict weak ordering
  pinned by `orderingIsDomainThenLocal`.

## 15. Artifact lifetime analysis

`SemanticType` values may outlive their artifact (pinned by
`extractedSemanticTypeOutlivesArtifactSafely`): because identity is
domain-qualified at mint time, a surviving value can never compare
equal to a type from any other authority; semantics queries against a
foreign context reject. Artifact copies share the one authority via
the const shared handle (T2A-07); the authority outlives all artifact
copies by shared ownership. Pointer identity is never used as semantic
identity — the shared_ptr is lifetime transport only.

## 16. Replay determinism semantics

Determinism now means: same source → same formation structure, same
derived semantics, same diagnostic order, and the same LOCAL identity
sequence within each fresh domain (`...local()` payloads replay
exactly). It no longer means raw (domain, local) equality across
independent analyses — that was the bug shape. No observable behavior
depends on the domain value.

## 17. Existing T19 correction

Phase 2 T19's tail ("same source + same TypeUniverseId + fresh context
⇒ equal instance") encoded the fork. Corrected
(`crossContextIdentityStaysSafe` in
SourceProgramTypeContextTest.cpp): replay now mints a fresh domain and
asserts equal local payloads + equal derived semantics + **distinct**
identity. The Phase 1A test `sameDomainIdMeansSameIdentityDomain`
(two universes, one literal domain) pinned a domain fork and is
deleted; `repeatedConstructionIsDeterministic` (two universes, one
literal domain) is replaced by
`freshDomainsReplayLocalSequenceNotIdentity`; new
`issuerNeverRepeatsDomains` pins the mint contract including the
compile-time unforgeability asserts.

## 18. Production vs test fixture authority

Production: drivers take `SemanticDomainIssuer&`; the only production
mint call and the only production context construction are the single
driver line. Fixture seam (explicitly retained): `TypeUniverse` and
`SourceProgramTypeContext` constructors stay public so tests can build
fixture universes from issuer-minted ids (Phase 1A adversarial tests
need two real universes with colliding locals). The seam cannot be
exercised with a forged number — only with an issued (or copied)
issuance.

## 19. TypeUniverse construction-site audit

Production: one member (`SourceProgramTypeContext::universe_`),
constructed from the context's constructor argument. No other
production construction (grep `TypeUniverse ` / `TypeUniverse(` over
include/lib). Tests: fixture constructions only, all from
issuer-minted ids.

## 20. TypeUniverseId issuance-site audit

All mints: `SemanticDomainIssuer::issue()` (the only one possible —
private constructor, single friend). Production `issue()` call sites:
1 (the driver). Test call sites: test files only. No parameter
pass-through, factory return, stored copy, or wrapper re-mints a
domain anywhere else; `identity()` accessors only READ the domain of
an existing authority.

## 21. SourceProgramTypeContext construction-site audit

Production: exactly one (`std::make_unique<SourceProgramTypeContext>(
domains.issue())` in the driver). Tests: direct fixture constructions
with issuer-minted ids. The drivers accept no domain value, so no
analysis path can create a context for a caller-chosen domain.

## 22. Files changed

- `include/DualJ/Semantics/SemanticTypes.h` — `TypeUniverseId` is now
  a dedicated class with a private constructor (friend:
  `SemanticDomainIssuer`); `TypeUniverseIdTag` removed.
- `include/DualJ/Semantics/TypeUniverse.h` — `SemanticDomainIssuer`
  added.
- `include/DualJ/Source/SourceCallableContractFormation.h` / `.cpp` —
  issuer parameter; fresh-domain mint in the driver.
- `include/DualJ/Source/SourceProgramReadiness.h` / `.cpp` — issuer
  pass-through.
- Tests: `SemanticTypesTest.cpp` (consteval `twoTestDomains` fixture),
  `TypeUniverseTest.cpp` (issuer-based fixtures; fork-pinning tests
  replaced; 108 assertions),
  `SourceProgramTypeContextTest.cpp` (issuer migration + T19
  correction + T2A tests; 161 assertions),
  `CallableContractFormationTest.cpp` (32 sites → `analysisDomains()`),
  `SourceProgramReadinessTest.cpp` (5 sites → `analysisDomains()`).
- This document (new).

No Phase 2 formation code, parser code, or diagnostics changed.

## 23. New tests

- `issuerNeverRepeatsDomains` (TypeUniverseTest).
- `freshDomainsReplayLocalSequenceNotIdentity` (TypeUniverseTest).
- Six T2A functions in SourceProgramTypeContextTest (§24).

## 24. Adversarial matrix

| Case | Result |
|---|---|
| T2A-01 same domain cannot create divergent authorities: unforgeable id (static_asserts) + driver accepts no domain + two analyses get distinct domains | PASS |
| T2A-02 different programs, colliding locals, distinct SemanticTypes (the original RED case, green) | PASS |
| T2A-03 same artifact repeated inspection: stable canonical identity | PASS |
| T2A-04 same source, fresh domain: equivalent structure/semantics, distinct identity | PASS |
| T2A-05 cross-domain foreign query rejects (artifact level) | PASS |
| T2A-06 authority non-copyable/non-movable (context + issuer static_asserts) | PASS |
| T2A-07 artifact copies share the one authority (same object, same identities) | PASS |
| T2A-08 simultaneous artifacts, interleaved queries stay domain-correct | PASS |
| T2A-09 builtins unaffected through artifacts | PASS |
| T2A-10 same-schema nominal types stay distinct (T02 + T2A-02) | PASS |
| T2A-11 derived TypeSemantics identical to Phase 2 results | PASS |
| T2A-12 identity API surface accepts no policy/device/layout/MLIR/LLVM/size input (structural: issuer + source + semantic authorities only) | PASS |
| extra: SemanticType extracted from a destroyed artifact stays domain-safe | PASS |

## 25. Phase 2 regression

All Phase 2 adversarial cases pass unchanged (empty nominal, same-schema
distinct, Copy/Move/cleanup derivation, deep nesting, forward
reference, unknown type, direct/mutual/long cycles, diamond, order
independence, duplicate names/fields, namespace separation, driver
integration incl. Invalid unit status). No formation code was touched.

## 26. Phase 1A regression

DualJTypeUniverseTests 108 assertions PASS: cross-domain collision
inequality, foreign-domain rejection, same-domain interning stability,
family firewall, deterministic local replay, ordering. The two deleted
fork-pinning tests are replaced as described in §17.

## 27. Builtin regression

DualJSemanticsTests and all builtin paths unchanged; frozen table
asserted through universe, context, and artifacts.

## 28. Policy firewall audit

No `.policy` artifact touched; the issuer and identity path carry no
policy/target/device/layout input. `.duj` remains the sole owner of
nominal semantic meaning.

## 29. Representation firewall audit

Identity payloads are still (domain, local) integers only; no offset/
size/alignment/MLIR/LLVM/representation field exists anywhere in the
identity or descriptor path. `TypeDeclarationIdentity != SemanticType
!= RepresentationPlan` preserved.

## 30. MLIR/LLVM firewall

MLIR adapter untouched; no MLIR/LLVM identity participates. lit MLIR
tests identical.

## 31. Contract Core untouched

No contract/projection/lifetime/staging change. The only
ContractFormation deltas remain the `typeContext` member and the
driver signature.

## 32. Deferred public/ABI/serialization identity

`TypeUniverseId`/`TypeDeclarationId`/`NominalTypeInstanceId` remain
compiler-internal semantic identity: not serialized, not stable across
builds/processes, not a module/package/FFI identity. Any future stable
encoding is separate research.

## 33. Full build results

- `build-linux`: full default `ninja` clean; all 16 test binaries exit
  0 (TypeUniverse 108, TypeContext 161 assertions).
- `build` (second configured tree): full build clean; all 16 test
  binaries exit 0.

## 34. lit results

`ninja check-standalone`: 11 discovered, 10 passed, 1 unsupported —
identical to baseline.

## 35. git diff --check

PASS.

## 36. Working-tree status

HEAD `dd7b3b1`; Phase 1 + 1A + 2 + 2A uncommitted on
`feat/duj-dialect-bootstrap`. Phase 2A files: §22. Untracked research
docs untouched. The RED scratch reproduction was removed after
evidence capture.

## 37. Final gate evaluation

- G1 baseline recorded: §2. PASS
- G2 original case reproduced: §4 (RED confirmed pre-fix;
  unexpressible post-fix — the scratch program fails to compile). PASS
- G3 no naked caller discipline as the only guarantee: driver accepts
  no domain; minting is issuer-only (§9). PASS
- G4 one domain = exactly one coherent authority: §8–9. PASS
- G5 same domain cannot own divergent counters: unforgeable id +
  monotone issuer + no domain parameter (§9). PASS
- G6 distinct simultaneously-live domains cannot alias: T2A-01/02/08.
  PASS
- G7 same-domain repeated analysis model explicit: fresh domain per
  analysis (§8, model B). PASS
- G8 fresh domain + same source never aliases: T2A-04. PASS
- G9 artifact copy preserves authority: T2A-07. PASS
- G10 artifact lifetime defined: §15 + extracted-value test. PASS
- G11 SemanticType equality valid: §14. PASS
- G12 hash/order coherent: §14 (no hash; ordering pinned). PASS
- G13 foreign-domain query rejects: T2A-05. PASS
- G14 Phase 1A tests PASS: §26. PASS
- G15 Phase 2 tests PASS: §25. PASS
- G16 builtin semantics unchanged: §27. PASS
- G17 recordSemantics absent: grep 0. PASS
- G18 finalizeNominalType sole derivation authority: unchanged; single
  production caller remains the formation pipeline. PASS
- G19 declaration != SemanticType != representation: §29. PASS
- G20 no policy/device/layout input: §28. PASS
- G21 no pointer-address identity: §15 (shared_ptr is lifetime
  transport only). PASS
- G22 no random/UUID shortcut: none used; issuer is deterministic and
  explicit (§11). PASS
- G23 no MvmTypeKind::Struct: grep 0. PASS
- G24 no FieldId/Place work: none. PASS
- G25 no aggregate runtime: none. PASS
- G26 no constructor: none. PASS
- G27 no partial Move: none. PASS
- G28 no ABI/repr/FFI: §32. PASS
- G29 no Step 240: none. PASS
- G30 all tests PASS: §33 (16/16 both trees). PASS
- G31 lit baseline preserved: §34. PASS
- G32 git diff --check PASS: §35. PASS

**DualJ Struct Production Phase 2A: PASS / PRODUCTION.**
**Persistent Semantic Identity Domain: CLOSED.**
**DualJ Struct Production Phase 2: PASS / FROZEN.**

Final adversarial answer (§43 of the brief): within an issuer's scope,
two simultaneously-live independent authorities can no longer produce
equal SemanticTypes from a reused numeric domain — domains are
unforgeable and each analysis mints a fresh one; equal nominal
identities now imply the same single authority object. Distinct
coherent authorities imply distinct nominal identity.

Next mainline slice: Struct Production Phase 3 — Generalized Place,
field projection, field read. Not started here.
