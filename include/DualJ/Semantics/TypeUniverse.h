#ifndef DUALJ_SEMANTICS_TYPEUNIVERSE_H
#define DUALJ_SEMANTICS_TYPEUNIVERSE_H

#include "DualJ/Semantics/SemanticTypes.h"

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace dualj::semantics {

// TypeUniverse is the single authority that owns nominal type declaration
// identities and their canonical nominal type instances.
//
// Identity domain discipline:
//
//   - A TypeUniverse is an explicitly constructed, non-copyable,
//     non-movable object. It is never a global mutable singleton and it is
//     never an MLIRContext. Its intended owner is a program type context
//     (one per compiled program analysis); tests may own fixture
//     universes directly.
//
//   - Construction takes NO identity: every TypeUniverse draws a fresh
//     TypeUniverseId from the single process-local ephemeral mint, a
//     translation-unit-private counter inside the semantics library.
//     There is no constructor that accepts an existing identity, so
//     observing or copying a TypeUniverseId can never reconstruct a
//     second authority for the same domain. Within one process, equal
//     TypeUniverseIds therefore always denote the SAME universe object.
//
//   - Local identities are allocated from per-universe monotonic
//     counters, so duplicate identity allocation inside one universe is
//     impossible by construction. Because every allocated identity
//     carries its process-unique domain, identities from different
//     universes can never compare equal even when their local numeric
//     payloads coincide: the local payload alone is not a nominal
//     semantic identity.
//
// Two-phase formation seam:
//
//   declareNominalType() creates a TypeDeclarationId BEFORE any field
//   schema exists. Semantic identity therefore never depends on schema
//   resolution order, which keeps future forward nominal references
//   architecturally possible. Schema resolution, field graphs, and
//   recursive-cycle validation are NOT implemented here.
//
// Generic seam:
//
//   canonicalInstance() interns exactly one NominalTypeInstanceId per
//   declaration because v0 has no type arguments. Future generic
//   arguments extend the instance key; SemanticType identity (a single
//   NominalTypeInstanceId) does not change.
class TypeUniverse {
public:
  // A fresh universe with a freshly minted process-unique identity
  // domain. This is the ONLY way to obtain a universe; there is no
  // identity-accepting constructor. Defined out-of-line
  // (SemanticTypes.cpp) so the process-local uniqueness counter stays
  // translation-unit private: ordinary compiler code can construct a
  // TypeUniverse, but can never mint a TypeUniverseId directly.
  TypeUniverse();

  TypeUniverse(const TypeUniverse&) = delete;
  TypeUniverse& operator=(const TypeUniverse&) = delete;
  TypeUniverse(TypeUniverse&&) = delete;
  TypeUniverse& operator=(TypeUniverse&&) = delete;

  // The semantic identity domain this universe owns. Read-only
  // observation: the returned value grants no construction capability.
  [[nodiscard]] TypeUniverseId identity() const {
    return identity_;
  }

  // Phase 1 of nominal type formation: allocate a fresh declaration
  // identity. Always succeeds; the identity is unique within this
  // universe's domain by construction.
  [[nodiscard]] TypeDeclarationId declareNominalType() {
    const TypeDeclarationId declaration{identity_,
                                        nextDeclaration_++};
    declarations_.push_back(declaration);
    return declaration;
  }

  [[nodiscard]] bool
  isDeclared(TypeDeclarationId declaration) const {
    for (const auto existing : declarations_) {
      if (existing == declaration)
        return true;
    }
    return false;
  }

  // Canonical v0 instance of a declaration. Interning is stable: calling
  // this twice for the same declaration returns the same instance, so
  // SemanticType::nominal(canonicalInstance(d)) has stable equality.
  //
  // A declaration foreign to this universe -- including one from a
  // different domain with a colliding local payload -- yields
  // std::nullopt, never a fabricated instance and never a mis-hit on a
  // local declaration.
  [[nodiscard]] std::optional<NominalTypeInstanceId>
  canonicalInstance(TypeDeclarationId declaration) {
    if (!isDeclared(declaration))
      return std::nullopt;

    for (const auto& record : instances_) {
      if (record.declaration == declaration)
        return record.instance;
    }

    const NominalTypeInstanceId instance{identity_,
                                         nextInstance_++};
    instances_.push_back(
        NominalInstanceRecord{instance, declaration, std::nullopt});
    return instance;
  }

  [[nodiscard]] bool
  isKnownInstance(NominalTypeInstanceId instance) const {
    return findInstance(instance) != nullptr;
  }

  [[nodiscard]] std::optional<TypeDeclarationId>
  declarationOf(NominalTypeInstanceId instance) const {
    if (const auto* record = findInstance(instance))
      return record->declaration;
    return std::nullopt;
  }

  // Finalize a nominal instance: derive and commit its TypeSemantics from
  // its resolved field schema (the field semantic types in source
  // declaration order). This is the ONLY way nominal TypeSemantics come
  // into existence; the Phase 1 transitional arbitrary-record hook is
  // gone, so no caller can declare a nominal type Copy/Move/cleanup
  // without going through field-based derivation.
  //
  // Derivation is pure source semantics over the field types:
  //
  //   assignmentMode  = Copy  iff every field is Copy (empty => Copy)
  //   requiresCleanup = true  iff any field requires cleanup
  //
  // No policy, target, device, runtime-size, layout, or representation
  // input exists here, and none ever will.
  //
  // Finalization is one-shot and fail-closed; it returns std::nullopt
  // when:
  //
  //   - the instance is unknown or foreign to this universe's domain;
  //   - the instance is already finalized (re-finalization can never
  //     rewrite committed semantics); or
  //   - any field's semantics are unavailable -- a nominal field whose
  //     own finalization has not completed in this universe. Callers
  //     must therefore finalize in dependency (topological) order;
  //     a recursive by-value component can never be finalized.
  //
  // TypeSemantics never decide type identity; they are properties OF an
  // already-identified type.
  [[nodiscard]] std::optional<TypeSemantics>
  finalizeNominalType(NominalTypeInstanceId instance,
                      std::span<const SemanticType> fields) {
    auto* record = findInstance(instance);
    if (record == nullptr || record->semantics.has_value())
      return std::nullopt;

    auto derived = TypeSemantics{AssignmentMode::Copy, false};
    for (const auto field : fields) {
      const auto fieldSemantics = typeSemantics(field);
      if (!fieldSemantics.has_value())
        return std::nullopt;
      if (fieldSemantics->assignmentMode == AssignmentMode::Move)
        derived.assignmentMode = AssignmentMode::Move;
      derived.requiresCleanup =
          derived.requiresCleanup || fieldSemantics->requiresCleanup;
    }

    record->semantics = derived;
    return derived;
  }

  [[nodiscard]] std::optional<TypeSemantics>
  nominalSemanticsOf(NominalTypeInstanceId instance) const {
    if (const auto* record = findInstance(instance))
      return record->semantics;
    return std::nullopt;
  }

  // Unified type-semantics query: builtin types resolve intrinsically,
  // nominal types resolve through the recorded derived semantics.
  //
  // Unavailable is never a permission: an unknown instance or a nominal
  // type whose semantics are not yet derived yields std::nullopt, never a
  // default Copy and never a default no-cleanup. No policy, target,
  // device, runtime-size, or representation input exists here.
  [[nodiscard]] std::optional<TypeSemantics>
  typeSemantics(SemanticType type) const {
    if (const auto builtin = type.asBuiltin(); builtin.has_value())
      return builtinTypeSemantics(*builtin);

    const auto nominal = type.asNominal();
    if (!nominal.has_value())
      return std::nullopt;

    return nominalSemanticsOf(*nominal);
  }

private:
  struct NominalInstanceRecord {
    NominalTypeInstanceId instance;
    TypeDeclarationId declaration;
    // std::nullopt while schema resolution has not completed (i.e.
    // until finalizeNominalType commits the derived semantics).
    std::optional<TypeSemantics> semantics;
  };

  [[nodiscard]] NominalInstanceRecord*
  findInstance(NominalTypeInstanceId instance) {
    // An instance from a different domain can never be a member here,
    // whatever its local payload.
    if (instance.universe() != identity_)
      return nullptr;
    for (auto& record : instances_) {
      if (record.instance == instance)
        return &record;
    }
    return nullptr;
  }

  [[nodiscard]] const NominalInstanceRecord*
  findInstance(NominalTypeInstanceId instance) const {
    if (instance.universe() != identity_)
      return nullptr;
    for (const auto& record : instances_) {
      if (record.instance == instance)
        return &record;
    }
    return nullptr;
  }

  TypeUniverseId identity_;
  std::uint64_t nextDeclaration_ = 0;
  std::uint64_t nextInstance_ = 0;
  std::vector<TypeDeclarationId> declarations_;
  std::vector<NominalInstanceRecord> instances_;
};

} // namespace dualj::semantics

#endif // DUALJ_SEMANTICS_TYPEUNIVERSE_H
