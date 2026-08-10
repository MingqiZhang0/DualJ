#include "DualJ/Semantics/FunctionBodySummary.h"

#include <array>
#include <span>

using namespace dualj::semantics;

namespace {

constexpr auto unknownAccess =
    AnalysisFact<AccessPermission>::unknown();

constexpr auto knownRead =
    AnalysisFact<AccessPermission>::known(
        AccessPermission::Read);

static_assert(!unknownAccess.isKnown());
static_assert(!unknownAccess.value().has_value());

static_assert(knownRead.isKnown());
static_assert(knownRead.value().has_value());
static_assert(
    *knownRead.value() ==
    AccessPermission::Read);

constexpr std::array<LifetimeDependency, 0>
    noLifetimeDependencies{};

constexpr auto unknownLifetimeSet =
    AnalysisSetView<LifetimeDependency>::unknown();

constexpr auto knownEmptyLifetimeSet =
    AnalysisSetView<LifetimeDependency>::known(
        std::span<const LifetimeDependency>{
            noLifetimeDependencies});

static_assert(!unknownLifetimeSet.isKnown());
static_assert(
    unknownLifetimeSet.values().empty());

static_assert(knownEmptyLifetimeSet.isKnown());
static_assert(
    knownEmptyLifetimeSet.values().empty());

static_assert(
    unknownLifetimeSet.knowledge() !=
    knownEmptyLifetimeSet.knowledge());

constexpr ContractParameterIndex parameter0{0};

constexpr std::array<ParameterBodySummary, 1>
    unknownParameterSummaries{
        ParameterBodySummary{
            parameter0,
            AnalysisFact<AccessPermission>::unknown(),
            AnalysisFact<ShapePermission>::unknown(),
            AnalysisFact<StoragePermission>::unknown(),
        },
    };

constexpr std::array<CapabilityRetention, 0>
    noRetentions{};

constexpr std::array<CallableUseContract, 0>
    noCallableUses{};

constexpr FunctionBodySummaryView
    fullyUnknownSummary{
        std::span<const ParameterBodySummary>{
            unknownParameterSummaries},
        ResultBodySummary{
            AnalysisFact<ResultOwnership>::unknown(),
            AnalysisFact<ResultRelation>::unknown(),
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

// A summary may be perfectly well-formed while still being incomplete.
// "Well formed" is deliberately not "projection ready".
static_assert(
    isFunctionBodySummaryWellFormed(
        fullyUnknownSummary));

constexpr FunctionBodySummaryView
    preciseSameValueSummary{
        std::span<const ParameterBodySummary>{
            unknownParameterSummaries},
        ResultBodySummary{
            AnalysisFact<ResultOwnership>::known(
                ResultOwnership::Owned),
            AnalysisFact<ResultRelation>::known(
                ResultRelation::
                    sameValueInstanceAs(parameter0)),
        },
        AnalysisSetView<LifetimeDependency>::known(
            std::span<const LifetimeDependency>{
                noLifetimeDependencies}),
        AnalysisSetView<CapabilityRetention>::known(
            std::span<const CapabilityRetention>{
                noRetentions}),
        AnalysisSetView<CallableUseContract>::known(
            std::span<const CallableUseContract>{
                noCallableUses}),
        ObservableBodySummary{
            AnalysisFact<IoPermission>::unknown(),
            AnalysisFact<PanicPermission>::unknown(),
            AnalysisFact<NumericContract>::known(
                NumericContract::Strict),
        },
    };

static_assert(
    isFunctionBodySummaryWellFormed(
        preciseSameValueSummary));

constexpr FunctionBodySummaryView
    analysisMustNotUsePublicUnspecified{
        std::span<const ParameterBodySummary>{
            unknownParameterSummaries},
        ResultBodySummary{
            AnalysisFact<ResultOwnership>::unknown(),
            AnalysisFact<ResultRelation>::known(
                ResultRelation::unspecified()),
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

static_assert(
    !isFunctionBodySummaryWellFormed(
        analysisMustNotUsePublicUnspecified));

constexpr ContractParameterIndex parameter1{1};

constexpr FunctionBodySummaryView
    outOfRangeResultRelation{
        std::span<const ParameterBodySummary>{
            unknownParameterSummaries},
        ResultBodySummary{
            AnalysisFact<ResultOwnership>::unknown(),
            AnalysisFact<ResultRelation>::known(
                ResultRelation::
                    viewOf(parameter1)),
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

static_assert(
    !isFunctionBodySummaryWellFormed(
        outOfRangeResultRelation));

constexpr std::array<ParameterBodySummary, 1>
    wrongParameterOrder{
        ParameterBodySummary{
            parameter1,
            AnalysisFact<AccessPermission>::unknown(),
            AnalysisFact<ShapePermission>::unknown(),
            AnalysisFact<StoragePermission>::unknown(),
        },
    };

constexpr FunctionBodySummaryView
    wrongParameterOrderSummary{
        std::span<const ParameterBodySummary>{
            wrongParameterOrder},
        ResultBodySummary{
            AnalysisFact<ResultOwnership>::unknown(),
            AnalysisFact<ResultRelation>::unknown(),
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

static_assert(
    !isFunctionBodySummaryWellFormed(
        wrongParameterOrderSummary));

// A known analysis fact must itself be structurally legal. Knowledge of an
// illegal fact is InvalidInput, not complete knowledge that later becomes a
// ProjectedContractInvalid CCIR.

constexpr LifetimeDependency
    malformedLifetimeDependency{
        ContractEntityRef::result(),
        ContractEntityRef::parameter(
            parameter1),
    };

constexpr std::array<LifetimeDependency, 1>
    malformedLifetimeDependencies{
        malformedLifetimeDependency,
    };

constexpr FunctionBodySummaryView
    malformedLifetimeSummary{
        std::span<const ParameterBodySummary>{
            unknownParameterSummaries},
        ResultBodySummary{
            AnalysisFact<ResultOwnership>::unknown(),
            AnalysisFact<ResultRelation>::unknown(),
        },
        AnalysisSetView<LifetimeDependency>::known(
            std::span<const LifetimeDependency>{
                malformedLifetimeDependencies}),
        AnalysisSetView<CapabilityRetention>::unknown(),
        AnalysisSetView<CallableUseContract>::unknown(),
        ObservableBodySummary{
            AnalysisFact<IoPermission>::unknown(),
            AnalysisFact<PanicPermission>::unknown(),
            AnalysisFact<NumericContract>::unknown(),
        },
    };

static_assert(
    !isFunctionBodySummaryWellFormed(
        malformedLifetimeSummary));

constexpr CapabilityRetention
    malformedCapabilityRetention{
        ContractEntityRef::parameter(
            parameter1),
        AccessPermission::Read,
        RetirementAnchor::entityLifetime(
            ContractEntityRef::result()),
    };

constexpr std::array<CapabilityRetention, 1>
    malformedCapabilityRetentions{
        malformedCapabilityRetention,
    };

constexpr FunctionBodySummaryView
    malformedCapabilitySummary{
        std::span<const ParameterBodySummary>{
            unknownParameterSummaries},
        ResultBodySummary{
            AnalysisFact<ResultOwnership>::unknown(),
            AnalysisFact<ResultRelation>::unknown(),
        },
        AnalysisSetView<LifetimeDependency>::unknown(),
        AnalysisSetView<CapabilityRetention>::known(
            std::span<const CapabilityRetention>{
                malformedCapabilityRetentions}),
        AnalysisSetView<CallableUseContract>::unknown(),
        ObservableBodySummary{
            AnalysisFact<IoPermission>::unknown(),
            AnalysisFact<PanicPermission>::unknown(),
            AnalysisFact<NumericContract>::unknown(),
        },
    };

static_assert(
    !isFunctionBodySummaryWellFormed(
        malformedCapabilitySummary));

constexpr CallableUseContract
    malformedCallableUse{
        parameter1,
        RetirementAnchor::callBoundary(),
        InvocationPhase::DuringCall,
        InvocationConcurrency::Serial,
        InvocationCardinality::ZeroOrOne,
    };

constexpr std::array<CallableUseContract, 1>
    malformedCallableUses{
        malformedCallableUse,
    };

constexpr FunctionBodySummaryView
    malformedCallableSummary{
        std::span<const ParameterBodySummary>{
            unknownParameterSummaries},
        ResultBodySummary{
            AnalysisFact<ResultOwnership>::unknown(),
            AnalysisFact<ResultRelation>::unknown(),
        },
        AnalysisSetView<LifetimeDependency>::unknown(),
        AnalysisSetView<CapabilityRetention>::unknown(),
        AnalysisSetView<CallableUseContract>::known(
            std::span<const CallableUseContract>{
                malformedCallableUses}),
        ObservableBodySummary{
            AnalysisFact<IoPermission>::unknown(),
            AnalysisFact<PanicPermission>::unknown(),
            AnalysisFact<NumericContract>::unknown(),
        },
    };

static_assert(
    !isFunctionBodySummaryWellFormed(
        malformedCallableSummary));

constexpr std::array<ParameterBodySummary, 1>
    invalidAccessParameters{
        ParameterBodySummary{
            parameter0,
            AnalysisFact<AccessPermission>::known(
                static_cast<AccessPermission>(
                    0xff)),
            AnalysisFact<ShapePermission>::unknown(),
            AnalysisFact<StoragePermission>::unknown(),
        },
    };

constexpr FunctionBodySummaryView
    invalidAccessSummary{
        std::span<const ParameterBodySummary>{
            invalidAccessParameters},
        ResultBodySummary{
            AnalysisFact<ResultOwnership>::unknown(),
            AnalysisFact<ResultRelation>::unknown(),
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

static_assert(
    !isFunctionBodySummaryWellFormed(
        invalidAccessSummary));


} // namespace
