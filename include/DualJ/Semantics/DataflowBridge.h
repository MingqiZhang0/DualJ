#ifndef DUALJ_SEMANTICS_DATAFLOWBRIDGE_H
#define DUALJ_SEMANTICS_DATAFLOWBRIDGE_H

#include "DualJ/Semantics/DataflowState.h"
#include "DualJ/Semantics/SemanticState.h"

#include <optional>
#include <span>

namespace dualj::semantics {

[[nodiscard]] constexpr std::optional<DataflowBindingFact>
liftStraightLineBindingFactToDataflow(
    const BindingFact& fact) {
  if (!isStraightLineBindingFactWellFormed(fact))
    return std::nullopt;

  const DataflowBindingFact result{
      fact.binding,
      fact.type,
      fact.init,
      fact.identity,
      fact.declaredDomain,
      fact.declaredDomain.has_value()
          ? fact.init == InitState::Uninitialized
                ? ExactClassPossibilities::None
                : ExactClassPossibilities::Both
          : ExactClassPossibilities::None,
  };

  if (!isDataflowBindingFactWellFormed(result))
    return std::nullopt;

  return result;
}

[[nodiscard]] constexpr std::optional<DataflowEnvironment>
liftStraightLineEnvironmentToDataflow(
    std::span<const BindingFact> bindings) {
  DataflowEnvironment result{};

  result.bindings.reserve(bindings.size());

  for (const auto& binding : bindings) {
    const auto lifted =
        liftStraightLineBindingFactToDataflow(binding);

    if (!lifted.has_value())
      return std::nullopt;

    result.bindings.push_back(*lifted);
  }

  if (!isDataflowEnvironmentWellFormed(result))
    return std::nullopt;

  return result;
}

} // namespace dualj::semantics

#endif // DUALJ_SEMANTICS_DATAFLOWBRIDGE_H
