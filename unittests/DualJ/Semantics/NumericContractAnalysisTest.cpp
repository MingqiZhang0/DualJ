#include "DualJ/Semantics/NumericContractAnalysis.h"

#include <cstdlib>

using namespace dualj::semantics;

namespace {

constexpr auto strictFact =
    analyzeNumericContractFromSemanticMode(
        NumericSemanticMode::Strict);

static_assert(
    isNumericSemanticModeWellFormed(
        NumericSemanticMode::Strict));

static_assert(
    strictFact.has_value());

static_assert(
    strictFact->isKnown());

static_assert(
    strictFact->value().has_value());

static_assert(
    *strictFact->value() ==
    NumericContract::Strict);

constexpr auto invalidMode =
    static_cast<NumericSemanticMode>(
        0xff);

static_assert(
    !isNumericSemanticModeWellFormed(
        invalidMode));

constexpr auto invalidFact =
    analyzeNumericContractFromSemanticMode(
        invalidMode);

static_assert(
    !invalidFact.has_value());

bool runtimeNumericAuthorityTestsHold() {
  const auto fact =
      analyzeNumericContractFromSemanticMode(
          NumericSemanticMode::Strict);

  if (!fact.has_value() ||
      !fact->isKnown() ||
      !fact->value().has_value())
    return false;

  if (*fact->value() !=
      NumericContract::Strict)
    return false;

  const auto rejected =
      analyzeNumericContractFromSemanticMode(
          static_cast<NumericSemanticMode>(
              0xff));

  return !rejected.has_value();
}

struct NumericAuthorityRuntimeGuard {
  NumericAuthorityRuntimeGuard() {
    if (!runtimeNumericAuthorityTestsHold())
      std::abort();
  }
};

const NumericAuthorityRuntimeGuard
    numericAuthorityRuntimeGuard{};

} // namespace
