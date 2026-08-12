#include "DualJ/Semantics/OwnedFunctionResultStaging.h"

#include <array>
#include <span>
#include <variant>

using namespace dualj::semantics;

namespace {

constexpr BindingFact vectorSource{
    BindingId{1},
    MvmTypeKind::VectorFloat64,
    InitState::Initialized,
    IdentityState::exact(ValueInstanceId{10}),
};

constexpr std::array<ValueRecord, 1> values{
    ValueRecord{
        ValueInstanceId{10},
        MvmTypeKind::VectorFloat64,
        StorageObjectId{77},
    },
};

constexpr std::array<CleanupObligation, 1> sourceCleanup{
    CleanupObligation{
        ValueInstanceId{10},
        CleanupScopeId{5},
        BindingId{1},
        true,
    },
};

constexpr std::array<CleanupObligation, 0> noCleanup{};

constexpr auto moved = stageOwnedFunctionResult(
    std::span<const ValueRecord>{values},
    std::span<const CleanupObligation>{sourceCleanup},
    vectorSource,
    FunctionResultTransferMode::Move,
    StagingId{100},
    CleanupScopeId{5},
    std::nullopt);

static_assert(moved.has_value());
static_assert(isOwnedResultStagingStateWellFormed(*moved));
static_assert(moved->source.init == InitState::Uninitialized);
static_assert(moved->sourceValue == moved->resultValue);
static_assert(moved->resultValue == ValueInstanceId{10});
static_assert(moved->resultRecord.storage == StorageObjectId{77});
static_assert(moved->cleanupResponsibility ==
              ResultCleanupResponsibility::CalleeStaging);
static_assert(std::holds_alternative<StagingId>(
    moved->cleanup->carrier));

// Move without active cleanup authority and Move after cleanup are invalid.
static_assert(!stageOwnedFunctionResult(
                   std::span<const ValueRecord>{values},
                   std::span<const CleanupObligation>{noCleanup},
                   vectorSource,
                   FunctionResultTransferMode::Move,
                   StagingId{100},
                   CleanupScopeId{5},
                   std::nullopt)
                   .has_value());

constexpr std::array<CleanupObligation, 1> retiredCleanup{
    CleanupObligation{
        ValueInstanceId{10},
        CleanupScopeId{5},
        BindingId{1},
        false,
    },
};
static_assert(!stageOwnedFunctionResult(
                   std::span<const ValueRecord>{values},
                   std::span<const CleanupObligation>{retiredCleanup},
                   vectorSource,
                   FunctionResultTransferMode::Move,
                   StagingId{100},
                   CleanupScopeId{5},
                   std::nullopt)
                   .has_value());

// A staging identifier already carrying any cleanup cannot be acquired a
// second time.
constexpr std::array<CleanupObligation, 2> doubleStageRegistry{
    sourceCleanup[0],
    CleanupObligation{
        ValueInstanceId{99},
        CleanupScopeId{5},
        StagingId{100},
        true,
    },
};
static_assert(!stageOwnedFunctionResult(
                   std::span<const ValueRecord>{values},
                   std::span<const CleanupObligation>{doubleStageRegistry},
                   vectorSource,
                   FunctionResultTransferMode::Move,
                   StagingId{100},
                   CleanupScopeId{5},
                   std::nullopt)
                   .has_value());

constexpr auto copied = stageOwnedFunctionResult(
    std::span<const ValueRecord>{values},
    std::span<const CleanupObligation>{sourceCleanup},
    vectorSource,
    FunctionResultTransferMode::Copy,
    StagingId{101},
    CleanupScopeId{5},
    ValueInstanceId{20});

static_assert(copied.has_value());
static_assert(copied->source == vectorSource);
static_assert(copied->sourceValue == ValueInstanceId{10});
static_assert(copied->resultValue == ValueInstanceId{20});
static_assert(!copied->resultRecord.storage.has_value());
static_assert(copied->cleanup->value == ValueInstanceId{20});

// Fresh ValueInstance is not used as evidence of different backing storage.
static_assert(copied->sourceValue != copied->resultValue);
static_assert(!copied->resultRecord.storage.has_value());

constexpr std::array<CleanupObligation, 1> stagedMoveCleanup{
    *moved->cleanup,
};
constexpr auto localsCleaned = completeCalleeLocalCleanup(
    *moved,
    std::span<const CleanupObligation>{stagedMoveCleanup});
static_assert(localsCleaned.has_value());

// Handoff cannot precede generic callee-local cleanup.
static_assert(!handoffOwnedResultAtBoundary(*moved).has_value());

constexpr auto handedOff = handoffOwnedResultAtBoundary(
    *localsCleaned);
static_assert(handedOff.has_value());
static_assert(handedOff->cleanupResponsibility ==
              ResultCleanupResponsibility::Boundary);
static_assert(!handedOff->cleanup.has_value());
static_assert(!handedOff->callerBinding.has_value());
static_assert(!handedOff->callerScope.has_value());

constexpr auto adopted = adoptOwnedResultByCaller(
    *handedOff,
    std::span<const CleanupObligation>{noCleanup},
    BindingId{500},
    CleanupScopeId{50});
static_assert(adopted.has_value());
static_assert(adopted->cleanupResponsibility ==
              ResultCleanupResponsibility::Caller);
static_assert(adopted->cleanup->value == ValueInstanceId{10});
static_assert(adopted->cleanup->scope == CleanupScopeId{50});
static_assert(std::get<BindingId>(adopted->cleanup->carrier) ==
              BindingId{500});

// Detachment, handoff, and adoption are each single-use transitions.
static_assert(!completeCalleeLocalCleanup(
                   *localsCleaned,
                   std::span<const CleanupObligation>{stagedMoveCleanup})
                   .has_value());
static_assert(!handoffOwnedResultAtBoundary(*handedOff).has_value());
static_assert(!adoptOwnedResultByCaller(
                   *adopted,
                   std::span<const CleanupObligation>{noCleanup},
                   BindingId{500},
                   CleanupScopeId{50})
                   .has_value());

constexpr std::array<CleanupObligation, 1> occupiedCallerCarrier{
    CleanupObligation{
        ValueInstanceId{900},
        CleanupScopeId{50},
        BindingId{500},
        true,
    },
};
static_assert(!adoptOwnedResultByCaller(
                   *handedOff,
                   std::span<const CleanupObligation>{occupiedCallerCarrier},
                   BindingId{500},
                   CleanupScopeId{50})
                   .has_value());

constexpr CleanupObligation unrelatedStaging{
    ValueInstanceId{99},
    CleanupScopeId{5},
    StagingId{100},
    true,
};
static_assert(!isCleanupObligationProtectedByResultStaging(
    unrelatedStaging,
    *moved));
static_assert(isCleanupObligationProtectedByResultStaging(
    *moved->cleanup,
    *moved));

constexpr OwnedResultStagingState malformedPhase{
    FunctionResultTransferMode::Move,
    static_cast<OwnedResultStagePhase>(0xff),
    moved->source,
    moved->sourceValue,
    moved->resultValue,
    moved->resultRecord,
    moved->staging,
    moved->calleeScope,
    moved->cleanupResponsibility,
    moved->cleanup,
    std::nullopt,
    std::nullopt,
};
static_assert(!isOwnedResultStagingStateWellFormed(malformedPhase));

} // namespace
