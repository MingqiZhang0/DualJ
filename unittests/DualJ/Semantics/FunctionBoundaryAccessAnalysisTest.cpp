#include "DualJ/Semantics/CallerVisibleParameterAttribution.h"
#include "DualJ/Semantics/FunctionBoundaryAccessAnalysis.h"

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

bool knownAttributionIntegrationHolds() {
  const std::array<ParameterAccessEvidence, 3>
      initial{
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

  const auto root0 =
      callerVisibleRootsForFunctionParameter(
          signature,
          0);

  if (!root0.has_value())
    return false;

  const auto attributed =
      attributeCallerVisibleMutation(
          signature,
          *root0,
          std::span<
              const ParameterAccessEvidence>{
              initial});

  if (!attributed.has_value())
    return false;

  const auto analysis =
      analyzeFunctionBoundaryAccess(
          signature,
          std::span<
              const ParameterAccessEvidence>{
              *attributed});

  if (!analysis.has_value())
    return false;

  const auto boundaries =
      analysis->boundaryParameters();

  if (boundaries.size() != 3)
    return false;

  if (!boundaries[0].ownership.isKnown() ||
      !boundaries[0].ownership.value().has_value() ||
      *boundaries[0].ownership.value() !=
          BoundaryOwnership::CallerRetains)
    return false;

  if (!boundaries[1].ownership.isKnown() ||
      !boundaries[1].ownership.value().has_value() ||
      *boundaries[1].ownership.value() !=
          BoundaryOwnership::OwnershipTransferred)
    return false;

  if (!boundaries[2].ownership.isKnown() ||
      !boundaries[2].ownership.value().has_value() ||
      *boundaries[2].ownership.value() !=
          BoundaryOwnership::CallerRetains)
    return false;

  const auto bodyParameters =
      analysis->bodyParameters();

  if (bodyParameters.size() != 3)
    return false;

  // p0: proven caller-visible mutation.
  if (!bodyParameters[0].access.isKnown() ||
      !bodyParameters[0].access.value().has_value() ||
      *bodyParameters[0].access.value() !=
          AccessPermission::Mutate)
    return false;

  // p1: Consume is a separate ownership axis. Do not manufacture retained
  // Read/Mutate permission for it.
  if (bodyParameters[1].access.isKnown() ||
      bodyParameters[1].access.value().has_value())
    return false;

  // p2: complete coverage and no mutation => Read.
  if (!bodyParameters[2].access.isKnown() ||
      !bodyParameters[2].access.value().has_value() ||
      *bodyParameters[2].access.value() !=
          AccessPermission::Read)
    return false;

  // Shape and storage have no producer yet.
  for (const auto& parameter :
       bodyParameters) {
    if (parameter.shape.isKnown() ||
        parameter.shape.value().has_value() ||
        parameter.storage.isKnown() ||
        parameter.storage.value().has_value())
      return false;
  }

  const auto body =
      analysis->bodySummary();

  if (!isFunctionBodySummaryWellFormed(body))
    return false;

  // All non-access body axes must remain Unknown.
  if (body.result.ownership != ResultOwnershipAnalysis::unknown() ||
      body.result.relation != ResultRelationAnalysis::unknown() ||
      body.lifetimeDependencies.isKnown() ||
      body.capabilityRetentions.isKnown() ||
      body.callableUses.isKnown() ||
      body.observable.io.isKnown() ||
      body.observable.panic.isKnown() ||
      body.observable.numerics.isKnown())
    return false;

  const auto input =
      analysis->projectionInput();

  if (!isFunctionContractProjectionInputWellFormed(
          input))
    return false;

  // The partial input is valid but cannot yet produce a complete CCIR:
  // shape/storage/result/lifetime/effect knowledge is intentionally absent.
  const auto ready =
      isFunctionContractProjectionKnowledgeReady(
          input);

  if (!ready.has_value() ||
      *ready)
    return false;

  return true;
}

bool unknownAttributionIntegrationHolds() {
  const std::array<ParameterAccessEvidence, 3>
      initial{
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

  const auto attributed =
      attributeCallerVisibleMutation(
          signature,
          CallerVisibleParameterRoots::unknown(),
          std::span<
              const ParameterAccessEvidence>{
              initial});

  if (!attributed.has_value())
    return false;

  const auto analysis =
      analyzeFunctionBoundaryAccess(
          signature,
          std::span<
              const ParameterAccessEvidence>{
              *attributed});

  if (!analysis.has_value())
    return false;

  const auto bodyParameters =
      analysis->bodyParameters();

  // Unknown mutation origin destroys completeness for both Borrow roots.
  if (bodyParameters[0].access.isKnown() ||
      bodyParameters[2].access.isKnown())
    return false;

  // Consume remains outside caller-retained access projection as well.
  if (bodyParameters[1].access.isKnown())
    return false;

  const auto ready =
      isFunctionContractProjectionKnowledgeReady(
          analysis->projectionInput());

  return ready.has_value() &&
         !*ready;
}

bool invalidIntegrationInputsAreRejected() {
  const std::array<ParameterAccessEvidence, 2>
      wrongCount{
          ParameterAccessEvidence{
              ParameterAccessCoverage::Complete,
              false,
          },
          ParameterAccessEvidence{
              ParameterAccessCoverage::Complete,
              false,
          },
      };

  if (analyzeFunctionBoundaryAccess(
          signature,
          std::span<
              const ParameterAccessEvidence>{
              wrongCount})
          .has_value())
    return false;

  const std::array<ParameterAccessEvidence, 3>
      malformedCoverage{
          ParameterAccessEvidence{
              static_cast<ParameterAccessCoverage>(
                  0xff),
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

  if (analyzeFunctionBoundaryAccess(
          signature,
          std::span<
              const ParameterAccessEvidence>{
              malformedCoverage})
          .has_value())
    return false;

  // Caller-visible mutation evidence is contradictory for a Consume
  // parameter because Consume is not a caller-retained access root.
  const std::array<ParameterAccessEvidence, 3>
      impossibleConsumeMutation{
          ParameterAccessEvidence{
              ParameterAccessCoverage::Complete,
              false,
          },
          ParameterAccessEvidence{
              ParameterAccessCoverage::Complete,
              true,
          },
          ParameterAccessEvidence{
              ParameterAccessCoverage::Complete,
              false,
          },
      };

  return !analyzeFunctionBoundaryAccess(
              signature,
              std::span<
                  const ParameterAccessEvidence>{
                  impossibleConsumeMutation})
              .has_value();
}

struct BoundaryAccessRuntimeGuard {
  BoundaryAccessRuntimeGuard() {
    if (!knownAttributionIntegrationHolds() ||
        !unknownAttributionIntegrationHolds() ||
        !invalidIntegrationInputsAreRejected())
      std::abort();
  }
};

const BoundaryAccessRuntimeGuard
    boundaryAccessRuntimeGuard{};

} // namespace
