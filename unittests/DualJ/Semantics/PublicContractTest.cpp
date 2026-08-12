#include "DualJ/Semantics/PublicContract.h"
#include "DualJ/Semantics/PublicContractSerialization.h"

#include <array>

using namespace dualj::semantics;

static_assert(
    classifyBoundaryOwnershipCompatibility(
        BoundaryOwnership::CallerRetains,
        BoundaryOwnership::CallerRetains) ==
    CompatibilityDecision::Compatible);

static_assert(
    classifyBoundaryOwnershipCompatibility(
        BoundaryOwnership::CallerRetains,
        BoundaryOwnership::OwnershipTransferred) ==
    CompatibilityDecision::Breaking);

static_assert(
    classifyBoundaryOwnershipCompatibility(
        BoundaryOwnership::OwnershipTransferred,
        BoundaryOwnership::CallerRetains) ==
    CompatibilityDecision::Breaking);

static_assert(
    classifyAccessCompatibility(
        AccessPermission::Mutate,
        AccessPermission::Read) ==
    CompatibilityDecision::Compatible);

static_assert(
    classifyAccessCompatibility(
        AccessPermission::Read,
        AccessPermission::Mutate) ==
    CompatibilityDecision::Breaking);

static_assert(
    classifyShapeCompatibility(
        ShapePermission::MayChangeShape,
        ShapePermission::ShapeStable) ==
    CompatibilityDecision::Compatible);

static_assert(
    classifyShapeCompatibility(
        ShapePermission::ShapeStable,
        ShapePermission::MayChangeShape) ==
    CompatibilityDecision::Breaking);

static_assert(
    classifyStorageCompatibility(
        StoragePermission::MayReplaceStorage,
        StoragePermission::StorageStable) ==
    CompatibilityDecision::Compatible);

static_assert(
    classifyStorageCompatibility(
        StoragePermission::StorageStable,
        StoragePermission::MayReplaceStorage) ==
    CompatibilityDecision::Breaking);

static_assert(
    classifyIoCompatibility(
        IoPermission::MayIO,
        IoPermission::NoIO) ==
    CompatibilityDecision::Compatible);

static_assert(
    classifyIoCompatibility(
        IoPermission::NoIO,
        IoPermission::MayIO) ==
    CompatibilityDecision::Breaking);

static_assert(
    classifyPanicCompatibility(
        PanicPermission::MayPanic,
        PanicPermission::NoPanic) ==
    CompatibilityDecision::Compatible);

static_assert(
    classifyPanicCompatibility(
        PanicPermission::NoPanic,
        PanicPermission::MayPanic) ==
    CompatibilityDecision::Breaking);

static_assert(
    classifyCallableCompletionCompatibility(
        CallableCompletion::NormalOnly,
        CallableCompletion::MayDiverge) ==
    CompatibilityDecision::Breaking);

static_assert(
    classifyCallableCompletionCompatibility(
        CallableCompletion::MayDiverge,
        CallableCompletion::NormalOnly) ==
    CompatibilityDecision::Compatible);

static_assert(
    classifyNumericCompatibility(
        NumericContract::Strict,
        NumericContract::Strict) ==
    CompatibilityDecision::Compatible);

static_assert(
    classifyInvocationPhaseCompatibility(
        InvocationPhase::MayAfterReturn,
        InvocationPhase::DuringCall) ==
    CompatibilityDecision::Compatible);

static_assert(
    classifyInvocationPhaseCompatibility(
        InvocationPhase::DuringCall,
        InvocationPhase::MayAfterReturn) ==
    CompatibilityDecision::Breaking);

static_assert(
    classifyInvocationConcurrencyCompatibility(
        InvocationConcurrency::MayOverlap,
        InvocationConcurrency::Serial) ==
    CompatibilityDecision::Compatible);

static_assert(
    classifyInvocationConcurrencyCompatibility(
        InvocationConcurrency::Serial,
        InvocationConcurrency::MayOverlap) ==
    CompatibilityDecision::Breaking);

static_assert(
    invocationCardinalityIsSubsetOf(
        InvocationCardinality::ExactlyOne,
        InvocationCardinality::ZeroOrOne));

static_assert(
    invocationCardinalityIsSubsetOf(
        InvocationCardinality::ExactlyOne,
        InvocationCardinality::OneOrMore));

static_assert(
    invocationCardinalityIsSubsetOf(
        InvocationCardinality::OneOrMore,
        InvocationCardinality::ZeroOrMore));

static_assert(
    !invocationCardinalityIsSubsetOf(
        InvocationCardinality::ZeroOrMore,
        InvocationCardinality::ZeroOrOne));

static_assert(
    !invocationCardinalityIsSubsetOf(
        InvocationCardinality::ZeroOrOne,
        InvocationCardinality::ExactlyOne));

static_assert(
    classifyInvocationCardinalityCompatibility(
        InvocationCardinality::ZeroOrMore,
        InvocationCardinality::ZeroOrOne) ==
    CompatibilityDecision::Compatible);

static_assert(
    classifyInvocationCardinalityCompatibility(
        InvocationCardinality::ZeroOrOne,
        InvocationCardinality::ExactlyOne) ==
    CompatibilityDecision::Compatible);

static_assert(
    classifyInvocationCardinalityCompatibility(
        InvocationCardinality::ExactlyOne,
        InvocationCardinality::ZeroOrOne) ==
    CompatibilityDecision::Breaking);

static_assert(
    classifyInvocationCardinalityCompatibility(
        InvocationCardinality::ZeroOrOne,
        InvocationCardinality::ZeroOrMore) ==
    CompatibilityDecision::Breaking);


// === Lifetime/result contract tests ===

constexpr ContractParameterIndex parameter0{0};
constexpr ContractParameterIndex parameter1{1};

constexpr auto parameter0Entity =
    ContractEntityRef::parameter(parameter0);

constexpr auto parameter1Entity =
    ContractEntityRef::parameter(parameter1);

constexpr auto resultEntity =
    ContractEntityRef::result();

static_assert(
    parameter0Entity.kind() ==
    ContractEntityKind::Parameter);

static_assert(
    parameter0Entity.parameterIndex().has_value());

static_assert(
    parameter0Entity.parameterIndex() ==
    parameter0);

static_assert(
    resultEntity.kind() ==
    ContractEntityKind::Result);

static_assert(
    !resultEntity.parameterIndex().has_value());

constexpr LifetimeDependency resultDependsOnParameter0{
    resultEntity,
    parameter0Entity,
};

static_assert(
    isLifetimeDependencyWellFormed(
        resultDependsOnParameter0));

constexpr LifetimeDependency invalidSelfDependency{
    parameter0Entity,
    parameter0Entity,
};

static_assert(
    !isLifetimeDependencyWellFormed(
        invalidSelfDependency));

constexpr auto callBoundaryAnchor =
    RetirementAnchor::callBoundary();

static_assert(
    callBoundaryAnchor.kind() ==
    RetirementAnchorKind::CallBoundary);

static_assert(
    !callBoundaryAnchor.entity().has_value());

constexpr auto resultLifetimeAnchor =
    RetirementAnchor::entityLifetime(resultEntity);

static_assert(
    resultLifetimeAnchor.kind() ==
    RetirementAnchorKind::EntityLifetime);

static_assert(
    resultLifetimeAnchor.entity().has_value());

static_assert(
    resultLifetimeAnchor.entity() ==
    resultEntity);

constexpr CapabilityRetention callBoundReadOfParameter0{
    parameter0Entity,
    AccessPermission::Read,
    callBoundaryAnchor,
};

static_assert(
    callBoundReadOfParameter0.source ==
    parameter0Entity);

static_assert(
    callBoundReadOfParameter0.access ==
    AccessPermission::Read);

static_assert(
    callBoundReadOfParameter0.retirement ==
    callBoundaryAnchor);

constexpr CapabilityRetention
    parameter0RetainedUntilResultRetires{
        parameter0Entity,
        AccessPermission::Read,
        resultLifetimeAnchor,
    };

static_assert(
    parameter0RetainedUntilResultRetires.retirement ==
    resultLifetimeAnchor);

constexpr auto independentResult =
    ResultRelation::semanticallyIndependent();

constexpr auto sameAsParameter0 =
    ResultRelation::sameValueInstanceAs(parameter0);

constexpr auto viewOfParameter0 =
    ResultRelation::viewOf(parameter0);

constexpr auto viewOfParameter1 =
    ResultRelation::viewOf(parameter1);

constexpr auto unspecifiedResult =
    ResultRelation::unspecified();

static_assert(
    independentResult.kind() ==
    ResultRelation::Kind::SemanticallyIndependent);

static_assert(
    !independentResult.parameterIndex().has_value());

static_assert(
    sameAsParameter0.kind() ==
    ResultRelation::Kind::SameValueInstanceAsParameter);

static_assert(
    sameAsParameter0.parameterIndex() ==
    parameter0);

static_assert(
    viewOfParameter0.kind() ==
    ResultRelation::Kind::ViewOfParameter);

static_assert(
    viewOfParameter0.parameterIndex() ==
    parameter0);

static_assert(
    unspecifiedResult.kind() ==
    ResultRelation::Kind::Unspecified);

static_assert(
    !unspecifiedResult.parameterIndex().has_value());

static_assert(
    classifyResultOwnershipCompatibility(
        ResultOwnership::Owned,
        ResultOwnership::Owned) ==
    CompatibilityDecision::Compatible);

static_assert(
    classifyResultOwnershipCompatibility(
        ResultOwnership::Owned,
        ResultOwnership::Borrowed) ==
    CompatibilityDecision::Breaking);

static_assert(
    classifyResultOwnershipCompatibility(
        ResultOwnership::Borrowed,
        ResultOwnership::Owned) ==
    CompatibilityDecision::Breaking);

static_assert(
    classifyResultRelationCompatibility(
        viewOfParameter0,
        viewOfParameter0) ==
    CompatibilityDecision::Compatible);

static_assert(
    classifyResultRelationCompatibility(
        unspecifiedResult,
        viewOfParameter0) ==
    CompatibilityDecision::Compatible);

static_assert(
    classifyResultRelationCompatibility(
        viewOfParameter0,
        unspecifiedResult) ==
    CompatibilityDecision::Breaking);

static_assert(
    classifyResultRelationCompatibility(
        viewOfParameter0,
        viewOfParameter1) ==
    CompatibilityDecision::Breaking);

static_assert(
    classifyResultRelationCompatibility(
        independentResult,
        viewOfParameter0) ==
    CompatibilityDecision::Breaking);

static_assert(
    classifyResultRelationCompatibility(
        sameAsParameter0,
        independentResult) ==
    CompatibilityDecision::Breaking);


// === Canonical function contract v0 tests ===

// Also uses parameter1Entity so the lifetime/result test corpus remains
// warning-clean.
static_assert(
    parameter0Entity != parameter1Entity);

constexpr ParameterContract validParameter0{
    parameter0,
    BoundaryOwnership::CallerRetains,
    std::optional<AccessPermission>{
        AccessPermission::Read},
    ShapePermission::ShapeStable,
    // Deliberately allowed: Read and storage stability are orthogonal.
    StoragePermission::MayReplaceStorage,
};

constexpr ParameterContract validParameter1{
    parameter1,
    BoundaryOwnership::OwnershipTransferred,
    std::nullopt,
    ShapePermission::MayChangeShape,
    StoragePermission::MayReplaceStorage,
};

static_assert(
    isParameterContractWellFormed(
        validParameter0,
        0,
        2));

static_assert(
    isParameterContractWellFormed(
        validParameter1,
        1,
        2));

constexpr ParameterContract invalidRetainedMissingAccess{
    parameter0,
    BoundaryOwnership::CallerRetains,
    std::nullopt,
    ShapePermission::ShapeStable,
    StoragePermission::StorageStable,
};

static_assert(
    !isParameterContractWellFormed(
        invalidRetainedMissingAccess,
        0,
        2));

constexpr ParameterContract invalidTransferredWithAccess{
    parameter1,
    BoundaryOwnership::OwnershipTransferred,
    std::optional<AccessPermission>{
        AccessPermission::Read},
    ShapePermission::ShapeStable,
    StoragePermission::StorageStable,
};

static_assert(
    !isParameterContractWellFormed(
        invalidTransferredWithAccess,
        1,
        2));

constexpr ParameterContract invalidReadShapeMutation{
    parameter0,
    BoundaryOwnership::CallerRetains,
    std::optional<AccessPermission>{
        AccessPermission::Read},
    ShapePermission::MayChangeShape,
    StoragePermission::StorageStable,
};

static_assert(
    !isParameterContractWellFormed(
        invalidReadShapeMutation,
        0,
        2));

constexpr std::array<ParameterContract, 2>
    validParameters{
        validParameter0,
        validParameter1,
    };

constexpr ResultContract validViewResult{
    ResultOwnership::Borrowed,
    viewOfParameter0,
};

constexpr std::array<LifetimeDependency, 1>
    validLifetimeDependencies{
        resultDependsOnParameter0,
    };

constexpr std::array<CapabilityRetention, 0>
    noCapabilityRetentions{};

constexpr std::array<CallableUseContract, 0>
    noCallableUses{};

constexpr ObservableSemantics
    strictPureObservableSemantics{
        IoPermission::NoIO,
        PanicPermission::NoPanic,
        NumericContract::Strict,
    };

constexpr CanonicalFunctionContractView
    validFunctionContract{
        CanonicalPublicContractSchemaV0,
        std::span<const ParameterContract>{
            validParameters},
        validViewResult,
        std::span<const LifetimeDependency>{
            validLifetimeDependencies},
        std::span<const CapabilityRetention>{
            noCapabilityRetentions},
        std::span<const CallableUseContract>{
            noCallableUses},
        strictPureObservableSemantics,
        CallableCompletion::NormalOnly,
    };

static_assert(
    isCanonicalFunctionContractWellFormed(
        validFunctionContract));

constexpr std::array<LifetimeDependency, 0>
    noLifetimeDependencies{};

constexpr CanonicalFunctionContractView
    invalidViewWithoutDependency{
        CanonicalPublicContractSchemaV0,
        std::span<const ParameterContract>{
            validParameters},
        validViewResult,
        std::span<const LifetimeDependency>{
            noLifetimeDependencies},
        std::span<const CapabilityRetention>{
            noCapabilityRetentions},
        std::span<const CallableUseContract>{
            noCallableUses},
        strictPureObservableSemantics,
        CallableCompletion::NormalOnly,
    };

static_assert(
    !isCanonicalFunctionContractWellFormed(
        invalidViewWithoutDependency));

constexpr auto outOfRangeView =
    ResultRelation::viewOf(
        ContractParameterIndex{2});

constexpr ResultContract
    invalidOutOfRangeResult{
        ResultOwnership::Borrowed,
        outOfRangeView,
    };

constexpr CanonicalFunctionContractView
    invalidOutOfRangeResultContract{
        CanonicalPublicContractSchemaV0,
        std::span<const ParameterContract>{
            validParameters},
        invalidOutOfRangeResult,
        std::span<const LifetimeDependency>{
            noLifetimeDependencies},
        std::span<const CapabilityRetention>{
            noCapabilityRetentions},
        std::span<const CallableUseContract>{
            noCallableUses},
        strictPureObservableSemantics,
        CallableCompletion::NormalOnly,
    };

static_assert(
    !isCanonicalFunctionContractWellFormed(
        invalidOutOfRangeResultContract));

constexpr CapabilityRetention
    validReadRetentionUntilResult{
        parameter0Entity,
        AccessPermission::Read,
        resultLifetimeAnchor,
    };

constexpr std::array<CapabilityRetention, 1>
    validCapabilityRetentions{
        validReadRetentionUntilResult,
    };

constexpr CanonicalFunctionContractView
    validRetainedCapabilityContract{
        CanonicalPublicContractSchemaV0,
        std::span<const ParameterContract>{
            validParameters},
        validViewResult,
        std::span<const LifetimeDependency>{
            validLifetimeDependencies},
        std::span<const CapabilityRetention>{
            validCapabilityRetentions},
        std::span<const CallableUseContract>{
            noCallableUses},
        strictPureObservableSemantics,
        CallableCompletion::NormalOnly,
    };

static_assert(
    isCanonicalFunctionContractWellFormed(
        validRetainedCapabilityContract));

constexpr CapabilityRetention
    invalidRetentionFromConsumedParameter{
        parameter1Entity,
        AccessPermission::Read,
        callBoundaryAnchor,
    };

constexpr std::array<CapabilityRetention, 1>
    invalidConsumedRetentions{
        invalidRetentionFromConsumedParameter,
    };

constexpr CanonicalFunctionContractView
    invalidConsumedRetentionContract{
        CanonicalPublicContractSchemaV0,
        std::span<const ParameterContract>{
            validParameters},
        validViewResult,
        std::span<const LifetimeDependency>{
            validLifetimeDependencies},
        std::span<const CapabilityRetention>{
            invalidConsumedRetentions},
        std::span<const CallableUseContract>{
            noCallableUses},
        strictPureObservableSemantics,
        CallableCompletion::NormalOnly,
    };

static_assert(
    !isCanonicalFunctionContractWellFormed(
        invalidConsumedRetentionContract));

constexpr CallableUseContract
    validDuringCallCallable{
        parameter0,
        RetirementAnchor::callBoundary(),
        InvocationPhase::DuringCall,
        InvocationConcurrency::Serial,
        InvocationCardinality::ZeroOrMore,
    };

static_assert(
    isCallableUseContractWellFormed(
        validDuringCallCallable,
        2));

constexpr CallableUseContract
    invalidAfterReturnCallBoundCallable{
        parameter0,
        RetirementAnchor::callBoundary(),
        InvocationPhase::MayAfterReturn,
        InvocationConcurrency::Serial,
        InvocationCardinality::ZeroOrMore,
    };

static_assert(
    !isCallableUseContractWellFormed(
        invalidAfterReturnCallBoundCallable,
        2));

constexpr CallableUseContract
    validAfterReturnResultBoundCallable{
        parameter0,
        RetirementAnchor::entityLifetime(
            resultEntity),
        InvocationPhase::MayAfterReturn,
        InvocationConcurrency::MayOverlap,
        InvocationCardinality::ZeroOrMore,
    };

static_assert(
    isCallableUseContractWellFormed(
        validAfterReturnResultBoundCallable,
        2));

constexpr CanonicalFunctionContractView
    invalidSchemaContract{
        CanonicalPublicContractSchemaV0 + 1,
        std::span<const ParameterContract>{
            validParameters},
        validViewResult,
        std::span<const LifetimeDependency>{
            validLifetimeDependencies},
        std::span<const CapabilityRetention>{
            noCapabilityRetentions},
        std::span<const CallableUseContract>{
            noCallableUses},
        strictPureObservableSemantics,
        CallableCompletion::NormalOnly,
    };

static_assert(
    !isCanonicalFunctionContractWellFormed(
        invalidSchemaContract));


// === Result/ownership/lifetime cross-invariant tests ===

constexpr LifetimeDependency reverseLifetimeDependency{
    parameter0Entity,
    resultEntity,
};

static_assert(
    !isLifetimeDependencyWithinFunction(
        reverseLifetimeDependency,
        2));

constexpr LifetimeDependency
    parameterToParameterLifetimeDependency{
        parameter0Entity,
        parameter1Entity,
    };

static_assert(
    !isLifetimeDependencyWithinFunction(
        parameterToParameterLifetimeDependency,
        2));

constexpr ResultContract invalidOwnedViewResult{
    ResultOwnership::Owned,
    viewOfParameter0,
};

constexpr CanonicalFunctionContractView
    invalidOwnedViewContract{
        CanonicalPublicContractSchemaV0,
        std::span<const ParameterContract>{
            validParameters},
        invalidOwnedViewResult,
        std::span<const LifetimeDependency>{
            validLifetimeDependencies},
        std::span<const CapabilityRetention>{
            noCapabilityRetentions},
        std::span<const CallableUseContract>{
            noCallableUses},
        strictPureObservableSemantics,
        CallableCompletion::NormalOnly,
    };

static_assert(
    !isCanonicalFunctionContractWellFormed(
        invalidOwnedViewContract));

constexpr LifetimeDependency
    resultDependsOnConsumedParameter1{
        resultEntity,
        parameter1Entity,
    };

constexpr std::array<LifetimeDependency, 1>
    consumedParameterLifetimeDependencies{
        resultDependsOnConsumedParameter1,
    };

constexpr ResultContract
    invalidViewOfConsumedParameterResult{
        ResultOwnership::Borrowed,
        viewOfParameter1,
    };

constexpr CanonicalFunctionContractView
    invalidViewOfConsumedParameterContract{
        CanonicalPublicContractSchemaV0,
        std::span<const ParameterContract>{
            validParameters},
        invalidViewOfConsumedParameterResult,
        std::span<const LifetimeDependency>{
            consumedParameterLifetimeDependencies},
        std::span<const CapabilityRetention>{
            noCapabilityRetentions},
        std::span<const CallableUseContract>{
            noCallableUses},
        strictPureObservableSemantics,
        CallableCompletion::NormalOnly,
    };

static_assert(
    !isCanonicalFunctionContractWellFormed(
        invalidViewOfConsumedParameterContract));

constexpr ResultContract
    invalidOwnedSameRetainedParameterResult{
        ResultOwnership::Owned,
        sameAsParameter0,
    };

constexpr CanonicalFunctionContractView
    invalidOwnedSameRetainedParameterContract{
        CanonicalPublicContractSchemaV0,
        std::span<const ParameterContract>{
            validParameters},
        invalidOwnedSameRetainedParameterResult,
        std::span<const LifetimeDependency>{
            noLifetimeDependencies},
        std::span<const CapabilityRetention>{
            noCapabilityRetentions},
        std::span<const CallableUseContract>{
            noCallableUses},
        strictPureObservableSemantics,
        CallableCompletion::NormalOnly,
    };

static_assert(
    !isCanonicalFunctionContractWellFormed(
        invalidOwnedSameRetainedParameterContract));

constexpr ResultContract
    validBorrowedSameRetainedParameterResult{
        ResultOwnership::Borrowed,
        sameAsParameter0,
    };

constexpr CanonicalFunctionContractView
    validBorrowedSameRetainedParameterContract{
        CanonicalPublicContractSchemaV0,
        std::span<const ParameterContract>{
            validParameters},
        validBorrowedSameRetainedParameterResult,
        std::span<const LifetimeDependency>{
            validLifetimeDependencies},
        std::span<const CapabilityRetention>{
            noCapabilityRetentions},
        std::span<const CallableUseContract>{
            noCallableUses},
        strictPureObservableSemantics,
        CallableCompletion::NormalOnly,
    };

static_assert(
    isCanonicalFunctionContractWellFormed(
        validBorrowedSameRetainedParameterContract));

constexpr auto sameAsParameter1 =
    ResultRelation::sameValueInstanceAs(parameter1);

constexpr ResultContract
    validOwnedSameConsumedParameterResult{
        ResultOwnership::Owned,
        sameAsParameter1,
    };

constexpr CanonicalFunctionContractView
    validOwnedSameConsumedParameterContract{
        CanonicalPublicContractSchemaV0,
        std::span<const ParameterContract>{
            validParameters},
        validOwnedSameConsumedParameterResult,
        std::span<const LifetimeDependency>{
            noLifetimeDependencies},
        std::span<const CapabilityRetention>{
            noCapabilityRetentions},
        std::span<const CallableUseContract>{
            noCallableUses},
        strictPureObservableSemantics,
        CallableCompletion::NormalOnly,
    };

static_assert(
    isCanonicalFunctionContractWellFormed(
        validOwnedSameConsumedParameterContract));

constexpr ResultContract
    invalidBorrowedSameConsumedParameterResult{
        ResultOwnership::Borrowed,
        sameAsParameter1,
    };

constexpr CanonicalFunctionContractView
    invalidBorrowedSameConsumedParameterContract{
        CanonicalPublicContractSchemaV0,
        std::span<const ParameterContract>{
            validParameters},
        invalidBorrowedSameConsumedParameterResult,
        std::span<const LifetimeDependency>{
            consumedParameterLifetimeDependencies},
        std::span<const CapabilityRetention>{
            noCapabilityRetentions},
        std::span<const CallableUseContract>{
            noCallableUses},
        strictPureObservableSemantics,
        CallableCompletion::NormalOnly,
    };

static_assert(
    !isCanonicalFunctionContractWellFormed(
        invalidBorrowedSameConsumedParameterContract));


// === Canonical representation hardening tests ===

static_assert(
    !isCapabilityRetentionWellFormed(
        callBoundReadOfParameter0,
        std::span<const ParameterContract>{
            validParameters}));

constexpr std::array<LifetimeDependency, 2>
    duplicateLifetimeDependencies{
        resultDependsOnParameter0,
        resultDependsOnParameter0,
    };

constexpr CanonicalFunctionContractView
    duplicateLifetimeDependencyContract{
        CanonicalPublicContractSchemaV0,
        std::span<const ParameterContract>{
            validParameters},
        validViewResult,
        std::span<const LifetimeDependency>{
            duplicateLifetimeDependencies},
        std::span<const CapabilityRetention>{
            noCapabilityRetentions},
        std::span<const CallableUseContract>{
            noCallableUses},
        strictPureObservableSemantics,
        CallableCompletion::NormalOnly,
    };

static_assert(
    !isCanonicalFunctionContractWellFormed(
        duplicateLifetimeDependencyContract));

// A consumed parameter cannot serve as the caller-maintained lifetime
// authority for a returned borrow.
constexpr ResultContract
    borrowedUnspecifiedResult{
        ResultOwnership::Borrowed,
        ResultRelation::unspecified(),
    };

constexpr CanonicalFunctionContractView
    borrowedFromConsumedParameterContract{
        CanonicalPublicContractSchemaV0,
        std::span<const ParameterContract>{
            validParameters},
        borrowedUnspecifiedResult,
        std::span<const LifetimeDependency>{
            consumedParameterLifetimeDependencies},
        std::span<const CapabilityRetention>{
            noCapabilityRetentions},
        std::span<const CallableUseContract>{
            noCallableUses},
        strictPureObservableSemantics,
        CallableCompletion::NormalOnly,
    };

static_assert(
    !isCanonicalFunctionContractWellFormed(
        borrowedFromConsumedParameterContract));

constexpr ResultContract
    borrowedIndependentResult{
        ResultOwnership::Borrowed,
        ResultRelation::semanticallyIndependent(),
    };

constexpr CanonicalFunctionContractView
    borrowedIndependentContract{
        CanonicalPublicContractSchemaV0,
        std::span<const ParameterContract>{
            validParameters},
        borrowedIndependentResult,
        std::span<const LifetimeDependency>{
            validLifetimeDependencies},
        std::span<const CapabilityRetention>{
            noCapabilityRetentions},
        std::span<const CallableUseContract>{
            noCallableUses},
        strictPureObservableSemantics,
        CallableCompletion::NormalOnly,
    };

static_assert(
    !isCanonicalFunctionContractWellFormed(
        borrowedIndependentContract));

constexpr std::array<CapabilityRetention, 2>
    duplicateCapabilityRetentions{
        validReadRetentionUntilResult,
        validReadRetentionUntilResult,
    };

constexpr CanonicalFunctionContractView
    duplicateCapabilityRetentionContract{
        CanonicalPublicContractSchemaV0,
        std::span<const ParameterContract>{
            validParameters},
        validViewResult,
        std::span<const LifetimeDependency>{
            validLifetimeDependencies},
        std::span<const CapabilityRetention>{
            duplicateCapabilityRetentions},
        std::span<const CallableUseContract>{
            noCallableUses},
        strictPureObservableSemantics,
        CallableCompletion::NormalOnly,
    };

static_assert(
    !isCanonicalFunctionContractWellFormed(
        duplicateCapabilityRetentionContract));

constexpr std::array<CallableUseContract, 2>
    duplicateCallableUses{
        validDuringCallCallable,
        validDuringCallCallable,
    };

constexpr CanonicalFunctionContractView
    duplicateCallableUseContract{
        CanonicalPublicContractSchemaV0,
        std::span<const ParameterContract>{
            validParameters},
        validViewResult,
        std::span<const LifetimeDependency>{
            validLifetimeDependencies},
        std::span<const CapabilityRetention>{
            noCapabilityRetentions},
        std::span<const CallableUseContract>{
            duplicateCallableUses},
        strictPureObservableSemantics,
        CallableCompletion::NormalOnly,
    };

static_assert(
    !isCanonicalFunctionContractWellFormed(
        duplicateCallableUseContract));


// === Whole-contract compatibility tests ===

static_assert(
    combineCompatibilityDecisions(
        CompatibilityDecision::Compatible,
        CompatibilityDecision::Compatible) ==
    CompatibilityDecision::Compatible);

static_assert(
    combineCompatibilityDecisions(
        CompatibilityDecision::Compatible,
        CompatibilityDecision::Unknown) ==
    CompatibilityDecision::Unknown);

static_assert(
    combineCompatibilityDecisions(
        CompatibilityDecision::Unknown,
        CompatibilityDecision::Breaking) ==
    CompatibilityDecision::Breaking);

constexpr auto sameContractCompatibility =
    classifyCanonicalFunctionContractCompatibility(
        validFunctionContract,
        validFunctionContract);

static_assert(
    sameContractCompatibility.has_value());

static_assert(
    *sameContractCompatibility ==
    CompatibilityDecision::Compatible);

// ----- Access narrowing/widening -----

constexpr ParameterContract mutateParameter0{
    parameter0,
    BoundaryOwnership::CallerRetains,
    std::optional<AccessPermission>{
        AccessPermission::Mutate},
    ShapePermission::ShapeStable,
    StoragePermission::MayReplaceStorage,
};

constexpr std::array<ParameterContract, 2>
    mutateParameters{
        mutateParameter0,
        validParameter1,
    };

constexpr CanonicalFunctionContractView
    mutateAccessFunctionContract{
        CanonicalPublicContractSchemaV0,
        std::span<const ParameterContract>{
            mutateParameters},
        validViewResult,
        std::span<const LifetimeDependency>{
            validLifetimeDependencies},
        std::span<const CapabilityRetention>{
            noCapabilityRetentions},
        std::span<const CallableUseContract>{
            noCallableUses},
        strictPureObservableSemantics,
        CallableCompletion::NormalOnly,
    };

static_assert(
    isCanonicalFunctionContractWellFormed(
        mutateAccessFunctionContract));

constexpr auto mutateToReadCompatibility =
    classifyCanonicalFunctionContractCompatibility(
        mutateAccessFunctionContract,
        validFunctionContract);

static_assert(
    mutateToReadCompatibility.has_value());

static_assert(
    *mutateToReadCompatibility ==
    CompatibilityDecision::Compatible);

constexpr auto readToMutateCompatibility =
    classifyCanonicalFunctionContractCompatibility(
        validFunctionContract,
        mutateAccessFunctionContract);

static_assert(
    readToMutateCompatibility.has_value());

static_assert(
    *readToMutateCompatibility ==
    CompatibilityDecision::Breaking);

// ----- Shape narrowing/widening -----

constexpr ParameterContract shapeChangingParameter0{
    parameter0,
    BoundaryOwnership::CallerRetains,
    std::optional<AccessPermission>{
        AccessPermission::Mutate},
    ShapePermission::MayChangeShape,
    StoragePermission::MayReplaceStorage,
};

constexpr std::array<ParameterContract, 2>
    shapeChangingParameters{
        shapeChangingParameter0,
        validParameter1,
    };

constexpr CanonicalFunctionContractView
    shapeChangingFunctionContract{
        CanonicalPublicContractSchemaV0,
        std::span<const ParameterContract>{
            shapeChangingParameters},
        validViewResult,
        std::span<const LifetimeDependency>{
            validLifetimeDependencies},
        std::span<const CapabilityRetention>{
            noCapabilityRetentions},
        std::span<const CallableUseContract>{
            noCallableUses},
        strictPureObservableSemantics,
        CallableCompletion::NormalOnly,
    };

static_assert(
    isCanonicalFunctionContractWellFormed(
        shapeChangingFunctionContract));

constexpr auto shapeNarrowingCompatibility =
    classifyCanonicalFunctionContractCompatibility(
        shapeChangingFunctionContract,
        mutateAccessFunctionContract);

static_assert(
    shapeNarrowingCompatibility.has_value());

static_assert(
    *shapeNarrowingCompatibility ==
    CompatibilityDecision::Compatible);

constexpr auto shapeWideningCompatibility =
    classifyCanonicalFunctionContractCompatibility(
        mutateAccessFunctionContract,
        shapeChangingFunctionContract);

static_assert(
    shapeWideningCompatibility.has_value());

static_assert(
    *shapeWideningCompatibility ==
    CompatibilityDecision::Breaking);

// ----- Storage narrowing/widening -----

constexpr ParameterContract stableStorageParameter0{
    parameter0,
    BoundaryOwnership::CallerRetains,
    std::optional<AccessPermission>{
        AccessPermission::Read},
    ShapePermission::ShapeStable,
    StoragePermission::StorageStable,
};

constexpr std::array<ParameterContract, 2>
    stableStorageParameters{
        stableStorageParameter0,
        validParameter1,
    };

constexpr CanonicalFunctionContractView
    stableStorageFunctionContract{
        CanonicalPublicContractSchemaV0,
        std::span<const ParameterContract>{
            stableStorageParameters},
        validViewResult,
        std::span<const LifetimeDependency>{
            validLifetimeDependencies},
        std::span<const CapabilityRetention>{
            noCapabilityRetentions},
        std::span<const CallableUseContract>{
            noCallableUses},
        strictPureObservableSemantics,
        CallableCompletion::NormalOnly,
    };

static_assert(
    isCanonicalFunctionContractWellFormed(
        stableStorageFunctionContract));

constexpr auto storageNarrowingCompatibility =
    classifyCanonicalFunctionContractCompatibility(
        validFunctionContract,
        stableStorageFunctionContract);

static_assert(
    storageNarrowingCompatibility.has_value());

static_assert(
    *storageNarrowingCompatibility ==
    CompatibilityDecision::Compatible);

constexpr auto storageWideningCompatibility =
    classifyCanonicalFunctionContractCompatibility(
        stableStorageFunctionContract,
        validFunctionContract);

static_assert(
    storageWideningCompatibility.has_value());

static_assert(
    *storageWideningCompatibility ==
    CompatibilityDecision::Breaking);

// ----- Observable effects -----

constexpr ObservableSemantics mayIoObservableSemantics{
    IoPermission::MayIO,
    PanicPermission::NoPanic,
    NumericContract::Strict,
};

constexpr CanonicalFunctionContractView
    mayIoFunctionContract{
        CanonicalPublicContractSchemaV0,
        std::span<const ParameterContract>{
            validParameters},
        validViewResult,
        std::span<const LifetimeDependency>{
            validLifetimeDependencies},
        std::span<const CapabilityRetention>{
            noCapabilityRetentions},
        std::span<const CallableUseContract>{
            noCallableUses},
        mayIoObservableSemantics,
        CallableCompletion::NormalOnly,
    };

constexpr auto ioNarrowingCompatibility =
    classifyCanonicalFunctionContractCompatibility(
        mayIoFunctionContract,
        validFunctionContract);

static_assert(
    ioNarrowingCompatibility.has_value());

static_assert(
    *ioNarrowingCompatibility ==
    CompatibilityDecision::Compatible);

constexpr auto ioWideningCompatibility =
    classifyCanonicalFunctionContractCompatibility(
        validFunctionContract,
        mayIoFunctionContract);

static_assert(
    ioWideningCompatibility.has_value());

static_assert(
    *ioWideningCompatibility ==
    CompatibilityDecision::Breaking);

// ----- Lifetime dependency set refinement -----

constexpr ResultContract ownedUnspecifiedResult{
    ResultOwnership::Owned,
    ResultRelation::unspecified(),
};

constexpr CanonicalFunctionContractView
    ownedNoDependencyContract{
        CanonicalPublicContractSchemaV0,
        std::span<const ParameterContract>{
            validParameters},
        ownedUnspecifiedResult,
        std::span<const LifetimeDependency>{
            noLifetimeDependencies},
        std::span<const CapabilityRetention>{
            noCapabilityRetentions},
        std::span<const CallableUseContract>{
            noCallableUses},
        strictPureObservableSemantics,
        CallableCompletion::NormalOnly,
    };

constexpr CanonicalFunctionContractView
    ownedWithDependencyContract{
        CanonicalPublicContractSchemaV0,
        std::span<const ParameterContract>{
            validParameters},
        ownedUnspecifiedResult,
        std::span<const LifetimeDependency>{
            validLifetimeDependencies},
        std::span<const CapabilityRetention>{
            noCapabilityRetentions},
        std::span<const CallableUseContract>{
            noCallableUses},
        strictPureObservableSemantics,
        CallableCompletion::NormalOnly,
    };

static_assert(
    isCanonicalFunctionContractWellFormed(
        ownedNoDependencyContract));

static_assert(
    isCanonicalFunctionContractWellFormed(
        ownedWithDependencyContract));

constexpr auto lifetimeGuaranteeStrengthening =
    classifyCanonicalFunctionContractCompatibility(
        ownedWithDependencyContract,
        ownedNoDependencyContract);

static_assert(
    lifetimeGuaranteeStrengthening.has_value());

static_assert(
    *lifetimeGuaranteeStrengthening ==
    CompatibilityDecision::Compatible);

constexpr auto lifetimeRestrictionAdded =
    classifyCanonicalFunctionContractCompatibility(
        ownedNoDependencyContract,
        ownedWithDependencyContract);

static_assert(
    lifetimeRestrictionAdded.has_value());

static_assert(
    *lifetimeRestrictionAdded ==
    CompatibilityDecision::Breaking);

// ----- Result relation refinement -----

constexpr CanonicalFunctionContractView
    borrowedUnspecifiedWithDependencyContract{
        CanonicalPublicContractSchemaV0,
        std::span<const ParameterContract>{
            validParameters},
        borrowedUnspecifiedResult,
        std::span<const LifetimeDependency>{
            validLifetimeDependencies},
        std::span<const CapabilityRetention>{
            noCapabilityRetentions},
        std::span<const CallableUseContract>{
            noCallableUses},
        strictPureObservableSemantics,
        CallableCompletion::NormalOnly,
    };

static_assert(
    isCanonicalFunctionContractWellFormed(
        borrowedUnspecifiedWithDependencyContract));

constexpr auto resultRelationRefinement =
    classifyCanonicalFunctionContractCompatibility(
        borrowedUnspecifiedWithDependencyContract,
        validFunctionContract);

static_assert(
    resultRelationRefinement.has_value());

static_assert(
    *resultRelationRefinement ==
    CompatibilityDecision::Compatible);

constexpr auto resultRelationGuaranteeLost =
    classifyCanonicalFunctionContractCompatibility(
        validFunctionContract,
        borrowedUnspecifiedWithDependencyContract);

static_assert(
    resultRelationGuaranteeLost.has_value());

static_assert(
    *resultRelationGuaranteeLost ==
    CompatibilityDecision::Breaking);

// ----- Capability retention add/remove -----

constexpr auto retentionRemovalCompatibility =
    classifyCanonicalFunctionContractCompatibility(
        validRetainedCapabilityContract,
        validFunctionContract);

static_assert(
    retentionRemovalCompatibility.has_value());

static_assert(
    *retentionRemovalCompatibility ==
    CompatibilityDecision::Compatible);

constexpr auto retentionAdditionCompatibility =
    classifyCanonicalFunctionContractCompatibility(
        validFunctionContract,
        validRetainedCapabilityContract);

static_assert(
    retentionAdditionCompatibility.has_value());

static_assert(
    *retentionAdditionCompatibility ==
    CompatibilityDecision::Breaking);

// Different entity-lifetime retirement anchors are intentionally unordered.
constexpr CapabilityRetention
    retentionUntilParameter0{
        parameter0Entity,
        AccessPermission::Read,
        RetirementAnchor::entityLifetime(
            parameter0Entity),
    };

constexpr std::array<CapabilityRetention, 1>
    parameterLifetimeRetentions{
        retentionUntilParameter0,
    };

constexpr CanonicalFunctionContractView
    parameterLifetimeRetentionContract{
        CanonicalPublicContractSchemaV0,
        std::span<const ParameterContract>{
            validParameters},
        validViewResult,
        std::span<const LifetimeDependency>{
            validLifetimeDependencies},
        std::span<const CapabilityRetention>{
            parameterLifetimeRetentions},
        std::span<const CallableUseContract>{
            noCallableUses},
        strictPureObservableSemantics,
        CallableCompletion::NormalOnly,
    };

static_assert(
    isCanonicalFunctionContractWellFormed(
        parameterLifetimeRetentionContract));

constexpr auto incomparableRetentionAnchors =
    classifyCanonicalFunctionContractCompatibility(
        validRetainedCapabilityContract,
        parameterLifetimeRetentionContract);

static_assert(
    incomparableRetentionAnchors.has_value());

static_assert(
    *incomparableRetentionAnchors ==
    CompatibilityDecision::Unknown);

// ----- Callable invocation envelope -----

constexpr std::array<CallableUseContract, 1>
    duringCallCallableUses{
        validDuringCallCallable,
    };

constexpr std::array<CallableUseContract, 1>
    afterReturnCallableUses{
        validAfterReturnResultBoundCallable,
    };

constexpr CanonicalFunctionContractView
    duringCallCallableContract{
        CanonicalPublicContractSchemaV0,
        std::span<const ParameterContract>{
            validParameters},
        validViewResult,
        std::span<const LifetimeDependency>{
            validLifetimeDependencies},
        std::span<const CapabilityRetention>{
            noCapabilityRetentions},
        std::span<const CallableUseContract>{
            duringCallCallableUses},
        strictPureObservableSemantics,
        CallableCompletion::NormalOnly,
    };

constexpr CanonicalFunctionContractView
    afterReturnCallableContract{
        CanonicalPublicContractSchemaV0,
        std::span<const ParameterContract>{
            validParameters},
        validViewResult,
        std::span<const LifetimeDependency>{
            validLifetimeDependencies},
        std::span<const CapabilityRetention>{
            noCapabilityRetentions},
        std::span<const CallableUseContract>{
            afterReturnCallableUses},
        strictPureObservableSemantics,
        CallableCompletion::NormalOnly,
    };

static_assert(
    isCanonicalFunctionContractWellFormed(
        duringCallCallableContract));

static_assert(
    isCanonicalFunctionContractWellFormed(
        afterReturnCallableContract));

constexpr auto callableNarrowingCompatibility =
    classifyCanonicalFunctionContractCompatibility(
        afterReturnCallableContract,
        duringCallCallableContract);

static_assert(
    callableNarrowingCompatibility.has_value());

static_assert(
    *callableNarrowingCompatibility ==
    CompatibilityDecision::Compatible);

constexpr auto callableWideningCompatibility =
    classifyCanonicalFunctionContractCompatibility(
        duringCallCallableContract,
        afterReturnCallableContract);

static_assert(
    callableWideningCompatibility.has_value());

static_assert(
    *callableWideningCompatibility ==
    CompatibilityDecision::Breaking);

constexpr CallableUseContract
    zeroOrOneDuringCallCallable{
        parameter0,
        RetirementAnchor::callBoundary(),
        InvocationPhase::DuringCall,
        InvocationConcurrency::Serial,
        InvocationCardinality::ZeroOrOne,
    };

constexpr std::array<CallableUseContract, 1>
    zeroOrOneCallableUses{
        zeroOrOneDuringCallCallable,
    };

constexpr CanonicalFunctionContractView
    zeroOrOneCallableContract{
        CanonicalPublicContractSchemaV0,
        std::span<const ParameterContract>{
            validParameters},
        validViewResult,
        std::span<const LifetimeDependency>{
            validLifetimeDependencies},
        std::span<const CapabilityRetention>{
            noCapabilityRetentions},
        std::span<const CallableUseContract>{
            zeroOrOneCallableUses},
        strictPureObservableSemantics,
        CallableCompletion::NormalOnly,
    };

constexpr auto cardinalityNarrowingCompatibility =
    classifyCanonicalFunctionContractCompatibility(
        duringCallCallableContract,
        zeroOrOneCallableContract);

static_assert(
    cardinalityNarrowingCompatibility.has_value());

static_assert(
    *cardinalityNarrowingCompatibility ==
    CompatibilityDecision::Compatible);

constexpr auto cardinalityWideningCompatibility =
    classifyCanonicalFunctionContractCompatibility(
        zeroOrOneCallableContract,
        duringCallCallableContract);

static_assert(
    cardinalityWideningCompatibility.has_value());

static_assert(
    *cardinalityWideningCompatibility ==
    CompatibilityDecision::Breaking);

// ----- Breaking dominates Unknown -----

constexpr CanonicalFunctionContractView
    parameterLifetimeRetentionMayIoContract{
        CanonicalPublicContractSchemaV0,
        std::span<const ParameterContract>{
            validParameters},
        validViewResult,
        std::span<const LifetimeDependency>{
            validLifetimeDependencies},
        std::span<const CapabilityRetention>{
            parameterLifetimeRetentions},
        std::span<const CallableUseContract>{
            noCallableUses},
        mayIoObservableSemantics,
        CallableCompletion::NormalOnly,
    };

constexpr auto breakingDominatesUnknown =
    classifyCanonicalFunctionContractCompatibility(
        validRetainedCapabilityContract,
        parameterLifetimeRetentionMayIoContract);

static_assert(
    breakingDominatesUnknown.has_value());

static_assert(
    *breakingDominatesUnknown ==
    CompatibilityDecision::Breaking);

// ----- Arity and invalid-input separation -----

constexpr std::array<ParameterContract, 1>
    oneParameter{
        validParameter0,
    };

constexpr CanonicalFunctionContractView
    oneParameterFunctionContract{
        CanonicalPublicContractSchemaV0,
        std::span<const ParameterContract>{
            oneParameter},
        validViewResult,
        std::span<const LifetimeDependency>{
            validLifetimeDependencies},
        std::span<const CapabilityRetention>{
            noCapabilityRetentions},
        std::span<const CallableUseContract>{
            noCallableUses},
        strictPureObservableSemantics,
        CallableCompletion::NormalOnly,
    };

static_assert(
    isCanonicalFunctionContractWellFormed(
        oneParameterFunctionContract));

constexpr auto arityChangeCompatibility =
    classifyCanonicalFunctionContractCompatibility(
        oneParameterFunctionContract,
        validFunctionContract);

static_assert(
    arityChangeCompatibility.has_value());

static_assert(
    *arityChangeCompatibility ==
    CompatibilityDecision::Breaking);

constexpr auto invalidInputCompatibility =
    classifyCanonicalFunctionContractCompatibility(
        invalidSchemaContract,
        validFunctionContract);

static_assert(
    !invalidInputCompatibility.has_value());


// === Canonical serialization/fingerprint tests ===

template <std::size_t N>
[[nodiscard]] constexpr std::array<std::uint8_t, N>
serializeContractCoreForTest(
    const CanonicalFunctionContractView& contract) {
  std::array<std::uint8_t, N> bytes{};

  if (!serializeCanonicalContractCoreV0Into(
          contract,
          std::span<std::uint8_t>{bytes}))
    return {};

  return bytes;
}

constexpr auto validContractSerializedSize =
    canonicalContractCoreV0SerializedSize(
        validFunctionContract);

static_assert(
    validContractSerializedSize.has_value());

constexpr std::size_t validContractByteCount =
    *validContractSerializedSize;

constexpr auto validContractBytes =
    serializeContractCoreForTest<
        validContractByteCount>(
            validFunctionContract);

static_assert(
    validContractBytes[0] ==
    static_cast<std::uint8_t>('D'));

static_assert(
    validContractBytes[1] ==
    static_cast<std::uint8_t>('U'));

static_assert(
    validContractBytes[2] ==
    static_cast<std::uint8_t>('J'));

static_assert(
    validContractBytes[3] ==
    static_cast<std::uint8_t>('C'));

static_assert(
    validContractBytes[4] ==
    static_cast<std::uint8_t>('C'));

static_assert(
    validContractBytes[5] ==
    static_cast<std::uint8_t>('I'));

static_assert(
    validContractBytes[6] ==
    static_cast<std::uint8_t>('R'));

static_assert(
    validContractBytes[7] ==
    static_cast<std::uint8_t>('0'));

static_assert(
    validContractBytes.back() == 0xee);

// === Step 236-B pre-freeze encoding certificates ===
//
// These pin structural encoding properties WITHOUT freezing the current
// exact byte sequence: Contract Core V0 schema/encoding remain pre-freeze.
// Exact-byte golden certificates are deferred to the first explicit
// Contract Core V0 freeze gate.

// Schema version and encoding version both participate in canonical
// identity: they are little-endian u32 fields immediately after the magic.
static_assert(
    validContractBytes[8] == 0 &&
    validContractBytes[9] == 0 &&
    validContractBytes[10] == 0 &&
    validContractBytes[11] == 0);

static_assert(
    validContractBytes[8 + 4] == 0 &&
    validContractBytes[9 + 4] == 0 &&
    validContractBytes[10 + 4] == 0 &&
    validContractBytes[11 + 4] == 0);

static_assert(
    CanonicalContractCoreEncodingVersionV0 ==
        0 &&
    CanonicalPublicContractSchemaV0 == 0);

// Serialization is deterministic: the same contract serialized twice is
// byte-identical.
constexpr auto validContractBytesAgain =
    serializeContractCoreForTest<
        validContractByteCount>(
            validFunctionContract);

static_assert(
    validContractBytes == validContractBytesAgain);

// Completion is a canonical field: it is the final semantic byte before the
// terminator.
static_assert(
    validContractBytes[
        validContractByteCount - 2] ==
    *contract_encoding_detail::canonicalTag(
        CallableCompletion::NormalOnly));

static_assert(
    *contract_encoding_detail::canonicalTag(
        CallableCompletion::NormalOnly) ==
    0xe1);

// Completion distinctions change canonical bytes.
constexpr CanonicalFunctionContractView
    mayDivergeFunctionContract{
        CanonicalPublicContractSchemaV0,
        std::span<const ParameterContract>{
            validParameters},
        validViewResult,
        std::span<const LifetimeDependency>{
            validLifetimeDependencies},
        std::span<const CapabilityRetention>{
            noCapabilityRetentions},
        std::span<const CallableUseContract>{
            noCallableUses},
        strictPureObservableSemantics,
        CallableCompletion::MayDiverge,
    };

constexpr auto mayDivergeContractBytes =
    serializeContractCoreForTest<
        validContractByteCount>(
            mayDivergeFunctionContract);

static_assert(
    validContractBytes != mayDivergeContractBytes);

static_assert(
    mayDivergeContractBytes[
        validContractByteCount - 2] ==
    *contract_encoding_detail::canonicalTag(
        CallableCompletion::MayDiverge));

// Global canonical-tag uniqueness certificate: every serialized enum tag is
// unique across all domains, so no two semantic domains share a wire byte.
constexpr std::array<std::uint8_t, 34>
    allCanonicalEnumTags{
        *contract_encoding_detail::canonicalTag(
            BoundaryOwnership::CallerRetains),
        *contract_encoding_detail::canonicalTag(
            BoundaryOwnership::OwnershipTransferred),
        *contract_encoding_detail::canonicalTag(
            AccessPermission::Read),
        *contract_encoding_detail::canonicalTag(
            AccessPermission::Mutate),
        *contract_encoding_detail::canonicalTag(
            ShapePermission::ShapeStable),
        *contract_encoding_detail::canonicalTag(
            ShapePermission::MayChangeShape),
        *contract_encoding_detail::canonicalTag(
            StoragePermission::StorageStable),
        *contract_encoding_detail::canonicalTag(
            StoragePermission::MayReplaceStorage),
        *contract_encoding_detail::canonicalTag(
            ResultOwnership::Owned),
        *contract_encoding_detail::canonicalTag(
            ResultOwnership::Borrowed),
        *contract_encoding_detail::canonicalTag(
            ResultRelation::Kind::SemanticallyIndependent),
        *contract_encoding_detail::canonicalTag(
            ResultRelation::Kind::
                SameValueInstanceAsParameter),
        *contract_encoding_detail::canonicalTag(
            ResultRelation::Kind::ViewOfParameter),
        *contract_encoding_detail::canonicalTag(
            ResultRelation::Kind::Unspecified),
        *contract_encoding_detail::canonicalTag(
            ContractEntityKind::Parameter),
        *contract_encoding_detail::canonicalTag(
            ContractEntityKind::Result),
        *contract_encoding_detail::canonicalTag(
            RetirementAnchorKind::CallBoundary),
        *contract_encoding_detail::canonicalTag(
            RetirementAnchorKind::EntityLifetime),
        *contract_encoding_detail::canonicalTag(
            IoPermission::NoIO),
        *contract_encoding_detail::canonicalTag(
            IoPermission::MayIO),
        *contract_encoding_detail::canonicalTag(
            PanicPermission::NoPanic),
        *contract_encoding_detail::canonicalTag(
            PanicPermission::MayPanic),
        *contract_encoding_detail::canonicalTag(
            NumericContract::Strict),
        *contract_encoding_detail::canonicalTag(
            InvocationPhase::DuringCall),
        *contract_encoding_detail::canonicalTag(
            InvocationPhase::MayAfterReturn),
        *contract_encoding_detail::canonicalTag(
            InvocationConcurrency::Serial),
        *contract_encoding_detail::canonicalTag(
            InvocationConcurrency::MayOverlap),
        *contract_encoding_detail::canonicalTag(
            InvocationCardinality::ZeroOrOne),
        *contract_encoding_detail::canonicalTag(
            InvocationCardinality::ExactlyOne),
        *contract_encoding_detail::canonicalTag(
            InvocationCardinality::ZeroOrMore),
        *contract_encoding_detail::canonicalTag(
            InvocationCardinality::OneOrMore),
        *contract_encoding_detail::canonicalTag(
            CallableCompletion::NormalOnly),
        *contract_encoding_detail::canonicalTag(
            CallableCompletion::MayDiverge),
        *contract_encoding_detail::canonicalTag(
            CallableCompletion::AlwaysDiverges),
    };

[[nodiscard]] constexpr bool
canonicalTagsAreGloballyUnique() {
  for (std::size_t i = 0;
       i < allCanonicalEnumTags.size();
       ++i) {
    for (std::size_t j = i + 1;
         j < allCanonicalEnumTags.size();
         ++j) {
      if (allCanonicalEnumTags[i] ==
          allCanonicalEnumTags[j])
        return false;
    }
  }

  return true;
}

static_assert(canonicalTagsAreGloballyUnique());

// Semantic changes must change canonical bytes.
constexpr auto mutateContractSerializedSize =
    canonicalContractCoreV0SerializedSize(
        mutateAccessFunctionContract);

static_assert(
    mutateContractSerializedSize.has_value());

static_assert(
    *mutateContractSerializedSize ==
    validContractByteCount);

constexpr auto mutateContractBytes =
    serializeContractCoreForTest<
        *mutateContractSerializedSize>(
            mutateAccessFunctionContract);

static_assert(
    validContractBytes !=
    mutateContractBytes);

// Build a two-retained-parameter contract so all set-like collections can be
// presented in opposite declaration orders.
constexpr ParameterContract retainedParameter1{
    parameter1,
    BoundaryOwnership::CallerRetains,
    std::optional<AccessPermission>{
        AccessPermission::Read},
    ShapePermission::ShapeStable,
    StoragePermission::StorageStable,
};

constexpr std::array<ParameterContract, 2>
    bothRetainedParameters{
        validParameter0,
        retainedParameter1,
    };

constexpr LifetimeDependency
    resultDependsOnParameter1{
        resultEntity,
        parameter1Entity,
    };

constexpr std::array<LifetimeDependency, 2>
    orderedLifetimeDependencies{
        resultDependsOnParameter0,
        resultDependsOnParameter1,
    };

constexpr std::array<LifetimeDependency, 2>
    reversedLifetimeDependencies{
        resultDependsOnParameter1,
        resultDependsOnParameter0,
    };

constexpr CapabilityRetention
    retentionOfParameter1UntilResult{
        parameter1Entity,
        AccessPermission::Read,
        resultLifetimeAnchor,
    };

constexpr std::array<CapabilityRetention, 2>
    orderedRetentions{
        validReadRetentionUntilResult,
        retentionOfParameter1UntilResult,
    };

constexpr std::array<CapabilityRetention, 2>
    reversedRetentions{
        retentionOfParameter1UntilResult,
        validReadRetentionUntilResult,
    };

constexpr CallableUseContract
    parameter1DuringCallCallable{
        parameter1,
        RetirementAnchor::callBoundary(),
        InvocationPhase::DuringCall,
        InvocationConcurrency::Serial,
        InvocationCardinality::ZeroOrOne,
    };

constexpr std::array<CallableUseContract, 2>
    orderedCallableUses{
        validDuringCallCallable,
        parameter1DuringCallCallable,
    };

constexpr std::array<CallableUseContract, 2>
    reversedCallableUses{
        parameter1DuringCallCallable,
        validDuringCallCallable,
    };

constexpr CanonicalFunctionContractView
    orderedDeclarationContract{
        CanonicalPublicContractSchemaV0,
        std::span<const ParameterContract>{
            bothRetainedParameters},
        borrowedUnspecifiedResult,
        std::span<const LifetimeDependency>{
            orderedLifetimeDependencies},
        std::span<const CapabilityRetention>{
            orderedRetentions},
        std::span<const CallableUseContract>{
            orderedCallableUses},
        strictPureObservableSemantics,
        CallableCompletion::NormalOnly,
    };

constexpr CanonicalFunctionContractView
    reversedDeclarationContract{
        CanonicalPublicContractSchemaV0,
        std::span<const ParameterContract>{
            bothRetainedParameters},
        borrowedUnspecifiedResult,
        std::span<const LifetimeDependency>{
            reversedLifetimeDependencies},
        std::span<const CapabilityRetention>{
            reversedRetentions},
        std::span<const CallableUseContract>{
            reversedCallableUses},
        strictPureObservableSemantics,
        CallableCompletion::NormalOnly,
    };

static_assert(
    isCanonicalFunctionContractWellFormed(
        orderedDeclarationContract));

static_assert(
    isCanonicalFunctionContractWellFormed(
        reversedDeclarationContract));

constexpr auto orderedDeclarationSize =
    canonicalContractCoreV0SerializedSize(
        orderedDeclarationContract);

constexpr auto reversedDeclarationSize =
    canonicalContractCoreV0SerializedSize(
        reversedDeclarationContract);

static_assert(
    orderedDeclarationSize.has_value());

static_assert(
    reversedDeclarationSize.has_value());

static_assert(
    *orderedDeclarationSize ==
    *reversedDeclarationSize);

constexpr auto orderedDeclarationBytes =
    serializeContractCoreForTest<
        *orderedDeclarationSize>(
            orderedDeclarationContract);

constexpr auto reversedDeclarationBytes =
    serializeContractCoreForTest<
        *reversedDeclarationSize>(
            reversedDeclarationContract);

// Declaration order of set-like CCIR relations is non-semantic.
static_assert(
    orderedDeclarationBytes ==
    reversedDeclarationBytes);

// The compatibility checker agrees that these are semantically equivalent
// under the currently modeled Contract Core v0 dimensions.
constexpr auto declarationOrderCompatibilityForward =
    classifyCanonicalFunctionContractCompatibility(
        orderedDeclarationContract,
        reversedDeclarationContract);

constexpr auto declarationOrderCompatibilityReverse =
    classifyCanonicalFunctionContractCompatibility(
        reversedDeclarationContract,
        orderedDeclarationContract);

static_assert(
    declarationOrderCompatibilityForward.has_value());

static_assert(
    declarationOrderCompatibilityReverse.has_value());

static_assert(
    *declarationOrderCompatibilityForward ==
    CompatibilityDecision::Compatible);

static_assert(
    *declarationOrderCompatibilityReverse ==
    CompatibilityDecision::Compatible);

// Invalid CCIR has no canonical serialization/fingerprint domain.
constexpr auto invalidContractSerializedSize =
    canonicalContractCoreV0SerializedSize(
        invalidSchemaContract);

static_assert(
    !invalidContractSerializedSize.has_value());

// === Adversarial validity/lifetime-support tests ===

constexpr auto invalidBoundaryOwnershipDiscriminant =
    static_cast<BoundaryOwnership>(0xff);

constexpr auto invalidAccessPermissionDiscriminant =
    static_cast<AccessPermission>(0xff);

constexpr auto invalidShapePermissionDiscriminant =
    static_cast<ShapePermission>(0xff);

constexpr auto invalidStoragePermissionDiscriminant =
    static_cast<StoragePermission>(0xff);

constexpr auto invalidResultOwnershipDiscriminant =
    static_cast<ResultOwnership>(0xff);

constexpr auto invalidIoPermissionDiscriminant =
    static_cast<IoPermission>(0xff);

constexpr auto invalidPanicPermissionDiscriminant =
    static_cast<PanicPermission>(0xff);

constexpr auto invalidNumericContractDiscriminant =
    static_cast<NumericContract>(0xff);

constexpr auto invalidInvocationPhaseDiscriminant =
    static_cast<InvocationPhase>(0xff);

constexpr auto invalidInvocationConcurrencyDiscriminant =
    static_cast<InvocationConcurrency>(0xff);

constexpr auto invalidInvocationCardinalityDiscriminant =
    static_cast<InvocationCardinality>(0xff);

constexpr ParameterContract
    invalidBoundaryOwnershipParameter{
        parameter0,
        invalidBoundaryOwnershipDiscriminant,
        std::optional<AccessPermission>{
            AccessPermission::Read},
        ShapePermission::ShapeStable,
        StoragePermission::StorageStable,
    };

static_assert(
    !isParameterContractWellFormed(
        invalidBoundaryOwnershipParameter,
        0,
        2));

constexpr ParameterContract
    invalidAccessDiscriminantParameter{
        parameter0,
        BoundaryOwnership::CallerRetains,
        std::optional<AccessPermission>{
            invalidAccessPermissionDiscriminant},
        ShapePermission::ShapeStable,
        StoragePermission::StorageStable,
    };

static_assert(
    !isParameterContractWellFormed(
        invalidAccessDiscriminantParameter,
        0,
        2));

constexpr ParameterContract
    invalidShapeDiscriminantParameter{
        parameter0,
        BoundaryOwnership::CallerRetains,
        std::optional<AccessPermission>{
            AccessPermission::Read},
        invalidShapePermissionDiscriminant,
        StoragePermission::StorageStable,
    };

static_assert(
    !isParameterContractWellFormed(
        invalidShapeDiscriminantParameter,
        0,
        2));

constexpr ParameterContract
    invalidStorageDiscriminantParameter{
        parameter0,
        BoundaryOwnership::CallerRetains,
        std::optional<AccessPermission>{
            AccessPermission::Read},
        ShapePermission::ShapeStable,
        invalidStoragePermissionDiscriminant,
    };

static_assert(
    !isParameterContractWellFormed(
        invalidStorageDiscriminantParameter,
        0,
        2));

constexpr CapabilityRetention
    invalidRetentionAccessDiscriminant{
        parameter0Entity,
        invalidAccessPermissionDiscriminant,
        resultLifetimeAnchor,
    };

static_assert(
    !isCapabilityRetentionWellFormed(
        invalidRetentionAccessDiscriminant,
        std::span<const ParameterContract>{
            validParameters}));

constexpr CallableUseContract
    invalidCallablePhaseDiscriminant{
        parameter0,
        RetirementAnchor::callBoundary(),
        invalidInvocationPhaseDiscriminant,
        InvocationConcurrency::Serial,
        InvocationCardinality::ZeroOrOne,
    };

constexpr CallableUseContract
    invalidCallableConcurrencyDiscriminant{
        parameter0,
        RetirementAnchor::callBoundary(),
        InvocationPhase::DuringCall,
        invalidInvocationConcurrencyDiscriminant,
        InvocationCardinality::ZeroOrOne,
    };

constexpr CallableUseContract
    invalidCallableCardinalityDiscriminant{
        parameter0,
        RetirementAnchor::callBoundary(),
        InvocationPhase::DuringCall,
        InvocationConcurrency::Serial,
        invalidInvocationCardinalityDiscriminant,
    };

static_assert(
    !isCallableUseContractWellFormed(
        invalidCallablePhaseDiscriminant,
        2));

static_assert(
    !isCallableUseContractWellFormed(
        invalidCallableConcurrencyDiscriminant,
        2));

static_assert(
    !isCallableUseContractWellFormed(
        invalidCallableCardinalityDiscriminant,
        2));

constexpr ResultContract
    invalidResultOwnershipContract{
        invalidResultOwnershipDiscriminant,
        viewOfParameter0,
    };

constexpr CanonicalFunctionContractView
    invalidResultOwnershipFunctionContract{
        CanonicalPublicContractSchemaV0,
        std::span<const ParameterContract>{
            validParameters},
        invalidResultOwnershipContract,
        std::span<const LifetimeDependency>{
            validLifetimeDependencies},
        std::span<const CapabilityRetention>{
            noCapabilityRetentions},
        std::span<const CallableUseContract>{
            noCallableUses},
        strictPureObservableSemantics,
        CallableCompletion::NormalOnly,
    };

static_assert(
    !isCanonicalFunctionContractWellFormed(
        invalidResultOwnershipFunctionContract));

constexpr ObservableSemantics
    invalidIoObservable{
        invalidIoPermissionDiscriminant,
        PanicPermission::NoPanic,
        NumericContract::Strict,
    };

constexpr ObservableSemantics
    invalidPanicObservable{
        IoPermission::NoIO,
        invalidPanicPermissionDiscriminant,
        NumericContract::Strict,
    };

constexpr ObservableSemantics
    invalidNumericObservable{
        IoPermission::NoIO,
        PanicPermission::NoPanic,
        invalidNumericContractDiscriminant,
    };

constexpr CanonicalFunctionContractView
    invalidIoFunctionContract{
        CanonicalPublicContractSchemaV0,
        std::span<const ParameterContract>{
            validParameters},
        validViewResult,
        std::span<const LifetimeDependency>{
            validLifetimeDependencies},
        std::span<const CapabilityRetention>{
            noCapabilityRetentions},
        std::span<const CallableUseContract>{
            noCallableUses},
        invalidIoObservable,
        CallableCompletion::NormalOnly,
    };

constexpr CanonicalFunctionContractView
    invalidPanicFunctionContract{
        CanonicalPublicContractSchemaV0,
        std::span<const ParameterContract>{
            validParameters},
        validViewResult,
        std::span<const LifetimeDependency>{
            validLifetimeDependencies},
        std::span<const CapabilityRetention>{
            noCapabilityRetentions},
        std::span<const CallableUseContract>{
            noCallableUses},
        invalidPanicObservable,
        CallableCompletion::NormalOnly,
    };

constexpr CanonicalFunctionContractView
    invalidNumericFunctionContract{
        CanonicalPublicContractSchemaV0,
        std::span<const ParameterContract>{
            validParameters},
        validViewResult,
        std::span<const LifetimeDependency>{
            validLifetimeDependencies},
        std::span<const CapabilityRetention>{
            noCapabilityRetentions},
        std::span<const CallableUseContract>{
            noCallableUses},
        invalidNumericObservable,
        CallableCompletion::NormalOnly,
    };

static_assert(
    !isCanonicalFunctionContractWellFormed(
        invalidIoFunctionContract));

static_assert(
    !isCanonicalFunctionContractWellFormed(
        invalidPanicFunctionContract));

static_assert(
    !isCanonicalFunctionContractWellFormed(
        invalidNumericFunctionContract));

static_assert(
    !canonicalContractCoreV0SerializedSize(
        invalidIoFunctionContract)
         .has_value());

// Retaining a caller-owned parameter until result retirement requires the
// result capability to depend on that source parameter.
constexpr CanonicalFunctionContractView
    retentionWithoutLifetimeSupportContract{
        CanonicalPublicContractSchemaV0,
        std::span<const ParameterContract>{
            validParameters},
        ownedUnspecifiedResult,
        std::span<const LifetimeDependency>{
            noLifetimeDependencies},
        std::span<const CapabilityRetention>{
            validCapabilityRetentions},
        std::span<const CallableUseContract>{
            noCallableUses},
        strictPureObservableSemantics,
        CallableCompletion::NormalOnly,
    };

static_assert(
    !isCanonicalFunctionContractWellFormed(
        retentionWithoutLifetimeSupportContract));

// Contract Core v0 has no parameter-to-parameter lifetime relation, so one
// parameter cannot be used as a nontrivial retirement anchor for a borrow
// sourced from another parameter.
constexpr CapabilityRetention
    retentionUntilOtherParameter{
        parameter0Entity,
        AccessPermission::Read,
        RetirementAnchor::entityLifetime(
            parameter1Entity),
    };

constexpr std::array<CapabilityRetention, 1>
    unsupportedOtherParameterRetentions{
        retentionUntilOtherParameter,
    };

constexpr CanonicalFunctionContractView
    unsupportedOtherParameterRetentionContract{
        CanonicalPublicContractSchemaV0,
        std::span<const ParameterContract>{
            validParameters},
        validViewResult,
        std::span<const LifetimeDependency>{
            validLifetimeDependencies},
        std::span<const CapabilityRetention>{
            unsupportedOtherParameterRetentions},
        std::span<const CallableUseContract>{
            noCallableUses},
        strictPureObservableSemantics,
        CallableCompletion::NormalOnly,
    };

static_assert(
    !isCanonicalFunctionContractWellFormed(
        unsupportedOtherParameterRetentionContract));

// A caller-retained callback surviving the call boundary needs the same
// lifetime support.
constexpr CanonicalFunctionContractView
    callerRetainedCallbackWithoutLifetimeSupport{
        CanonicalPublicContractSchemaV0,
        std::span<const ParameterContract>{
            validParameters},
        ownedUnspecifiedResult,
        std::span<const LifetimeDependency>{
            noLifetimeDependencies},
        std::span<const CapabilityRetention>{
            noCapabilityRetentions},
        std::span<const CallableUseContract>{
            afterReturnCallableUses},
        strictPureObservableSemantics,
        CallableCompletion::NormalOnly,
    };

static_assert(
    !isCanonicalFunctionContractWellFormed(
        callerRetainedCallbackWithoutLifetimeSupport));

// Ownership transfer is different: the callee owns parameter1, so a
// post-return callable capability does not require caller lifetime support.
constexpr CallableUseContract
    transferredAfterReturnCallable{
        parameter1,
        RetirementAnchor::entityLifetime(
            resultEntity),
        InvocationPhase::MayAfterReturn,
        InvocationConcurrency::Serial,
        InvocationCardinality::ZeroOrOne,
    };

constexpr std::array<CallableUseContract, 1>
    transferredAfterReturnCallableUses{
        transferredAfterReturnCallable,
    };

constexpr CanonicalFunctionContractView
    transferredCallbackOwnsLifetimeContract{
        CanonicalPublicContractSchemaV0,
        std::span<const ParameterContract>{
            validParameters},
        ownedUnspecifiedResult,
        std::span<const LifetimeDependency>{
            noLifetimeDependencies},
        std::span<const CapabilityRetention>{
            noCapabilityRetentions},
        std::span<const CallableUseContract>{
            transferredAfterReturnCallableUses},
        strictPureObservableSemantics,
        CallableCompletion::NormalOnly,
    };

static_assert(
    isCanonicalFunctionContractWellFormed(
        transferredCallbackOwnsLifetimeContract));
