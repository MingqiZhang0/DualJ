#ifndef DUALJ_SEMANTICS_FUNCTIONNUMERICCONTRACTCOMPOSITION_H
#define DUALJ_SEMANTICS_FUNCTIONNUMERICCONTRACTCOMPOSITION_H

#include "DualJ/Semantics/ContractProjectionReadiness.h"
#include "DualJ/Semantics/FunctionBoundaryAccessAnalysis.h"
#include "DualJ/Semantics/NumericContractAnalysis.h"

#include <optional>

namespace dualj::semantics {

// Compose independently-authoritative function analysis facts.
//
// FunctionBoundaryAccessAnalysis deliberately remains responsible only for
// function-boundary ownership and caller-visible parameter access.
//
// NumericSemanticMode is supplied explicitly by the language/source semantic
// authority and is projected through NumericContractAnalysis.
//
// The returned projection-input view borrows parameter storage from
// `analysis`; the caller must therefore keep `analysis` alive while using
// the returned view.
//
// This layer does not infer or attach ContractOrigin metadata.
[[nodiscard]]
inline std::optional<FunctionContractProjectionInputView>
composeFunctionContractProjectionInputWithNumericSemanticMode(
    const FunctionBoundaryAccessAnalysis& analysis,
    NumericSemanticMode numericMode) {
  const auto numericContract =
      analyzeNumericContractFromSemanticMode(
          numericMode);

  if (!numericContract.has_value())
    return std::nullopt;

  auto body =
      analysis.bodySummary();

  body.observable.numerics =
      *numericContract;

  FunctionContractProjectionInputView input{
      analysis.boundaryParameters(),
      body,
      // This composition layer contributes no completion evidence.
      AnalysisFact<CallableCompletion>::unknown(),
  };

  if (!isFunctionContractProjectionInputWellFormed(
          input))
    return std::nullopt;

  return input;
}

} // namespace dualj::semantics

#endif // DUALJ_SEMANTICS_FUNCTIONNUMERICCONTRACTCOMPOSITION_H
