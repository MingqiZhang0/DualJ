#include "DualJ/Semantics/ContractProjectionReadiness.h"

#include <array>
#include <span>

using namespace dualj::semantics;

namespace {

constexpr ContractParameterIndex parameter0{0};
constexpr ContractParameterIndex parameter1{1};

constexpr std::array<ParameterBodySummary, 1>
    unknownBodyParameters{
        ParameterBodySummary{
            parameter0,
            AnalysisFact<AccessPermission>::unknown(),
            AnalysisFact<ShapePermission>::unknown(),
            AnalysisFact<StoragePermission>::unknown(),
        },
    };

constexpr FunctionBodySummaryView
    unknownBody{
        std::span<const ParameterBodySummary>{
            unknownBodyParameters},
        ResultBodySummary{
            ResultOwnershipAnalysis::unknown(),
            ResultRelationAnalysis::unknown(),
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

constexpr std::array<ParameterBoundarySummary, 1>
    unknownBoundary{
        ParameterBoundarySummary{
            parameter0,
            AnalysisFact<BoundaryOwnership>::unknown(),
        },
    };

constexpr FunctionContractProjectionInputView
    unknownInput{
        std::span<const ParameterBoundarySummary>{
            unknownBoundary},
        unknownBody,
        AnalysisFact<CallableCompletion>::unknown(),
    };

static_assert(
    isFunctionContractProjectionInputWellFormed(
        unknownInput));

constexpr auto unknownGapCount =
    countContractProjectionKnowledgeGaps(
        unknownInput);

static_assert(unknownGapCount.has_value());

// Access is not reported yet because boundary ownership itself is Unknown.
static_assert(*unknownGapCount == 12);

constexpr auto unknownGap0 =
    contractProjectionKnowledgeGapAt(
        unknownInput,
        0);

constexpr auto unknownGap1 =
    contractProjectionKnowledgeGapAt(
        unknownInput,
        1);

constexpr auto unknownGap10 =
    contractProjectionKnowledgeGapAt(
        unknownInput,
        10);

static_assert(unknownGap0.has_value());
static_assert(
    unknownGap0->kind ==
    ContractProjectionKnowledgeGapKind::
        ParameterBoundaryOwnership);
static_assert(
    unknownGap0->parameter ==
    std::optional<ContractParameterIndex>{
        parameter0});

static_assert(unknownGap1.has_value());
static_assert(
    unknownGap1->kind ==
    ContractProjectionKnowledgeGapKind::
        ParameterShape);

static_assert(unknownGap10.has_value());
static_assert(
    unknownGap10->kind ==
    ContractProjectionKnowledgeGapKind::
        Numerics);

// Completion evidence is the final knowledge gap; unknown completion is a
// gap, never an implicit NormalOnly.
constexpr auto unknownGap11 =
    contractProjectionKnowledgeGapAt(
        unknownInput,
        11);

static_assert(unknownGap11.has_value());
static_assert(
    unknownGap11->kind ==
    ContractProjectionKnowledgeGapKind::
        Completion);
static_assert(
    !unknownGap11->parameter.has_value());

constexpr auto unknownReady =
    isFunctionContractProjectionKnowledgeReady(
        unknownInput);

static_assert(unknownReady.has_value());
static_assert(!*unknownReady);

constexpr std::array<ParameterBoundarySummary, 1>
    callerRetainsBoundary{
        ParameterBoundarySummary{
            parameter0,
            AnalysisFact<BoundaryOwnership>::known(
                BoundaryOwnership::CallerRetains),
        },
    };

constexpr FunctionContractProjectionInputView
    callerRetainsUnknownBodyInput{
        std::span<const ParameterBoundarySummary>{
            callerRetainsBoundary},
        unknownBody,
        AnalysisFact<CallableCompletion>::unknown(),
    };

constexpr auto callerRetainsFirstGap =
    contractProjectionKnowledgeGapAt(
        callerRetainsUnknownBodyInput,
        0);

static_assert(
    callerRetainsFirstGap.has_value());

static_assert(
    callerRetainsFirstGap->kind ==
    ContractProjectionKnowledgeGapKind::
        ParameterAccess);

constexpr std::array<ParameterBoundarySummary, 1>
    transferredBoundary{
        ParameterBoundarySummary{
            parameter0,
            AnalysisFact<BoundaryOwnership>::known(
                BoundaryOwnership::
                    OwnershipTransferred),
        },
    };

constexpr FunctionContractProjectionInputView
    transferredUnknownBodyInput{
        std::span<const ParameterBoundarySummary>{
            transferredBoundary},
        unknownBody,
        AnalysisFact<CallableCompletion>::unknown(),
    };

constexpr auto transferredGapCount =
    countContractProjectionKnowledgeGaps(
        transferredUnknownBodyInput);

static_assert(transferredGapCount.has_value());

// Consume-like ownership transfer has no caller-retained access requirement.
static_assert(*transferredGapCount == 11);

constexpr auto transferredFirstGap =
    contractProjectionKnowledgeGapAt(
        transferredUnknownBodyInput,
        0);

static_assert(transferredFirstGap.has_value());

static_assert(
    transferredFirstGap->kind ==
    ContractProjectionKnowledgeGapKind::
        ParameterShape);

constexpr std::array<ParameterBodySummary, 1>
    completeBodyParameters{
        ParameterBodySummary{
            parameter0,
            AnalysisFact<AccessPermission>::known(
                AccessPermission::Read),
            AnalysisFact<ShapePermission>::known(
                ShapePermission::ShapeStable),
            AnalysisFact<StoragePermission>::known(
                StoragePermission::StorageStable),
        },
    };

constexpr LifetimeDependency
    resultDependsOnParameter0{
        ContractEntityRef::result(),
        ContractEntityRef::parameter(
            parameter0),
    };

constexpr std::array<LifetimeDependency, 1>
    completeLifetimeDependencies{
        resultDependsOnParameter0,
    };

constexpr std::array<CapabilityRetention, 0>
    noRetentions{};

constexpr std::array<CallableUseContract, 0>
    noCallableUses{};

constexpr FunctionBodySummaryView
    completeBody{
        std::span<const ParameterBodySummary>{
            completeBodyParameters},
        ResultBodySummary{
            ResultOwnershipAnalysis::completeUniform(
                ResultOwnership::Borrowed),
            ResultRelationAnalysis::completeUniform(
                ResultRelation::
                    sameValueInstanceAs(parameter0)),
        },
        AnalysisSetView<LifetimeDependency>::known(
            std::span<const LifetimeDependency>{
                completeLifetimeDependencies}),
        AnalysisSetView<CapabilityRetention>::known(
            std::span<const CapabilityRetention>{
                noRetentions}),
        AnalysisSetView<CallableUseContract>::known(
            std::span<const CallableUseContract>{
                noCallableUses}),
        ObservableBodySummary{
            AnalysisFact<IoPermission>::known(
                IoPermission::NoIO),
            AnalysisFact<PanicPermission>::known(
                PanicPermission::NoPanic),
            AnalysisFact<NumericContract>::known(
                NumericContract::Strict),
        },
    };

constexpr FunctionContractProjectionInputView
    completeInput{
        std::span<const ParameterBoundarySummary>{
            callerRetainsBoundary},
        completeBody,
        AnalysisFact<CallableCompletion>::known(
            CallableCompletion::NormalOnly),
    };

static_assert(
    isFunctionContractProjectionInputWellFormed(
        completeInput));

constexpr auto completeGapCount =
    countContractProjectionKnowledgeGaps(
        completeInput);

static_assert(completeGapCount.has_value());
static_assert(*completeGapCount == 0);

constexpr auto completeReady =
    isFunctionContractProjectionKnowledgeReady(
        completeInput);

static_assert(completeReady.has_value());
static_assert(*completeReady);

static_assert(
    !contractProjectionKnowledgeGapAt(
         completeInput,
         0)
         .has_value());

constexpr std::array<ParameterBoundarySummary, 1>
    wrongBoundaryParameter{
        ParameterBoundarySummary{
            parameter1,
            AnalysisFact<BoundaryOwnership>::known(
                BoundaryOwnership::CallerRetains),
        },
    };

constexpr FunctionContractProjectionInputView
    wrongBoundaryInput{
        std::span<const ParameterBoundarySummary>{
            wrongBoundaryParameter},
        completeBody,
        AnalysisFact<CallableCompletion>::known(
            CallableCompletion::NormalOnly),
    };

static_assert(
    !isFunctionContractProjectionInputWellFormed(
        wrongBoundaryInput));

static_assert(
    !countContractProjectionKnowledgeGaps(
         wrongBoundaryInput)
         .has_value());

static_assert(
    !isFunctionContractProjectionKnowledgeReady(
         wrongBoundaryInput)
         .has_value());

constexpr auto invalidBoundaryOwnership =
    static_cast<BoundaryOwnership>(0xff);

constexpr std::array<ParameterBoundarySummary, 1>
    invalidBoundaryValue{
        ParameterBoundarySummary{
            parameter0,
            AnalysisFact<BoundaryOwnership>::known(
                invalidBoundaryOwnership),
        },
    };

constexpr FunctionContractProjectionInputView
    invalidBoundaryValueInput{
        std::span<const ParameterBoundarySummary>{
            invalidBoundaryValue},
        completeBody,
        AnalysisFact<CallableCompletion>::known(
            CallableCompletion::NormalOnly),
    };

static_assert(
    !isFunctionContractProjectionInputWellFormed(
        invalidBoundaryValueInput));

} // namespace
