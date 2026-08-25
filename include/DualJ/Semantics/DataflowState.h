#ifndef DUALJ_SEMANTICS_DATAFLOWSTATE_H
#define DUALJ_SEMANTICS_DATAFLOWSTATE_H

#include "DualJ/Semantics/TypeObservation.h"

#include <optional>
#include <vector>

namespace dualj::semantics {

struct DataflowBindingFact {
  BindingId binding;
  SemanticType type;
  InitState init;
  IdentityState identity;
  // Gate D: present IFF this binding was introduced by the dedicated
  // `Rational ? Irrational` declaration. The declared domain is binding
  // metadata; `type` then holds the canonical first domain member
  // (Rational) purely as a path-invariant join/equality key - every
  // type-QUERY path (read, assignment compatibility) must consult
  // declaredDomain first and never trust `type` alone for such a
  // binding. Ordinary bindings always carry std::nullopt here.
  std::optional<DeclaredExactClassDomain> declaredDomain = std::nullopt;
  // Gate G: dynamic active-class possibilities for a classification binding.
  // None for every ordinary binding. The domain identity stays above.
  ExactClassPossibilities exactClassPossibilities =
      ExactClassPossibilities::None;

  friend constexpr bool operator==(
      const DataflowBindingFact&,
      const DataflowBindingFact&) = default;
};

[[nodiscard]] constexpr bool
isDataflowBindingFactWellFormed(
    const DataflowBindingFact& fact) {
  if (fact.declaredDomain.has_value()) {
    if (fact.type != SemanticType::builtin(BuiltinTypeKind::Rational) ||
        !isClassificationTypestateWellFormed(
            ClassificationTypestate{fact.init,
                                    fact.exactClassPossibilities}))
      return false;
  } else if (fact.exactClassPossibilities !=
             ExactClassPossibilities::None) {
    return false;
  }
  switch (fact.init) {
  case InitState::Uninitialized:
    return fact.identity == IdentityState::none();

  case InitState::Initialized:
  case InitState::MaybeInitialized:
    switch (fact.identity.kind()) {
    case IdentityState::Kind::None:
      return false;

    case IdentityState::Kind::Exact:
      return fact.identity.exactValue().has_value();

    case IdentityState::Kind::Choice:
    case IdentityState::Kind::Unknown:
      return true;
    }
  }

  return false;
}

[[nodiscard]] constexpr bool
identityStateSubsumes(
    const IdentityState& general,
    const IdentityState& specific) {
  switch (general.kind()) {
  case IdentityState::Kind::Unknown:
    return specific.kind() != IdentityState::Kind::None;

  case IdentityState::Kind::Choice:
    return specific.kind() == IdentityState::Kind::Choice ||
           specific.kind() == IdentityState::Kind::Exact;

  case IdentityState::Kind::Exact:
    return specific.kind() == IdentityState::Kind::Exact &&
           general.exactValue().has_value() &&
           specific.exactValue().has_value() &&
           general.exactValue() == specific.exactValue();

  case IdentityState::Kind::None:
    return specific.kind() == IdentityState::Kind::None;
  }

  return false;
}

[[nodiscard]] constexpr bool
dataflowBindingFactSubsumes(
    const DataflowBindingFact& general,
    const DataflowBindingFact& specific) {
  if (!isDataflowBindingFactWellFormed(general) ||
      !isDataflowBindingFactWellFormed(specific))
    return false;

  if (general.binding != specific.binding ||
      general.type != specific.type ||
      general.declaredDomain != specific.declaredDomain)
    return false;

  if (general.declaredDomain.has_value() &&
      !classificationTypestateSubsumes(
          ClassificationTypestate{general.init,
                                  general.exactClassPossibilities},
          ClassificationTypestate{specific.init,
                                  specific.exactClassPossibilities}))
    return false;

  if (general.init == InitState::Uninitialized)
    return specific.init == InitState::Uninitialized;

  if (general.init == InitState::Initialized) {
    return specific.init == InitState::Initialized &&
           identityStateSubsumes(
               general.identity,
               specific.identity);
  }

  if (general.init != InitState::MaybeInitialized)
    return false;

  if (specific.init == InitState::Uninitialized)
    return true;

  return identityStateSubsumes(
      general.identity,
      specific.identity);
}

[[nodiscard]] constexpr InitState
joinInitStates(InitState lhs, InitState rhs) {
  if (lhs == rhs)
    return lhs;

  return InitState::MaybeInitialized;
}

[[nodiscard]] constexpr IdentityState
joinIdentityStates(
    const IdentityState& lhs,
    const IdentityState& rhs) {
  if (lhs.kind() == IdentityState::Kind::Unknown ||
      rhs.kind() == IdentityState::Kind::Unknown)
    return IdentityState::unknown();

  if (lhs.kind() == IdentityState::Kind::None)
    return rhs;

  if (rhs.kind() == IdentityState::Kind::None)
    return lhs;

  if (lhs.kind() == IdentityState::Kind::Choice ||
      rhs.kind() == IdentityState::Kind::Choice)
    return IdentityState::choice();

  const auto lhsValue = lhs.exactValue();
  const auto rhsValue = rhs.exactValue();

  if (lhsValue.has_value() &&
      rhsValue.has_value() &&
      *lhsValue == *rhsValue)
    return IdentityState::exact(*lhsValue);

  return IdentityState::choice();
}

[[nodiscard]] constexpr std::optional<DataflowBindingFact>
joinDataflowBindingFacts(
    const DataflowBindingFact& lhs,
    const DataflowBindingFact& rhs) {
  if (!isDataflowBindingFactWellFormed(lhs) ||
      !isDataflowBindingFactWellFormed(rhs))
    return std::nullopt;

  if (lhs.binding != rhs.binding ||
      lhs.type != rhs.type ||
      lhs.declaredDomain != rhs.declaredDomain)
    return std::nullopt;

  const auto joinedClassification = lhs.declaredDomain.has_value()
      ? joinClassificationTypestates(
            ClassificationTypestate{lhs.init, lhs.exactClassPossibilities},
            ClassificationTypestate{rhs.init, rhs.exactClassPossibilities})
      : std::optional<ClassificationTypestate>{};
  if (lhs.declaredDomain.has_value() && !joinedClassification.has_value())
    return std::nullopt;

  const InitState joinedInit = joinedClassification.has_value()
                                   ? joinedClassification->init
                                   : joinInitStates(lhs.init, rhs.init);

  const IdentityState joinedIdentity =
      joinedInit == InitState::Uninitialized
          ? IdentityState::none()
          : joinIdentityStates(
                lhs.identity,
                rhs.identity);

  // Gate D: the declared domain is binding-static metadata - one
  // BindingId has exactly ONE declared-domain fact (or none) for its
  // whole lexical lifetime, so the joined fact inherits it verbatim.
  const DataflowBindingFact result{
      lhs.binding,
      lhs.type,
      joinedInit,
      joinedIdentity,
      lhs.declaredDomain,
      joinedClassification.has_value()
          ? joinedClassification->active
          : ExactClassPossibilities::None,
  };

  if (!isDataflowBindingFactWellFormed(result))
    return std::nullopt;

  return result;
}

struct DataflowEnvironment {
  std::vector<DataflowBindingFact> bindings;

  friend constexpr bool operator==(
      const DataflowEnvironment&,
      const DataflowEnvironment&) = default;
};

[[nodiscard]] constexpr bool
isDataflowEnvironmentWellFormed(
    const DataflowEnvironment& environment) {
  for (std::size_t i = 0;
       i < environment.bindings.size();
       ++i) {
    const auto& fact = environment.bindings[i];

    if (!isDataflowBindingFactWellFormed(fact))
      return false;

    for (std::size_t j = i + 1;
         j < environment.bindings.size();
         ++j) {
      if (environment.bindings[j].binding ==
          fact.binding)
        return false;
    }
  }

  return true;
}

[[nodiscard]] constexpr const DataflowBindingFact*
findDataflowBindingFact(
    const DataflowEnvironment& environment,
    BindingId binding) {
  for (const auto& fact : environment.bindings) {
    if (fact.binding == binding)
      return &fact;
  }

  return nullptr;
}

[[nodiscard]] constexpr bool
dataflowEnvironmentsHaveSameDomain(
    const DataflowEnvironment& lhs,
    const DataflowEnvironment& rhs) {
  if (!isDataflowEnvironmentWellFormed(lhs) ||
      !isDataflowEnvironmentWellFormed(rhs))
    return false;

  if (lhs.bindings.size() != rhs.bindings.size())
    return false;

  for (const auto& lhsFact : lhs.bindings) {
    const auto* rhsFact =
        findDataflowBindingFact(
            rhs,
            lhsFact.binding);

    if (rhsFact == nullptr)
      return false;

    if (rhsFact->type != lhsFact.type ||
        rhsFact->declaredDomain != lhsFact.declaredDomain)
      return false;
  }

  return true;
}

[[nodiscard]] constexpr bool
dataflowEnvironmentSubsumes(
    const DataflowEnvironment& general,
    const DataflowEnvironment& specific) {
  if (!isDataflowEnvironmentWellFormed(general) ||
      !isDataflowEnvironmentWellFormed(specific))
    return false;

  if (general.bindings.size() != specific.bindings.size())
    return false;

  for (const auto& specificFact : specific.bindings) {
    const auto* generalFact =
        findDataflowBindingFact(
            general,
            specificFact.binding);

    if (generalFact == nullptr)
      return false;

    if (!dataflowBindingFactSubsumes(
            *generalFact,
            specificFact))
      return false;
  }

  return true;
}

[[nodiscard]] constexpr bool
dataflowEnvironmentsEquivalent(
    const DataflowEnvironment& lhs,
    const DataflowEnvironment& rhs);

enum class DataflowEnvironmentChange : std::uint8_t {
  Unchanged,
  Weakened,
};

[[nodiscard]] constexpr std::optional<DataflowEnvironmentChange>
classifyDataflowEnvironmentChange(
    const DataflowEnvironment& previous,
    const DataflowEnvironment& next) {
  if (!dataflowEnvironmentsHaveSameDomain(
          previous,
          next))
    return std::nullopt;

  if (dataflowEnvironmentsEquivalent(
          previous,
          next))
    return DataflowEnvironmentChange::Unchanged;

  if (dataflowEnvironmentSubsumes(
          next,
          previous))
    return DataflowEnvironmentChange::Weakened;

  return std::nullopt;
}

[[nodiscard]] constexpr bool
dataflowEnvironmentsEquivalent(
    const DataflowEnvironment& lhs,
    const DataflowEnvironment& rhs) {
  return dataflowEnvironmentSubsumes(lhs, rhs) &&
         dataflowEnvironmentSubsumes(rhs, lhs);
}

[[nodiscard]] constexpr std::optional<DataflowEnvironment>
joinDataflowEnvironments(
    const DataflowEnvironment& lhs,
    const DataflowEnvironment& rhs) {
  if (!isDataflowEnvironmentWellFormed(lhs) ||
      !isDataflowEnvironmentWellFormed(rhs))
    return std::nullopt;

  if (lhs.bindings.size() != rhs.bindings.size())
    return std::nullopt;

  DataflowEnvironment result{lhs.bindings};

  for (std::size_t lhsIndex = 0;
       lhsIndex < lhs.bindings.size();
       ++lhsIndex) {
    const auto& lhsFact = lhs.bindings[lhsIndex];

    const DataflowBindingFact* rhsFact = nullptr;

    for (const auto& candidate : rhs.bindings) {
      if (candidate.binding != lhsFact.binding)
        continue;

      rhsFact = &candidate;
      break;
    }

    if (rhsFact == nullptr)
      return std::nullopt;

    const auto joined =
        joinDataflowBindingFacts(
            lhsFact,
            *rhsFact);

    if (!joined.has_value())
      return std::nullopt;

    result.bindings[lhsIndex] = *joined;
  }

  if (!isDataflowEnvironmentWellFormed(result))
    return std::nullopt;

  return result;
}

struct DataflowEnvironmentAccumulationResult {
  DataflowEnvironment environment;
  DataflowEnvironmentChange change;

  friend constexpr bool operator==(
      const DataflowEnvironmentAccumulationResult&,
      const DataflowEnvironmentAccumulationResult&) = default;
};

[[nodiscard]] constexpr
std::optional<DataflowEnvironmentAccumulationResult>
accumulateDataflowEnvironment(
    const DataflowEnvironment& previous,
    const DataflowEnvironment& incoming) {
  if (!dataflowEnvironmentsHaveSameDomain(
          previous,
          incoming))
    return std::nullopt;

  const auto joined =
      joinDataflowEnvironments(
          previous,
          incoming);

  if (!joined.has_value())
    return std::nullopt;

  const auto change =
      classifyDataflowEnvironmentChange(
          previous,
          *joined);

  if (!change.has_value())
    return std::nullopt;

  return DataflowEnvironmentAccumulationResult{
      *joined,
      *change,
  };
}

inline constexpr std::size_t
kMaxStrictBindingWeakenings = 4;

[[nodiscard]] constexpr std::optional<std::size_t>
guaranteedDataflowFixedPointIterationBudget(
    const DataflowEnvironment& environment) {
  if (!isDataflowEnvironmentWellFormed(environment))
    return std::nullopt;

  return environment.bindings.size() *
             kMaxStrictBindingWeakenings +
         1;
}

struct DataflowFixedPointResult {
  DataflowEnvironment environment;
  std::size_t iterations;

  friend constexpr bool operator==(
      const DataflowFixedPointResult&,
      const DataflowFixedPointResult&) = default;
};

template <typename BackedgeTransfer>
[[nodiscard]] constexpr std::optional<DataflowFixedPointResult>
runDataflowFixedPoint(
    const DataflowEnvironment& entry,
    BackedgeTransfer transfer,
    std::size_t maxIterations) {
  if (!isDataflowEnvironmentWellFormed(entry) ||
      maxIterations == 0)
    return std::nullopt;

  DataflowEnvironment current = entry;

  for (std::size_t iteration = 1;
       iteration <= maxIterations;
       ++iteration) {
    const auto incoming = transfer(current);

    if (!incoming.has_value())
      return std::nullopt;

    if (!dataflowEnvironmentsHaveSameDomain(
            current,
            *incoming))
      return std::nullopt;

    const auto accumulated =
        accumulateDataflowEnvironment(
            current,
            *incoming);

    if (!accumulated.has_value())
      return std::nullopt;

    current = accumulated->environment;

    if (accumulated->change ==
        DataflowEnvironmentChange::Unchanged) {
      return DataflowFixedPointResult{
          current,
          iteration,
      };
    }
  }

  return std::nullopt;
}

template <typename BackedgeTransfer>
[[nodiscard]] constexpr std::optional<DataflowFixedPointResult>
runDataflowFixedPointToConvergence(
    const DataflowEnvironment& entry,
    BackedgeTransfer transfer) {
  const auto budget =
      guaranteedDataflowFixedPointIterationBudget(entry);

  if (!budget.has_value())
    return std::nullopt;

  return runDataflowFixedPoint(
      entry,
      transfer,
      *budget);
}

} // namespace dualj::semantics

#endif // DUALJ_SEMANTICS_DATAFLOWSTATE_H
