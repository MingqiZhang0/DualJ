#ifndef DUALJ_SEMANTICS_FUNCTIONBOUNDARYANALYSIS_H
#define DUALJ_SEMANTICS_FUNCTIONBOUNDARYANALYSIS_H

#include "DualJ/Semantics/ContractProjectionReadiness.h"
#include "DualJ/Semantics/FunctionSemantics.h"

#include <cstddef>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace dualj::semantics {

// Map one authoritative function-semantic entry disposition to its public
// boundary ownership fact.
//
// Assignment Copy/Move semantics have no authority here.
[[nodiscard]] constexpr
std::optional<BoundaryOwnership>
boundaryOwnershipForFunctionEntry(
    FunctionParameterEntryDisposition disposition) {
  switch (disposition) {
  case FunctionParameterEntryDisposition::Borrow:
    return BoundaryOwnership::CallerRetains;

  case FunctionParameterEntryDisposition::Consume:
    return BoundaryOwnership::OwnershipTransferred;
  }

  return std::nullopt;
}

// Produces exactly one boundary-ownership fact.
//
// Access/Shape/Storage/body effects are intentionally outside this producer.
[[nodiscard]] constexpr
std::optional<ParameterBoundarySummary>
analyzeFunctionParameterBoundary(
    const FunctionParameterSemantic& parameter,
    std::size_t expectedIndex) {
  if (!isFunctionParameterSemanticWellFormed(
          parameter,
          expectedIndex))
    return std::nullopt;

  const auto ownership =
      boundaryOwnershipForFunctionEntry(
          parameter.entryDisposition);

  if (!ownership.has_value())
    return std::nullopt;

  return ParameterBoundarySummary{
      ContractParameterIndex{
          parameter.parameter.value()},
      AnalysisFact<BoundaryOwnership>::known(
          *ownership),
  };
}

// Owning result of function-boundary analysis.
//
// Parameter order remains semantic function-parameter order. The contained
// ContractParameterIndex values are the corresponding public boundary
// positions, never compiler-local BindingIds.
class FunctionBoundaryAnalysis {
public:
  explicit FunctionBoundaryAnalysis(
      std::vector<ParameterBoundarySummary> parameters)
      : parameters_(std::move(parameters)) {}

  [[nodiscard]]
  std::span<const ParameterBoundarySummary>
  parameters() const {
    return std::span<const ParameterBoundarySummary>{
        parameters_};
  }

private:
  std::vector<ParameterBoundarySummary>
      parameters_;
};

// Analyze the complete signature boundary.
//
// This function performs no body inference and no assignment analysis.
// Failure means the semantic signature itself is invalid or a boundary fact
// could not be produced from its authoritative function-entry disposition.
[[nodiscard]]
inline std::optional<FunctionBoundaryAnalysis>
analyzeFunctionBoundary(
    const FunctionSignatureSemanticView& signature) {
  if (!isFunctionSignatureSemanticWellFormed(
          signature))
    return std::nullopt;

  std::vector<ParameterBoundarySummary>
      parameters;

  parameters.reserve(
      signature.parameters.size());

  for (std::size_t i = 0;
       i < signature.parameters.size();
       ++i) {
    const auto analyzed =
        analyzeFunctionParameterBoundary(
            signature.parameters[i],
            i);

    if (!analyzed.has_value())
      return std::nullopt;

    parameters.push_back(*analyzed);
  }

  return FunctionBoundaryAnalysis{
      std::move(parameters)};
}

[[nodiscard]]
inline std::optional<FunctionBoundaryAnalysis>
analyzeFunctionBoundary(
    const FunctionSignatureSemantic& signature) {
  return analyzeFunctionBoundary(
      signature.view());
}

} // namespace dualj::semantics

#endif // DUALJ_SEMANTICS_FUNCTIONBOUNDARYANALYSIS_H
