#include "DualJ/Semantics/FunctionBoundaryAnalysis.h"

#include <array>
#include <cstdlib>
#include <vector>
#include <span>
#include <type_traits>

using namespace dualj::semantics;

namespace {

static_assert(
    !std::is_same_v<
        FunctionParameterIndex,
        BindingId>);

static_assert(
    !std::is_same_v<
        FunctionParameterIndex,
        ContractParameterIndex>);

constexpr FunctionParameterSemantic
    borrowedVector{
        FunctionParameterIndex{0},
        MvmTypeKind::VectorFloat64,
        FunctionParameterEntryDisposition::Borrow,
    };

// Critical constitutional regression:
//
// Vector assignment is Move-semantic, but ordinary borrowed function entry
// remains caller-retained. Assignment semantics cannot imply Consume.
static_assert(
    builtinTypeSemantics(BuiltinTypeKind::VectorFloat64)
        .assignmentMode ==
    AssignmentMode::Move);

constexpr auto borrowedVectorBoundary =
    analyzeFunctionParameterBoundary(
        borrowedVector,
        0);

static_assert(
    borrowedVectorBoundary.has_value());

static_assert(
    borrowedVectorBoundary->parameter ==
    ContractParameterIndex{0});

static_assert(
    borrowedVectorBoundary
        ->ownership
        .isKnown());

static_assert(
    *borrowedVectorBoundary
         ->ownership
         .value() ==
    BoundaryOwnership::CallerRetains);

constexpr FunctionParameterSemantic
    consumedVector{
        FunctionParameterIndex{0},
        MvmTypeKind::VectorFloat64,
        FunctionParameterEntryDisposition::Consume,
    };

constexpr auto consumedVectorBoundary =
    analyzeFunctionParameterBoundary(
        consumedVector,
        0);

static_assert(
    consumedVectorBoundary.has_value());

static_assert(
    *consumedVectorBoundary
         ->ownership
         .value() ==
    BoundaryOwnership::OwnershipTransferred);

constexpr std::array<
    FunctionParameterSemantic,
    2>
    validSignatureParameters{
        FunctionParameterSemantic{
            FunctionParameterIndex{0},
            MvmTypeKind::Float64,
            FunctionParameterEntryDisposition::Borrow,
        },
        FunctionParameterSemantic{
            FunctionParameterIndex{1},
            MvmTypeKind::VectorFloat64,
            FunctionParameterEntryDisposition::Consume,
        },
    };

constexpr FunctionSignatureSemanticView
    validSignature{
        std::span<
            const FunctionParameterSemantic>{
            validSignatureParameters},
    };

static_assert(
    isFunctionSignatureSemanticWellFormed(
        validSignature));

constexpr std::array<
    FunctionParameterSemantic,
    1>
    wrongPositionParameters{
        FunctionParameterSemantic{
            FunctionParameterIndex{1},
            MvmTypeKind::Float64,
            FunctionParameterEntryDisposition::Borrow,
        },
    };

constexpr FunctionSignatureSemanticView
    wrongPositionSignature{
        std::span<
            const FunctionParameterSemantic>{
            wrongPositionParameters},
    };

static_assert(
    !isFunctionSignatureSemanticWellFormed(
        wrongPositionSignature));

constexpr FunctionParameterSemantic
    invalidDisposition{
        FunctionParameterIndex{0},
        MvmTypeKind::Float64,
        static_cast<
            FunctionParameterEntryDisposition>(
            0xff),
    };

static_assert(
    !analyzeFunctionParameterBoundary(
         invalidDisposition,
         0)
         .has_value());

constexpr FunctionParameterSemantic
    invalidType{
        FunctionParameterIndex{0},
        static_cast<MvmTypeKind>(0xff),
        FunctionParameterEntryDisposition::Borrow,
    };

static_assert(
    !analyzeFunctionParameterBoundary(
         invalidType,
         0)
         .has_value());

// Expected position is independently checked by the producer.
static_assert(
    !analyzeFunctionParameterBoundary(
         borrowedVector,
         1)
         .has_value());

const FunctionSignatureSemantic
    owningSignature{
        std::vector<FunctionParameterSemantic>{
            FunctionParameterSemantic{
                FunctionParameterIndex{0},
                MvmTypeKind::Float64,
                FunctionParameterEntryDisposition::Borrow,
            },
            FunctionParameterSemantic{
                FunctionParameterIndex{1},
                MvmTypeKind::VectorFloat64,
                FunctionParameterEntryDisposition::Consume,
            },
        },
    };

bool wholeSignatureBoundaryTestsHold() {
  if (!isFunctionSignatureSemanticWellFormed(
          owningSignature.view()))
    return false;

  const auto wholeSignatureBoundary =
      analyzeFunctionBoundary(
          owningSignature);

  if (!wholeSignatureBoundary.has_value())
    return false;

  const auto parameters =
      wholeSignatureBoundary->parameters();

  if (parameters.size() != 2)
    return false;

  if (parameters[0].parameter !=
          ContractParameterIndex{0} ||
      !parameters[0].ownership.isKnown() ||
      !parameters[0].ownership.value().has_value() ||
      *parameters[0].ownership.value() !=
          BoundaryOwnership::CallerRetains)
    return false;

  if (parameters[1].parameter !=
          ContractParameterIndex{1} ||
      !parameters[1].ownership.isKnown() ||
      !parameters[1].ownership.value().has_value() ||
      *parameters[1].ownership.value() !=
          BoundaryOwnership::OwnershipTransferred)
    return false;

  // Whole-signature analysis must preserve the same constitutional
  // separation as single-parameter analysis.
  if (builtinTypeSemantics(BuiltinTypeKind::VectorFloat64)
          .assignmentMode !=
      AssignmentMode::Move)
    return false;

  if (*parameters[0].ownership.value() !=
      BoundaryOwnership::CallerRetains)
    return false;

  return true;
}

const FunctionSignatureSemantic
    invalidOwningSignature{
        std::vector<FunctionParameterSemantic>{
            FunctionParameterSemantic{
                FunctionParameterIndex{1},
                MvmTypeKind::Float64,
                FunctionParameterEntryDisposition::Borrow,
            },
        },
    };

bool invalidWholeSignatureIsRejected() {
  return !analyzeFunctionBoundary(
              invalidOwningSignature)
              .has_value();
}


struct WholeSignatureRuntimeGuard {
  WholeSignatureRuntimeGuard() {
    if (!wholeSignatureBoundaryTestsHold() ||
        !invalidWholeSignatureIsRejected())
      std::abort();
  }
};

const WholeSignatureRuntimeGuard
    wholeSignatureRuntimeGuard{};


} // namespace
