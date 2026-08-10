#include "DualJ/Semantics/FunctionBoundaryAnalysis.h"
#include "DualJ/Semantics/FunctionSemantics.h"

#include <array>
#include <cstdlib>
#include <span>
#include <vector>

using namespace dualj::semantics;

namespace {

constexpr auto unitResult =
    FunctionResultValueType::unit();

static_assert(
    unitResult.kind ==
    FunctionResultValueTypeKind::Unit);

static_assert(
    !unitResult.mvmType.has_value());

static_assert(
    isFunctionResultValueTypeWellFormed(
        unitResult));

constexpr auto floatResult =
    FunctionResultValueType::mvm(
        MvmTypeKind::Float64);

static_assert(
    floatResult.kind ==
    FunctionResultValueTypeKind::Mvm);

static_assert(
    floatResult.mvmType.has_value());

static_assert(
    *floatResult.mvmType ==
    MvmTypeKind::Float64);

static_assert(
    isFunctionResultValueTypeWellFormed(
        floatResult));

constexpr auto vectorResult =
    FunctionResultValueType::mvm(
        MvmTypeKind::VectorFloat64);

static_assert(
    isFunctionResultValueTypeWellFormed(
        vectorResult));

constexpr auto inferredResult =
    FunctionResultExpectation::infer();

static_assert(
    inferredResult.kind ==
    FunctionResultExpectationKind::Infer);

static_assert(
    !inferredResult.valueType.has_value());

static_assert(
    isFunctionResultExpectationWellFormed(
        inferredResult));

constexpr auto explicitUnit =
    FunctionResultExpectation::explicitType(
        unitResult);

static_assert(
    isFunctionResultExpectationWellFormed(
        explicitUnit));

constexpr auto explicitFloat =
    FunctionResultExpectation::explicitType(
        floatResult);

static_assert(
    isFunctionResultExpectationWellFormed(
        explicitFloat));

constexpr auto explicitVector =
    FunctionResultExpectation::explicitType(
        vectorResult);

static_assert(
    isFunctionResultExpectationWellFormed(
        explicitVector));

constexpr FunctionResultValueType
    invalidValueKind{
        static_cast<
            FunctionResultValueTypeKind>(0xff),
        std::nullopt,
    };

static_assert(
    !isFunctionResultValueTypeWellFormed(
        invalidValueKind));

constexpr FunctionResultValueType
    invalidUnitWithMvmPayload{
        FunctionResultValueTypeKind::Unit,
        MvmTypeKind::Float64,
    };

static_assert(
    !isFunctionResultValueTypeWellFormed(
        invalidUnitWithMvmPayload));

constexpr FunctionResultValueType
    invalidMvmWithoutPayload{
        FunctionResultValueTypeKind::Mvm,
        std::nullopt,
    };

static_assert(
    !isFunctionResultValueTypeWellFormed(
        invalidMvmWithoutPayload));

constexpr auto invalidMvmType =
    FunctionResultValueType::mvm(
        static_cast<MvmTypeKind>(0xff));

static_assert(
    !isFunctionResultValueTypeWellFormed(
        invalidMvmType));

constexpr FunctionResultExpectation
    invalidExpectationKind{
        static_cast<
            FunctionResultExpectationKind>(0xff),
        std::nullopt,
    };

static_assert(
    !isFunctionResultExpectationWellFormed(
        invalidExpectationKind));

constexpr FunctionResultExpectation
    invalidInferWithValue{
        FunctionResultExpectationKind::Infer,
        unitResult,
    };

static_assert(
    !isFunctionResultExpectationWellFormed(
        invalidInferWithValue));

constexpr FunctionResultExpectation
    invalidExplicitWithoutValue{
        FunctionResultExpectationKind::Explicit,
        std::nullopt,
    };

static_assert(
    !isFunctionResultExpectationWellFormed(
        invalidExplicitWithoutValue));

constexpr FunctionResultExpectation
    invalidExplicitMalformedValue{
        FunctionResultExpectationKind::Explicit,
        invalidMvmType,
    };

static_assert(
    !isFunctionResultExpectationWellFormed(
        invalidExplicitMalformedValue));

constexpr std::array<
    FunctionParameterSemantic,
    1>
    parameters{
        FunctionParameterSemantic{
            FunctionParameterIndex{0},
            MvmTypeKind::Float64,
            FunctionParameterEntryDisposition::Borrow,
        },
    };

// Existing one-field aggregate construction must remain valid and mean Infer.
constexpr FunctionSignatureSemanticView
    legacyCompatibleView{
        std::span<
            const FunctionParameterSemantic>{
            parameters},
    };

static_assert(
    legacyCompatibleView.resultExpectation ==
    FunctionResultExpectation::infer());

static_assert(
    isFunctionSignatureSemanticWellFormed(
        legacyCompatibleView));

constexpr FunctionSignatureSemanticView
    explicitUnitView{
        std::span<
            const FunctionParameterSemantic>{
            parameters},
        explicitUnit,
    };

static_assert(
    isFunctionSignatureSemanticWellFormed(
        explicitUnitView));

constexpr FunctionSignatureSemanticView
    invalidExpectationView{
        std::span<
            const FunctionParameterSemantic>{
            parameters},
        invalidExplicitWithoutValue,
    };

static_assert(
    !isFunctionSignatureSemanticWellFormed(
        invalidExpectationView));

constexpr FunctionSignatureSemanticView
    malformedNestedExpectationView{
        std::span<
            const FunctionParameterSemantic>{
            parameters},
        invalidExplicitMalformedValue,
    };

static_assert(
    !isFunctionSignatureSemanticWellFormed(
        malformedNestedExpectationView));

bool owningSignatureResultExpectationTestsHold() {
  const FunctionSignatureSemantic
      inferredSignature{
          std::vector<FunctionParameterSemantic>{
              parameters.begin(),
              parameters.end()},
      };

  if (inferredSignature.resultExpectation() !=
      FunctionResultExpectation::infer())
    return false;

  if (!isFunctionSignatureSemanticWellFormed(
          inferredSignature.view()))
    return false;

  const FunctionSignatureSemantic
      explicitSignature{
          std::vector<FunctionParameterSemantic>{
              parameters.begin(),
              parameters.end()},
          explicitVector,
      };

  if (explicitSignature.resultExpectation() !=
      explicitVector)
    return false;

  if (explicitSignature.view().resultExpectation !=
      explicitVector)
    return false;

  if (!isFunctionSignatureSemanticWellFormed(
          explicitSignature.view()))
    return false;

  // Result expectation is not a parameter-boundary dispatch/access axis.
  // The same parameter semantics must project identically under Infer and
  // Explicit result expectations.
  const auto inferredBoundary =
      analyzeFunctionBoundary(
          inferredSignature);

  const auto explicitBoundary =
      analyzeFunctionBoundary(
          explicitSignature);

  if (!inferredBoundary.has_value() ||
      !explicitBoundary.has_value())
    return false;

  const auto inferredParameters =
      inferredBoundary->parameters();

  const auto explicitParameters =
      explicitBoundary->parameters();

  if (inferredParameters.size() !=
          explicitParameters.size())
    return false;

  for (std::size_t i = 0;
       i < inferredParameters.size();
       ++i) {
    const auto& inferredParameter =
        inferredParameters[i];

    const auto& explicitParameter =
        explicitParameters[i];

    // Compare only the semantic axes owned by
    // FunctionBoundaryAnalysis. Do not require or invent
    // whole-object equality for ParameterBoundarySummary.
    if (inferredParameter.parameter !=
        explicitParameter.parameter)
      return false;

    if (inferredParameter.ownership.isKnown() !=
        explicitParameter.ownership.isKnown())
      return false;

    if (inferredParameter.ownership.value() !=
        explicitParameter.ownership.value())
      return false;
  }

  // A malformed result expectation makes the semantic signature invalid.
  // Function-boundary analysis must reject it rather than silently ignoring
  // the result axis while analyzing parameters.
  if (analyzeFunctionBoundary(
          invalidExpectationView)
          .has_value())
    return false;

  if (analyzeFunctionBoundary(
          malformedNestedExpectationView)
          .has_value())
    return false;

  return true;
}

struct FunctionSemanticsRuntimeGuard {
  FunctionSemanticsRuntimeGuard() {
    if (!owningSignatureResultExpectationTestsHold())
      std::abort();
  }
};

const FunctionSemanticsRuntimeGuard
    functionSemanticsRuntimeGuard{};

} // namespace
