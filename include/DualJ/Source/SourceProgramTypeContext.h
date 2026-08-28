#ifndef DUALJ_SOURCE_SOURCEPROGRAMTYPECONTEXT_H
#define DUALJ_SOURCE_SOURCEPROGRAMTYPECONTEXT_H

#include "DualJ/Semantics/Place.h"
#include "DualJ/Semantics/SemanticTypes.h"
#include "DualJ/Semantics/TypeUniverse.h"
#include "DualJ/Source/SourceSyntax.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace dualj::source {

// Immutable validation authority issued only after one program's nominal
// formation has completed.  FlowStateArena owns this snapshot rather than a
// SourceProgramTypeContext pointer, so a validation certificate cannot outlive
// or observe mutation of the authority that proved it.
class SourceFlowValidationAuthority final {
public:
  [[nodiscard]] std::optional<semantics::TypeSemantics>
  typeSemantics(semantics::SemanticType type) const;

  [[nodiscard]] std::optional<semantics::TypeUniverseId> identity() const {
    return identity_;
  }

  [[nodiscard]] static std::shared_ptr<const SourceFlowValidationAuthority>
  intrinsicOnly();

private:
  friend class SourceProgramTypeContext;
  SourceFlowValidationAuthority(
      std::optional<semantics::TypeUniverseId> identity,
      std::map<semantics::SemanticType, semantics::TypeSemantics> nominal);

  std::optional<semantics::TypeUniverseId> identity_;
  std::map<semantics::SemanticType, semantics::TypeSemantics> nominal_;
};

// Nominal type formation diagnostics. Every kind here is a source
// validity error: a program that produces any of them fails nominal type
// formation, and the affected nominal types never grant any permission.
enum class SourceNominalFormationDiagnosticKind : std::uint8_t {
  DuplicateNominalTypeName,
  DuplicateFieldName,
  UnknownFieldType,
  RecursiveByValueTypeCycle,
};

struct SourceNominalFormationDiagnostic {
  SourceNominalFormationDiagnosticKind kind;
  SourceSpan span;
  std::string message;
};

// One resolved field of a nominal type schema. Vector order inside the
// descriptor is the source declaration order; it is deterministic schema
// metadata (diagnostics, future initializer mapping), never a physical
// byte layout.
//
// The field carries its declaration-scoped semantic identity (FieldId).
// The parser object (SourceFieldDeclarationSyntax) owns only the spelling;
// the resolved semantic identity is established here, during formation.
struct SourceNominalFieldSchema {
  semantics::FieldId id;
  std::string name;
  SourceSpan nameSpan;
  semantics::SemanticType type;
};

enum class SourceNominalFormationState : std::uint8_t {
  // Declaration identity exists; field schema not (successfully)
  // resolved yet. Grants no permissions.
  Predeclared,
  // Schema resolved, by-value graph validated, derived TypeSemantics
  // committed to the universe.
  Finalized,
  // Formation failed (duplicate name/field, unknown field type, or a
  // by-value recursive component). Grants no permissions.
  Invalid,
};

// The semantic descriptor of one root-level nominal type declaration.
// Pure semantic/source identity data: no offset, size, alignment, MLIR
// or LLVM type, or representation plan of any kind.
struct SourceNominalTypeDescriptor {
  semantics::TypeDeclarationId declaration;
  semantics::NominalTypeInstanceId instance;
  std::string name;
  SourceSpan nameSpan;
  std::vector<SourceNominalFieldSchema> fields;
  SourceNominalFormationState state =
      SourceNominalFormationState::Predeclared;
};

// SourceProgramTypeContext is the production owner of the semantic type
// authority of ONE compiled source program.
//
// Ownership discipline:
//
//   - It owns exactly one TypeUniverse. Construction takes no identity:
//     the universe draws a fresh process-unique TypeUniverseId from the
//     process-local ephemeral mint, so a context can never be built for
//     an observed/existing domain. One analysis = one context = one
//     coherent semantic identity domain.
//
//   - The context is non-copyable and non-movable, so its universe
//     authority can never be duplicated with divergent counters.
//
//   - The program pipeline drivers create exactly one context per
//     analysis. Tests may construct fixture contexts directly; every
//     construction still receives a process-unique domain.
//
// Formation is two-phase (see formNominalTypes): declaration identities
// are preallocated for every root-level nominal declaration BEFORE any
// field type is resolved, so forward nominal references are legal and
// parser order never decides type-formation legality.
class SourceProgramTypeContext {
public:
  SourceProgramTypeContext() = default;

  SourceProgramTypeContext(const SourceProgramTypeContext&) = delete;
  SourceProgramTypeContext&
  operator=(const SourceProgramTypeContext&) = delete;
  SourceProgramTypeContext(SourceProgramTypeContext&&) = delete;
  SourceProgramTypeContext&
  operator=(SourceProgramTypeContext&&) = delete;

  [[nodiscard]] semantics::TypeUniverseId identity() const {
    return universe_.identity();
  }

  [[nodiscard]] const semantics::TypeUniverse& universe() const {
    return universe_;
  }

  // Runs two-phase nominal type formation over the root-level struct
  // declarations of a parsed program. One-shot: a context forms the
  // nominal types of exactly one program; a second invocation is a
  // caller bug and is ignored.
  //
  //   Phase A (predeclaration): every root-level nominal declaration
  //     receives its TypeDeclarationId and canonical
  //     NominalTypeInstanceId and is registered in the program type
  //     namespace. No field is resolved yet.
  //
  //   Phase B (resolution/finalization): field type spellings resolve
  //     against the builtin spellings and the fully predeclared type
  //     namespace; the by-value dependency graph is built; every
  //     recursive by-value cycle is rejected; and TypeSemantics are
  //     derived in dependency order and committed through
  //     TypeUniverse::finalizeNominalType.
  //
  // When the parse already carries diagnostics, formation is skipped
  // entirely: no nominal identity is formed over a syntactically broken
  // program, and every nominal type semantics query stays unavailable.
  void formNominalTypes(const SourceParseResult& parsed);

  // The unified type-semantics query of this program: builtin types
  // resolve intrinsically, nominal types through their finalized
  // derived semantics. Unknown, foreign-domain, unresolved, or invalid
  // nominal types yield std::nullopt -- never a guessed Copy and never
  // a guessed no-cleanup.
  [[nodiscard]] std::optional<semantics::TypeSemantics>
  typeSemantics(semantics::SemanticType type) const {
    return universe_.typeSemantics(type);
  }

  // The program type namespace. It is deliberately separate from the
  // lexical value/callable namespace: a value binding and a nominal
  // type may share a spelling.
  [[nodiscard]] const SourceNominalTypeDescriptor*
  findNominalType(std::string_view name) const;

  // Struct v0 Closure S4: the ONE authoritative source type-spelling
  // resolution route for callable-boundary and typed-annotation
  // positions. A spelling resolves through the builtin table OR the
  // program nominal namespace — never both, never structural matching.
  // A nominal spelling grants an identity only when its descriptor is
  // Finalized (unknown, invalid, still-forming, or foreign-domain
  // nominals resolve to nothing) — the same finalized rule findField
  // enforces. Pure identity: this performs no TypeSemantics inference
  // and no guessed defaults.
  [[nodiscard]] std::optional<semantics::SemanticType>
  resolveTypeSpelling(std::string_view name) const;

  // Fail-closed field lookup: resolves a FieldId to the resolved semantic
  // field schema of THIS formed program. Rejects (returns nullptr) when the
  // FieldId owner is foreign to this context, when the owner declaration
  // is not finalized, or when the ordinal is out of bounds. No string
  // fallback, no layout fallback, no guessed default field.
  [[nodiscard]] const SourceNominalFieldSchema*
  findField(semantics::FieldId id) const;

  // Pure semantic projection: applies a FieldPath to a root SemanticType
  // and returns the projected field's SemanticType. An empty path returns
  // the root type unchanged. Each non-empty segment must belong to the
  // nominal type produced by the previous segment; a builtin intermediate,
  // a foreign/unresolved instance, a wrong owner, or an out-of-bounds
  // ordinal all fail closed (std::nullopt). No runtime ValueInstance,
  // child ownership, or field read participates.
  [[nodiscard]] std::optional<semantics::SemanticType>
  projectType(semantics::SemanticType rootType,
              const semantics::FieldPath& path) const;

  [[nodiscard]] std::span<const SourceNominalTypeDescriptor>
  nominalTypes() const {
    return descriptors_;
  }

  [[nodiscard]] std::span<const SourceNominalFormationDiagnostic>
  diagnostics() const {
    return diagnostics_;
  }

  [[nodiscard]] bool nominalFormationSucceeded() const {
    return diagnostics_.empty();
  }

  // Non-null only after formNominalTypes() has completed. The returned object
  // is immutable and independently owned; pointer equality is therefore an
  // identity comparison between frozen snapshots, not a mutation epoch guess.
  [[nodiscard]] std::shared_ptr<const SourceFlowValidationAuthority>
  flowValidationAuthority() const {
    return flowValidationAuthority_;
  }

private:
  void freezeFlowValidationAuthority();

  semantics::TypeUniverse universe_;
  std::vector<SourceNominalTypeDescriptor> descriptors_;
  std::map<std::string, std::size_t, std::less<>> declarationsByName_;
  std::vector<SourceNominalFormationDiagnostic> diagnostics_;
  std::shared_ptr<const SourceFlowValidationAuthority>
      flowValidationAuthority_;
  bool formationComplete_ = false;
};

} // namespace dualj::source

#endif // DUALJ_SOURCE_SOURCEPROGRAMTYPECONTEXT_H
