#ifndef DUALJ_SEMANTICS_SEMANTICTYPES_H
#define DUALJ_SEMANTICS_SEMANTICTYPES_H

#include <atomic>
#include <compare>
#include <cstddef>
#include <cstdlib>
#include <cstdint>
#include <optional>
#include <variant>

namespace dualj::semantics {

// BuiltinTypeKind is the closed set of language-built-in value types.
//
// It is deliberately NOT the semantic type universe. SemanticType (below)
// is the unified semantic type identity that builtin and future nominal
// types both inhabit. BuiltinTypeKind is only the builtin projection of
// that universe.
enum class BuiltinTypeKind : std::uint8_t {
  Float64,
  Int64,
  Bool,
  VectorFloat64,
  // String v0 (0.0.1): immutable UTF-8 value, Move storage-backed
  // semantics (see builtinTypeSemantics). Not a scalar, not copyable.
  String,
  // Numeric classification fork v0 (N1): compiler-owned mathematical
  // semantic classes of exact real numbers. They are classification
  // authorities, NOT runtime representations: no literal, no host
  // floating-point payload, and no executor value ever carries one in
  // v0. Rational is the exact rational class; Irrational is the exact
  // real-but-not-rational class. They are disjoint by definition, and
  // the NumericClassificationAuthority is the sole operation authority
  // over them.
  Rational,
  Irrational,
  // Gate G: compiler-created immutable observation descriptor. There is no
  // source TypeExpr spelling for this builtin in Gate G; only x.type() can
  // produce a value. The descriptor carries structured ObservedType identity,
  // never presentation text.
  TypeInfo,
  // Approximation Gate (0.0.2): IEEE-754 binary32. A genuine scalar
  // semantic type — NOT a DualJ Rational (a finite binary float is
  // mathematically rational, but semantic type identity is not
  // mathematical set membership). Created only through the explicit
  // approx.float32(exact) intrinsic; no literal syntax in this gate.
  Float32,
};

// Compatibility alias for the pre-universe name. BuiltinTypeKind is the
// authority; this alias exists so existing builtin-only call sites keep
// compiling during the migration. Removal: once no consumer names it.
using MvmTypeKind = BuiltinTypeKind;

enum class AssignmentMode : std::uint8_t {
  Copy,
  Move,
};

enum class InitState : std::uint8_t {
  Uninitialized,
  Initialized,
  MaybeInitialized,
};

// TypeSemantics are the derived semantic properties of a type.
//
// Type identity is NEVER derived from TypeSemantics: two distinct types
// may carry identical TypeSemantics and remain distinct types.
struct TypeSemantics {
  AssignmentMode assignmentMode;
  bool requiresCleanup;

  friend constexpr bool operator==(TypeSemantics,
                                   TypeSemantics) = default;
};

// Intrinsic semantics of the builtin types.
//
// This is the frozen builtin behavior table, moved verbatim from the
// historical assignmentModeForType/requiresCleanupForType pair:
//
//   Float64:       Copy, no cleanup
//   Int64:         Copy, no cleanup
//   Bool:          Copy, no cleanup
//   VectorFloat64: Move, cleanup
//   Rational:      Copy, no cleanup (N1 provisional, see below)
//   Irrational:    Copy, no cleanup (N1 provisional, see below)
//
// Copy/Move are source type semantics. This query therefore takes no
// policy, target, device, runtime-size, or representation input, and it
// never will.
[[nodiscard]] constexpr TypeSemantics
builtinTypeSemantics(BuiltinTypeKind type) {
  switch (type) {
  case BuiltinTypeKind::Float64:
  case BuiltinTypeKind::Float32:
  case BuiltinTypeKind::Int64:
  case BuiltinTypeKind::Bool:
  case BuiltinTypeKind::TypeInfo:
    return TypeSemantics{AssignmentMode::Copy, false};

  case BuiltinTypeKind::VectorFloat64:
    return TypeSemantics{AssignmentMode::Move, true};

  // String v0: a real Move value. It is NOT a Copy scalar: the host
  // std::string copyability is a host implementation detail and never a
  // DualJ semantic claim. Storage-backed values carry cleanup
  // obligations, exactly like the frozen VectorFloat64 entry.
  case BuiltinTypeKind::String:
    return TypeSemantics{AssignmentMode::Move, true};

  // Numeric classification classes (N1): pure exact-real mathematical
  // classes. Copy is the genuine semantic value behavior: mathematical
  // values are freely duplicable, and Copy here asserts nothing about
  // storage. The no-cleanup entry was re-examined when the N1.3/N1.4
  // exact representation landed: the backend-ON runtime payload is an
  // IMMUTABLE, reference-counted exact algebraic value whose finalization
  // is owned by the runtime value store (release drops the reference;
  // the payload frees its backend resources when the last reference
  // goes). No per-value semantic cleanup obligation exists, so the
  // entry stays {Copy, false} in BOTH build modes. TypeSemantics never
  // answers representation questions; the reference-engine preparation
  // gate rejects or accepts these types separately.
  case BuiltinTypeKind::Rational:
  case BuiltinTypeKind::Irrational:
    return TypeSemantics{AssignmentMode::Copy, false};
  }

  std::abort();
}

template <typename Tag>
class StrongId {
public:
  constexpr explicit StrongId(std::uint64_t value) : value_(value) {}

  [[nodiscard]] constexpr std::uint64_t value() const {
    return value_;
  }

  friend constexpr bool operator==(StrongId, StrongId) = default;
  friend constexpr auto operator<=>(StrongId, StrongId) = default;

private:
  std::uint64_t value_;
};

struct BindingIdTag;
struct ValueInstanceIdTag;
struct StorageObjectIdTag;
struct CleanupScopeIdTag;
struct StagingIdTag;
struct TypeDeclarationIdTag;
struct NominalTypeInstanceIdTag;

using BindingId = StrongId<BindingIdTag>;
using ValueInstanceId = StrongId<ValueInstanceIdTag>;
using StorageObjectId = StrongId<StorageObjectIdTag>;
using CleanupScopeId = StrongId<CleanupScopeIdTag>;
using StagingId = StrongId<StagingIdTag>;

class TypeUniverseId;

namespace identity_detail {

// Claims the next value from a monotonic issuance counter; returns
// std::nullopt once the counter is exhausted (0 and UINT64_MAX are
// never issued; the counter settles on UINT64_MAX). The linearization
// point of one claim is its successful compare_exchange; relaxed
// ordering suffices because only the uniqueness of issued values
// matters -- no semantic operation is ordered by this counter.
//
// This operates on raw counters only -- it cannot mint a TypeUniverseId
// (the TypeUniverseId constructor is closed to ordinary code). It
// exists as a separate primitive so boundary/exhaustion tests exercise
// the exact production transition without looping to UINT64_MAX.
[[nodiscard]] inline std::optional<std::uint64_t>
tryClaimTypeUniverseDomainValue(std::atomic<std::uint64_t>& next) {
  auto current = next.load(std::memory_order_relaxed);
  for (;;) {
    if (current == 0 || current == UINT64_MAX)
      return std::nullopt;
    if (next.compare_exchange_weak(current, current + 1,
                                   std::memory_order_relaxed,
                                   std::memory_order_relaxed))
      return current;
  }
}

} // namespace identity_detail

// TypeUniverseId identifies one semantic identity domain: the scope in
// which nominal type identities are unique. One TypeUniverse owns exactly
// one domain for its lifetime.
//
// A TypeUniverseId cannot be constructed by arbitrary code, and no
// callable mint for it exists in any public header: the only code that
// can construct one is the TypeUniverse constructor itself, drawing a
// fresh value from the single process-local monotonic counter (an
// implementation detail of the semantics library). Every TypeUniverse
// created in one DualJ process therefore receives a domain that no
// other TypeUniverse in the process can ever hold, and observing or
// copying a TypeUniverseId grants NO capability to construct another
// authority for it.
//
// This is an ephemeral in-memory compiler identity, meaningful only
// within the current process comparison scope. It is NOT a stable
// cross-build, cross-process, serialized, module-ABI, package, or FFI
// identity; any future stable encoding is a separate research item.
class TypeUniverseId {
public:
  [[nodiscard]] constexpr std::uint64_t value() const {
    return value_;
  }

  friend constexpr bool operator==(TypeUniverseId,
                                   TypeUniverseId) = default;
  friend constexpr auto operator<=>(TypeUniverseId,
                                    TypeUniverseId) = default;

private:
  // TypeUniverse is the sole semantic-domain acquisition authority:
  // its constructor is the only code that can mint a TypeUniverseId.
  friend class TypeUniverse;

  constexpr explicit TypeUniverseId(std::uint64_t value)
      : value_(value) {}

  std::uint64_t value_;
};

// DomainScopedId is an identity that is unique only within its owning
// semantic identity domain. Equality and ordering compare the domain
// first and the local payload second, so a local integer payload alone is
// NEVER sufficient to identify an entity across independent domains: two
// identities from different domains with the same local payload are
// different identities.
//
// The domain is part of the value, not of the tag type: domains are a
// runtime notion (one per owning context), while the tag keeps the
// compile-time family firewall (a TypeDeclarationId can never be confused
// with a NominalTypeInstanceId, a BindingId, or any other family).
//
// Construction is closed: the owning TypeUniverse is the SOLE mint of
// these identities, with no test seam and no fixture exception.
// Arbitrary compiler code may copy, compare, and inspect them, but can
// never mint one -- observing a (domain, local) pair does not grant
// identity forgery.
template <typename Tag>
class DomainScopedId {
public:
  [[nodiscard]] constexpr TypeUniverseId universe() const {
    return universe_;
  }

  [[nodiscard]] constexpr std::uint64_t local() const {
    return local_;
  }

  friend constexpr bool operator==(DomainScopedId,
                                   DomainScopedId) = default;
  friend constexpr auto operator<=>(DomainScopedId,
                                    DomainScopedId) = default;

private:
  friend class TypeUniverse;

  constexpr DomainScopedId(TypeUniverseId universe, std::uint64_t local)
      : universe_(universe), local_(local) {}

  TypeUniverseId universe_;
  std::uint64_t local_;
};

// TypeDeclarationId is the stable semantic identity of one nominal type
// declaration in the source. It is not a spelling, not a builtin kind, not
// an MLIR/LLVM type, and not a layout. It is allocated by a TypeUniverse
// and can exist before any field schema is resolved (two-phase formation).
// Its local payload is unique only within the allocating universe's domain.
using TypeDeclarationId = DomainScopedId<TypeDeclarationIdTag>;

// NominalTypeInstanceId is the identity of one instantiated nominal
// semantic type. In v0 a declaration has exactly one canonical instance
// (no type arguments exist); the declaration/instance split is the seam
// where future generic arguments will live without changing SemanticType.
// Its local payload is unique only within the allocating universe's domain.
using NominalTypeInstanceId = DomainScopedId<NominalTypeInstanceIdTag>;

// FieldOrdinal is the declaration-local semantic ordinal of one field.
//
// It is a pure semantic ordering index inside a single nominal
// declaration. It is NOT a memory offset, an ABI slot, an MLIR element
// number, an LLVM field index, or any other physical layout position;
// no physical layout is implied by it.
//
// It is not an identity authority: it has no global mint, no registry,
// and no issuer. A FieldOrdinal alone never identifies a field across
// declarations.
//
// The storage domain is std::size_t, the exact index domain of the
// formed field schema container, so every schema index is represented
// losslessly: two distinct schema indices can never collide in
// FieldOrdinal. This is a representational choice, not a physical
// layout identity.
class FieldOrdinal {
public:
  constexpr explicit FieldOrdinal(std::size_t value) : value_(value) {}

  [[nodiscard]] constexpr std::size_t value() const { return value_; }

  friend constexpr bool operator==(FieldOrdinal, FieldOrdinal) = default;

private:
  std::size_t value_;
};

// FieldId is the declaration-qualified semantic identity of one logical
// field. Equality requires the same owning nominal declaration AND the
// same declaration-local semantic ordinal; the local ordinal alone is
// never a field identity across declarations.
//
// FieldId carries no spelling, no layout, no MLIR/LLVM index, and no
// policy identity. Construction is a plain structural value: constructing
// a FieldId grants no capability. Membership and projection validity are
// decided by the owning SourceProgramTypeContext schema lookup (owner
// membership + ordinal bounds), never by the fact that a value was
// constructed. There is no independent field mint, counter, or registry.
class FieldId {
public:
  constexpr FieldId(TypeDeclarationId owner, FieldOrdinal ordinal)
      : owner_(owner), ordinal_(ordinal) {}

  [[nodiscard]] constexpr TypeDeclarationId owner() const { return owner_; }
  [[nodiscard]] constexpr FieldOrdinal ordinal() const { return ordinal_; }

  friend constexpr bool operator==(FieldId, FieldId) = default;

private:
  TypeDeclarationId owner_;
  FieldOrdinal ordinal_;
};

// SemanticType is the unified semantic type identity of the language.
//
//   SemanticType::Builtin(BuiltinTypeKind)
//   SemanticType::Nominal(NominalTypeInstanceId)
//
// It is pure semantic identity: it carries no layout, no MLIR/LLVM type,
// no policy, and no representation plan. Equality is value equality over
// the identity payload; it never depends on pointer identity. The nominal
// payload is domain-scoped: two nominal SemanticTypes from different
// semantic identity domains are never equal, even when their local
// numeric payloads coincide.
//
// Widening from BuiltinTypeKind is implicit and total: every builtin kind
// is a semantic type. The reverse projection (asBuiltin) is explicit and
// failable; there is deliberately no implicit conversion back, so a
// SemanticType can never silently degrade into a builtin-only authority.
class SemanticType {
public:
  enum class Kind : std::uint8_t {
    Builtin,
    Nominal,
  };

  // Implicit widening: builtin -> semantic is always valid.
  constexpr SemanticType(BuiltinTypeKind builtin)
      : identity_(builtin) {}

  [[nodiscard]] static constexpr SemanticType
  builtin(BuiltinTypeKind kind) {
    return SemanticType{kind};
  }

  [[nodiscard]] static constexpr SemanticType
  nominal(NominalTypeInstanceId instance) {
    return SemanticType{NominalTag{}, instance};
  }

  [[nodiscard]] constexpr Kind kind() const {
    return std::holds_alternative<BuiltinTypeKind>(identity_)
               ? Kind::Builtin
               : Kind::Nominal;
  }

  [[nodiscard]] constexpr bool isBuiltin() const {
    return kind() == Kind::Builtin;
  }

  [[nodiscard]] constexpr bool isNominal() const {
    return kind() == Kind::Nominal;
  }

  // Explicit, failable builtin projection. Consumers that are genuinely
  // builtin-only must go through this and handle the nominal case as
  // unsupported/unavailable.
  //
  // Step 241: implemented with holds_alternative + get, not get_if:
  // std::get_if for std::variant is NOT a constant expression until
  // C++23 (P2231R1), so get_if silently broke the declared-constexpr
  // contract of this accessor under the project's C++20 standard.
  // holds_alternative and std::get are constexpr since C++17; the
  // projection, the representation, and the runtime behavior are
  // unchanged.
  [[nodiscard]] constexpr std::optional<BuiltinTypeKind>
  asBuiltin() const {
    if (!std::holds_alternative<BuiltinTypeKind>(identity_))
      return std::nullopt;
    return std::get<BuiltinTypeKind>(identity_);
  }

  [[nodiscard]] constexpr std::optional<NominalTypeInstanceId>
  asNominal() const {
    if (!std::holds_alternative<NominalTypeInstanceId>(identity_))
      return std::nullopt;
    return std::get<NominalTypeInstanceId>(identity_);
  }

  friend constexpr bool operator==(SemanticType,
                                   SemanticType) = default;
  friend constexpr auto operator<=>(SemanticType,
                                    SemanticType) = default;

private:
  struct NominalTag {};

  constexpr SemanticType(NominalTag,
                         NominalTypeInstanceId instance)
      : identity_(instance) {}

  std::variant<BuiltinTypeKind, NominalTypeInstanceId> identity_;
};

// Type-semantics query over SemanticType that needs no TypeUniverse.
//
// Builtin types resolve intrinsically. Nominal types have no intrinsic
// semantics: their derived semantics are recorded in the owning
// TypeUniverse once schema resolution completes, so this query returns
// std::nullopt for every nominal type. Callers that can hold a
// TypeUniverse should prefer TypeUniverse::typeSemantics.
//
// Unavailable is never guessed: an unknown/unresolvable type yields
// std::nullopt, never a default Copy or a default no-cleanup.
[[nodiscard]] constexpr std::optional<TypeSemantics>
intrinsicTypeSemantics(SemanticType type) {
  const auto builtin = type.asBuiltin();
  if (!builtin.has_value())
    return std::nullopt;
  return builtinTypeSemantics(*builtin);
}

// Gate D: the ONE persistent exact-classification declared domain,
// exactly { Rational, Irrational } (canonical presentation order:
// Rational, Irrational). This is binding/slot METADATA, never a type:
// no value, literal, or TypeExpr ever has this domain as its type, and
// no general union representation is created. The domain is frozen, so
// the fact needs no payload: presence of the tag IS the domain.
struct DeclaredExactClassDomain {
  friend constexpr bool
  operator==(const DeclaredExactClassDomain &,
             const DeclaredExactClassDomain &) = default;
};

// Membership in the Gate D declared domain is decided by the builtin
// exact-classification class alone. Nominal types are never members.
[[nodiscard]] constexpr bool
isExactClassDomainMember(SemanticType type) {
  const auto builtin = type.asBuiltin();
  return builtin.has_value() &&
         (*builtin == BuiltinTypeKind::Rational ||
          *builtin == BuiltinTypeKind::Irrational);
}

// The active runtime class of a value held by a Gate D binding is
// derived from the authoritative value type alone; the declared domain
// is metadata and the current value state is Empty / PresentOwned(v)
// with store.typeOf(v). No Q/I tag is ever stored beside a value.

class IdentityState {
public:
  enum class Kind : std::uint8_t {
    None,
    Exact,
    Choice,
    Unknown,
  };

  [[nodiscard]] static constexpr IdentityState none() {
    return IdentityState{Kind::None, std::nullopt};
  }

  [[nodiscard]] static constexpr IdentityState exact(ValueInstanceId value) {
    return IdentityState{Kind::Exact, value};
  }

  [[nodiscard]] static constexpr IdentityState choice() {
    return IdentityState{Kind::Choice, std::nullopt};
  }

  [[nodiscard]] static constexpr IdentityState unknown() {
    return IdentityState{Kind::Unknown, std::nullopt};
  }

  [[nodiscard]] constexpr Kind kind() const {
    return kind_;
  }

  [[nodiscard]] constexpr bool isExact() const {
    return kind_ == Kind::Exact;
  }

  [[nodiscard]] constexpr std::optional<ValueInstanceId> exactValue() const {
    return value_;
  }

  friend constexpr bool operator==(IdentityState, IdentityState) = default;

private:
  constexpr IdentityState(Kind kind,
                          std::optional<ValueInstanceId> value)
      : kind_(kind), value_(value) {}

  Kind kind_;
  std::optional<ValueInstanceId> value_;
};

} // namespace dualj::semantics

#endif // DUALJ_SEMANTICS_SEMANTICTYPES_H
