# DualJ Struct Production Phase 1 — Semantic Type Universe Bridge

Implementation record. Status: **PASS / PRODUCTION** (all completion
gates evaluated below).

This slice changes zero user-visible behavior. It upgrades the compiler's
semantic type architecture from builtin-only (`MvmTypeKind` as the de
facto type universe) to a nominal-ready Semantic Type Universe. No Struct
syntax, schema, or aggregate runtime is implemented.

## 1. Starting HEAD / branch

- Branch: `feat/duj-dialect-bootstrap`
- HEAD: `dd7b3b1741ac9b60a8a13ae65a73b052f0421ad0` ("harden provenance
  issuance exhaustion")
- Pre-existing untracked files: several `docs/*.md` research/blueprint
  documents. Untouched by this slice.

## 2. Baseline results (recorded before any modification)

All targets built in `build-linux` (ninja) and run directly (no ctest
registration exists; each test binary is self-checking, exit 0 = pass):

- DualJSemanticsTests, DualJSemanticsRuntimeTests,
  DualJContractProjectionRuntimeTests,
  DualJContractProjectionOriginRuntimeTests,
  DualJResultProjectionRuntimeTests, DualJMLIRDataflowAdapterTests,
  DualJSourceSyntaxTests, DualJLexicalResolutionTests,
  DualJQuantitySymbolTests, DualJSourceResultTests,
  DualJCallableInvocationTests, DualJSourceControlFlowTests,
  DualJCallableContractFormationTests, DualJSourceProgramReadinessTests
  — all exit 0.
- lit (`ninja check-standalone`): 11 discovered, 10 passed,
  1 unsupported (identical before and after).

## 3. Authority inventory (pre-change)

- `include/DualJ/Semantics/SemanticTypes.h` held the entire semantic
  type authority: `enum class MvmTypeKind {Float64, Int64, Bool,
  VectorFloat64}` plus the total queries `assignmentModeForType` /
  `requiresCleanupForType`.
- `MvmTypeKind` was stored as semantic type identity in:
  `DataflowBindingFact.type`, `BindingFact.type`, `ValueRecord.type`
  (SemanticState.h), `FunctionParameterSemantic.type`,
  `FunctionResultValueType.mvmType` (FunctionSemantics.h),
  `CallCallerBindingState.type` (CallableInvocation.h),
  `SourceBindingStateSnapshot.type` (SourceResultProducer.h),
  `SourceFlowValueType.mvmType`, `SourceFlowIterationResolution.elementType`
  (SourceControlFlowAnalysis.h).
- `assignmentModeForType` / `requiresCleanupForType` were consumed by:
  SemanticState.h (9 sites), DataflowTransfer.h (1),
  OwnedFunctionResultStaging.h (4), SourceControlFlowAnalysis.cpp (13),
  SourceResultProducer.cpp (6), CallableInvocation.cpp (1), and 2 test
  files.
- The MLIR adapter (`MLIRDataflowAdapter.cpp`) mapped IR binding-kind
  strings onto `MvmTypeKind` and cross-checked them against dataflow
  facts.
- `Unit` is deliberately NOT part of the builtin value universe: it lives
  in the separate `FunctionResultValueTypeKind`/`SourceFlowValueTypeKind`
  Unit/Mvm lane. This slice preserves that exactly.

## 4. Pre-implementation contradiction audit

The task brief assumes a `Unit` enumerator inside `MvmTypeKind`. The
actual frozen code has no such enumerator; `Unit` is a separate
result-value lane (FunctionSemantics.h comment: "Unit ... is deliberately
not an MvmTypeKind"). No contradiction with frozen semantics — the brief's
"Unit: 按当前已冻结实现保持原有行为" is satisfied by not touching that
lane. No other contradictions found.

## 5. Type model adopted

In `include/DualJ/Semantics/SemanticTypes.h`:

- `BuiltinTypeKind {Float64, Int64, Bool, VectorFloat64}` — the closed
  builtin set (renamed from `MvmTypeKind`; see §10 for the alias).
- `TypeSemantics { AssignmentMode assignmentMode; bool requiresCleanup; }`
  — derived properties, explicitly separated from identity.
- `builtinTypeSemantics(BuiltinTypeKind) -> TypeSemantics` — the frozen
  builtin table, verbatim: Float64/Int64/Bool = Copy+no-cleanup,
  VectorFloat64 = Move+cleanup. Total, constexpr, and takes no
  policy/target/device/size input by construction.
- `TypeDeclarationId`, `NominalTypeInstanceId` — new `StrongId` families,
  same framework as `BindingId` etc.
- `SemanticType` — discriminated identity,
  `variant<BuiltinTypeKind, NominalTypeInstanceId>`. Value equality,
  constexpr, no pointer identity. Implicit widening
  `BuiltinTypeKind -> SemanticType` (total and safe); the reverse
  projection is only `asBuiltin() -> optional<BuiltinTypeKind>` —
  explicit and failable. No implicit downgrade exists.
- `intrinsicTypeSemantics(SemanticType) -> optional<TypeSemantics>` —
  builtin resolves intrinsically; nominal yields `nullopt` (nominal
  semantics are TypeUniverse authority). Unknown is never guessed.

In `include/DualJ/Semantics/TypeUniverse.h`:

- `TypeUniverse` — explicit, non-copyable, non-movable authority owning
  nominal declaration/instance identity allocation (monotonic counters,
  duplicates impossible by construction). `declareNominalType()` creates
  declaration identity before any schema (two-phase formation seam).
  `canonicalInstance(decl)` interns one stable instance per declaration
  (v0 generic seam: the instance key is where future type arguments
  attach; `SemanticType` identity is unaffected). `recordSemantics` is
  the Phase-4 derived-semantics hook: monotone, conflict-rejecting, and
  unknown instances are rejected. `typeSemantics(SemanticType)` is the
  unified query.

RepresentationPlan is not implemented (out of scope); it is
architecturally excluded because `SemanticType`/`TypeUniverse` carry no
layout, alignment, MLIR/LLVM type, or representation field of any kind.

## 6. Rejected alternatives

- `MvmTypeKind::Struct` enumerator: collapses all nominal types into one
  identity; forbidden by the frozen architecture.
- Tagging `SemanticType` with an inert payload struct instead of
  `std::variant`: variant makes garbage states unconstructible and keeps
  equality/well-formedness free.
- SemanticType carrying derived `TypeSemantics` inline: would conflate
  identity with properties and freeze v0 guesses into identity.
- Global/static type registry: rejected (authority must be an explicit
  typed owner); a full CompilationContext framework was rejected as
  oversized for this slice — `TypeUniverse` is the minimal typed owner,
  designed to be embedded in a future compilation/semantic context.
- Keeping `assignmentModeForType`/`requiresCleanupForType` as deprecated
  shims: rejected in final state — a second total query over builtin
  kinds would be a parallel semantic authority. They are deleted, not
  deprecated.

## 7. Files changed

- `include/DualJ/Semantics/SemanticTypes.h` — new universe core.
- `include/DualJ/Semantics/TypeUniverse.h` — NEW. Nominal identity
  authority.
- `lib/DualJ/Semantics/SemanticTypes.cpp` — strong-ID compile-time
  firewall static_asserts.
- `include/DualJ/Semantics/DataflowState.h` — `DataflowBindingFact.type`
  is now `SemanticType`.
- `include/DualJ/Semantics/SemanticState.h` — `BindingFact.type`,
  `ValueRecord.type`, `declareUninitializedBinding` param migrated;
  9 query sites now use `intrinsicTypeSemantics` with unavailable →
  `nullopt` (invalid operation), never a default.
- `include/DualJ/Semantics/DataflowTransfer.h` — assignment mode via
  intrinsic query; unavailable → transfer rejected.
- `include/DualJ/Semantics/FunctionSemantics.h` — parameter type and
  result-value `mvmType` payload migrated; `isKnown(SemanticType)`
  validates builtin enumerators, treats nominal identity as structurally
  well-formed (universe membership is validated by resolving analyses).
- `include/DualJ/Semantics/OwnedFunctionResultStaging.h` — 4 cleanup
  queries migrated; unavailable → not-well-formed / `nullopt`.
- `include/DualJ/Source/SourceControlFlowAnalysis.h` —
  `SourceFlowValueType.mvmType`, `SourceFlowIterationResolution.elementType`
  migrated.
- `lib/DualJ/Source/SourceControlFlowAnalysis.cpp` — `resolveType` now
  returns `optional<SemanticType>`; 13 query sites migrated through three
  local helpers (`hasAssignmentMode`, `knownToRequireCleanup`,
  `conservativelyRequiresCleanup`, `cleanupOwnershipForType`) encoding:
  unknown semantics never grant a permission (Copy/Move classification,
  cleanup-freedom) and conservatively require cleanup ownership tracking
  where an obligation decision is forced.
- `include/DualJ/Source/CallableInvocation.h` —
  `CallCallerBindingState.type` migrated.
- `lib/DualJ/Source/CallableInvocation.cpp` — Consume cleanup check
  migrated; unavailable semantics → OwnershipTransferUnavailable.
- `include/DualJ/Source/SourceResultProducer.h` —
  `SourceBindingStateSnapshot.type` migrated.
- `lib/DualJ/Source/SourceResultProducer.cpp` — 6 query sites migrated
  (same unavailable discipline); `registerParameter` param type migrated.
- `lib/DualJ/Semantics/MLIR/MLIRDataflowAdapter.cpp` — IR kind string →
  `SemanticType::Builtin(...)` translator; unsupported kinds still error;
  IR↔semantic mismatch still errors.
- Comment-only: FunctionBodySummary.h, ContractProjectionReadiness.h,
  OwnedFunctionResultStaging.h (dangling references to the deleted
  function names).
- Tests: SemanticTypesTest.cpp (rewritten to the new authority plus new
  SemanticType/strong-ID static_asserts), FunctionBoundaryAnalysisTest.cpp
  (2 query sites), SourceResultProducerTest.cpp (builtin-only test
  authority now uses the explicit failable `asBuiltin()` projection),
  unittests/CMakeLists.txt (new target), NEW
  unittests/DualJ/Semantics/TypeUniverseTest.cpp.

## 8. Semantic authority migration map

| Consumer | Needs | Now uses |
|---|---|---|
| SemanticState.h copy/move/cleanup kernels | derived semantics | `intrinsicTypeSemantics` → optional; nullopt = invalid op |
| DataflowTransfer.h | derived semantics | same |
| OwnedFunctionResultStaging.h | derived semantics | same |
| FunctionSemantics.h validation | identity well-formedness | `isKnown(SemanticType)` |
| SourceControlFlowAnalysis | identity + derived semantics | `SemanticType` fields + 4 local query helpers |
| SourceResultProducer | identity + derived semantics | `SemanticType` fields + `intrinsicTypeSemantics` |
| CallableInvocation | identity + cleanup semantics | `SemanticType` + `intrinsicTypeSemantics` |
| MLIRDataflowAdapter | representation→semantic translation | kind string → `SemanticType::Builtin(...)` only |
| Source `resolveType` | source spelling → semantic type | builtin spellings → `SemanticType::Builtin`; anything else → `nullopt` (unknown stays unknown) |

## 9. Remaining `MvmTypeKind` uses and classification

- `SemanticTypes.h:28`: `using MvmTypeKind = BuiltinTypeKind;` — the
  compatibility alias itself.
- Test fixtures and a few source-side construction/comparison sites
  (`SourceResultProducer.cpp`, `SourceControlFlowAnalysis.cpp`,
  test files): enumerator references like `MvmTypeKind::Float64` used to
  construct/compare `SemanticType` via the total widening, plus one
  `static_cast<MvmTypeKind>(0xff)` garbage-enumerator robustness test.
  Classification: all are builtin-kind literal uses, none is a stored
  type-authority field. No `MvmTypeKind` field or parameter type remains
  in any semantic/source struct.

## 10. Compatibility adapters

- `using MvmTypeKind = BuiltinTypeKind;` (SemanticTypes.h:28).
  Reason: keeps builtin-literal construction/comparison call sites
  source-compatible during migration; it cannot produce different
  semantic answers because it is the same enum. Direction is one-way:
  builtin → semantic only. Removal plan: mechanical rename of enumerator
  literals in a future cleanup slice once consumers name
  `BuiltinTypeKind` directly.
- Implicit `SemanticType(BuiltinTypeKind)` constructor. Reason: total,
  safe widening; keeps the frozen builtin call sites compiling. The
  dangerous direction (SemanticType → builtin) exists only as the
  explicit failable `asBuiltin()`; a compile-time assert forbids the
  implicit downgrade.
No other adapters were introduced.

## 11. Strong-ID proof/tests

`lib/DualJ/Semantics/SemanticTypes.cpp` static_asserts:
`TypeDeclarationId`/`NominalTypeInstanceId` are distinct from each other
and from `BindingId`/`ValueInstanceId`/`StorageObjectId`/`CleanupScopeId`/
`StagingId`; not convertible from `uint64_t` or across families;
`SemanticType` not convertible to `BuiltinTypeKind`; nominal/declaration
IDs not convertible to `SemanticType`. Mirrored in SemanticTypesTest.cpp.
Runtime half in TypeUniverseTest.cpp
(`collidingNumericPayloadsStayDistinct`).

## 12. Builtin behavior equivalence evidence

- The frozen table moved verbatim into `builtinTypeSemantics`;
  SemanticTypesTest.cpp asserts Copy/no-cleanup for Float64, Int64, Bool
  and Move/cleanup for VectorFloat64 through the new
  `intrinsicTypeSemantics` authority, and TypeUniverseTest.cpp asserts
  the same table through `TypeUniverse::typeSemantics`.
- Every pre-existing test binary (14/14) passes unchanged in behavior;
  no `.duj` fixture, diagnostic kind, or legality class was modified.
  Diagnostic text: one new internal message in SourceResultProducer.cpp
  ("assignment source type semantics are unavailable") is reachable only
  for nominal types, which cannot arise from source in v0 — no existing
  diagnostic output changes.

## 13. MLIR firewall evidence

`MLIRDataflowAdapter.cpp` translates IR binding-kind strings to
`SemanticType::Builtin(...)` only; the translator cannot construct a
nominal SemanticType (no API takes a string/representation — compile-time
asserted in TypeUniverseTest.cpp). Unsupported IR kinds still produce the
"unsupported DUJ-0003 binding kind" op error, and IR/semantic mismatch
still produces the "disagrees with the analysis-internal semantic type"
error. DualJMLIRDataflowAdapterTests passes; lit MLIR tests pass
identically (10 passed, 1 unsupported).

## 14. Policy firewall evidence

`builtinTypeSemantics`, `intrinsicTypeSemantics`, and
`TypeUniverse::typeSemantics` accept exactly a builtin kind or a
`SemanticType`. No policy, target, device, runtime-size, profitability,
or representation parameter exists anywhere in the query surface, so no
call site can pass one.

## 15. Adversarial test matrix (TypeUniverseTest.cpp, 51 assertions, PASS)

1. Two empty nominal declarations → distinct SemanticTypes ✓
2. Nominal ID vs BindingId with identical numeric payload → no
   cross-family comparison/conversion (compile-time + runtime payload
   collision documented) ✓
3. Nominal ID vs ValueInstanceId, same ✓
4. Nominal wrapper ≠ Builtin(Float64) regardless of any future payload
   coincidence ✓
5. IR `f64` ↔ Builtin(Float64) consistency — covered by
   DualJMLIRDataflowAdapterTests (passing) ✓
6. Unsupported IR kind → error, never a default — MLIR adapter tests ✓
7. Unknown source type spelling → `resolveType` nullopt (not Unit, not
   any builtin) — SourceControlFlowAnalysis.cpp; lexical/source tests ✓
8. Copy/Move query over unresolved type → unavailable — covered by
   `unknownTypeSemanticsAreUnavailableNotGuessed` ✓
9. requiresCleanup over unknown type → unavailable (never default false);
   obligation-forced sites conservatively track cleanup ✓
10. SemanticType equality is value equality; no pointer identity —
    `semanticTypeEqualityIsValueBased` ✓
11. Unknown instance ID → detected invalid (`isKnownInstance`,
    `declarationOf`, `nominalSemanticsOf`, `typeSemantics`,
    `recordSemantics` all reject) ✓
12. Duplicate declaration allocation → impossible by monotonic counter;
    `declarationAllocationIsUnique` ✓

## 16. Regression results (post-change)

- All 15 test binaries exit 0 (14 pre-existing + DualJTypeUniverseTests).
- lit: 10 passed, 1 unsupported — identical to baseline.
- Full default `ninja` build: clean.

## 17. Deferred items (explicitly not this slice)

- Nominal/Struct source syntax, parser, declarations, constructors.
- Field schemas, FieldId, field resolution, aggregate ownership.
- Derived nominal TypeSemantics computation (the `recordSemantics` hook
  exists; nothing derives semantics automatically yet).
- Generic type arguments (the declaration/instance seam exists; no
  syntax, inference, substitution, or equality rules).
- RepresentationPlan (layout/AoS/SoA/MLIR/LLVM/GPU/FFI representation).
- Nominal MLIR lowering.
- TypeUniverse embedding into a future compilation/semantic context
  (v0: tests own universes directly; no production code path allocates
  nominal types yet).
- `MvmTypeKind` alias removal (mechanical rename, future cleanup slice).

## 18. Implementation stop-lines honored

No `MvmTypeKind::Struct`. No struct/end grammar, field syntax, FieldId,
aggregate ValueInstance, partial Move, destructuring, custom
copy/move/destructors, generic syntax, traits, ABI/repr/FFI, AoS/SoA, or
any representation authority. Contract Core schema (positional identity,
Borrow/Consume, Read/Mutate, result ownership/relation, lifetime
dependency, completion) untouched — only the type payload representation
migrated. No policy/backend authority introduced. No Step240 work.

## 19. `git diff --check`

Passes (no whitespace errors).

## 20. Working-tree status

Modified: 20 files listed in §7. Added:
`include/DualJ/Semantics/TypeUniverse.h`,
`unittests/DualJ/Semantics/TypeUniverseTest.cpp`. Untracked pre-existing
`docs/*.md` research files are not part of this slice and were not
modified. No unrelated modifications.

## Completion gate evaluation

G1–G2: 14/14 pre-existing binaries + lit pass. G3: `SemanticType` =
Builtin + Nominal unified interface, landed. G4: no `MvmTypeKind::Struct`
anywhere. G5: declaration identity / SemanticType / representation are
separate (representation has no presence in the semantic layer).
G6: nominal identity is a `StrongId` allocated by `TypeUniverse`; no
string/layout/MLIR/LLVM/policy input. G7–G8: assignment mode and cleanup
queries flow through `builtinTypeSemantics` / `intrinsicTypeSemantics` /
`TypeUniverse::typeSemantics` only; the old free functions are deleted.
G9: unknown → unavailable everywhere (§15.7–9). G10: builtin table
verbatim + full regression. G11: §11 static_asserts. G12:
TypeUniverseTest.cpp synthetic nominal tests. G13: adapter is a
translator only (§13). G14: no syntax/runtime aggregate work. G15:
Contract Core schema untouched (only type payload representation
changed). G16: §14. G17–G18: §16. G19: §19. G20: §20.
