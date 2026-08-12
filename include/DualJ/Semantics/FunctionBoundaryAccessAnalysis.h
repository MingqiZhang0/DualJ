#ifndef DUALJ_SEMANTICS_FUNCTIONBOUNDARYACCESSANALYSIS_H
#define DUALJ_SEMANTICS_FUNCTIONBOUNDARYACCESSANALYSIS_H

#include "DualJ/Semantics/ContractProjectionReadiness.h"
#include "DualJ/Semantics/FunctionBoundaryAnalysis.h"
#include "DualJ/Semantics/ParameterAccessAnalysis.h"

#include <cstddef>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace dualj::semantics {

// Owning partial function-contract analysis.
//
// This object intentionally owns only facts for which C.2-C.8 currently have
// semantic authority:
//
//   - function-boundary ownership,
//   - caller-visible parameter access.
//
// Every other FunctionBodySummary axis remains analysis Unknown.
//
// It is therefore a valid projection INPUT, but is not expected to be
// projection-knowledge-ready yet.
class FunctionBoundaryAccessAnalysis {
public:
  FunctionBoundaryAccessAnalysis(
      std::vector<ParameterBoundarySummary> boundaryParameters,
      std::vector<ParameterBodySummary> bodyParameters)
      : boundaryParameters_(
            std::move(boundaryParameters)),
        bodyParameters_(
            std::move(bodyParameters)) {}

  [[nodiscard]]
  std::span<const ParameterBoundarySummary>
  boundaryParameters() const {
    return std::span<
        const ParameterBoundarySummary>{
        boundaryParameters_};
  }

  [[nodiscard]]
  std::span<const ParameterBodySummary>
  bodyParameters() const {
    return std::span<
        const ParameterBodySummary>{
        bodyParameters_};
  }

  [[nodiscard]]
  FunctionBodySummaryView
  bodySummary() const {
    return FunctionBodySummaryView{
        std::span<const ParameterBodySummary>{
            bodyParameters_},
        ResultBodySummary{
            ResultOwnershipAnalysis::unknown(),
            ResultRelationAnalysis::unknown(),
        },
        AnalysisSetView<LifetimeDependency>::unknown(),
        AnalysisSetView<CapabilityRetention>::unknown(),
        AnalysisSetView<CallableUseContract>::unknown(),
        ObservableBodySummary{
            AnalysisFact<IoPermission>::unknown(),
            AnalysisFact<PanicPermission>::unknown(),
            AnalysisFact<NumericContract>::unknown(),
        },
    };
  }

  [[nodiscard]]
  FunctionContractProjectionInputView
  projectionInput() const {
    return FunctionContractProjectionInputView{
        std::span<const ParameterBoundarySummary>{
            boundaryParameters_},
        bodySummary(),
        // Boundary-access analysis has no completion/divergence evidence.
        // Unknown here keeps projection knowledge-incomplete instead of
        // inventing a NormalOnly promise.
        AnalysisFact<CallableCompletion>::unknown(),
    };
  }

private:
  std::vector<ParameterBoundarySummary>
      boundaryParameters_;

  std::vector<ParameterBodySummary>
      bodyParameters_;
};

// Produce the currently-supported partial contract-analysis snapshot.
//
// Borrow parameters:
//   Access evidence is caller-visible and therefore contributes to the
//   ParameterBodySummary access fact.
//
// Consume parameters:
//   caller ownership has already crossed the function boundary, so there is
//   no caller-retained access permission to project. Their access analysis
//   fact remains Unknown.
//
// A positive *caller-visible* mutation observation on a Consume parameter is
// contradictory input and is rejected.
[[nodiscard]]
inline std::optional<FunctionBoundaryAccessAnalysis>
analyzeFunctionBoundaryAccess(
    const FunctionSignatureSemanticView& signature,
    std::span<const ParameterAccessEvidence>
        accessEvidence) {
  if (!isFunctionSignatureSemanticWellFormed(
          signature))
    return std::nullopt;

  if (accessEvidence.size() !=
      signature.parameters.size())
    return std::nullopt;

  const auto boundary =
      analyzeFunctionBoundary(
          signature);

  if (!boundary.has_value())
    return std::nullopt;

  std::vector<ParameterBoundarySummary>
      boundaryParameters{
          boundary->parameters().begin(),
          boundary->parameters().end()};

  std::vector<ParameterBodySummary>
      bodyParameters;

  bodyParameters.reserve(
      signature.parameters.size());

  for (std::size_t i = 0;
       i < signature.parameters.size();
       ++i) {
    const auto& semanticParameter =
        signature.parameters[i];

    const auto access =
        analyzeParameterAccess(
            accessEvidence[i]);

    if (!access.has_value())
      return std::nullopt;

    AnalysisFact<AccessPermission>
        projectedAccess =
            AnalysisFact<AccessPermission>::unknown();

    switch (semanticParameter.entryDisposition) {
    case FunctionParameterEntryDisposition::Borrow:
      projectedAccess = *access;
      break;

    case FunctionParameterEntryDisposition::Consume:
      if (accessEvidence[i]
              .callerVisibleMutationObserved)
        return std::nullopt;

      // Consume has no caller-retained access axis.
      // Do not manufacture Read/Mutate from owned-body behavior.
      break;
    }

    bodyParameters.push_back(
        ParameterBodySummary{
            ContractParameterIndex{
                semanticParameter.parameter.value()},
            projectedAccess,
            AnalysisFact<ShapePermission>::unknown(),
            AnalysisFact<StoragePermission>::unknown(),
        });
  }

  FunctionBoundaryAccessAnalysis result{
      std::move(boundaryParameters),
      std::move(bodyParameters)};

  if (!isFunctionContractProjectionInputWellFormed(
          result.projectionInput()))
    return std::nullopt;

  return result;
}

[[nodiscard]]
inline std::optional<FunctionBoundaryAccessAnalysis>
analyzeFunctionBoundaryAccess(
    const FunctionSignatureSemantic& signature,
    std::span<const ParameterAccessEvidence>
        accessEvidence) {
  return analyzeFunctionBoundaryAccess(
      signature.view(),
      accessEvidence);
}

} // namespace dualj::semantics

#endif // DUALJ_SEMANTICS_FUNCTIONBOUNDARYACCESSANALYSIS_H
