#include "DualJ/Semantics/CallerVisibleParameterAttribution.h"

#include <array>
#include <cstdlib>
#include <span>
#include <vector>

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
            MvmTypeKind::VectorFloat64,
            FunctionParameterEntryDisposition::Borrow,
        },
    };

constexpr FunctionSignatureSemanticView
    signature{
        std::span<
            const FunctionParameterSemantic>{
            parameters},
    };

bool directRootTestsHold() {
  const auto borrowed0 =
      callerVisibleRootsForFunctionParameter(
          signature,
          0);

  if (!borrowed0.has_value() ||
      !borrowed0->isKnown() ||
      borrowed0->roots().size() != 1 ||
      borrowed0->roots()[0] !=
          FunctionParameterIndex{0})
    return false;

  const auto consumed1 =
      callerVisibleRootsForFunctionParameter(
          signature,
          1);

  if (!consumed1.has_value() ||
      !consumed1->isKnown() ||
      !consumed1->roots().empty())
    return false;

  const auto borrowed2 =
      callerVisibleRootsForFunctionParameter(
          signature,
          2);

  if (!borrowed2.has_value() ||
      !borrowed2->isKnown() ||
      borrowed2->roots().size() != 1 ||
      borrowed2->roots()[0] !=
          FunctionParameterIndex{2})
    return false;

  return true;
}

bool joinAndPropagationTestsHold() {
  const auto root0 =
      *callerVisibleRootsForFunctionParameter(
          signature,
          0);

  const auto root2 =
      *callerVisibleRootsForFunctionParameter(
          signature,
          2);

  const auto propagated =
      propagateCallerVisibleParameterRoots(
          root0);

  if (!propagated.isKnown() ||
      propagated.roots().size() != 1 ||
      propagated.roots()[0] !=
          FunctionParameterIndex{0})
    return false;

  const auto joined =
      joinCallerVisibleParameterRoots(
          root2,
          root0);

  if (!joined.isKnown() ||
      joined.roots().size() != 2 ||
      joined.roots()[0] !=
          FunctionParameterIndex{0} ||
      joined.roots()[1] !=
          FunctionParameterIndex{2})
    return false;

  const auto duplicateJoin =
      joinCallerVisibleParameterRoots(
          root0,
          root0);

  if (!duplicateJoin.isKnown() ||
      duplicateJoin.roots().size() != 1)
    return false;

  const auto unknownJoin =
      joinCallerVisibleParameterRoots(
          CallerVisibleParameterRoots::unknown(),
          root0);

  return !unknownJoin.isKnown();
}

bool knownMutationAttributionTestsHold() {
  const std::array<ParameterAccessEvidence, 3>
      before{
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
      *callerVisibleRootsForFunctionParameter(
          signature,
          0);

  const auto after =
      attributeCallerVisibleMutation(
          signature,
          root0,
          std::span<
              const ParameterAccessEvidence>{
              before});

  if (!after.has_value())
    return false;

  const auto p0 =
      analyzeParameterAccess(
          (*after)[0]);

  const auto p1 =
      analyzeParameterAccess(
          (*after)[1]);

  const auto p2 =
      analyzeParameterAccess(
          (*after)[2]);

  if (!p0.has_value() ||
      !p0->isKnown() ||
      !p0->value().has_value() ||
      *p0->value() !=
          AccessPermission::Mutate)
    return false;

  if (!p1.has_value() ||
      p1->isKnown())
    return false;

  if (!p2.has_value() ||
      !p2->isKnown() ||
      !p2->value().has_value() ||
      *p2->value() !=
          AccessPermission::Read)
    return false;

  return true;
}

bool independentMutationTestsHold() {
  const std::array<ParameterAccessEvidence, 3>
      before{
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

  const auto after =
      attributeCallerVisibleMutation(
          signature,
          callerVisibleRootsForIndependentValue(),
          std::span<
              const ParameterAccessEvidence>{
              before});

  if (!after.has_value())
    return false;

  return *after ==
      std::vector<ParameterAccessEvidence>{
          before.begin(),
          before.end()};
}

bool unknownMutationTestsHold() {
  const std::array<ParameterAccessEvidence, 3>
      before{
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
              true,
          },
      };

  const auto after =
      attributeCallerVisibleMutation(
          signature,
          CallerVisibleParameterRoots::unknown(),
          std::span<
              const ParameterAccessEvidence>{
              before});

  if (!after.has_value())
    return false;

  // Borrow parameters lose completeness because the target root is unknown.
  if ((*after)[0].coverage !=
          ParameterAccessCoverage::Incomplete ||
      (*after)[2].coverage !=
          ParameterAccessCoverage::Incomplete)
    return false;

  // Consume parameter is not a caller-visible access root.
  if ((*after)[1] != before[1])
    return false;

  // Existing positive mutation evidence survives loss of coverage.
  const auto p2 =
      analyzeParameterAccess(
          (*after)[2]);

  return p2.has_value() &&
         p2->isKnown() &&
         p2->value().has_value() &&
         *p2->value() ==
             AccessPermission::Mutate;
}

bool invalidRootTestsHold() {
  const std::array<ParameterAccessEvidence, 3>
      before{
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

  // Parameter 1 is Consume, so it cannot be a caller-visible retained root.
  const auto consumedRoot =
      CallerVisibleParameterRoots::known(
          std::vector<FunctionParameterIndex>{
              FunctionParameterIndex{1}});

  if (attributeCallerVisibleMutation(
          signature,
          consumedRoot,
          std::span<
              const ParameterAccessEvidence>{
              before})
          .has_value())
    return false;

  const auto outOfRangeRoot =
      CallerVisibleParameterRoots::known(
          std::vector<FunctionParameterIndex>{
              FunctionParameterIndex{99}});

  return !attributeCallerVisibleMutation(
              signature,
              outOfRangeRoot,
              std::span<
                  const ParameterAccessEvidence>{
                  before})
              .has_value();
}

struct AttributionRuntimeGuard {
  AttributionRuntimeGuard() {
    if (!directRootTestsHold() ||
        !joinAndPropagationTestsHold() ||
        !knownMutationAttributionTestsHold() ||
        !independentMutationTestsHold() ||
        !unknownMutationTestsHold() ||
        !invalidRootTestsHold())
      std::abort();
  }
};

const AttributionRuntimeGuard
    attributionRuntimeGuard{};

} // namespace
