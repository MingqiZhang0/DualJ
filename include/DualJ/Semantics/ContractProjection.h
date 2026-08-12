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
      ObservableSemantics observable,
      CallableCompletion completion)
      : parameters_(
            std::move(parameters)),
        result_(result),
        lifetimeDependencies_(
            std::move(lifetimeDependencies)),
        capabilityRetentions_(
            std::move(capabilityRetentions)),
        callableUses_(
            std::move(callableUses)),
        observable_(observable),
        completion_(completion) {}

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
        completion_,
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

  // Proven completion evidence carried through projection.  Projection only
  // succeeds when this fact is known; there is no NormalOnly fallback.
  CallableCompletion completion_;
};

enum class ContractProjectionFailureKind
    : std::uint8_t {
  InvalidInput,
  KnowledgeIncomplete,
  NotRepresentable,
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
  case ContractProjectionFailureKind::NotRepresentable:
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

namespace contract_projection_result_detail {

enum class ResultReductionKind : std::uint8_t {
  Projectable,
  InvalidInput,
  KnowledgeIncomplete,
  NotRepresentable,
};

struct ResultReduction {
  ResultReductionKind kind;
  std::optional<ResultContract> result;
};

[[nodiscard]] constexpr ResultReduction
reduceResultBodySummary(
    const ResultBodySummary& body,
    std::size_t parameterCount) {
  if (!isResultOwnershipAnalysisWellFormed(
          body.ownership) ||
      !isResultRelationAnalysisWellFormed(
          body.relation,
          parameterCount)) {
    return ResultReduction{
        ResultReductionKind::InvalidInput,
        std::nullopt,
    };
  }

  // A proven Owned/Borrowed conflict is decisive even if analysis
  // coverage elsewhere remains incomplete. Contract Core v0 has no
  // single public ResultOwnership envelope for this evidence.
  if (body.ownership.evidence ==
      ResultOwnershipEvidenceKind::ProvenConflict) {
    return ResultReduction{
        ResultReductionKind::NotRepresentable,
        std::nullopt,
    };
  }

  if (body.ownership.coverage !=
          ResultAnalysisCoverage::Complete ||
      body.ownership.evidence !=
          ResultOwnershipEvidenceKind::Uniform ||
      !body.ownership.witness.has_value()) {
    return ResultReduction{
        ResultReductionKind::KnowledgeIncomplete,
        std::nullopt,
    };
  }

  std::optional<ResultRelation> projectedRelation;

  switch (body.relation.evidence) {
  case ResultRelationEvidenceKind::None:
    return ResultReduction{
        ResultReductionKind::KnowledgeIncomplete,
        std::nullopt,
    };

  case ResultRelationEvidenceKind::Uniform:
    if (body.relation.coverage !=
            ResultAnalysisCoverage::Complete ||
        !body.relation.witness.has_value()) {
      return ResultReduction{
          ResultReductionKind::KnowledgeIncomplete,
          std::nullopt,
      };
    }

    projectedRelation =
        body.relation.witness;
    break;

  case ResultRelationEvidenceKind::ProvenNonUniform:
    // Different precise relations have already been observed.
    // Future paths cannot restore one uniform precise relation.
    projectedRelation =
        ResultRelation::unspecified();
    break;
  }

  if (!projectedRelation.has_value()) {
    return ResultReduction{
        ResultReductionKind::InvalidInput,
        std::nullopt,
    };
  }

  return ResultReduction{
      ResultReductionKind::Projectable,
      ResultContract{
          *body.ownership.witness,
          *projectedRelation,
      },
  };
}

} // namespace contract_projection_result_detail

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

  const auto reducedResult =
      contract_projection_result_detail::
          reduceResultBodySummary(
              input.body.result,
              input.body.parameters.size());

  switch (reducedResult.kind) {
  case contract_projection_result_detail::
      ResultReductionKind::InvalidInput:
    return ContractProjectionFailure{
        ContractProjectionFailureKind::
            InvalidInput,
        std::nullopt,
    };

  case contract_projection_result_detail::
      ResultReductionKind::NotRepresentable:
    return ContractProjectionFailure{
        ContractProjectionFailureKind::
            NotRepresentable,
        std::nullopt,
    };

  case contract_projection_result_detail::
      ResultReductionKind::KnowledgeIncomplete:
  case contract_projection_result_detail::
      ResultReductionKind::Projectable:
    break;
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

  if (reducedResult.kind !=
          contract_projection_result_detail::
              ResultReductionKind::Projectable ||
      !reducedResult.result.has_value()) {
    // Projection readiness and result reduction must agree.
    // If readiness reached this point while the result is still not
    // projectable, the projection pipeline itself is inconsistent.
    return ContractProjectionFailure{
        ContractProjectionFailureKind::
            InvalidInput,
        std::nullopt,
    };
  }

  const ResultContract result =
      *reducedResult.result;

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

  // KnowledgeReady guarantees the completion fact is present.  An unknown
  // completion therefore cannot reach this point and can never silently
  // become NormalOnly.
  const auto completion =
      *input.completion.value();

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
          completion,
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
