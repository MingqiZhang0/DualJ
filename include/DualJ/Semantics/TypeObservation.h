#ifndef DUALJ_SEMANTICS_TYPEOBSERVATION_H
#define DUALJ_SEMANTICS_TYPEOBSERVATION_H

#include "DualJ/Semantics/SemanticTypes.h"

#include <optional>

namespace dualj::semantics {

// Gate G: the semantic identity observed by type()/istype(). This descriptor
// is compiler-owned metadata. It is not a TypeExpr, RuntimeValue payload for
// the observed binding, result alternative, or presentation string.
struct ObservedType {
  enum class Kind : std::uint8_t { Concrete, Unclarified };

  Kind kind = Kind::Unclarified;
  std::optional<SemanticType> concrete;
  std::optional<DeclaredExactClassDomain> unclarifiedDomain =
      DeclaredExactClassDomain{};

  [[nodiscard]] static constexpr ObservedType concreteType(SemanticType type) {
    return ObservedType{Kind::Concrete, type, std::nullopt};
  }

  [[nodiscard]] static constexpr ObservedType
  unclarified(DeclaredExactClassDomain domain = {}) {
    return ObservedType{Kind::Unclarified, std::nullopt, domain};
  }

  friend constexpr bool operator==(const ObservedType &,
                                   const ObservedType &) = default;
};

[[nodiscard]] constexpr bool isObservedTypeWellFormed(ObservedType observed) {
  if (observed.kind == ObservedType::Kind::Concrete)
    return observed.concrete.has_value() &&
           isExactClassDomainMember(*observed.concrete) &&
           !observed.unclarifiedDomain.has_value();
  return !observed.concrete.has_value() &&
         observed.unclarifiedDomain.has_value();
}

// istype() consumes one statically resolved pattern. No runtime expression
// or TypeInfo value can inhabit this structure.
struct TypePattern {
  enum class Kind : std::uint8_t {
    Concrete,
    UnclarifiedFamily,
    UnclarifiedExactDomain,
  };

  Kind kind = Kind::UnclarifiedFamily;
  std::optional<SemanticType> concrete;
  std::optional<DeclaredExactClassDomain> unclarifiedDomain;

  [[nodiscard]] static constexpr TypePattern concreteType(SemanticType type) {
    return TypePattern{Kind::Concrete, type, std::nullopt};
  }

  [[nodiscard]] static constexpr TypePattern unclarifiedFamily() {
    return TypePattern{Kind::UnclarifiedFamily, std::nullopt, std::nullopt};
  }

  [[nodiscard]] static constexpr TypePattern
  unclarifiedExact(DeclaredExactClassDomain domain = {}) {
    return TypePattern{Kind::UnclarifiedExactDomain, std::nullopt, domain};
  }

  friend constexpr bool operator==(const TypePattern &,
                                   const TypePattern &) = default;
};

[[nodiscard]] constexpr bool isTypePatternWellFormed(TypePattern pattern) {
  switch (pattern.kind) {
  case TypePattern::Kind::Concrete:
    return pattern.concrete.has_value() &&
           isExactClassDomainMember(*pattern.concrete) &&
           !pattern.unclarifiedDomain.has_value();
  case TypePattern::Kind::UnclarifiedFamily:
    return !pattern.concrete.has_value() &&
           !pattern.unclarifiedDomain.has_value();
  case TypePattern::Kind::UnclarifiedExactDomain:
    return !pattern.concrete.has_value() &&
           pattern.unclarifiedDomain.has_value();
  }
  return false;
}

// The ONE Gate G observed-type satisfaction law. Every compiler/runtime
// consumer compares structured semantic identity through this function.
[[nodiscard]] constexpr bool matchesObservedType(ObservedType observed,
                                                 TypePattern pattern) {
  if (!isObservedTypeWellFormed(observed) ||
      !isTypePatternWellFormed(pattern))
    return false;
  switch (pattern.kind) {
  case TypePattern::Kind::Concrete:
    return observed.kind == ObservedType::Kind::Concrete &&
           observed.concrete == pattern.concrete;
  case TypePattern::Kind::UnclarifiedFamily:
    return observed.kind == ObservedType::Kind::Unclarified;
  case TypePattern::Kind::UnclarifiedExactDomain:
    return observed.kind == ObservedType::Kind::Unclarified &&
           observed.unclarifiedDomain == pattern.unclarifiedDomain;
  }
  return false;
}

static_assert(isObservedTypeWellFormed(
    ObservedType::concreteType(BuiltinTypeKind::Rational)));
static_assert(isObservedTypeWellFormed(ObservedType::unclarified()));
static_assert(matchesObservedType(
    ObservedType::unclarified(), TypePattern::unclarifiedFamily()));
static_assert(matchesObservedType(
    ObservedType::unclarified(), TypePattern::unclarifiedExact()));
static_assert(!matchesObservedType(
    ObservedType::unclarified(),
    TypePattern::concreteType(BuiltinTypeKind::Rational)));

} // namespace dualj::semantics

#endif // DUALJ_SEMANTICS_TYPEOBSERVATION_H
