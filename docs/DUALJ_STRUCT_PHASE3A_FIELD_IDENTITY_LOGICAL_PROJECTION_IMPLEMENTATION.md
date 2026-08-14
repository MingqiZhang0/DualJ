# DualJ Struct Production Phase 3A — Field Identity / Logical Projection

Implementation record. This slice is uncommitted.

**Independent Review Correction (appended after independent adversarial
review):**

The independent review found ONE BLOCKING issue: the Phase B1 formation
path formed `FieldOrdinal` from `descriptor.fields.size()` via
`static_cast<std::uint32_t>(...)` while `FieldOrdinal` stored
`std::uint32_t`. With no field-count contract this is a lossy narrowing:
distinct schema indices (e.g. 0 and 2^32) could collide in `FieldOrdinal`,
and `findField` would resolve both to field 0. Correction applied:

- `FieldOrdinal` storage and accessor now use `std::size_t` (the exact
  schema index domain);
- Phase B1 now forms `FieldOrdinal{descriptor.fields.size()}` with no
  narrowing conversion;
- regression tests added: `FieldOrdinal::value()` returns `std::size_t`,
  maximum-`std::size_t` round-trip, huge-ordinal FieldId distinct from
  field 0 and rejected by `findField`/`projectType`, and the empty-path
  identity-projection contract (which does NOT certify context
  membership).

Unchanged: `FieldPath`, `PlaceRoot`, `Place`, the projection algorithm,
`TypeUniverse`, and the parser. The independent review has NOT been
re-run; re-review is required.

**Current status: corrective implementation complete, pending narrow
independent re-review.**

## 1. Baseline HEAD

- Branch: `feat/duj-dialect-bootstrap`
- HEAD: `77185f004e5dcc8798434dc87602d177100364a7`
  ("Establish Struct semantic type and nominal foundation")
- Pre-existing dirty files (OUT OF CHECKPOINT, untouched): 8 untracked
  research docs in `docs/` (representation / many-body / symbol / physics /
  STRUCT-F / policy research + blueprint v1.1 + v1.2).

## 2. Files Changed

Modified (5):

- `include/DualJ/Semantics/SemanticTypes.h` — add `FieldOrdinal`, `FieldId`
- `include/DualJ/Source/SourceProgramTypeContext.h` — include Place.h,
  `SourceNominalFieldSchema.id`, declare `findField` / `projectType`
- `lib/DualJ/Semantics/SemanticTypes.cpp` — FieldId family-firewall
  static_asserts
- `lib/DualJ/Source/SourceProgramTypeContext.cpp` — canonical FieldId in
  Phase B1, implement `findField` / `projectType`
- `unittests/CMakeLists.txt` — register new test target

Added (3):

- `include/DualJ/Semantics/Place.h` — `FieldPath`, `PlaceRootKind`,
  `PlaceRoot`, `Place`
- `unittests/DualJ/Source/Phase3AFieldIdentityProjectionTest.cpp` — tests
- `docs/DUALJ_STRUCT_PHASE3A_FIELD_IDENTITY_LOGICAL_PROJECTION_IMPLEMENTATION.md`
  — this implementation record

## 3. FieldId Representation

`FieldId = { TypeDeclarationId owner_; FieldOrdinal ordinal_; }`.

- `owner()` = the owning nominal declaration's identity (declaration-scoped).
- `ordinal()` = declaration-local semantic field ordinal.
- Equality: defaulted `operator==` over (owner, ordinal).
- Construction: `constexpr FieldId(TypeDeclarationId, FieldOrdinal)`,
  public structural value. No ordering contract (`<=>`/hash not added; no
  consumer requires them).
- No capability is granted by construction; membership is validation-gated.

## 4. Why No Independent Mint

Field membership is structurally decidable from the frozen schema (owner
∈ program declarations ∧ ordinal < resolved field count), unlike nominal
instance membership which historically required a universe allocation
record. A fabricated `FieldId{realOwner, k}` for a real `k` is the
canonical value itself; for a bogus `k` it is rejected by `findField`.
There is therefore no freshness authority to protect and no RED-driven
need for a counter/issuer/manager/registry/friend hierarchy.

## 5. FieldOrdinal Representation

`FieldOrdinal = { std::size_t value_; }` — a strongly typed
declaration-local ordinal over the exact schema index domain (lossless:
no schema index narrows on the way in; two distinct schema indices can
never collide). `explicit` construction from `std::size_t` (no implicit
integer conversion). Equality only. No mint/registry/issuer. The
`std::size_t` domain is a representational choice only — it is still
purely semantic declaration-local ordering, with no physical-layout
meaning. (Corrected from the original `std::uint32_t` representation,
which was the independent review's BLOCKING finding.)

## 6. Formation Timing

Established in `SourceProgramTypeContext::formNominalTypes` Phase B1
(field schema resolution), derived as:

```cpp
FieldId{ descriptor.declaration,
         FieldOrdinal{ static_cast<uint32_t>(descriptor.fields.size()) } }
```

Only a successfully resolved field appended to the descriptor obtains a
FieldId. Duplicate/unknown/malformed fields do not produce usable
phantom identities (the declaration becomes Invalid and grants none).

## 7. Field Schema Integration

`SourceNominalFieldSchema` gains `semantics::FieldId id;` as its first
member. The parser object `SourceFieldDeclarationSyntax` is unchanged
(spelling/syntax only); semantic field identity lives in the resolved
semantic descriptor.

## 8. Lookup Validation

`SourceProgramTypeContext::findField(FieldId)` fails closed (nullptr):

1. owner is not a formed declaration of THIS context → foreign → reject;
2. owner declaration is not `Finalized` → reject;
3. ordinal >= field count → reject (no unchecked vector access, no wrap,
   no fallback).

## 9. FieldPath Representation

`FieldPath` wraps `std::vector<FieldId>` as a logically immutable value:

- `empty()`, `size()`, `operator[]`, `segments()`, `begin()/end()`,
  `extended(FieldId)` (value append), `FieldPath::of({...})`.
- Structural equality (segment-wise). No interning, no global registry,
  no spelling/source-span storage, no ownership/lifetime/capability data.

## 10. PlaceRoot Representation

`enum class PlaceRootKind : uint8_t { Binding }` + `PlaceRoot` holding
`{ PlaceRootKind kind_; BindingId binding_; }`. v0 carries only the
Binding root kind. `PlaceRoot::binding(BindingId)` factory; no implicit
`BindingId -> PlaceRoot` conversion (keeps Place/Binding distinct).

## 11. Place Representation

`Place = { PlaceRoot root_; FieldPath path_; }`.

- `bindingRoot(BindingId)`, `root()`, `path()`, `isRoot()`,
  `extended(FieldId)`.
- No projected-type cache, no span, no capability, no ownership/lifetime/
  dependency/storage/address/offset/cleanup, no child ValueInstance.

## 12. Locator Equality Terminology

`Place` equality is described as **locator equality**: same `PlaceRoot`
AND structurally equal `FieldPath`. It does not imply same ValueInstance,
same storage, same lifetime origin, same child value, or same address.
The code comments deliberately avoid "identity" wording.

## 13. Projection Algorithm

`SourceProgramTypeContext::projectType(SemanticType rootType, const FieldPath& path) -> optional<SemanticType>`:

```text
current = rootType
for segment in path:
    nominal = current.asNominal()          else reject
    decl    = universe.declarationOf(nominal) else reject
    segment.owner != decl                 => reject (wrong owner)
    field   = findField(segment)          null => reject
    current = field.type
return current
```

Empty path returns `rootType` unchanged. Purely semantic: no ValueInstance,
no child ownership, no field read.

## 14. Invalid / Wrong-Owner Behavior

- Wrong owner rejected at the offending segment (owner identity in FieldId).
- Builtin intermediate with remaining segments rejected.
- Out-of-range ordinal rejected (bounds-checked before indexing).
- Foreign declaration owner rejected (not a member of this context).
- Invalid/unformed declaration grants no field identity.

## 15. Representation Firewall

FieldId / FieldOrdinal / FieldPath / PlaceRoot / Place carry no MLIR, LLVM,
DataLayout, offset, alignment, policy, device, storage-address, capability,
ownership, lifetime, or dependency data. The only occurrences of
"offset"/"MLIR" in the new code are negative firewall comments. Declaration
order ordinal is semantic ordering only, never physical layout.

## 16. Explicit Non-Goals

No capability algebra (Read/Mutate/Replace/MoveOut), no field read /
flow plumbing, no aggregate ownership / child ValueInstance, no
construction, no replacement, no callable field boundary, no parser
grammar change, no nominal value-flow enablement, no Step 240, no policy.

## 17. New Tests

`unittests/DualJ/Source/Phase3AFieldIdentityProjectionTest.cpp`
(assertions, PASS; see §18 for the exact count): field owner distinction,
same-owner distinct fields, semantic declaration order, canonical repeated
lookup, foreign owner rejection, invalid ordinal rejection, invalid
declaration grants no field, FieldPath structural equality + append,
empty-path identity projection, nested type transition, projection
fail-closed (wrong owner / builtin intermediate / over-projection), Place
skeleton locator equality + extension. Plus compile-time family firewall
static_asserts.

Corrective-slice regressions added: `FieldOrdinal::value()` returns
`std::size_t` (compile-time), maximum-`std::size_t` ordinal round-trip
(compile-time), huge-ordinal FieldId distinct from field 0 and rejected by
`findField`/`projectType` (runtime), empty-path identity projection on a
foreign nominal root (runtime; does NOT certify context membership).

## 18. Regression Results

- `build-linux`: all test binaries PASS.
  - TypeUniverse 122, TypeContext 161, Syntax 20 (unchanged baselines).
  - Phase3A binary: see final count recorded below (started at 74 before
    the corrective slice; the exact post-correction count is reported at
    run time).
- `build`: existing binaries + Phase3A binary PASS.
- lit (`ninja check-standalone`): 11 discovered / 10 passed / 1 unsupported
  (baseline preserved).
- Tracked diff hygiene: `git diff --check` covers tracked modifications
  only. The three untracked Phase3A files (`Place.h`, the Phase3A test,
  this record) were separately inspected for trailing whitespace and merge
  markers; all clean.

## 19. Static Audits

- Merge markers: 0.
- Secrets: 0.
- Forbidden-concept grep: only negative firewall comments.
- Narrowing audit: no `static_cast<std::uint32_t>(...fields.size())` or
  equivalent `size_t -> uint32_t -> FieldOrdinal` narrowing remains in the
  Phase 3A formation path.
- `MvmTypeKind::Struct`: still 0 (untouched).
- TypeUniverse authority model: UNCHANGED (TypeUniverse.h untouched).
- Parser grammar: UNCHANGED (SourceSyntax.* untouched).

## 20. Completion Gates

The original G1–G42 all held at initial implementation; the corrective
slice is audited against C1–C37 (see the corrective report), all REQUIRED
PASS. lit executed successfully this environment: 10 passed / 1
unsupported preserved. No commit/push.

## 21. Final Status

```text
Phase 3A Implementation:
    Corrective implementation complete,
    pending narrow independent re-review

FieldId:
    IMPLEMENTED (FieldOrdinal representability corrected)

FieldPath:
    IMPLEMENTED (unchanged by correction)

Logical Place Skeleton:
    IMPLEMENTED (unchanged by correction)

Pure Semantic Projection:
    IMPLEMENTED (algorithm unchanged)

Previous Struct Foundation:
    PRESERVED

Working Tree:
    UNCOMMITTED FOR RE-REVIEW

Next allowed action:
    Narrow independent re-review
    of the FieldOrdinal correction only
```
