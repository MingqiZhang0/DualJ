#ifndef DUALJ_SEMANTICS_CANONICALCALLABLECONTRACT_H
#define DUALJ_SEMANTICS_CANONICALCALLABLECONTRACT_H

#include "DualJ/Semantics/FunctionSemantics.h"
#include "DualJ/Semantics/FunctionCompletionAnalysis.h"
#include "DualJ/Semantics/OwnedFunctionResultStaging.h"
#include "DualJ/Semantics/PublicContract.h"

#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace dualj::semantics {

[[nodiscard]] constexpr std::optional<CallableCompletion>
projectCallableCompletion(const FunctionCompletionAnalysis &analysis) {
  if (!isFunctionCompletionAnalysisWellFormed(analysis) ||
      analysis.coverage != FunctionExitCoverage::Complete ||
      analysis.resultType.evidence ==
          FunctionResultTypeEvidenceKind::ProvenConflict)
    return std::nullopt;
  const bool normal = analysis.resultType.evidence ==
                      FunctionResultTypeEvidenceKind::Uniform;
  if (!normal && !analysis.observedDivergence)
    return std::nullopt;
  if (!normal)
    return CallableCompletion::AlwaysDiverges;
  return analysis.observedDivergence ? CallableCompletion::MayDiverge
                                     : CallableCompletion::NormalOnly;
}

// Owning, validated callable contract used by semantic call application.
// Its public axes are exactly CCIR axes; parameter/result types and the
// Step-230 transfer mode are typed bridge facts rather than another effect
// vocabulary.
class CanonicalCallableContract {
public:
  CanonicalCallableContract(
      std::vector<FunctionResultValueType> parameterTypes,
      std::optional<FunctionResultValueType> resultType,
      std::vector<ParameterContract> parameters,
      ResultContract result,
      std::vector<LifetimeDependency> lifetimeDependencies,
      std::vector<CapabilityRetention> capabilityRetentions,
      std::vector<CallableUseContract> callableUses,
      ObservableSemantics observable,
      CallableCompletion completion,
      std::optional<FunctionResultTransferMode> resultTransfer)
      : parameterTypes_(std::move(parameterTypes)),
        resultType_(resultType), parameters_(std::move(parameters)),
        result_(result), lifetimeDependencies_(std::move(lifetimeDependencies)),
        capabilityRetentions_(std::move(capabilityRetentions)),
        callableUses_(std::move(callableUses)), observable_(observable),
        completion_(completion), resultTransfer_(resultTransfer) {}

  [[nodiscard]] CanonicalFunctionContractView publicView() const {
    return CanonicalFunctionContractView{
        CanonicalPublicContractSchemaV0,
        std::span<const ParameterContract>{parameters_},
        result_,
        std::span<const LifetimeDependency>{lifetimeDependencies_},
        std::span<const CapabilityRetention>{capabilityRetentions_},
        std::span<const CallableUseContract>{callableUses_},
        observable_,
        completion_,
    };
  }

  [[nodiscard]] std::span<const FunctionResultValueType>
  parameterTypes() const { return parameterTypes_; }
  [[nodiscard]] std::optional<FunctionResultValueType> resultType() const {
    return resultType_;
  }
  [[nodiscard]] std::span<const ParameterContract> parameters() const {
    return parameters_;
  }
  [[nodiscard]] ResultContract result() const { return result_; }
  [[nodiscard]] std::span<const LifetimeDependency>
  lifetimeDependencies() const { return lifetimeDependencies_; }
  [[nodiscard]] std::span<const CapabilityRetention>
  capabilityRetentions() const { return capabilityRetentions_; }
  [[nodiscard]] CallableCompletion completion() const { return completion_; }
  [[nodiscard]] std::optional<FunctionResultTransferMode>
  resultTransfer() const { return resultTransfer_; }

  friend bool operator==(const CanonicalCallableContract &,
                         const CanonicalCallableContract &) = default;

private:
  std::vector<FunctionResultValueType> parameterTypes_;
  std::optional<FunctionResultValueType> resultType_;
  std::vector<ParameterContract> parameters_;
  ResultContract result_;
  std::vector<LifetimeDependency> lifetimeDependencies_;
  std::vector<CapabilityRetention> capabilityRetentions_;
  std::vector<CallableUseContract> callableUses_;
  ObservableSemantics observable_;
  CallableCompletion completion_;
  std::optional<FunctionResultTransferMode> resultTransfer_;
};

[[nodiscard]] inline bool isCanonicalCallableContractWellFormed(
    const CanonicalCallableContract &contract) {
  if (!isCanonicalFunctionContractWellFormed(contract.publicView()) ||
      contract.parameterTypes().size() != contract.parameters().size())
    return false;

  for (const auto type : contract.parameterTypes())
    if (!isFunctionResultValueTypeWellFormed(type))
      return false;

  const bool normal = callableCompletionAllowsNormal(contract.completion());
  if (normal != contract.resultType().has_value())
    return false;
  if (contract.resultType().has_value() &&
      !isFunctionResultValueTypeWellFormed(*contract.resultType()))
    return false;

  const bool ownedMaterialResult =
      normal && contract.result().ownership == ResultOwnership::Owned &&
      contract.resultType()->kind == FunctionResultValueTypeKind::Mvm;
  if (ownedMaterialResult != contract.resultTransfer().has_value())
    return false;

  if (contract.resultTransfer() == FunctionResultTransferMode::Copy &&
      contract.result().relation.kind() !=
          ResultRelation::Kind::SemanticallyIndependent)
    return false;
  if (contract.resultTransfer() == FunctionResultTransferMode::Move &&
      contract.result().relation.kind() == ResultRelation::Kind::ViewOfParameter)
    return false;

  return true;
}

} // namespace dualj::semantics

#endif // DUALJ_SEMANTICS_CANONICALCALLABLECONTRACT_H
