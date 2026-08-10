#include "DualJ/Semantics/FunctionNumericContractComposition.h"

#include <array>
#include <cstdlib>
#include <span>

using namespace dualj::semantics;

namespace {

constexpr std::array<
    FunctionParameterSemantic,
    3>
    parameters{
        FunctionParameterSemantic{
            FunctionParameterIndex{0},
            MvmTypeKind::VectorFloat64,
            FunctionParameterEntryDisposition::Borrow,
        },
        FunctionParameterSemantic{
            FunctionParameterIndex{1},
            MvmTypeKind::VectorFloat64,
            FunctionParameterEntryDisposition::Consume,
        },
        FunctionParameterSemantic{
            FunctionParameterIndex{2},
            MvmTypeKind::Float64,
            FunctionParameterEntryDisposition::Borrow,
        },
    };

constexpr FunctionSignatureSemanticView
    signature{
        std::span<
            const FunctionParameterSemantic>{
            parameters},
    };

bool strictCompositionHolds() {
  const std::array<ParameterAccessEvidence, 3>
      evidence{
          ParameterAccessEvidence{
              ParameterAccessCoverage::Complete,
              false,
          },
          ParameterAccessEvidence{
              ParameterAccessCoverage::Incomplete,
              false,
          },
          ParameterAccessEvidence{
              ParameterAccessCoverage::Complete,
              false,
          },
      };

  const auto base =
      analyzeFunctionBoundaryAccess(
          signature,
          std::span<
              const ParameterAccessEvidence>{
              evidence});

  if (!base.has_value())
    return false;

  // C.8 remains a genuinely partial producer with no numeric authority.
  const auto baseBody =
      base->bodySummary();

  if (baseBody.observable.numerics.isKnown() ||
      baseBody.observable.numerics
          .value().has_value())
    return false;

  const auto baseInput =
      base->projectionInput();

  const auto baseGaps =
      countContractProjectionKnowledgeGaps(
          baseInput);

  if (!baseGaps.has_value() ||
      *baseGaps == 0)
    return false;

  const auto composed =
      composeFunctionContractProjectionInputWithNumericSemanticMode(
          *base,
          NumericSemanticMode::Strict);

  if (!composed.has_value())
    return false;

  if (!isFunctionContractProjectionInputWellFormed(
          *composed))
    return false;

  const auto& numeric =
      composed->body.observable.numerics;

  if (!numeric.isKnown() ||
      !numeric.value().has_value() ||
      *numeric.value() !=
          NumericContract::Strict)
    return false;

  // Composition must not invent any unrelated body fact.
  if (composed->body.result.ownership != ResultOwnershipAnalysis::unknown() ||
      composed->body.result.relation != ResultRelationAnalysis::unknown() ||
      composed->body.lifetimeDependencies.isKnown() ||
      composed->body.capabilityRetentions.isKnown() ||
      composed->body.callableUses.isKnown() ||
      composed->body.observable.io.isKnown() ||
      composed->body.observable.panic.isKnown())
    return false;

  for (const auto& parameter :
       composed->body.parameters) {
    if (parameter.shape.isKnown() ||
        parameter.storage.isKnown())
      return false;
  }

  // Adding one proven numeric axis must remove exactly one readiness gap.
  const auto composedGaps =
      countContractProjectionKnowledgeGaps(
          *composed);

  if (!composedGaps.has_value() ||
      *baseGaps !=
          *composedGaps + 1)
    return false;

  // Numeric knowledge alone is intentionally insufficient for full CCIR.
  const auto ready =
      isFunctionContractProjectionKnowledgeReady(
          *composed);

  if (!ready.has_value() ||
      *ready)
    return false;

  // Composition is non-mutating: the underlying C.8 analysis still has no
  // numeric authority after the derived view is created.
  const auto baseBodyAfter =
      base->bodySummary();

  return !baseBodyAfter
              .observable.numerics
              .isKnown() &&
         !baseBodyAfter
              .observable.numerics
              .value().has_value();
}

bool invalidNumericModeIsRejected() {
  const std::array<ParameterAccessEvidence, 3>
      evidence{
          ParameterAccessEvidence{
              ParameterAccessCoverage::Complete,
              false,
          },
          ParameterAccessEvidence{
              ParameterAccessCoverage::Incomplete,
              false,
          },
          ParameterAccessEvidence{
              ParameterAccessCoverage::Complete,
              false,
          },
      };

  const auto base =
      analyzeFunctionBoundaryAccess(
          signature,
          std::span<
              const ParameterAccessEvidence>{
              evidence});

  if (!base.has_value())
    return false;

  return !composeFunctionContractProjectionInputWithNumericSemanticMode(
              *base,
              static_cast<NumericSemanticMode>(
                  0xff))
              .has_value();
}

struct FunctionNumericCompositionRuntimeGuard {
  FunctionNumericCompositionRuntimeGuard() {
    if (!strictCompositionHolds() ||
        !invalidNumericModeIsRejected())
      std::abort();
  }
};

const FunctionNumericCompositionRuntimeGuard
    functionNumericCompositionRuntimeGuard{};

} // namespace
