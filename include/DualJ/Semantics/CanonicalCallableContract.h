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

enum class FunctionResultAlternativeRole : std::uint8_t {
  Normal,
  Error,
};

// Canonical computation-level completion alternative.  This is not a
// source-visible union type and carries no physical/runtime tag number.
// sourceOrder is presentation evidence only; identity is payloadType+role.
struct FunctionResultAlternative {
  FunctionResultValueType payloadType;
  FunctionResultAlternativeRole role = FunctionResultAlternativeRole::Normal;
  std::size_t sourceOrder = 0;

  friend constexpr bool operator==(const FunctionResultAlternative &lhs,
                                   const FunctionResultAlternative &rhs) {
    return lhs.payloadType == rhs.payloadType && lhs.role == rhs.role;
  }
};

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
      std::optional<FunctionResultTransferMode> resultTransfer,
      std::vector<FunctionResultAlternative> resultAlternatives = {})
      : parameterTypes_(std::move(parameterTypes)),
        resultType_(resultType), parameters_(std::move(parameters)),
        result_(result), lifetimeDependencies_(std::move(lifetimeDependencies)),
        capabilityRetentions_(std::move(capabilityRetentions)),
        callableUses_(std::move(callableUses)), observable_(observable),
        completion_(completion), resultTransfer_(resultTransfer),
        resultAlternatives_(std::move(resultAlternatives)) {
    if (resultAlternatives_.empty() && resultType_.has_value())
      resultAlternatives_.push_back(FunctionResultAlternative{
          *resultType_, FunctionResultAlternativeRole::Normal, 0});
    // A nontrivial closed completion protocol has no singular ordinary-result
    // projection.  Normalize at the owning representation boundary so no
    // downstream consumer can observe a source-order representative even if
    // an older builder supplied one.
    if (hasNontrivialResultContract()) {
      resultType_.reset();
      resultTransfer_.reset();
    }
  }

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
    return ordinaryResultType();
  }
  [[nodiscard]] std::span<const ParameterContract> parameters() const {
    return parameters_;
  }
  // This untyped ownership/relation axis is a whole-protocol boundary fact.
  // For nontrivial source contracts well-formedness requires Owned and
  // SemanticallyIndependent; payload type and transfer authority always come
  // from the active entry in resultAlternatives().
  [[nodiscard]] ResultContract result() const { return result_; }
  [[nodiscard]] std::span<const LifetimeDependency>
  lifetimeDependencies() const { return lifetimeDependencies_; }
  [[nodiscard]] std::span<const CapabilityRetention>
  capabilityRetentions() const { return capabilityRetentions_; }
  [[nodiscard]] CallableCompletion completion() const { return completion_; }
  [[nodiscard]] std::optional<FunctionResultTransferMode>
  resultTransfer() const { return ordinaryResultTransfer(); }
  [[nodiscard]] std::span<const FunctionResultAlternative>
  resultAlternatives() const { return resultAlternatives_; }
  [[nodiscard]] bool hasNontrivialResultContract() const {
    return !resultAlternatives_.empty() &&
           (resultAlternatives_.size() != 1 ||
           resultAlternatives_.front().role !=
               FunctionResultAlternativeRole::Normal);
  }
  [[nodiscard]] bool hasTrivialSingleNormalResultContract() const {
    return resultAlternatives_.size() == 1 &&
           resultAlternatives_.front().role ==
               FunctionResultAlternativeRole::Normal;
  }
  [[nodiscard]] std::optional<FunctionResultAlternative>
  singleNormalResultAlternative() const {
    if (!hasTrivialSingleNormalResultContract())
      return std::nullopt;
    return resultAlternatives_.front();
  }
  [[nodiscard]] std::optional<FunctionResultValueType>
  ordinaryResultType() const {
    return hasTrivialSingleNormalResultContract() ? resultType_
                                                  : std::nullopt;
  }
  [[nodiscard]] std::optional<FunctionResultTransferMode>
  ordinaryResultTransfer() const {
    return hasTrivialSingleNormalResultContract() ? resultTransfer_
                                                  : std::nullopt;
  }
  [[nodiscard]] bool hasSameResultProtocol(
      const CanonicalCallableContract &other) const {
    if (resultAlternatives_.size() != other.resultAlternatives_.size())
      return false;
    for (const auto &alternative : resultAlternatives_) {
      bool found = false;
      for (const auto &candidate : other.resultAlternatives_)
        if (alternative == candidate) {
          found = true;
          break;
        }
      if (!found)
        return false;
    }
    return true;
  }

  friend bool operator==(const CanonicalCallableContract &lhs,
                         const CanonicalCallableContract &rhs) {
    return lhs.parameterTypes_ == rhs.parameterTypes_ &&
           lhs.resultType_ == rhs.resultType_ &&
           lhs.parameters_ == rhs.parameters_ && lhs.result_ == rhs.result_ &&
           lhs.lifetimeDependencies_ == rhs.lifetimeDependencies_ &&
           lhs.capabilityRetentions_ == rhs.capabilityRetentions_ &&
           lhs.callableUses_ == rhs.callableUses_ &&
           lhs.observable_ == rhs.observable_ &&
           lhs.completion_ == rhs.completion_ &&
           lhs.resultTransfer_ == rhs.resultTransfer_ &&
           lhs.hasSameResultProtocol(rhs);
  }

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
  std::vector<FunctionResultAlternative> resultAlternatives_;
};

[[nodiscard]] inline bool isCanonicalCallableContractWellFormed(
    const CanonicalCallableContract &contract) {
  if (!isCanonicalFunctionContractWellFormed(contract.publicView()) ||
      contract.parameterTypes().size() != contract.parameters().size())
    return false;

  for (const auto type : contract.parameterTypes())
    if (!isFunctionResultValueTypeWellFormed(type))
      return false;

  if (contract.resultAlternatives().empty() &&
      contract.completion() != CallableCompletion::AlwaysDiverges)
    return false;
  for (std::size_t i = 0; i < contract.resultAlternatives().size(); ++i) {
    const auto &alternative = contract.resultAlternatives()[i];
    if (!isFunctionResultValueTypeWellFormed(alternative.payloadType))
      return false;
    for (std::size_t j = 0; j < i; ++j)
      // v0 rejects the same canonical payload identity even across roles.
      if (contract.resultAlternatives()[j].payloadType ==
          alternative.payloadType)
        return false;
  }

  if (contract.hasNontrivialResultContract()) {
    // Nontrivial protocols have no singular type/transfer authority.  Their
    // untyped boundary fact is deliberately universal across every active
    // alternative; per-payload transport is resolved from payload semantics.
    return contract.completion() != CallableCompletion::AlwaysDiverges &&
           !contract.resultType().has_value() &&
           !contract.resultTransfer().has_value() &&
           contract.result().ownership == ResultOwnership::Owned &&
           contract.result().relation.kind() ==
               ResultRelation::Kind::SemanticallyIndependent;
  }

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
