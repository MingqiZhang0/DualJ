#ifndef DUALJ_SEMANTICS_CONTRACTPROJECTIONREADINESS_H
#define DUALJ_SEMANTICS_CONTRACTPROJECTIONREADINESS_H

#include "DualJ/Semantics/FunctionBodySummary.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace dualj::semantics {

// Function-boundary facts are deliberately separate from body-analysis facts.
//
// In particular, ordinary borrowed parameter passing versus Consume-like
// ownership transfer must come from function-boundary/signature semantics,
// never from type-semantics assignment mode (builtinTypeSemantics()).
struct ParameterBoundarySummary {
  ContractParameterIndex parameter;
  AnalysisFact<BoundaryOwnership> ownership;
};

struct FunctionContractProjectionInputView {
  std::span<const ParameterBoundarySummary>
      boundaryParameters;

  FunctionBodySummaryView body;

  // CallableCompletion is a proven semantic promise, not a default.  The
  // projection input must carry explicit completion evidence; without it the
  // projection is knowledge-incomplete rather than NormalOnly.
  AnalysisFact<CallableCompletion> completion;
};

enum class ContractProjectionKnowledgeGapKind
    : std::uint8_t {
  ParameterBoundaryOwnership,
  ParameterAccess,
  ParameterShape,
  ParameterStorage,

  ResultOwnership,
  ResultRelation,

  LifetimeDependencies,
  CapabilityRetentions,
  CallableUses,

  Io,
  Panic,
  Numerics,

  Completion,
};

struct ContractProjectionKnowledgeGap {
  ContractProjectionKnowledgeGapKind kind;

  // Present only for parameter-local gaps.
  std::optional<ContractParameterIndex> parameter;

  friend constexpr bool operator==(
      const ContractProjectionKnowledgeGap&,
      const ContractProjectionKnowledgeGap&) = default;
};

namespace contract_projection_readiness_detail {

[[nodiscard]] constexpr bool
isKnownContractValue(BoundaryOwnership value) {
  switch (value) {
  case BoundaryOwnership::CallerRetains:
  case BoundaryOwnership::OwnershipTransferred:
    return true;
  }

  return false;
}

[[nodiscard]] constexpr bool
isKnownContractValue(AccessPermission value) {
  switch (value) {
  case AccessPermission::Read:
  case AccessPermission::Mutate:
    return true;
  }

  return false;
}

[[nodiscard]] constexpr bool
isKnownContractValue(ShapePermission value) {
  switch (value) {
  case ShapePermission::ShapeStable:
  case ShapePermission::MayChangeShape:
    return true;
  }

  return false;
}

[[nodiscard]] constexpr bool
isKnownContractValue(StoragePermission value) {
  switch (value) {
  case StoragePermission::StorageStable:
  case StoragePermission::MayReplaceStorage:
    return true;
  }

  return false;
}

[[nodiscard]] constexpr bool
isKnownContractValue(ResultOwnership value) {
  switch (value) {
  case ResultOwnership::Owned:
  case ResultOwnership::Borrowed:
    return true;
  }

  return false;
}

[[nodiscard]] constexpr bool
isKnownContractValue(IoPermission value) {
  switch (value) {
  case IoPermission::NoIO:
  case IoPermission::MayIO:
    return true;
  }

  return false;
}

[[nodiscard]] constexpr bool
isKnownContractValue(PanicPermission value) {
  switch (value) {
  case PanicPermission::NoPanic:
  case PanicPermission::MayPanic:
    return true;
  }

  return false;
}

[[nodiscard]] constexpr bool
isKnownContractValue(NumericContract value) {
  switch (value) {
  case NumericContract::Strict:
    return true;
  }

  return false;
}

[[nodiscard]] constexpr bool
isKnownContractValue(CallableCompletion value) {
  switch (value) {
  case CallableCompletion::NormalOnly:
  case CallableCompletion::MayDiverge:
  case CallableCompletion::AlwaysDiverges:
    return true;
  }

  return false;
}

template <typename T>
[[nodiscard]] constexpr bool
isKnownAnalysisFactValueWellFormed(
    const AnalysisFact<T>& fact) {
  if (!fact.isKnown())
    return true;

  if (!fact.value().has_value())
    return false;

  return isKnownContractValue(
      *fact.value());
}

[[nodiscard]] constexpr bool
selectGap(
    std::size_t& current,
    std::size_t requested) {
  if (current == requested)
    return true;

  ++current;
  return false;
}

} // namespace contract_projection_readiness_detail

[[nodiscard]] constexpr bool
isFunctionContractProjectionInputWellFormed(
    const FunctionContractProjectionInputView& input) {
  if (!isFunctionBodySummaryWellFormed(
          input.body))
    return false;

  if (input.boundaryParameters.size() !=
      input.body.parameters.size())
    return false;

  for (std::size_t i = 0;
       i < input.boundaryParameters.size();
       ++i) {
    const auto& boundary =
        input.boundaryParameters[i];

    const auto& bodyParameter =
        input.body.parameters[i];

    if (boundary.parameter.value() != i)
      return false;

    if (boundary.parameter !=
        bodyParameter.parameter)
      return false;

    if (!contract_projection_readiness_detail::
            isKnownAnalysisFactValueWellFormed(
                boundary.ownership))
      return false;

    if (!contract_projection_readiness_detail::
            isKnownAnalysisFactValueWellFormed(
                bodyParameter.access))
      return false;

    if (!contract_projection_readiness_detail::
            isKnownAnalysisFactValueWellFormed(
                bodyParameter.shape))
      return false;

    if (!contract_projection_readiness_detail::
            isKnownAnalysisFactValueWellFormed(
                bodyParameter.storage))
      return false;
  }

  if (!isResultOwnershipAnalysisWellFormed(
          input.body.result.ownership))
    return false;

  if (!isResultRelationAnalysisWellFormed(
          input.body.result.relation,
          input.body.parameters.size()))
    return false;

  if (!contract_projection_readiness_detail::
          isKnownAnalysisFactValueWellFormed(
              input.body.observable.io))
    return false;

  if (!contract_projection_readiness_detail::
          isKnownAnalysisFactValueWellFormed(
              input.body.observable.panic))
    return false;

  if (!contract_projection_readiness_detail::
          isKnownAnalysisFactValueWellFormed(
              input.body.observable.numerics))
    return false;

  if (!contract_projection_readiness_detail::
          isKnownAnalysisFactValueWellFormed(
              input.completion))
    return false;

  return true;
}

// Knowledge-gap order is deterministic:
//
//   each parameter, in positional order:
//     boundary ownership,
//     access if CallerRetains,
//     shape,
//     storage
//
//   then result ownership/relation,
//   then set-like facts,
//   then observable semantics,
//   then completion.
//
// If boundary ownership is Unknown, ParameterAccess is intentionally not
// reported yet because whether caller-visible retained access is required
// depends on that ownership fact.
[[nodiscard]] constexpr
std::optional<ContractProjectionKnowledgeGap>
contractProjectionKnowledgeGapAt(
    const FunctionContractProjectionInputView& input,
    std::size_t requestedIndex) {
  if (!isFunctionContractProjectionInputWellFormed(
          input))
    return std::nullopt;

  std::size_t current = 0;

  for (std::size_t i = 0;
       i < input.body.parameters.size();
       ++i) {
    const auto& boundary =
        input.boundaryParameters[i];

    const auto& parameter =
        input.body.parameters[i];

    if (!boundary.ownership.isKnown()) {
      if (contract_projection_readiness_detail::
              selectGap(
                  current,
                  requestedIndex)) {
        return ContractProjectionKnowledgeGap{
            ContractProjectionKnowledgeGapKind::
                ParameterBoundaryOwnership,
            parameter.parameter,
        };
      }
    } else {
      const auto ownership =
          *boundary.ownership.value();

      if (ownership ==
              BoundaryOwnership::CallerRetains &&
          !parameter.access.isKnown()) {
        if (contract_projection_readiness_detail::
                selectGap(
                    current,
                    requestedIndex)) {
          return ContractProjectionKnowledgeGap{
              ContractProjectionKnowledgeGapKind::
                  ParameterAccess,
              parameter.parameter,
          };
        }
      }
    }

    if (!parameter.shape.isKnown()) {
      if (contract_projection_readiness_detail::
              selectGap(
                  current,
                  requestedIndex)) {
        return ContractProjectionKnowledgeGap{
            ContractProjectionKnowledgeGapKind::
                ParameterShape,
            parameter.parameter,
        };
      }
    }

    if (!parameter.storage.isKnown()) {
      if (contract_projection_readiness_detail::
              selectGap(
                  current,
                  requestedIndex)) {
        return ContractProjectionKnowledgeGap{
            ContractProjectionKnowledgeGapKind::
                ParameterStorage,
            parameter.parameter,
        };
      }
    }
  }

  if (!isResultOwnershipAnalysisConclusive(
          input.body.result.ownership)) {
    if (contract_projection_readiness_detail::
            selectGap(
                current,
                requestedIndex)) {
      return ContractProjectionKnowledgeGap{
          ContractProjectionKnowledgeGapKind::
              ResultOwnership,
          std::nullopt,
      };
    }
  }

  if (!isResultRelationAnalysisConclusive(
          input.body.result.relation,
          input.body.parameters.size())) {
    if (contract_projection_readiness_detail::
            selectGap(
                current,
                requestedIndex)) {
      return ContractProjectionKnowledgeGap{
          ContractProjectionKnowledgeGapKind::
              ResultRelation,
          std::nullopt,
      };
    }
  }

  if (!input.body.lifetimeDependencies.isKnown()) {
    if (contract_projection_readiness_detail::
            selectGap(
                current,
                requestedIndex)) {
      return ContractProjectionKnowledgeGap{
          ContractProjectionKnowledgeGapKind::
              LifetimeDependencies,
          std::nullopt,
      };
    }
  }

  if (!input.body.capabilityRetentions.isKnown()) {
    if (contract_projection_readiness_detail::
            selectGap(
                current,
                requestedIndex)) {
      return ContractProjectionKnowledgeGap{
          ContractProjectionKnowledgeGapKind::
              CapabilityRetentions,
          std::nullopt,
      };
    }
  }

  if (!input.body.callableUses.isKnown()) {
    if (contract_projection_readiness_detail::
            selectGap(
                current,
                requestedIndex)) {
      return ContractProjectionKnowledgeGap{
          ContractProjectionKnowledgeGapKind::
              CallableUses,
          std::nullopt,
      };
    }
  }

  if (!input.body.observable.io.isKnown()) {
    if (contract_projection_readiness_detail::
            selectGap(
                current,
                requestedIndex)) {
      return ContractProjectionKnowledgeGap{
          ContractProjectionKnowledgeGapKind::Io,
          std::nullopt,
      };
    }
  }

  if (!input.body.observable.panic.isKnown()) {
    if (contract_projection_readiness_detail::
            selectGap(
                current,
                requestedIndex)) {
      return ContractProjectionKnowledgeGap{
          ContractProjectionKnowledgeGapKind::Panic,
          std::nullopt,
      };
    }
  }

  if (!input.body.observable.numerics.isKnown()) {
    if (contract_projection_readiness_detail::
            selectGap(
                current,
                requestedIndex)) {
      return ContractProjectionKnowledgeGap{
          ContractProjectionKnowledgeGapKind::
              Numerics,
          std::nullopt,
      };
    }
  }

  if (!input.completion.isKnown()) {
    if (contract_projection_readiness_detail::
            selectGap(
                current,
                requestedIndex)) {
      return ContractProjectionKnowledgeGap{
          ContractProjectionKnowledgeGapKind::
              Completion,
          std::nullopt,
      };
    }
  }

  return std::nullopt;
}

[[nodiscard]] constexpr
std::optional<std::size_t>
countContractProjectionKnowledgeGaps(
    const FunctionContractProjectionInputView& input) {
  if (!isFunctionContractProjectionInputWellFormed(
          input))
    return std::nullopt;

  std::size_t count = 0;

  while (contractProjectionKnowledgeGapAt(
             input,
             count)
             .has_value()) {
    ++count;
  }

  return count;
}

[[nodiscard]] constexpr
std::optional<bool>
isFunctionContractProjectionKnowledgeReady(
    const FunctionContractProjectionInputView& input) {
  const auto count =
      countContractProjectionKnowledgeGaps(
          input);

  if (!count.has_value())
    return std::nullopt;

  return *count == 0;
}

} // namespace dualj::semantics

#endif // DUALJ_SEMANTICS_CONTRACTPROJECTIONREADINESS_H
