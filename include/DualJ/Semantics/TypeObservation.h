#ifndef DUALJ_SEMANTICS_TYPEOBSERVATION_H
#define DUALJ_SEMANTICS_TYPEOBSERVATION_H

#include "DualJ/Semantics/SemanticTypes.h"

#include <cstdint>
#include <optional>

namespace dualj::semantics {

// Compact dynamic information for the two members of the Gate D declared
// domain. This never stores the domain identity and is never a runtime tag:
// a present value's concrete type remains RuntimeValueStore-authoritative.
enum class ExactClassPossibilities : std::uint8_t {
  None = 0,
  Rational = 1,
  Irrational = 2,
  Both = 3,
};

[[nodiscard]] constexpr ExactClassPossibilities
exactClassPossibility(SemanticType type) {
  const auto builtin = type.asBuiltin();
  if (builtin == BuiltinTypeKind::Rational)
    return ExactClassPossibilities::Rational;
  if (builtin == BuiltinTypeKind::Irrational)
    return ExactClassPossibilities::Irrational;
  return ExactClassPossibilities::None;
}

[[nodiscard]] constexpr ExactClassPossibilities
joinExactClassPossibilities(ExactClassPossibilities lhs,
                            ExactClassPossibilities rhs) {
  return static_cast<ExactClassPossibilities>(
      static_cast<std::uint8_t>(lhs) | static_cast<std::uint8_t>(rhs));
}

[[nodiscard]] constexpr bool
exactClassPossibilitiesContain(ExactClassPossibilities general,
                               ExactClassPossibilities specific) {
  const auto generalBits = static_cast<std::uint8_t>(general);
  const auto specificBits = static_cast<std::uint8_t>(specific);
  return (generalBits | specificBits) == generalBits;
}

[[nodiscard]] constexpr bool
isExactClassPossibilitiesWellFormed(ExactClassPossibilities possibilities) {
  return static_cast<std::uint8_t>(possibilities) <=
         static_cast<std::uint8_t>(ExactClassPossibilities::Both);
}

// Finite concrete-state encoding used only to define gamma/alpha and generic
// refinement. U is separate from the active-class mask by design.
enum class ClassificationConcreteStates : std::uint8_t {
  None = 0,
  Unclarified = 1,
  Rational = 2,
  Irrational = 4,
};

[[nodiscard]] constexpr ClassificationConcreteStates
joinClassificationConcreteStates(ClassificationConcreteStates lhs,
                                 ClassificationConcreteStates rhs) {
  return static_cast<ClassificationConcreteStates>(
      static_cast<std::uint8_t>(lhs) | static_cast<std::uint8_t>(rhs));
}

struct ClassificationTypestate {
  InitState init = InitState::Uninitialized;
  ExactClassPossibilities active = ExactClassPossibilities::None;

  friend constexpr bool operator==(ClassificationTypestate,
                                   ClassificationTypestate) = default;
};

[[nodiscard]] constexpr bool
isClassificationTypestateWellFormed(ClassificationTypestate state) {
  if (!isExactClassPossibilitiesWellFormed(state.active))
    return false;
  if (state.init == InitState::Uninitialized)
    return state.active == ExactClassPossibilities::None;
  return state.active != ExactClassPossibilities::None;
}

// gamma(A): convert InitState + active mask into its exact finite concrete
// state set. DeclaredDomain is static identity supplied by the binding fact;
// it is intentionally absent from this compact dynamic projection.
[[nodiscard]] constexpr ClassificationConcreteStates
concretizeClassificationTypestate(ClassificationTypestate state) {
  if (!isClassificationTypestateWellFormed(state))
    return ClassificationConcreteStates::None;
  auto concrete = ClassificationConcreteStates::None;
  if (state.init != InitState::Initialized)
    concrete = joinClassificationConcreteStates(
        concrete, ClassificationConcreteStates::Unclarified);
  if (exactClassPossibilitiesContain(
          state.active, ExactClassPossibilities::Rational))
    concrete = joinClassificationConcreteStates(
        concrete, ClassificationConcreteStates::Rational);
  if (exactClassPossibilitiesContain(
          state.active, ExactClassPossibilities::Irrational))
    concrete = joinClassificationConcreteStates(
        concrete, ClassificationConcreteStates::Irrational);
  return concrete;
}

// alpha(S): the unique well-formed InitState + mask representation for every
// non-empty subset of {U,Q,I}. Empty represents an unreachable edge.
[[nodiscard]] constexpr std::optional<ClassificationTypestate>
abstractClassificationStates(ClassificationConcreteStates concrete) {
  const auto bits = static_cast<std::uint8_t>(concrete);
  if (bits == 0 || (bits & ~std::uint8_t{7}) != 0)
    return std::nullopt;
  ExactClassPossibilities active = ExactClassPossibilities::None;
  if ((bits & static_cast<std::uint8_t>(
                  ClassificationConcreteStates::Rational)) != 0)
    active = joinExactClassPossibilities(
        active, ExactClassPossibilities::Rational);
  if ((bits & static_cast<std::uint8_t>(
                  ClassificationConcreteStates::Irrational)) != 0)
    active = joinExactClassPossibilities(
        active, ExactClassPossibilities::Irrational);
  const bool includesUnclarified =
      (bits & static_cast<std::uint8_t>(
                  ClassificationConcreteStates::Unclarified)) != 0;
  const auto init = active == ExactClassPossibilities::None
                        ? InitState::Uninitialized
                        : includesUnclarified ? InitState::MaybeInitialized
                                              : InitState::Initialized;
  ClassificationTypestate result{init, active};
  if (!isClassificationTypestateWellFormed(result))
    return std::nullopt;
  return result;
}

[[nodiscard]] constexpr std::optional<ClassificationTypestate>
joinClassificationTypestates(ClassificationTypestate lhs,
                              ClassificationTypestate rhs) {
  if (!isClassificationTypestateWellFormed(lhs) ||
      !isClassificationTypestateWellFormed(rhs))
    return std::nullopt;
  const auto joined = joinClassificationConcreteStates(
      concretizeClassificationTypestate(lhs),
      concretizeClassificationTypestate(rhs));
  return abstractClassificationStates(joined);
}

[[nodiscard]] constexpr bool
classificationTypestateSubsumes(ClassificationTypestate general,
                                ClassificationTypestate specific) {
  if (!isClassificationTypestateWellFormed(general) ||
      !isClassificationTypestateWellFormed(specific))
    return false;
  const auto generalBits = static_cast<std::uint8_t>(
      concretizeClassificationTypestate(general));
  const auto specificBits = static_cast<std::uint8_t>(
      concretizeClassificationTypestate(specific));
  return (generalBits | specificBits) == generalBits;
}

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

[[nodiscard]] constexpr ClassificationConcreteStates
classificationStatesMatchingPattern(DeclaredExactClassDomain domain,
                                    TypePattern pattern) {
  if (!isTypePatternWellFormed(pattern))
    return ClassificationConcreteStates::None;
  switch (pattern.kind) {
  case TypePattern::Kind::Concrete:
    if (pattern.concrete == SemanticType::builtin(BuiltinTypeKind::Rational))
      return ClassificationConcreteStates::Rational;
    if (pattern.concrete ==
        SemanticType::builtin(BuiltinTypeKind::Irrational))
      return ClassificationConcreteStates::Irrational;
    return ClassificationConcreteStates::None;
  case TypePattern::Kind::UnclarifiedFamily:
    return ClassificationConcreteStates::Unclarified;
  case TypePattern::Kind::UnclarifiedExactDomain:
    return pattern.unclarifiedDomain == domain
               ? ClassificationConcreteStates::Unclarified
               : ClassificationConcreteStates::None;
  }
  return ClassificationConcreteStates::None;
}

struct ClassificationTypestateRefinement {
  // nullopt is the empty concrete set: that control-flow edge is unreachable.
  std::optional<ClassificationTypestate> whenTrue;
  std::optional<ClassificationTypestate> whenFalse;

  friend constexpr bool operator==(
      const ClassificationTypestateRefinement &,
      const ClassificationTypestateRefinement &) = default;
};

// The ONE Gate G refinement law: alpha(gamma(A) intersect [[P]]) and
// alpha(gamma(A) minus [[P]]). No caller may infer a complement class by
// special case; U participates in the same finite set arithmetic.
[[nodiscard]] constexpr ClassificationTypestateRefinement
refineClassificationTypestate(ClassificationTypestate incoming,
                              DeclaredExactClassDomain domain,
                              TypePattern pattern) {
  if (!isClassificationTypestateWellFormed(incoming) ||
      !isTypePatternWellFormed(pattern))
    return {};
  const auto incomingBits = static_cast<std::uint8_t>(
      concretizeClassificationTypestate(incoming));
  const auto patternBits = static_cast<std::uint8_t>(
      classificationStatesMatchingPattern(domain, pattern));
  const auto trueBits = static_cast<ClassificationConcreteStates>(
      incomingBits & patternBits);
  const auto falseBits = static_cast<ClassificationConcreteStates>(
      incomingBits & static_cast<std::uint8_t>(~patternBits));
  return {abstractClassificationStates(trueBits),
          abstractClassificationStates(falseBits)};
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
static_assert(
    refineClassificationTypestate(
        {InitState::Initialized, ExactClassPossibilities::Both}, {},
        TypePattern::concreteType(BuiltinTypeKind::Rational)) ==
    ClassificationTypestateRefinement{
        ClassificationTypestate{InitState::Initialized,
                                ExactClassPossibilities::Rational},
        ClassificationTypestate{InitState::Initialized,
                                ExactClassPossibilities::Irrational}});

} // namespace dualj::semantics

#endif // DUALJ_SEMANTICS_TYPEOBSERVATION_H
