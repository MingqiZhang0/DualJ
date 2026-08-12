#include "DualJ/Semantics/FunctionResultLifetimeProvenance.h"

#include <array>
#include <span>

using namespace dualj::semantics;

namespace {

constexpr std::array<FunctionParameterSemantic, 2> parameters{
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
};

constexpr FunctionSignatureSemanticView signature{
    std::span<const FunctionParameterSemantic>{parameters},
};

constexpr std::array<ValueLifetimeProvenance, 7> provenance{
    ValueLifetimeProvenance::parameterRoot(
        ValueInstanceId{10}, FunctionParameterIndex{0}),
    ValueLifetimeProvenance::parameterRoot(
        ValueInstanceId{20}, FunctionParameterIndex{1}),
    ValueLifetimeProvenance::localRoot(ValueInstanceId{30}),
    ValueLifetimeProvenance::derived(
        ValueInstanceId{11}, ValueInstanceId{10}),
    ValueLifetimeProvenance::derived(
        ValueInstanceId{12}, ValueInstanceId{11}),
    ValueLifetimeProvenance::derived(
        ValueInstanceId{21}, ValueInstanceId{20}),
    ValueLifetimeProvenance::unknown(ValueInstanceId{40}),
};

static_assert(isValueLifetimeProvenanceRegistryWellFormed(
    provenance,
    signature));

constexpr auto callerRetained = resolveBorrowedResultLifetime(
    provenance,
    ValueInstanceId{12},
    signature);
static_assert(callerRetained.has_value());
static_assert(callerRetained->kind ==
              BorrowedResultLifetimeOutcomeKind::CallerRetainedParameter);
static_assert(callerRetained->parameter == FunctionParameterIndex{0});
static_assert(isBorrowedResultLifetimeOutcomeWellFormed(*callerRetained));

constexpr auto localEscape = resolveBorrowedResultLifetime(
    provenance,
    ValueInstanceId{30},
    signature);
static_assert(localEscape.has_value());
static_assert(localEscape->kind ==
              BorrowedResultLifetimeOutcomeKind::InvalidLocalSource);

constexpr auto consumedEscape = resolveBorrowedResultLifetime(
    provenance,
    ValueInstanceId{21},
    signature);
static_assert(consumedEscape.has_value());
static_assert(consumedEscape->kind ==
              BorrowedResultLifetimeOutcomeKind::ConsumedParameterSource);
static_assert(consumedEscape->parameter == FunctionParameterIndex{1});

constexpr auto unknownEscape = resolveBorrowedResultLifetime(
    provenance,
    ValueInstanceId{40},
    signature);
static_assert(unknownEscape.has_value());
static_assert(unknownEscape->kind ==
              BorrowedResultLifetimeOutcomeKind::UnknownIncomplete);

constexpr auto missingRoot = resolveBorrowedResultLifetime(
    provenance,
    ValueInstanceId{999},
    signature);
static_assert(missingRoot.has_value());
static_assert(missingRoot->kind ==
              BorrowedResultLifetimeOutcomeKind::UnknownIncomplete);

// Carrier-independent Move keeps the same root attribution.
constexpr auto movedProvenance = preserveLifetimeProvenanceForMove(
    provenance[4],
    ValueInstanceId{12});
static_assert(movedProvenance.has_value());
static_assert(*movedProvenance == provenance[4]);
static_assert(!preserveLifetimeProvenanceForMove(
                   provenance[4],
                   ValueInstanceId{99})
                   .has_value());

// Copy creates a fresh local root and severs the parameter attribution.
constexpr auto copiedProvenance = lifetimeProvenanceForCopy(
    provenance,
    ValueInstanceId{50},
    signature);
static_assert(copiedProvenance.has_value());
static_assert(*copiedProvenance ==
              ValueLifetimeProvenance::localRoot(ValueInstanceId{50}));
constexpr std::array<ValueLifetimeProvenance, 1> copiedRegistry{
    *copiedProvenance,
};
constexpr auto copiedEscape = resolveBorrowedResultLifetime(
    copiedRegistry,
    ValueInstanceId{50},
    signature);
static_assert(copiedEscape.has_value());
static_assert(copiedEscape->kind ==
              BorrowedResultLifetimeOutcomeKind::InvalidLocalSource);

constexpr std::array<ValueLifetimeProvenance, 2> cycle{
    ValueLifetimeProvenance::derived(
        ValueInstanceId{60}, ValueInstanceId{61}),
    ValueLifetimeProvenance::derived(
        ValueInstanceId{61}, ValueInstanceId{60}),
};
static_assert(!isValueLifetimeProvenanceRegistryWellFormed(
    cycle,
    signature));

constexpr ValueLifetimeProvenance malformedPayload{
    ValueInstanceId{70},
    ValueLifetimeProvenanceKind::LocalRoot,
    ValueInstanceId{10},
    std::nullopt,
};
static_assert(!isValueLifetimeProvenanceWellFormed(
    malformedPayload,
    signature));

constexpr ValueLifetimeProvenance malformedKind{
    ValueInstanceId{70},
    static_cast<ValueLifetimeProvenanceKind>(0xff),
    std::nullopt,
    std::nullopt,
};
static_assert(!isValueLifetimeProvenanceWellFormed(
    malformedKind,
    signature));

constexpr BorrowedResultLifetimeOutcome malformedOutcome{
    BorrowedResultLifetimeOutcomeKind::InvalidLocalSource,
    FunctionParameterIndex{0},
};
static_assert(!isBorrowedResultLifetimeOutcomeWellFormed(
    malformedOutcome));

} // namespace
