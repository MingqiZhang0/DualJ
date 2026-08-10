#include "DualJ/Semantics/ParameterAccessAnalysis.h"

using namespace dualj::semantics;

namespace {

// Incomplete analysis + no positive mutation evidence must stay Unknown.
constexpr auto incompleteNoMutation =
    analyzeParameterAccess(
        ParameterAccessEvidence{
            ParameterAccessCoverage::Incomplete,
            false,
        });

static_assert(
    incompleteNoMutation.has_value());

static_assert(
    !incompleteNoMutation->isKnown());

static_assert(
    !incompleteNoMutation->value().has_value());

// Complete coverage + no mutation proves the public access ceiling is Read.
//
// No separate NoAccess state is required: an unused parameter is still
// compatible with the Read ceiling.
constexpr auto completeNoMutation =
    analyzeParameterAccess(
        ParameterAccessEvidence{
            ParameterAccessCoverage::Complete,
            false,
        });

static_assert(
    completeNoMutation.has_value());

static_assert(
    completeNoMutation->isKnown());

static_assert(
    completeNoMutation->value().has_value());

static_assert(
    *completeNoMutation->value() ==
    AccessPermission::Read);

// Positive mutation evidence saturates the current access ceiling even when
// the rest of the body has incomplete analysis coverage.
constexpr auto incompleteWithMutation =
    analyzeParameterAccess(
        ParameterAccessEvidence{
            ParameterAccessCoverage::Incomplete,
            true,
        });

static_assert(
    incompleteWithMutation.has_value());

static_assert(
    incompleteWithMutation->isKnown());

static_assert(
    incompleteWithMutation->value().has_value());

static_assert(
    *incompleteWithMutation->value() ==
    AccessPermission::Mutate);

constexpr auto completeWithMutation =
    analyzeParameterAccess(
        ParameterAccessEvidence{
            ParameterAccessCoverage::Complete,
            true,
        });

static_assert(
    completeWithMutation.has_value());

static_assert(
    completeWithMutation->isKnown());

static_assert(
    completeWithMutation->value().has_value());

static_assert(
    *completeWithMutation->value() ==
    AccessPermission::Mutate);

// Malformed analysis state is InvalidInput at the analysis-kernel boundary.
constexpr auto invalidCoverage =
    analyzeParameterAccess(
        ParameterAccessEvidence{
            static_cast<ParameterAccessCoverage>(
                0xff),
            false,
        });

static_assert(
    !invalidCoverage.has_value());

} // namespace
