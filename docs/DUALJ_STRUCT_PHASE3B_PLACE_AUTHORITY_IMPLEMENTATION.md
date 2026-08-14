# DualJ Struct Production Phase 3B — Place Authority Implementation

Implementation record.

**Final Close (provenance evidence hardening):**

The final close found TWO remaining default/missing-provenance holes in
the corrected provenance representation, both violations of the frozen
fail-closed law ("missing evidence grants NO permission"):

1. **Hole A — `SourceRootProvenance{}` defaulted to Local.** Because
   `SourceLocalRootProvenance` was variant alternative #0, a
   default-constructed variant meant "local" — missing provenance
   silently granted full local authority. Fixed: alternative #0 is now
   `std::monostate` (Unresolved), which derives `nullopt`.
2. **Hole B — `SourceCallerRetainedProvenance{}` was constructible.**
   As an aggregate with a raw enum member, empty-brace value
   initialization produced a zero-valued (Read-like) access ceiling from
   missing access evidence. Fixed: the access permission is a REQUIRED
   `explicit constexpr` constructor argument behind a private member;
   the evidence is not default constructible (compile-time enforced).

Required semantics now hold: default `SourceRootProvenance` = unresolved
= no authority; explicit `SourceLocalRootProvenance{}` = Local branch;
explicit `SourceCallerRetainedProvenance{Read|Mutate}` = caller branch;
`SourceCallerRetainedProvenance{}` = impossible.

New regressions (3B-R1..R7): missing-provenance runtime fail-closed
(root, empty path, valid field path), compile-time
non-default-constructibility and monostate-default certificates, plus
preserved caller-retained Read/Mutate, Local+Owned, field projection,
and binding/type-mismatch certificates. Assertion count: 59 → **69**.
Binding/type coupling (single authoritative `SourceBindingFlowFact`, no
detached rootType) is preserved unchanged.

**Independent Review Correction (appended after independent adversarial
review):**

The independent review found TWO BLOCKING defects in the root authority
derivation:

1. **BLOCKER A — absence of provenance evidence acted as Local proof.**
   The original input used `optional<AccessPermission>` where `nullopt`
   meant "local provenance". Missing caller-retained evidence could
   therefore silently upgrade a caller-retained root to full local
   authority (Mutate + MoveOut appeared from the absence of evidence).
2. **BLOCKER B — detached caller-supplied rootType.** The full
   derivation accepted an independent `SemanticType rootType` argument
   that was never verified against the authoritative type of the root
   BindingId, so a valid-for-A path could be attached to a binding whose
   authoritative type is B.

Correction applied (no frozen file modified):

- Provenance is now **positively discriminated**: exactly two evidence
  forms — `SourceLocalRootProvenance{}` and
  `SourceCallerRetainedProvenance{access}` — in a closed
  `std::variant<...>`. Caller-retained evidence carries a REQUIRED
  (non-optional) `AccessPermission` member; the absence of provenance is
  unrepresentable and can never mean local.
- The full derivation now takes ONE authoritative `SourceBindingFlowFact`
  (canonically coupling BindingId + SemanticType + ownership) and has
  **no detached rootType parameter**: the FieldPath is validated against
  `bindingFact.core.type`. An unrelated nominal type/path can no longer
  be paired with a binding.
- Adversarial regressions added: compile-time provenance-shape checks,
  missing-provenance impossibility, and the binding/type mismatch attack
  (Binding b : B + path A.x → nullopt).

Unchanged: `PlaceAuthority`, `projectFieldAuthority`, `Place.h`, the
Phase 3A validator, the frozen field projection algebra, the Field
MoveOut firewall, and the Mutate × topology firewall. The independent
review has NOT been re-run; re-review is required.

**Current status: final close complete (provenance hardened),
self-gate PASS, checkpointed; independent review REQUIRED.**

Corrective slice delta: **0 added, 3 modified** (SourcePlaceAuthority.h,
Phase3BPlaceAuthorityTest.cpp, this record).

## 1. Baseline HEAD

- Branch: `feat/duj-dialect-bootstrap`
- HEAD: `67368a62d475ebf7a326ef09e57b73768e92d8ec`
  ("Establish Struct field identity and logical projection")
- Pre-existing dirty files: the same 8 OUT-OF-CHECKPOINT untracked
  research docs (untouched).

## 2. Ownership-Fact Preflight (read before implementation)

`SourceOwnershipFlowState` (SourceControlFlowAnalysis.h:86) — header
comment: "Ownership is an authority attachment, not a second permission
lattice." Verified usage:

- `NotApplicable`: produced by `cleanupOwnershipForType` when the value's
  type does not require cleanup (SourceControlFlowAnalysis.cpp:50); join
  rule keeps NotApplicable dominant (lines 113-115). Meaning: the
  cleanup/ownership dimension does not apply to this value's type — the
  value itself is a normal binding; it is NOT "invalid" or "missing".
- `MaybeOwned`: join of Borrowed/Owned across paths (lines 116); blocks
  ownership transfer (return/result staging, lines 294/1088) and
  preserves read-only use. Not invalid.
- `Borrowed`/`Owned`: parameter entry (`parameterIsConsumed ? Owned :
  Borrowed`, lines 271-272) and call-argument ownership attachment.
- On assignment the destination binding's ownership is re-derived from
  the assigned value (`cleanupOwnershipForType(type, Owned)`, assignment
  path) — the post-rebind carrier fact is provable in the production
  flow; assembling it into adapter evidence is the Phase 3C/caller seam.

Consequence enforced by the adapter: ownership is never switched on as a
permission lattice; provenance must be positively supplied, and the
ownership attachment is consulted only inside the positive Local branch.

## 3. Files Changed

Original Phase 3B slice — Added (4):

- `include/DualJ/Semantics/PlaceAuthority.h` — `PlaceAuthority` value +
  pure `projectFieldAuthority` transform (no includes: pure semantics)
- `include/DualJ/Source/SourcePlaceAuthority.h` — positively
  discriminated provenance evidence + root/full derivation adapter
- `unittests/DualJ/Source/Phase3BPlaceAuthorityTest.cpp` — tests
- `docs/DUALJ_STRUCT_PHASE3B_PLACE_AUTHORITY_IMPLEMENTATION.md` — this record

Original Phase 3B slice — Modified (1):

- `unittests/CMakeLists.txt` — register `DualJPhase3BPlaceAuthorityTests`

Corrective slice — Modified (3): `SourcePlaceAuthority.h`,
`Phase3BPlaceAuthorityTest.cpp`, this record. No new files, no new
target, no CMake change.

Frozen inputs untouched: PlaceAuthority.h (byte-identical since initial
Phase 3B implementation), Place.h, SemanticTypes.h, SemanticTypes.cpp,
SourceProgramTypeContext.h/.cpp, SemanticState.h,
SourceControlFlowAnalysis.h/.cpp, ParameterAccessAnalysis.h,
CallerVisibleParameterAttribution.h, callable implementation, TypeUniverse.

## 4. PlaceAuthority Representation

```cpp
struct PlaceAuthority {
  bool read;
  bool mutate;
  bool replace;
  bool moveOut;
  friend constexpr bool operator==(PlaceAuthority, PlaceAuthority) = default;
};
```

Four independent axes; no enum ordering, no bitmask, no subset/meet/join
operators, no hash. Deliberately absent: dynamic state, topology axes,
layout/offset/MLIR/LLVM/policy data, ValueInstance, capability cache.
Invalid derivations are `std::nullopt`, never an all-false sentinel.

## 5. Root Evidence Representation (final)

```cpp
struct SourceLocalRootProvenance {};   // positive local evidence
struct SourceCallerRetainedProvenance {
  explicit constexpr SourceCallerRetainedProvenance(
      semantics::AccessPermission access) noexcept;  // REQUIRED argument
  semantics::AccessPermission access() const;
private:
  semantics::AccessPermission access_;
};
using SourceRootProvenance = std::variant<
    std::monostate,                  // Unresolved: default state, no authority
    SourceLocalRootProvenance,
    SourceCallerRetainedProvenance>;
```

Root authority is derived from ONE authoritative `SourceBindingFlowFact`
(canonical `DataflowBindingFact{ BindingId, SemanticType, InitState,
IdentityState }` plus the ownership attachment) plus one of the two
positive provenance forms. Missing provenance is representable ONLY as
the unresolved monostate default and derives `nullopt`; missing access
evidence is unconstructible; contradictory local+access state is
unrepresentable; there is no detached RootRole enum and no registry.

Root authority table:

| evidence | Read | Mutate | Replace | MoveOut |
|---|---|---|---|---|
| Unresolved (monostate, default) | — | — | — | — (nullopt) |
| CallerRetained(Read) | Y | N | Y | N |
| CallerRetained(Mutate) | Y | Y | Y | N |
| Local + Owned / NotApplicable | Y | Y | Y | Y |
| Local + Borrowed | Y | N | Y | N |
| Local + MaybeOwned | Y | N | N | N |
| unknown ownership | — | — | — | — (nullopt) |

## 6. Parameter Rebinding Firewall

Root `Replace` = changing the value carried by the local Binding (local
carrier fact only; Step 236 Parameter-rebind theorem). It never mutates
the caller-retained V. Read caller-retained root = (R=1, M=0, Rep=1,
MO=0); frozen field transform gives field (R=1, M=0, Rep=0, MO=0). The
adapter has no sticky Read ceiling: after a provable rebind, the caller
supplies POSITIVE `SourceLocalRootProvenance{}` and gets full local
authority — absence of access evidence can no longer produce this.

## 7. Field Projection Transform

`projectFieldAuthority(parent) = {parent.read, parent.mutate,
parent.mutate, false}`. Pure and total. `derivePlaceAuthority` validates
the whole path through the frozen Phase 3A
`SourceProgramTypeContext::projectType` against the authoritative binding
type first, then folds once per segment; empty path returns the root
authority unchanged (identity projection, not a membership certificate).

## 8. MoveOut Firewall

Any non-empty path: `moveOut' = false` unconditionally. Root MoveOut is
derived from positive Local evidence + ownership facts only;
AssignmentMode never derives nor forbids it at L2. No partial-move state.

## 9. Topology Firewall

`Mutate` = authority to modify the caller-visible logical state of the
SAME logical ValueInstance. It is NOT physical in-place, NOT ContentOnly,
NOT Exclusive, NOT NoAlias, NOT same-StorageObject. `PlaceAuthority`
carries no ShapePermission/StoragePermission; neither direction derives
the other. Existing topology axes are untouched.

## 10. Fail-Closed Cases

Mismatched BindingId (evidence for another binding) → nullopt; non-Binding
root kind (v0) → nullopt; unknown ownership attachment → nullopt;
binding/type mismatch (valid-for-A path on binding typed B) → nullopt;
wrong-owner field → nullopt; bogus ordinal → nullopt; builtin
continuation → nullopt.

## 11. Tests Added (69 assertions, PASS)

`Phase3BPlaceAuthorityTest.cpp`: structural equality + independent axes;
compile-time aggregate-of-4-bools / no-integer-conversion; compile-time
provenance-shape checks (monostate-first variant; default variant IS the
unresolved monostate, never Local; caller-retained is NOT default
constructible and requires an explicit AccessPermission constructor
argument); pure transform truth
table (incl. parent-Replace-only → child all-false); nested fold
monotonicity; LocalOwned full authority (incl. NotApplicable-local and
Copy-typed L2 MoveOut); local Borrowed; REQUIRED Read-parameter
certificate; Mutate-parameter certificate; caller-retained
Move-semantic MoveOut=false; MaybeOwned preserved-Read/fail-closed rest;
NotApplicable-not-invalid; mismatched-binding fail-closed; **binding/type
mismatch attack** (fact type B + path A.x → nullopt, with a sanity check
that A.x is valid for type A); wrong-owner/bogus-ordinal/builtin
continuation fail-closed; nested valid projection firewall; parameter
rebind transition via POSITIVE Local evidence; **missing-provenance
fail-closed** (default variant → nullopt at root, on empty path, and on
a valid field path — never laundered into Local); explicit
caller-retained evidence accessor certificates; empty-path
no-membership certificate.

## 12. Regression Results

- `build-linux`: 18/18 unit binaries PASS.
  - TypeUniverse 122, TypeContext 161, Syntax 20, Phase3A 84
    (all unchanged baselines), Phase3B **69**.
- `build` (second tree): 18/18 PASS (explicit Phase3B target built).
- lit (`check-standalone`): 11 discovered / 10 passed / 1 unsupported.

## 13. Static Audits

- Legacy `SourceRootAuthorityFacts` / `callerRetainedAccess` optional
  ambiguity: 0 occurrences (ABSENT).
- Detached unverified rootType: ABSENT — `derivePlaceAuthority` has no
  SemanticType parameter; the type comes from the authoritative fact.
- RootRole duplicate enum / registry / type map: NONE.
- AssignmentMode → MoveOut mapping: NONE.
- Mutate ↔ topology mapping: NONE.
- layout/offset/ABI/MLIR/LLVM/policy as authority input: NONE.
- Header layering: `PlaceAuthority.h` has zero includes;
  `SourcePlaceAuthority.h` includes only Semantics + Source headers; no
  Semantics → Source dependency.
- Place capability cache in Place: NONE (Place.h untouched).
- `git diff --check` (tracked): PASS; all four Phase3B new files
  individually whitespace-clean; merge markers 0; secrets 0.
- Phase leakage: no field read / mutation / replacement execution, no
  child ValueInstance, no aggregate ownership, no callable field
  plumbing, no Step 240, no .policy.

## 14. Adapter Seams

- **ConsumedOwned**: semantics supported by `FunctionParameterEntryDisposition::Consume`
  (ownership transfer); once the caller/callee machinery positively
  establishes the root as local-owned, it supplies
  `SourceLocalRootProvenance{}`. Automatic assembly of that positive
  evidence is a future Phase 3C/caller seam.
- **Parameter rebind**: the production flow re-derives the destination
  ownership to Owned/NotApplicable on assignment; assembling that into
  positive Local evidence is the Phase 3C/caller seam. Adapter semantics
  are fixed and tested (no sticky Read ceiling, no absence-as-proof).
- **MaybeOwned / NotApplicable**: fully handled inside the positive
  Local/CallerRetained branches from the existing flow facts.

## 15. Completion Gates

Original G3B-01..G3B-58 held at initial implementation; the corrective
slice is audited against C3B-A01..C3B-A58 (see the corrective report),
all REQUIRED PASS. lit executed successfully in this environment.
No commit/push.

## 16. Final Status

```text
Phase 3B Implementation:
    FINAL CLOSE COMPLETE
    (provenance default/missing holes hardened;
     binding/type coupling preserved)

PlaceAuthority:
    IMPLEMENTED (unchanged since initial Phase 3B)

Root Authority Derivation:
    IMPLEMENTED
    (monostate-unresolved provenance;
     non-default-constructible caller-retained evidence;
     single authoritative binding-flow fact)

Field Projection Non-Amplification:
    IMPLEMENTED (unchanged by final close)

Field MoveOut Firewall:
    ENFORCED

Mutate × Topology Firewall:
    PRESERVED

Previous Phase 3A:
    PRESERVED

Self-Gate:
    PASS (69 assertions; 18/18 both trees; lit 10/1)

Independent Review:
    REQUIRED

Phase 3B Freeze:
    PROVISIONAL FREEZE CANDIDATE (checkpointed)

Phase 3C:
    AUTHORIZED ON PROVISIONAL BASIS

Working Tree:
    CHECKPOINT COMMITTED (no push)

Next allowed action:
    Phase 3C field read research
```
