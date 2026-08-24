#include "DualJ/Semantics/SemanticState.h"
#include "DualJ/Semantics/SemanticTypes.h"
#include "DualJ/Semantics/TypeUniverse.h"

#include <array>
#include <cstdint>
#include <span>
#include <type_traits>
#include <variant>

using namespace dualj::semantics;

static_assert(!std::is_same_v<BindingId, ValueInstanceId>);
static_assert(!std::is_same_v<BindingId, StorageObjectId>);
static_assert(!std::is_same_v<BindingId, CleanupScopeId>);
static_assert(!std::is_same_v<BindingId, StagingId>);

static_assert(!std::is_convertible_v<std::uint64_t, BindingId>);
static_assert(!std::is_convertible_v<BindingId, ValueInstanceId>);
static_assert(!std::is_constructible_v<BindingId, ValueInstanceId>);

static_assert(BindingId{7}.value() == 7);
static_assert(BindingId{1} == BindingId{1});
static_assert(BindingId{1} != BindingId{2});
static_assert(BindingId{1} < BindingId{2});

// Frozen builtin behavior table, queried through the unified
// SemanticType semantics authority.
static_assert(
    intrinsicTypeSemantics(SemanticType::builtin(
        BuiltinTypeKind::Float64))
        ->assignmentMode == AssignmentMode::Copy);
static_assert(
    intrinsicTypeSemantics(SemanticType::builtin(
        BuiltinTypeKind::Int64))
        ->assignmentMode == AssignmentMode::Copy);
static_assert(
    intrinsicTypeSemantics(SemanticType::builtin(
        BuiltinTypeKind::Bool))
        ->assignmentMode == AssignmentMode::Copy);
static_assert(
    intrinsicTypeSemantics(SemanticType::builtin(
        BuiltinTypeKind::VectorFloat64))
        ->assignmentMode == AssignmentMode::Move);

static_assert(
    !intrinsicTypeSemantics(SemanticType::builtin(
         BuiltinTypeKind::Float64))
         ->requiresCleanup);
static_assert(
    !intrinsicTypeSemantics(SemanticType::builtin(
         BuiltinTypeKind::Int64))
         ->requiresCleanup);
static_assert(
    !intrinsicTypeSemantics(SemanticType::builtin(
         BuiltinTypeKind::Bool))
         ->requiresCleanup);
static_assert(
    intrinsicTypeSemantics(SemanticType::builtin(
        BuiltinTypeKind::VectorFloat64))
        ->requiresCleanup);

// The builtin-only widening and the intrinsic query agree.
static_assert(
    builtinTypeSemantics(BuiltinTypeKind::VectorFloat64) ==
    TypeSemantics{AssignmentMode::Move, true});

// A nominal SemanticType has no intrinsic semantics. Unknown is never
// guessed as Copy or no-cleanup. (Nominal VALUES only exist at runtime
// from a real TypeUniverse -- identity constructors are closed -- so the
// nominal-value assertions live in main(); the compile-time coverage
// here keeps the structural facts.)
static_assert(std::is_convertible_v<BuiltinTypeKind, SemanticType>);

// SemanticType identity: builtin kinds keep their distinct identities,
// and builtin/nominal variant tags never coincide.
static_assert(SemanticType::builtin(BuiltinTypeKind::Float64) ==
              SemanticType::builtin(BuiltinTypeKind::Float64));
static_assert(SemanticType::builtin(BuiltinTypeKind::Float64) !=
              SemanticType::builtin(BuiltinTypeKind::Int64));
static_assert(
    SemanticType::builtin(BuiltinTypeKind::Bool).asBuiltin() ==
    BuiltinTypeKind::Bool);

// Nominal type identity IDs form their own strong-ID families, disjoint
// from the identity-domain family and from every value/binding/storage
// family.
static_assert(!std::is_same_v<TypeDeclarationId, NominalTypeInstanceId>);
static_assert(!std::is_same_v<TypeDeclarationId, BindingId>);
static_assert(!std::is_same_v<NominalTypeInstanceId, ValueInstanceId>);
static_assert(!std::is_same_v<TypeUniverseId, BindingId>);
static_assert(!std::is_same_v<TypeUniverseId, TypeDeclarationId>);
static_assert(!std::is_same_v<TypeUniverseId, NominalTypeInstanceId>);
static_assert(
    !std::is_convertible_v<std::uint64_t, TypeUniverseId>);
static_assert(
    !std::is_convertible_v<std::uint64_t, TypeDeclarationId>);
static_assert(
    !std::is_convertible_v<std::uint64_t, NominalTypeInstanceId>);
static_assert(
    !std::is_constructible_v<TypeDeclarationId, std::uint64_t>);
static_assert(
    !std::is_constructible_v<NominalTypeInstanceId, std::uint64_t>);
static_assert(!std::is_convertible_v<BindingId, TypeDeclarationId>);
static_assert(!std::is_convertible_v<ValueInstanceId, TypeDeclarationId>);
static_assert(!std::is_constructible_v<TypeDeclarationId, BindingId>);
static_assert(
    !std::is_convertible_v<TypeDeclarationId, NominalTypeInstanceId>);

// SemanticType never implicitly degrades back into a builtin kind.
static_assert(std::is_convertible_v<BuiltinTypeKind, SemanticType>);
static_assert(!std::is_convertible_v<SemanticType, BuiltinTypeKind>);

constexpr auto noneIdentity = IdentityState::none();
constexpr auto exactZeroIdentity =
    IdentityState::exact(ValueInstanceId{0});
constexpr auto exactSevenIdentity =
    IdentityState::exact(ValueInstanceId{7});
constexpr auto choiceIdentity = IdentityState::choice();
constexpr auto unknownIdentity = IdentityState::unknown();

static_assert(noneIdentity.kind() == IdentityState::Kind::None);
static_assert(!noneIdentity.isExact());
static_assert(!noneIdentity.exactValue().has_value());

static_assert(exactZeroIdentity.kind() == IdentityState::Kind::Exact);
static_assert(exactZeroIdentity.isExact());
static_assert(exactZeroIdentity.exactValue().has_value());
static_assert(exactZeroIdentity.exactValue()->value() == 0);

static_assert(exactSevenIdentity.exactValue().has_value());
static_assert(exactSevenIdentity.exactValue()->value() == 7);

static_assert(choiceIdentity.kind() == IdentityState::Kind::Choice);
static_assert(!choiceIdentity.isExact());
static_assert(!choiceIdentity.exactValue().has_value());

static_assert(unknownIdentity.kind() == IdentityState::Kind::Unknown);
static_assert(!unknownIdentity.isExact());
static_assert(!unknownIdentity.exactValue().has_value());

static_assert(IdentityState::exact(ValueInstanceId{7}) ==
              IdentityState::exact(ValueInstanceId{7}));
static_assert(IdentityState::exact(ValueInstanceId{7}) !=
              IdentityState::exact(ValueInstanceId{8}));
static_assert(IdentityState::none() != IdentityState::unknown());

constexpr BindingFact validUninitializedBinding{
    BindingId{100},
    MvmTypeKind::Float64,
    InitState::Uninitialized,
    IdentityState::none(),
};

constexpr BindingFact validInitializedBinding{
    BindingId{101},
    MvmTypeKind::Float64,
    InitState::Initialized,
    IdentityState::exact(ValueInstanceId{200}),
};

constexpr BindingFact invalidUninitializedExactBinding{
    BindingId{102},
    MvmTypeKind::Float64,
    InitState::Uninitialized,
    IdentityState::exact(ValueInstanceId{201}),
};

constexpr BindingFact invalidInitializedNoneBinding{
    BindingId{103},
    MvmTypeKind::Float64,
    InitState::Initialized,
    IdentityState::none(),
};

constexpr BindingFact invalidUninitializedChoiceBinding{
    BindingId{104},
    MvmTypeKind::Float64,
    InitState::Uninitialized,
    IdentityState::choice(),
};

constexpr BindingFact invalidInitializedChoiceBinding{
    BindingId{105},
    MvmTypeKind::Float64,
    InitState::Initialized,
    IdentityState::choice(),
};

constexpr BindingFact invalidUninitializedUnknownBinding{
    BindingId{106},
    MvmTypeKind::Float64,
    InitState::Uninitialized,
    IdentityState::unknown(),
};

constexpr BindingFact invalidInitializedUnknownBinding{
    BindingId{107},
    MvmTypeKind::Float64,
    InitState::Initialized,
    IdentityState::unknown(),
};

static_assert(
    isStraightLineBindingFactWellFormed(validUninitializedBinding));
static_assert(
    isStraightLineBindingFactWellFormed(validInitializedBinding));

static_assert(
    !isStraightLineBindingFactWellFormed(
        invalidUninitializedExactBinding));
static_assert(
    !isStraightLineBindingFactWellFormed(
        invalidInitializedNoneBinding));
static_assert(
    !isStraightLineBindingFactWellFormed(
        invalidUninitializedChoiceBinding));
static_assert(
    !isStraightLineBindingFactWellFormed(
        invalidInitializedChoiceBinding));
static_assert(
    !isStraightLineBindingFactWellFormed(
        invalidUninitializedUnknownBinding));
static_assert(
    !isStraightLineBindingFactWellFormed(
        invalidInitializedUnknownBinding));

constexpr std::array<ValueRecord, 0> emptyValueRegistry{};

constexpr std::array<ValueRecord, 2> populatedValueRegistry{{
    ValueRecord{
        ValueInstanceId{7},
        MvmTypeKind::Float64,
        std::nullopt,
    },
    ValueRecord{
        ValueInstanceId{9},
        MvmTypeKind::VectorFloat64,
        StorageObjectId{300},
    },
}};

static_assert(
    isFreshValueInstanceId(
        std::span<const ValueRecord>{emptyValueRegistry},
        ValueInstanceId{0}));

static_assert(
    !isFreshValueInstanceId(
        std::span<const ValueRecord>{populatedValueRegistry},
        ValueInstanceId{7}));

static_assert(
    isFreshValueInstanceId(
        std::span<const ValueRecord>{populatedValueRegistry},
        ValueInstanceId{8}));

static_assert(
    !isFreshValueInstanceId(
        std::span<const ValueRecord>{populatedValueRegistry},
        ValueInstanceId{9}));

static_assert(
    isValueRegistryWellFormed(
        std::span<const ValueRecord>{emptyValueRegistry}));

static_assert(
    isValueRegistryWellFormed(
        std::span<const ValueRecord>{populatedValueRegistry}));

constexpr std::array<ValueRecord, 2> duplicateValueRegistry{{
    ValueRecord{
        ValueInstanceId{7},
        MvmTypeKind::Float64,
        std::nullopt,
    },
    ValueRecord{
        ValueInstanceId{7},
        MvmTypeKind::Float64,
        std::nullopt,
    },
}};

static_assert(
    !isValueRegistryWellFormed(
        std::span<const ValueRecord>{duplicateValueRegistry}));

constexpr std::array<CleanupObligation, 0> emptyCleanupRegistry{};

constexpr std::array<CleanupObligation, 1> singleCleanupRegistry{{
    CleanupObligation{
        ValueInstanceId{300},
        CleanupScopeId{1},
        BindingId{700},
        true,
    },
}};

constexpr std::array<CleanupObligation, 2> validCleanupRegistry{{
    CleanupObligation{
        ValueInstanceId{300},
        CleanupScopeId{1},
        BindingId{700},
        true,
    },
    CleanupObligation{
        ValueInstanceId{301},
        CleanupScopeId{2},
        StagingId{800},
        false,
    },
}};

constexpr std::array<CleanupObligation, 2> duplicateCleanupRegistry{{
    CleanupObligation{
        ValueInstanceId{300},
        CleanupScopeId{1},
        BindingId{700},
        true,
    },
    CleanupObligation{
        ValueInstanceId{300},
        CleanupScopeId{2},
        StagingId{800},
        false,
    },
}};

static_assert(
    isCleanupRegistryWellFormed(
        std::span<const CleanupObligation>{emptyCleanupRegistry}));

static_assert(
    isCleanupRegistryWellFormed(
        std::span<const CleanupObligation>{singleCleanupRegistry}));

static_assert(
    isCleanupRegistryWellFormed(
        std::span<const CleanupObligation>{validCleanupRegistry}));

static_assert(
    !isCleanupRegistryWellFormed(
        std::span<const CleanupObligation>{duplicateCleanupRegistry}));

constexpr std::array<CleanupObligation, 1>
    moveCleanupRegistry{{
        CleanupObligation{
            ValueInstanceId{300},
            CleanupScopeId{42},
            BindingId{700},
            true,
        },
    }};

constexpr auto successfulCleanupTransfer =
    transferActiveCleanupCarrierForMove(
        std::span<const CleanupObligation>{moveCleanupRegistry},
        ValueInstanceId{300},
        BindingId{700},
        BindingId{701});

static_assert(successfulCleanupTransfer.has_value());

static_assert(
    successfulCleanupTransfer->value ==
    ValueInstanceId{300});
static_assert(
    successfulCleanupTransfer->scope ==
    CleanupScopeId{42});
static_assert(successfulCleanupTransfer->active);

static_assert(
    std::holds_alternative<BindingId>(
        successfulCleanupTransfer->carrier));
static_assert(
    std::get<BindingId>(
        successfulCleanupTransfer->carrier) ==
    BindingId{701});

constexpr std::array<CleanupObligation, 1>
    inactiveMoveCleanupRegistry{{
        CleanupObligation{
            ValueInstanceId{300},
            CleanupScopeId{42},
            BindingId{700},
            false,
        },
    }};

constexpr auto rejectedInactiveCleanupTransfer =
    transferActiveCleanupCarrierForMove(
        std::span<const CleanupObligation>{inactiveMoveCleanupRegistry},
        ValueInstanceId{300},
        BindingId{700},
        BindingId{701});

static_assert(
    !rejectedInactiveCleanupTransfer.has_value());

constexpr std::array<CleanupObligation, 1>
    stagedMoveCleanupRegistry{{
        CleanupObligation{
            ValueInstanceId{300},
            CleanupScopeId{42},
            StagingId{800},
            true,
        },
    }};

constexpr auto rejectedStagedCleanupTransfer =
    transferActiveCleanupCarrierForMove(
        std::span<const CleanupObligation>{stagedMoveCleanupRegistry},
        ValueInstanceId{300},
        BindingId{700},
        BindingId{701});

static_assert(
    !rejectedStagedCleanupTransfer.has_value());

constexpr std::array<CleanupObligation, 1>
    wrongCarrierCleanupRegistry{{
        CleanupObligation{
            ValueInstanceId{300},
            CleanupScopeId{42},
            BindingId{702},
            true,
        },
    }};

constexpr auto rejectedWrongCarrierCleanupTransfer =
    transferActiveCleanupCarrierForMove(
        std::span<const CleanupObligation>{wrongCarrierCleanupRegistry},
        ValueInstanceId{300},
        BindingId{700},
        BindingId{701});

static_assert(
    !rejectedWrongCarrierCleanupTransfer.has_value());

constexpr auto rejectedMissingCleanupTransfer =
    transferActiveCleanupCarrierForMove(
        std::span<const CleanupObligation>{moveCleanupRegistry},
        ValueInstanceId{301},
        BindingId{700},
        BindingId{701});

static_assert(
    !rejectedMissingCleanupTransfer.has_value());

constexpr BindingFact overwriteDestinationBinding{
    BindingId{900},
    MvmTypeKind::VectorFloat64,
    InitState::Initialized,
    IdentityState::exact(ValueInstanceId{400}),
};

constexpr auto successfulDestinationRetirement =
    retireDestinationBindingForOverwrite(
        overwriteDestinationBinding);

static_assert(successfulDestinationRetirement.has_value());

static_assert(
    successfulDestinationRetirement->binding ==
    overwriteDestinationBinding.binding);
static_assert(
    successfulDestinationRetirement->type ==
    overwriteDestinationBinding.type);
static_assert(
    successfulDestinationRetirement->init ==
    InitState::Uninitialized);
static_assert(
    successfulDestinationRetirement->identity ==
    IdentityState::none());

constexpr std::array<CleanupObligation, 1>
    overwriteCleanupRegistry{{
        CleanupObligation{
            ValueInstanceId{400},
            CleanupScopeId{88},
            BindingId{900},
            true,
        },
    }};

constexpr auto successfulCleanupRetirement =
    retireActiveCleanupForOverwrite(
        std::span<const CleanupObligation>{overwriteCleanupRegistry},
        ValueInstanceId{400},
        BindingId{900});

static_assert(successfulCleanupRetirement.has_value());

static_assert(
    successfulCleanupRetirement->value ==
    ValueInstanceId{400});
static_assert(
    successfulCleanupRetirement->scope ==
    CleanupScopeId{88});
static_assert(
    !successfulCleanupRetirement->active);

static_assert(
    std::holds_alternative<BindingId>(
        successfulCleanupRetirement->carrier));
static_assert(
    std::get<BindingId>(
        successfulCleanupRetirement->carrier) ==
    BindingId{900});

constexpr std::array<CleanupObligation, 1>
    retiredCleanupRegistry{{
        *successfulCleanupRetirement,
    }};

constexpr auto rejectedSecondCleanupRetirement =
    retireActiveCleanupForOverwrite(
        std::span<const CleanupObligation>{retiredCleanupRegistry},
        ValueInstanceId{400},
        BindingId{900});

static_assert(
    !rejectedSecondCleanupRetirement.has_value());

constexpr std::array<ValueRecord, 1>
    overwriteVectorValueRegistry{{
        ValueRecord{
            ValueInstanceId{400},
            MvmTypeKind::VectorFloat64,
            StorageObjectId{444},
        },
    }};

constexpr auto successfulVectorOldDestinationRetirement =
    retireOldDestinationForOverwrite(
        std::span<const ValueRecord>{overwriteVectorValueRegistry},
        std::span<const CleanupObligation>{overwriteCleanupRegistry},
        overwriteDestinationBinding);

static_assert(
    successfulVectorOldDestinationRetirement.has_value());

static_assert(
    successfulVectorOldDestinationRetirement->destination.binding ==
    BindingId{900});
static_assert(
    successfulVectorOldDestinationRetirement->destination.init ==
    InitState::Uninitialized);
static_assert(
    successfulVectorOldDestinationRetirement->destination.identity ==
    IdentityState::none());
static_assert(
    successfulVectorOldDestinationRetirement->overwrittenValue ==
    ValueInstanceId{400});

static_assert(
    successfulVectorOldDestinationRetirement->cleanup.has_value());
static_assert(
    successfulVectorOldDestinationRetirement->cleanup->value ==
    ValueInstanceId{400});
static_assert(
    successfulVectorOldDestinationRetirement->cleanup->scope ==
    CleanupScopeId{88});
static_assert(
    !successfulVectorOldDestinationRetirement->cleanup->active);
static_assert(
    std::get<BindingId>(
        successfulVectorOldDestinationRetirement->cleanup->carrier) ==
    BindingId{900});

constexpr BindingFact scalarOverwriteDestination{
    BindingId{901},
    MvmTypeKind::Float64,
    InitState::Initialized,
    IdentityState::exact(ValueInstanceId{401}),
};

constexpr std::array<ValueRecord, 1>
    scalarOverwriteValueRegistry{{
        ValueRecord{
            ValueInstanceId{401},
            MvmTypeKind::Float64,
            std::nullopt,
        },
    }};

constexpr auto successfulScalarOldDestinationRetirement =
    retireOldDestinationForOverwrite(
        std::span<const ValueRecord>{scalarOverwriteValueRegistry},
        std::span<const CleanupObligation>{emptyCleanupRegistry},
        scalarOverwriteDestination);

static_assert(
    successfulScalarOldDestinationRetirement.has_value());

static_assert(
    successfulScalarOldDestinationRetirement->destination.binding ==
    BindingId{901});
static_assert(
    successfulScalarOldDestinationRetirement->destination.init ==
    InitState::Uninitialized);
static_assert(
    successfulScalarOldDestinationRetirement->destination.identity ==
    IdentityState::none());
static_assert(
    successfulScalarOldDestinationRetirement->overwrittenValue ==
    ValueInstanceId{401});
static_assert(
    !successfulScalarOldDestinationRetirement->cleanup.has_value());

constexpr std::array<ValueRecord, 2>
    scalarCopyOverwriteValueRegistry{{
        ValueRecord{
            ValueInstanceId{200},
            MvmTypeKind::Float64,
            std::nullopt,
        },
        ValueRecord{
            ValueInstanceId{401},
            MvmTypeKind::Float64,
            std::nullopt,
        },
    }};

constexpr auto successfulScalarCopyOverwrite =
    copyAssignOverwritingInitializedDestination(
        std::span<const ValueRecord>{scalarCopyOverwriteValueRegistry},
        std::span<const CleanupObligation>{emptyCleanupRegistry},
        validInitializedBinding,
        scalarOverwriteDestination,
        ValueInstanceId{402});

static_assert(successfulScalarCopyOverwrite.has_value());

static_assert(
    successfulScalarCopyOverwrite->source ==
    validInitializedBinding);

static_assert(
    successfulScalarCopyOverwrite->destination.binding ==
    scalarOverwriteDestination.binding);
static_assert(
    successfulScalarCopyOverwrite->destination.type ==
    MvmTypeKind::Float64);
static_assert(
    successfulScalarCopyOverwrite->destination.init ==
    InitState::Initialized);
static_assert(
    successfulScalarCopyOverwrite->destination.identity ==
    IdentityState::exact(ValueInstanceId{402}));

static_assert(
    successfulScalarCopyOverwrite->overwrittenValue ==
    ValueInstanceId{401});

static_assert(
    successfulScalarCopyOverwrite->createdValue.value ==
    ValueInstanceId{402});
static_assert(
    successfulScalarCopyOverwrite->createdValue.type ==
    MvmTypeKind::Float64);
static_assert(
    !successfulScalarCopyOverwrite->createdValue.storage.has_value());

constexpr auto rejectedOrdinaryScalarSelfOverwrite =
    copyAssignOverwritingInitializedDestination(
        std::span<const ValueRecord>{scalarOverwriteValueRegistry},
        std::span<const CleanupObligation>{emptyCleanupRegistry},
        scalarOverwriteDestination,
        scalarOverwriteDestination,
        ValueInstanceId{410});

static_assert(
    !rejectedOrdinaryScalarSelfOverwrite.has_value());

constexpr auto successfulScalarCopySelfAssignment =
    selfAssignCopyWithFreshValue(
        std::span<const ValueRecord>{scalarOverwriteValueRegistry},
        std::span<const CleanupObligation>{emptyCleanupRegistry},
        scalarOverwriteDestination,
        ValueInstanceId{410});

static_assert(
    successfulScalarCopySelfAssignment.has_value());

static_assert(
    successfulScalarCopySelfAssignment->binding.binding ==
    scalarOverwriteDestination.binding);
static_assert(
    successfulScalarCopySelfAssignment->binding.type ==
    MvmTypeKind::Float64);
static_assert(
    successfulScalarCopySelfAssignment->binding.init ==
    InitState::Initialized);
static_assert(
    successfulScalarCopySelfAssignment->binding.identity ==
    IdentityState::exact(ValueInstanceId{410}));

static_assert(
    successfulScalarCopySelfAssignment->overwrittenValue ==
    ValueInstanceId{401});

static_assert(
    successfulScalarCopySelfAssignment->createdValue.value ==
    ValueInstanceId{410});
static_assert(
    successfulScalarCopySelfAssignment->createdValue.type ==
    MvmTypeKind::Float64);
static_assert(
    !successfulScalarCopySelfAssignment
         ->createdValue.storage.has_value());

constexpr auto rejectedScalarCopySelfAssignmentReusedValue =
    selfAssignCopyWithFreshValue(
        std::span<const ValueRecord>{scalarOverwriteValueRegistry},
        std::span<const CleanupObligation>{emptyCleanupRegistry},
        scalarOverwriteDestination,
        ValueInstanceId{401});

static_assert(
    !rejectedScalarCopySelfAssignmentReusedValue.has_value());

constexpr std::array<ValueRecord, 1> copyValueRegistry{{
    ValueRecord{
        ValueInstanceId{200},
        MvmTypeKind::Float64,
        std::nullopt,
    },
}};

constexpr auto successfulCopy =
    copyAssignIntoUninitialized(
        std::span<const ValueRecord>{copyValueRegistry},
        validInitializedBinding,
        validUninitializedBinding,
        ValueInstanceId{201});

static_assert(successfulCopy.has_value());

static_assert(
    successfulCopy->source == validInitializedBinding);

static_assert(
    successfulCopy->destination.binding ==
    validUninitializedBinding.binding);
static_assert(
    successfulCopy->destination.type ==
    MvmTypeKind::Float64);
static_assert(
    successfulCopy->destination.init ==
    InitState::Initialized);
static_assert(
    successfulCopy->destination.identity ==
    IdentityState::exact(ValueInstanceId{201}));

static_assert(
    successfulCopy->createdValue.value ==
    ValueInstanceId{201});
static_assert(
    successfulCopy->createdValue.type ==
    MvmTypeKind::Float64);
static_assert(
    !successfulCopy->createdValue.storage.has_value());

constexpr auto rejectedCopyReusedValue =
    copyAssignIntoUninitialized(
        std::span<const ValueRecord>{copyValueRegistry},
        validInitializedBinding,
        validUninitializedBinding,
        ValueInstanceId{200});

static_assert(!rejectedCopyReusedValue.has_value());

constexpr auto rejectedCopyMissingSourceRecord =
    copyAssignIntoUninitialized(
        std::span<const ValueRecord>{emptyValueRegistry},
        validInitializedBinding,
        validUninitializedBinding,
        ValueInstanceId{201});

static_assert(!rejectedCopyMissingSourceRecord.has_value());

constexpr std::array<ValueRecord, 1> mismatchedSourceTypeRegistry{{
    ValueRecord{
        ValueInstanceId{200},
        MvmTypeKind::Int64,
        std::nullopt,
    },
}};

constexpr auto rejectedCopySourceRecordTypeMismatch =
    copyAssignIntoUninitialized(
        std::span<const ValueRecord>{mismatchedSourceTypeRegistry},
        validInitializedBinding,
        validUninitializedBinding,
        ValueInstanceId{201});

static_assert(
    !rejectedCopySourceRecordTypeMismatch.has_value());

constexpr BindingFact vectorInitializedBinding{
    BindingId{108},
    MvmTypeKind::VectorFloat64,
    InitState::Initialized,
    IdentityState::exact(ValueInstanceId{300}),
};

constexpr BindingFact vectorUninitializedBinding{
    BindingId{109},
    MvmTypeKind::VectorFloat64,
    InitState::Uninitialized,
    IdentityState::none(),
};

constexpr std::array<ValueRecord, 1> vectorValueRegistry{{
    ValueRecord{
        ValueInstanceId{300},
        MvmTypeKind::VectorFloat64,
        std::nullopt,
    },
}};

constexpr auto rejectedVectorThroughCopy =
    copyAssignIntoUninitialized(
        std::span<const ValueRecord>{vectorValueRegistry},
        vectorInitializedBinding,
        vectorUninitializedBinding,
        ValueInstanceId{301});

static_assert(!rejectedVectorThroughCopy.has_value());

constexpr auto successfulMoveBinding =
    moveBindingIdentityIntoUninitialized(
        std::span<const ValueRecord>{vectorValueRegistry},
        vectorInitializedBinding,
        vectorUninitializedBinding);

static_assert(successfulMoveBinding.has_value());

static_assert(
    successfulMoveBinding->source.binding ==
    vectorInitializedBinding.binding);
static_assert(
    successfulMoveBinding->source.type ==
    MvmTypeKind::VectorFloat64);
static_assert(
    successfulMoveBinding->source.init ==
    InitState::Uninitialized);
static_assert(
    successfulMoveBinding->source.identity ==
    IdentityState::none());

static_assert(
    successfulMoveBinding->destination.binding ==
    vectorUninitializedBinding.binding);
static_assert(
    successfulMoveBinding->destination.type ==
    MvmTypeKind::VectorFloat64);
static_assert(
    successfulMoveBinding->destination.init ==
    InitState::Initialized);
static_assert(
    successfulMoveBinding->destination.identity ==
    IdentityState::exact(ValueInstanceId{300}));

static_assert(
    successfulMoveBinding->movedValue ==
    ValueInstanceId{300});

constexpr BindingFact sameBindingVectorDestination{
    vectorInitializedBinding.binding,
    MvmTypeKind::VectorFloat64,
    InitState::Uninitialized,
    IdentityState::none(),
};

constexpr auto rejectedMoveBindingSameBinding =
    moveBindingIdentityIntoUninitialized(
        std::span<const ValueRecord>{vectorValueRegistry},
        vectorInitializedBinding,
        sameBindingVectorDestination);

static_assert(
    !rejectedMoveBindingSameBinding.has_value());

constexpr std::array<CleanupObligation, 1>
    vectorMoveCleanupRegistry{{
        CleanupObligation{
            ValueInstanceId{300},
            CleanupScopeId{77},
            vectorInitializedBinding.binding,
            true,
        },
    }};

constexpr auto successfulMoveAssignment =
    moveAssignIntoUninitialized(
        std::span<const ValueRecord>{vectorValueRegistry},
        std::span<const CleanupObligation>{vectorMoveCleanupRegistry},
        vectorInitializedBinding,
        vectorUninitializedBinding);

static_assert(successfulMoveAssignment.has_value());

static_assert(
    successfulMoveAssignment->source.binding ==
    vectorInitializedBinding.binding);
static_assert(
    successfulMoveAssignment->source.init ==
    InitState::Uninitialized);
static_assert(
    successfulMoveAssignment->source.identity ==
    IdentityState::none());

static_assert(
    successfulMoveAssignment->destination.binding ==
    vectorUninitializedBinding.binding);
static_assert(
    successfulMoveAssignment->destination.init ==
    InitState::Initialized);
static_assert(
    successfulMoveAssignment->destination.identity ==
    IdentityState::exact(ValueInstanceId{300}));

static_assert(
    successfulMoveAssignment->movedValue ==
    ValueInstanceId{300});

static_assert(
    successfulMoveAssignment->sourceDiagnostic ==
    UninitializedDiagnosticFact{
        vectorInitializedBinding.binding,
        UninitializedCause::MovedFrom,
    });

static_assert(
    successfulMoveAssignment->cleanup.value ==
    ValueInstanceId{300});
static_assert(
    successfulMoveAssignment->cleanup.scope ==
    CleanupScopeId{77});
static_assert(
    successfulMoveAssignment->cleanup.active);
static_assert(
    std::holds_alternative<BindingId>(
        successfulMoveAssignment->cleanup.carrier));
static_assert(
    std::get<BindingId>(
        successfulMoveAssignment->cleanup.carrier) ==
    vectorUninitializedBinding.binding);

constexpr std::array<ValueRecord, 2>
    vectorMoveOverwriteValueRegistry{{
        ValueRecord{
            ValueInstanceId{300},
            MvmTypeKind::VectorFloat64,
            std::nullopt,
        },
        ValueRecord{
            ValueInstanceId{400},
            MvmTypeKind::VectorFloat64,
            StorageObjectId{444},
        },
    }};

constexpr std::array<CleanupObligation, 2>
    vectorMoveOverwriteCleanupRegistry{{
        CleanupObligation{
            ValueInstanceId{300},
            CleanupScopeId{77},
            vectorInitializedBinding.binding,
            true,
        },
        CleanupObligation{
            ValueInstanceId{400},
            CleanupScopeId{88},
            overwriteDestinationBinding.binding,
            true,
        },
    }};

constexpr auto successfulVectorMoveOverwrite =
    moveAssignOverwritingInitializedDestination(
        std::span<const ValueRecord>{vectorMoveOverwriteValueRegistry},
        std::span<const CleanupObligation>{
            vectorMoveOverwriteCleanupRegistry},
        vectorInitializedBinding,
        overwriteDestinationBinding);

static_assert(successfulVectorMoveOverwrite.has_value());

static_assert(
    successfulVectorMoveOverwrite->source.binding ==
    vectorInitializedBinding.binding);
static_assert(
    successfulVectorMoveOverwrite->source.init ==
    InitState::Uninitialized);
static_assert(
    successfulVectorMoveOverwrite->source.identity ==
    IdentityState::none());

static_assert(
    successfulVectorMoveOverwrite->destination.binding ==
    overwriteDestinationBinding.binding);
static_assert(
    successfulVectorMoveOverwrite->destination.init ==
    InitState::Initialized);
static_assert(
    successfulVectorMoveOverwrite->destination.identity ==
    IdentityState::exact(ValueInstanceId{300}));

static_assert(
    successfulVectorMoveOverwrite->movedValue ==
    ValueInstanceId{300});
static_assert(
    successfulVectorMoveOverwrite->overwrittenValue ==
    ValueInstanceId{400});

static_assert(
    successfulVectorMoveOverwrite->sourceDiagnostic ==
    UninitializedDiagnosticFact{
        vectorInitializedBinding.binding,
        UninitializedCause::MovedFrom,
    });

static_assert(
    successfulVectorMoveOverwrite->retiredCleanup.value ==
    ValueInstanceId{400});
static_assert(
    successfulVectorMoveOverwrite->retiredCleanup.scope ==
    CleanupScopeId{88});
static_assert(
    !successfulVectorMoveOverwrite->retiredCleanup.active);
static_assert(
    std::get<BindingId>(
        successfulVectorMoveOverwrite->retiredCleanup.carrier) ==
    overwriteDestinationBinding.binding);

static_assert(
    successfulVectorMoveOverwrite->movedCleanup.value ==
    ValueInstanceId{300});
static_assert(
    successfulVectorMoveOverwrite->movedCleanup.scope ==
    CleanupScopeId{77});
static_assert(
    successfulVectorMoveOverwrite->movedCleanup.active);
static_assert(
    std::get<BindingId>(
        successfulVectorMoveOverwrite->movedCleanup.carrier) ==
    overwriteDestinationBinding.binding);

constexpr std::array<CleanupObligation, 1>
    vectorMoveOverwriteMissingDestinationCleanup{{
        CleanupObligation{
            ValueInstanceId{300},
            CleanupScopeId{77},
            vectorInitializedBinding.binding,
            true,
        },
    }};

constexpr auto rejectedVectorMoveOverwriteMissingDestinationCleanup =
    moveAssignOverwritingInitializedDestination(
        std::span<const ValueRecord>{vectorMoveOverwriteValueRegistry},
        std::span<const CleanupObligation>{
            vectorMoveOverwriteMissingDestinationCleanup},
        vectorInitializedBinding,
        overwriteDestinationBinding);

static_assert(
    !rejectedVectorMoveOverwriteMissingDestinationCleanup.has_value());

constexpr std::array<CleanupObligation, 1>
    vectorMoveOverwriteMissingSourceCleanup{{
        CleanupObligation{
            ValueInstanceId{400},
            CleanupScopeId{88},
            overwriteDestinationBinding.binding,
            true,
        },
    }};

constexpr auto rejectedVectorMoveOverwriteMissingSourceCleanup =
    moveAssignOverwritingInitializedDestination(
        std::span<const ValueRecord>{vectorMoveOverwriteValueRegistry},
        std::span<const CleanupObligation>{
            vectorMoveOverwriteMissingSourceCleanup},
        vectorInitializedBinding,
        overwriteDestinationBinding);

static_assert(
    !rejectedVectorMoveOverwriteMissingSourceCleanup.has_value());

constexpr std::array<ValueRecord, 1>
    vectorSelfOverwriteValueRegistry{{
        ValueRecord{
            ValueInstanceId{300},
            MvmTypeKind::VectorFloat64,
            std::nullopt,
        },
    }};

constexpr std::array<CleanupObligation, 1>
    vectorSelfOverwriteCleanupRegistry{{
        CleanupObligation{
            ValueInstanceId{300},
            CleanupScopeId{77},
            vectorInitializedBinding.binding,
            true,
        },
    }};

constexpr auto rejectedOrdinaryVectorSelfOverwrite =
    moveAssignOverwritingInitializedDestination(
        std::span<const ValueRecord>{vectorSelfOverwriteValueRegistry},
        std::span<const CleanupObligation>{
            vectorSelfOverwriteCleanupRegistry},
        vectorInitializedBinding,
        vectorInitializedBinding);

static_assert(
    !rejectedOrdinaryVectorSelfOverwrite.has_value());

constexpr auto successfulVectorSelfAssignmentStage =
    stageVectorSelfAssignment(
        std::span<const ValueRecord>{vectorSelfOverwriteValueRegistry},
        std::span<const CleanupObligation>{
            vectorSelfOverwriteCleanupRegistry},
        vectorInitializedBinding,
        StagingId{55});

static_assert(successfulVectorSelfAssignmentStage.has_value());

static_assert(
    successfulVectorSelfAssignmentStage->binding.binding ==
    vectorInitializedBinding.binding);
static_assert(
    successfulVectorSelfAssignmentStage->binding.type ==
    MvmTypeKind::VectorFloat64);
static_assert(
    successfulVectorSelfAssignmentStage->binding.init ==
    InitState::Uninitialized);
static_assert(
    successfulVectorSelfAssignmentStage->binding.identity ==
    IdentityState::none());

static_assert(
    successfulVectorSelfAssignmentStage->stagedValue ==
    ValueInstanceId{300});

static_assert(
    successfulVectorSelfAssignmentStage->cleanup.value ==
    ValueInstanceId{300});
static_assert(
    successfulVectorSelfAssignmentStage->cleanup.scope ==
    CleanupScopeId{77});
static_assert(
    successfulVectorSelfAssignmentStage->cleanup.active);
static_assert(
    std::holds_alternative<StagingId>(
        successfulVectorSelfAssignmentStage->cleanup.carrier));
static_assert(
    std::get<StagingId>(
        successfulVectorSelfAssignmentStage->cleanup.carrier) ==
    StagingId{55});

constexpr std::array<CleanupObligation, 1>
    vectorSelfAssignmentStagedCleanupRegistry{{
        successfulVectorSelfAssignmentStage->cleanup,
    }};

constexpr auto successfulVectorSelfAssignmentReinstall =
    reinstallVectorSelfAssignmentFromStaging(
        std::span<const ValueRecord>{vectorSelfOverwriteValueRegistry},
        std::span<const CleanupObligation>{
            vectorSelfAssignmentStagedCleanupRegistry},
        successfulVectorSelfAssignmentStage->binding,
        successfulVectorSelfAssignmentStage->stagedValue,
        StagingId{55});

static_assert(successfulVectorSelfAssignmentReinstall.has_value());

static_assert(
    successfulVectorSelfAssignmentReinstall->binding.binding ==
    vectorInitializedBinding.binding);
static_assert(
    successfulVectorSelfAssignmentReinstall->binding.type ==
    MvmTypeKind::VectorFloat64);
static_assert(
    successfulVectorSelfAssignmentReinstall->binding.init ==
    InitState::Initialized);
static_assert(
    successfulVectorSelfAssignmentReinstall->binding.identity ==
    IdentityState::exact(ValueInstanceId{300}));

static_assert(
    successfulVectorSelfAssignmentReinstall->reinstalledValue ==
    ValueInstanceId{300});

static_assert(
    successfulVectorSelfAssignmentReinstall->cleanup.value ==
    ValueInstanceId{300});
static_assert(
    successfulVectorSelfAssignmentReinstall->cleanup.scope ==
    CleanupScopeId{77});
static_assert(
    successfulVectorSelfAssignmentReinstall->cleanup.active);
static_assert(
    std::holds_alternative<BindingId>(
        successfulVectorSelfAssignmentReinstall->cleanup.carrier));
static_assert(
    std::get<BindingId>(
        successfulVectorSelfAssignmentReinstall->cleanup.carrier) ==
    vectorInitializedBinding.binding);

constexpr auto successfulAtomicVectorSelfAssignment =
    selfAssignVectorWithStaging(
        std::span<const ValueRecord>{vectorSelfOverwriteValueRegistry},
        std::span<const CleanupObligation>{
            vectorSelfOverwriteCleanupRegistry},
        vectorInitializedBinding,
        StagingId{55});

static_assert(successfulAtomicVectorSelfAssignment.has_value());

static_assert(
    successfulAtomicVectorSelfAssignment->binding ==
    vectorInitializedBinding);

static_assert(
    successfulAtomicVectorSelfAssignment->value ==
    ValueInstanceId{300});

static_assert(
    successfulAtomicVectorSelfAssignment->cleanup ==
    vectorSelfOverwriteCleanupRegistry[0]);

constexpr auto rejectedVectorSelfAssignmentMissingCleanup =
    selfAssignVectorWithStaging(
        std::span<const ValueRecord>{vectorSelfOverwriteValueRegistry},
        std::span<const CleanupObligation>{emptyCleanupRegistry},
        vectorInitializedBinding,
        StagingId{55});

static_assert(
    !rejectedVectorSelfAssignmentMissingCleanup.has_value());

constexpr std::array<CleanupObligation, 1>
    alreadyStagedSelfAssignmentCleanupRegistry{{
        CleanupObligation{
            ValueInstanceId{300},
            CleanupScopeId{77},
            StagingId{55},
            true,
        },
    }};

constexpr auto rejectedVectorSelfAssignmentAlreadyStaged =
    selfAssignVectorWithStaging(
        std::span<const ValueRecord>{vectorSelfOverwriteValueRegistry},
        std::span<const CleanupObligation>{
            alreadyStagedSelfAssignmentCleanupRegistry},
        vectorInitializedBinding,
        StagingId{55});

static_assert(
    !rejectedVectorSelfAssignmentAlreadyStaged.has_value());

constexpr auto rejectedCopyTypeSelfAssignmentStaging =
    selfAssignVectorWithStaging(
        std::span<const ValueRecord>{scalarOverwriteValueRegistry},
        std::span<const CleanupObligation>{emptyCleanupRegistry},
        scalarOverwriteDestination,
        StagingId{55});

static_assert(
    !rejectedCopyTypeSelfAssignmentStaging.has_value());

constexpr std::array<CleanupObligation, 2>
    postVectorMoveOverwriteCleanupRegistry{{
        successfulVectorMoveOverwrite->movedCleanup,
        successfulVectorMoveOverwrite->retiredCleanup,
    }};

constexpr auto successfulMovedBindingReinitialization =
    initializeFreshValueIntoUninitializedBinding(
        std::span<const ValueRecord>{vectorMoveOverwriteValueRegistry},
        std::span<const CleanupObligation>{
            postVectorMoveOverwriteCleanupRegistry},
        successfulVectorMoveOverwrite->source,
        ValueInstanceId{500},
        CleanupScopeId{99});

static_assert(
    successfulMovedBindingReinitialization.has_value());

static_assert(
    successfulMovedBindingReinitialization->binding.binding ==
    vectorInitializedBinding.binding);
static_assert(
    successfulMovedBindingReinitialization->binding.type ==
    MvmTypeKind::VectorFloat64);
static_assert(
    successfulMovedBindingReinitialization->binding.init ==
    InitState::Initialized);
static_assert(
    successfulMovedBindingReinitialization->binding.identity ==
    IdentityState::exact(ValueInstanceId{500}));

static_assert(
    successfulMovedBindingReinitialization->createdValue.value ==
    ValueInstanceId{500});
static_assert(
    successfulMovedBindingReinitialization->createdValue.type ==
    MvmTypeKind::VectorFloat64);
static_assert(
    !successfulMovedBindingReinitialization
         ->createdValue.storage.has_value());

static_assert(
    successfulMovedBindingReinitialization->cleanup.has_value());
static_assert(
    successfulMovedBindingReinitialization->cleanup->value ==
    ValueInstanceId{500});
static_assert(
    successfulMovedBindingReinitialization->cleanup->scope ==
    CleanupScopeId{99});
static_assert(
    successfulMovedBindingReinitialization->cleanup->active);
static_assert(
    std::get<BindingId>(
        successfulMovedBindingReinitialization->cleanup->carrier) ==
    vectorInitializedBinding.binding);

static_assert(
    !successfulMovedBindingReinitialization->diagnostic.has_value());

constexpr auto rejectedMovedBindingReinitializationReusedValue =
    initializeFreshValueIntoUninitializedBinding(
        std::span<const ValueRecord>{vectorMoveOverwriteValueRegistry},
        std::span<const CleanupObligation>{
            postVectorMoveOverwriteCleanupRegistry},
        successfulVectorMoveOverwrite->source,
        ValueInstanceId{300},
        CleanupScopeId{99});

static_assert(
    !rejectedMovedBindingReinitializationReusedValue.has_value());

constexpr auto rejectedFreshInitializationOfInitializedBinding =
    initializeFreshValueIntoUninitializedBinding(
        std::span<const ValueRecord>{vectorSelfOverwriteValueRegistry},
        std::span<const CleanupObligation>{
            vectorSelfOverwriteCleanupRegistry},
        vectorInitializedBinding,
        ValueInstanceId{500},
        CleanupScopeId{99});

static_assert(
    !rejectedFreshInitializationOfInitializedBinding.has_value());

constexpr std::array<CleanupObligation, 1>
    collidingFreshValueCleanupRegistry{{
        CleanupObligation{
            ValueInstanceId{500},
            CleanupScopeId{99},
            successfulVectorMoveOverwrite->source.binding,
            true,
        },
    }};

constexpr auto rejectedFreshInitializationCleanupCollision =
    initializeFreshValueIntoUninitializedBinding(
        std::span<const ValueRecord>{vectorMoveOverwriteValueRegistry},
        std::span<const CleanupObligation>{
            collidingFreshValueCleanupRegistry},
        successfulVectorMoveOverwrite->source,
        ValueInstanceId{500},
        CleanupScopeId{99});

static_assert(
    !rejectedFreshInitializationCleanupCollision.has_value());

constexpr auto declaredNeverInitializedBinding =
    declareUninitializedBinding(
        BindingId{1200},
        MvmTypeKind::Float64);

static_assert(
    declaredNeverInitializedBinding.binding ==
    BindingFact{
        BindingId{1200},
        MvmTypeKind::Float64,
        InitState::Uninitialized,
        IdentityState::none(),
    });

static_assert(
    declaredNeverInitializedBinding.diagnostic ==
    UninitializedDiagnosticFact{
        BindingId{1200},
        UninitializedCause::NeverInitialized,
    });

constexpr auto classifiedNeverInitializedUse =
    classifyBindingUse(
        declaredNeverInitializedBinding.binding,
        declaredNeverInitializedBinding.diagnostic);

static_assert(classifiedNeverInitializedUse.has_value());
static_assert(
    *classifiedNeverInitializedUse ==
    BindingUseStatus::UseOfUninitialized);

constexpr auto movedFromDiagnostic =
    successfulVectorMoveOverwrite->sourceDiagnostic;

constexpr auto classifiedMovedFromUse =
    classifyBindingUse(
        successfulVectorMoveOverwrite->source,
        movedFromDiagnostic);

static_assert(classifiedMovedFromUse.has_value());
static_assert(
    *classifiedMovedFromUse ==
    BindingUseStatus::UseAfterMove);

constexpr auto classifiedReinitializedUse =
    classifyBindingUse(
        successfulMovedBindingReinitialization->binding,
        std::nullopt);

static_assert(classifiedReinitializedUse.has_value());
static_assert(
    *classifiedReinitializedUse ==
    BindingUseStatus::Valid);

constexpr auto rejectedStaleMovedFromAfterReinitialization =
    classifyBindingUse(
        successfulMovedBindingReinitialization->binding,
        movedFromDiagnostic);

static_assert(
    !rejectedStaleMovedFromAfterReinitialization.has_value());

constexpr auto rejectedUninitializedUseWithoutDiagnostic =
    classifyBindingUse(
        successfulVectorMoveOverwrite->source,
        std::nullopt);

static_assert(
    !rejectedUninitializedUseWithoutDiagnostic.has_value());

constexpr UninitializedDiagnosticFact wrongBindingDiagnostic{
    BindingId{9999},
    UninitializedCause::MovedFrom,
};

constexpr auto rejectedMismatchedDiagnosticBinding =
    classifyBindingUse(
        successfulVectorMoveOverwrite->source,
        wrongBindingDiagnostic);

static_assert(
    !rejectedMismatchedDiagnosticBinding.has_value());

constexpr std::array<CleanupObligation, 1>
    inactiveVectorMoveCleanupRegistry{{
        CleanupObligation{
            ValueInstanceId{300},
            CleanupScopeId{77},
            vectorInitializedBinding.binding,
            false,
        },
    }};

constexpr auto rejectedMoveAssignmentInactiveCleanup =
    moveAssignIntoUninitialized(
        std::span<const ValueRecord>{vectorValueRegistry},
        std::span<const CleanupObligation>{
            inactiveVectorMoveCleanupRegistry},
        vectorInitializedBinding,
        vectorUninitializedBinding);

static_assert(
    !rejectedMoveAssignmentInactiveCleanup.has_value());

constexpr std::array<CleanupObligation, 1>
    wrongCarrierVectorMoveCleanupRegistry{{
        CleanupObligation{
            ValueInstanceId{300},
            CleanupScopeId{77},
            BindingId{999},
            true,
        },
    }};

constexpr auto rejectedMoveAssignmentWrongCarrier =
    moveAssignIntoUninitialized(
        std::span<const ValueRecord>{vectorValueRegistry},
        std::span<const CleanupObligation>{
            wrongCarrierVectorMoveCleanupRegistry},
        vectorInitializedBinding,
        vectorUninitializedBinding);

static_assert(
    !rejectedMoveAssignmentWrongCarrier.has_value());

constexpr BindingFact intUninitializedBinding{
    BindingId{110},
    MvmTypeKind::Int64,
    InitState::Uninitialized,
    IdentityState::none(),
};

constexpr auto rejectedCopyBindingTypeMismatch =
    copyAssignIntoUninitialized(
        std::span<const ValueRecord>{copyValueRegistry},
        validInitializedBinding,
        intUninitializedBinding,
        ValueInstanceId{201});

static_assert(
    !rejectedCopyBindingTypeMismatch.has_value());

constexpr BindingFact initializedCopyDestination{
    BindingId{111},
    MvmTypeKind::Float64,
    InitState::Initialized,
    IdentityState::exact(ValueInstanceId{202}),
};

constexpr auto rejectedCopyInitializedDestination =
    copyAssignIntoUninitialized(
        std::span<const ValueRecord>{copyValueRegistry},
        validInitializedBinding,
        initializedCopyDestination,
        ValueInstanceId{201});

static_assert(
    !rejectedCopyInitializedDestination.has_value());

constexpr std::array<ValueRecord, 2> malformedCopyRegistry{{
    ValueRecord{
        ValueInstanceId{200},
        MvmTypeKind::Float64,
        std::nullopt,
    },
    ValueRecord{
        ValueInstanceId{200},
        MvmTypeKind::Float64,
        std::nullopt,
    },
}};

constexpr auto rejectedCopyMalformedRegistry =
    copyAssignIntoUninitialized(
        std::span<const ValueRecord>{malformedCopyRegistry},
        validInitializedBinding,
        validUninitializedBinding,
        ValueInstanceId{201});

static_assert(
    !rejectedCopyMalformedRegistry.has_value());

constexpr BindingFact sameBindingUninitializedDestination{
    validInitializedBinding.binding,
    MvmTypeKind::Float64,
    InitState::Uninitialized,
    IdentityState::none(),
};

constexpr auto rejectedCopySameBinding =
    copyAssignIntoUninitialized(
        std::span<const ValueRecord>{copyValueRegistry},
        validInitializedBinding,
        sameBindingUninitializedDestination,
        ValueInstanceId{201});

static_assert(
    !rejectedCopySameBinding.has_value());


constexpr BindingFact invalidStraightLineMaybeInitialized{
    BindingId{1199},
    MvmTypeKind::Float64,
    InitState::MaybeInitialized,
    IdentityState::exact(ValueInstanceId{7999}),
};

static_assert(
    !isStraightLineBindingFactWellFormed(
        invalidStraightLineMaybeInitialized));

int main() {
  if (BindingId{4} != BindingId{4})
    return 1;

  if (!(BindingId{4} < BindingId{5}))
    return 2;

  if (ValueInstanceId{9}.value() != 9)
    return 3;

  if (StorageObjectId{11}.value() != 11)
    return 4;

  if (CleanupScopeId{13}.value() != 13)
    return 5;

  if (StagingId{17}.value() != 17)
    return 6;

  const auto exactIdentity =
      IdentityState::exact(ValueInstanceId{23});

  if (!exactIdentity.isExact())
    return 7;

  if (!exactIdentity.exactValue().has_value())
    return 8;

  if (exactIdentity.exactValue()->value() != 23)
    return 9;

  if (IdentityState::none().exactValue().has_value())
    return 10;

  if (IdentityState::choice().exactValue().has_value())
    return 11;

  if (IdentityState::unknown().exactValue().has_value())
    return 12;

  // Nominal identity values, obtained from the real authority (identity
  // constructors are closed to ordinary code; there is no constexpr
  // nominal fixture). A local numeric payload alone never identifies a
  // nominal type: the same local payload in a different domain is a
  // different type.
  TypeUniverse universeA;
  const auto declarationA = universeA.declareNominalType();
  const auto instanceA = universeA.canonicalInstance(declarationA);
  if (!instanceA.has_value())
    return 13;
  const auto nominalA = SemanticType::nominal(*instanceA);

  // A nominal SemanticType has no intrinsic semantics; unknown is never
  // guessed as Copy or no-cleanup.
  if (intrinsicTypeSemantics(nominalA).has_value())
    return 14;

  // Builtin and nominal identities never coincide.
  if (nominalA == SemanticType::builtin(BuiltinTypeKind::Float64))
    return 15;

  if (nominalA.kind() != SemanticType::Kind::Nominal)
    return 16;

  if (nominalA.asBuiltin().has_value())
    return 17;

  // Same domain, different local allocation: different identity.
  const auto declarationA2 = universeA.declareNominalType();
  const auto instanceA2 = universeA.canonicalInstance(declarationA2);
  if (!instanceA2.has_value())
    return 18;
  if (SemanticType::nominal(*instanceA2) == nominalA)
    return 19;

  // Different domain, same local payload: different identity.
  TypeUniverse universeB;
  const auto declarationB = universeB.declareNominalType();
  const auto instanceB = universeB.canonicalInstance(declarationB);
  if (!instanceB.has_value())
    return 20;
  if (instanceA->local() != instanceB->local())
    return 21;
  if (SemanticType::nominal(*instanceB) == nominalA)
    return 22;

  // F4: the owning production registry makes generic uniqueness an
  // incremental construction invariant while retaining the exact canonical
  // record order and copy/move behavior.
  IndexedValueRegistry indexed;
  if (!indexed.tryPushBack(
          ValueRecord{ValueInstanceId{2}, MvmTypeKind::Int64, std::nullopt}) ||
      !indexed.tryPushBack(
          ValueRecord{ValueInstanceId{7}, MvmTypeKind::Bool, std::nullopt}))
    return 23;
  if (!isValueRegistryWellFormed(indexed) ||
      !isValueRegistryWellFormed(indexed.records()))
    return 24;
  if (indexed.tryPushBack(
          ValueRecord{ValueInstanceId{7}, MvmTypeKind::Bool, std::nullopt}) ||
      !indexed.tryPushBack(
          ValueRecord{ValueInstanceId{5}, MvmTypeKind::Bool, std::nullopt}))
    return 25;
  if (indexed.size() != 3 || !indexed.contains(ValueInstanceId{2}) ||
      !indexed.contains(ValueInstanceId{5}) ||
      indexed.records()[2].value != ValueInstanceId{5} ||
      !isFreshValueInstanceId(indexed, ValueInstanceId{9}))
    return 26;
  auto indexedCopy = indexed;
  indexed = IndexedValueRegistry{};
  if (!isValueRegistryWellFormed(indexedCopy.records()) ||
      indexedCopy.size() != 3)
    return 27;
  auto indexedMove = std::move(indexedCopy);
  if (!isValueRegistryWellFormed(indexedMove.records()) ||
      !indexedMove.contains(ValueInstanceId{7}))
    return 28;

  // Deterministic property sweep: publication order is intentionally
  // unrelated to identity order (aggregate parents may publish after their
  // children), while the side index and the generic O(N^2) authority must
  // agree after every accepted record.
  IndexedValueRegistry permuted;
  for (std::uint64_t index = 0; index < 127; ++index) {
    const ValueInstanceId value{((index * 37) % 127) + 1};
    if (!permuted.tryPushBack(
            ValueRecord{value, MvmTypeKind::Int64, std::nullopt}) ||
        !isValueRegistryWellFormed(permuted) ||
        !isValueRegistryWellFormed(permuted.records()) ||
        !permuted.contains(value) ||
        isFreshValueInstanceId(permuted, value))
      return 29;
  }
  const auto sizeBeforeDuplicate = permuted.size();
  if (permuted.tryPushBack(ValueRecord{ValueInstanceId{42},
                                       MvmTypeKind::Int64, std::nullopt}) ||
      permuted.size() != sizeBeforeDuplicate ||
      !isFreshValueInstanceId(permuted, ValueInstanceId{1000}))
    return 30;

  const std::vector<ValueRecord> unorderedBatch{
      {ValueInstanceId{1002}, MvmTypeKind::Bool, std::nullopt},
      {ValueInstanceId{1001}, MvmTypeKind::Int64, std::nullopt}};
  if (!permuted.tryAppend(unorderedBatch.begin(), unorderedBatch.end()) ||
      permuted.records()[sizeBeforeDuplicate].value != ValueInstanceId{1002} ||
      !permuted.contains(ValueInstanceId{1001}))
    return 31;
  const auto sizeBeforeRejectedBatch = permuted.size();
  const std::vector<ValueRecord> duplicateBatch{
      {ValueInstanceId{2000}, MvmTypeKind::Int64, std::nullopt},
      {ValueInstanceId{2000}, MvmTypeKind::Bool, std::nullopt}};
  if (permuted.tryAppend(duplicateBatch.begin(), duplicateBatch.end()) ||
      permuted.size() != sizeBeforeRejectedBatch ||
      permuted.contains(ValueInstanceId{2000}))
    return 32;

  return 0;
}
