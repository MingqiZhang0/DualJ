#ifndef DUALJ_SEMANTICS_NUMERICCONTRACTANALYSIS_H
#define DUALJ_SEMANTICS_NUMERICCONTRACTANALYSIS_H

#include "DualJ/Semantics/FunctionBodySummary.h"
#include "DualJ/Semantics/NumericSemantics.h"

#include <optional>

namespace dualj::semantics {

// Project an authoritative language numeric semantic mode into analysis
// knowledge suitable for FunctionBodySummary.
//
// This function does not choose a mode. The caller must supply the language
// semantic authority explicitly.
//
// It also does not assign ContractOrigin metadata. Semantic value and
// provenance remain separate layers.
[[nodiscard]]
constexpr std::optional<
    AnalysisFact<NumericContract>>
analyzeNumericContractFromSemanticMode(
    NumericSemanticMode mode) {
  if (!isNumericSemanticModeWellFormed(
          mode))
    return std::nullopt;

  switch (mode) {
  case NumericSemanticMode::Strict:
    return AnalysisFact<NumericContract>::known(
        NumericContract::Strict);
  }

  return std::nullopt;
}

} // namespace dualj::semantics

#endif // DUALJ_SEMANTICS_NUMERICCONTRACTANALYSIS_H
