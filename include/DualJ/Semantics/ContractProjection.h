#ifndef DUALJ_SEMANTICS_CONTRACTPROJECTION_H
#define DUALJ_SEMANTICS_CONTRACTPROJECTION_H

#include "DualJ/Semantics/ContractProjectionReadiness.h"

#include <cstdint>
#include <optional>
#include <utility>
#include <variant>
#include <vector>

namespace dualj::semantics {

// Owning storage for one projected canonical public contract.
//
// CanonicalFunctionContractView is intentionally non-owning. Returning such a
// view directly from projection over temporary local vectors would create
// dangling spans, so projection materializes stable owning storage first.
//
// A view remains valid until this owning object is moved or destroyed.
class ProjectedCanonicalFunctionContract {
public:
  ProjectedCanonicalFunctionContract(
      std::vector<ParameterContract> parameters,
      ResultContract result,
      std::vector<LifetimeDependency>
          lifetimeDependencies,
      std::vector<CapabilityRetention>
          capabilityRetentions,
      std::vector<CallableUseContract>
          callableUses,
      ObservableSemantics observable)
      : parameters_(
            std::move(parameters)),
        result_(result),
        lifetimeDependencies_(
            std::move(lifetimeDependencies)),
        capabilityRetentions_(
            std::move(capabilityRetentions)),
        callableUses_(
            std::move(callableUses)),
        observable_(observable) {}

  [[nodiscard]]
  CanonicalFunctionContractView view() const {
    return CanonicalFunctionContractView{
        CanonicalPublicContractSchemaV0,
        std::span<const ParameterContract>{
            parameters_},
        result_,
        std::span<const LifetimeDependency>{
            lifetimeDependencies_},
        std::span<const CapabilityRetention>{
            capabilityRetentions_},
        std::span<const CallableUseContract>{
            callableUses_},
        observable_,
    };
  }

private:
  std::vector<ParameterContract> parameters_;
  ResultContract result_;

  std::vector<LifetimeDependency>
      lifetimeDependencies_;

  std::vector<CapabilityRetention>
      capabilityRetentions_;

  std::vector<CallableUseContract>
      callableUses_;

  ObservableSemantics observable_;
};

enum class ContractProjectionFailureKind
    : std::uint8_t {
  InvalidInput,
  KnowledgeIncomplete,
  ProjectedContractInvalid,
};

struct ContractProjectionFailure {
  ContractProjectionFailureKind kind;

  // Present exactly for KnowledgeIncomplete.
  std::optional<ContractProjectionKnowledgeGap>
      firstKnowledgeGap;

  friend bool operator==(
      const ContractProjectionFailure&,
      const ContractProjectionFailure&) = default;
};

[[nodiscard]] constexpr bool
isContractProjectionFailureWellFormed(
    const ContractProjectionFailure& failure) {
  switch (failure.kind) {
  case ContractProjectionFailureKind::InvalidInput:
  case ContractProjectionFailureKind::
      ProjectedContractInvalid:
    return !failure.firstKnowledgeGap.has_value();

  case ContractProjectionFailureKind::
      KnowledgeIncomplete:
    return failure.firstKnowledgeGap.has_value();
  }

  return false;
}

using ContractProjectionResult =
    std::variant<
        ProjectedCanonicalFunctionContract,
        ContractProjectionFailure>;

// Produces an inferred semantic CCIR projection only when:
//
//   1. the projection input representation is valid,
//   2. all caller-visible required knowledge is known,
//   3. the resulting CanonicalFunctionContract satisfies the full
//      Contract Core v0 well-formedness/cross-invariant rules.
//
// This function does NOT create ContractOriginMetadata. Provenance projection
// remains a separate layer.
[[nodiscard]]
inline ContractProjectionResult
projectInferredCanonicalFunctionContract(
    const FunctionContractProjectionInputView& input) {
  if (!isFunctionContractProjectionInputWellFormed(
          input)) {
    return ContractProjectionFailure{
        ContractProjectionFailureKind::
            InvalidInput,
        std::nullopt,
    };
  }

  const auto ready =
      isFunctionContractProjectionKnowledgeReady(
          input);

  if (!ready.has_value()) {
    return ContractProjectionFailure{
        ContractProjectionFailureKind::
            InvalidInput,
        std::nullopt,
    };
  }

  if (!*ready) {
    const auto firstGap =
        contractProjectionKnowledgeGapAt(
            input,
            0);

    if (!firstGap.has_value()) {
      return ContractProjectionFailure{
          ContractProjectionFailureKind::
              InvalidInput,
          std::nullopt,
      };
    }

    return ContractProjectionFailure{
        ContractProjectionFailureKind::
            KnowledgeIncomplete,
        firstGap,
    };
  }

  std::vector<ParameterContract>
      parameters;

  parameters.reserve(
      input.body.parameters.size());

  for (std::size_t i = 0;
       i < input.body.parameters.size();
       ++i) {
    const auto& boundary =
        input.boundaryParameters[i];

    const auto& body =
        input.body.parameters[i];

    // KnowledgeReady guarantees these values are present.
    const auto ownership =
        *boundary.ownership.value();

    const auto shape =
        *body.shape.value();

    const auto storage =
        *body.storage.value();

    std::optional<AccessPermission>
        retainedAccess;

    if (ownership ==
        BoundaryOwnership::CallerRetains) {
      retainedAccess =
          *body.access.value();
    }

    // OwnershipTransferred deliberately has no retainedAccess.
    // Any body-analysis access fact is not reinterpreted as caller-retained
    // access after ownership transfer.
    parameters.push_back(
        ParameterContract{
            body.parameter,
            ownership,
            retainedAccess,
            shape,
            storage,
        });
  }

  const ResultContract result{
      *input.body.result.ownership.value(),
      *input.body.result.relation.value(),
  };

  std::vector<LifetimeDependency>
      lifetimeDependencies{
          input.body
              .lifetimeDependencies
              .values()
              .begin(),
          input.body
              .lifetimeDependencies
              .values()
              .end(),
      };

  std::vector<CapabilityRetention>
      capabilityRetentions{
          input.body
              .capabilityRetentions
              .values()
              .begin(),
          input.body
              .capabilityRetentions
              .values()
              .end(),
      };

  std::vector<CallableUseContract>
      callableUses{
          input.body
              .callableUses
              .values()
              .begin(),
          input.body
              .callableUses
              .values()
              .end(),
      };

  const ObservableSemantics observable{
      *input.body.observable.io.value(),
      *input.body.observable.panic.value(),
      *input.body.observable.numerics.value(),
  };

  ProjectedCanonicalFunctionContract
      projected{
          std::move(parameters),
          result,
          std::move(
              lifetimeDependencies),
          std::move(
              capabilityRetentions),
          std::move(
              callableUses),
          observable,
      };

  if (!isCanonicalFunctionContractWellFormed(
          projected.view())) {
    return ContractProjectionFailure{
        ContractProjectionFailureKind::
            ProjectedContractInvalid,
        std::nullopt,
    };
  }

  return projected;
}

} // namespace dualj::semantics

#endif // DUALJ_SEMANTICS_CONTRACTPROJECTION_H
