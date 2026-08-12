#include "DualJ/Semantics/CleanupDomainSemantics.h"

#include <array>
#include <span>

using namespace dualj::semantics;

namespace {

constexpr CleanupScopeId root{1};
constexpr CleanupScopeId inner{2};
constexpr CleanupScopeId deeper{3};
constexpr CleanupScopeId sibling{4};

constexpr std::array<CleanupScopeSemantic, 4> scopes{
    CleanupScopeSemantic{root, std::nullopt},
    CleanupScopeSemantic{inner, root},
    CleanupScopeSemantic{deeper, inner},
    CleanupScopeSemantic{sibling, root},
};

static_assert(isCleanupScopeHierarchyWellFormed(scopes));
static_assert(isCleanupScopeAncestorOrSame(scopes, root, deeper));
static_assert(isCleanupScopeAncestorOrSame(scopes, inner, deeper));
static_assert(!isCleanupScopeAncestorOrSame(scopes, deeper, root));

constexpr std::array<CleanupScopeSemantic, 2> cyclicScopes{
    CleanupScopeSemantic{CleanupScopeId{10}, CleanupScopeId{11}},
    CleanupScopeSemantic{CleanupScopeId{11}, CleanupScopeId{10}},
};
static_assert(!isCleanupScopeHierarchyWellFormed(cyclicScopes));

constexpr BindingFact rootSource{
    BindingId{10},
    MvmTypeKind::VectorFloat64,
    InitState::Initialized,
    IdentityState::exact(ValueInstanceId{100}),
};
constexpr BindingFact innerDestination{
    BindingId{20},
    MvmTypeKind::VectorFloat64,
    InitState::Uninitialized,
    IdentityState::none(),
};
constexpr BindingFact rootDestination{
    BindingId{30},
    MvmTypeKind::VectorFloat64,
    InitState::Uninitialized,
    IdentityState::none(),
};
constexpr BindingFact siblingDestination{
    BindingId{40},
    MvmTypeKind::VectorFloat64,
    InitState::Uninitialized,
    IdentityState::none(),
};

constexpr std::array<ValueRecord, 1> values{
    ValueRecord{
        ValueInstanceId{100},
        MvmTypeKind::VectorFloat64,
        StorageObjectId{900},
    },
};
constexpr std::array<CleanupObligation, 1> cleanup{
    CleanupObligation{
        ValueInstanceId{100},
        root,
        BindingId{10},
        true,
    },
};
constexpr std::array<BindingCleanupDomain, 4> domains{
    BindingCleanupDomain{BindingId{10}, root},
    BindingCleanupDomain{BindingId{20}, inner},
    BindingCleanupDomain{BindingId{30}, root},
    BindingCleanupDomain{BindingId{40}, sibling},
};
constexpr std::array<CleanupScopeActivity, 4> activity{
    CleanupScopeActivity{root, true},
    CleanupScopeActivity{inner, true},
    CleanupScopeActivity{deeper, true},
    CleanupScopeActivity{sibling, true},
};
constexpr std::array<ValueLifetimeDependency, 0> noDependencies{};

// Same-domain rehome changes the carrier but not the cleanup horizon.
constexpr auto sameDomain = moveAndRehomeCleanupResponsibility(
    values, cleanup, scopes, domains, activity, noDependencies,
    rootSource, rootDestination);
static_assert(sameDomain.has_value());
static_assert(sameDomain->rehome == CleanupDomainRehomeKind::SameDomain);
static_assert(sameDomain->cleanup.scope == root);
static_assert(sameDomain->movedValue == ValueInstanceId{100});

// Ancestor -> inner shortens the horizon and is legal with no live dependent.
constexpr auto safeShortening = moveAndRehomeCleanupResponsibility(
    values, cleanup, scopes, domains, activity, noDependencies,
    rootSource, innerDestination);
static_assert(safeShortening.has_value());
static_assert(safeShortening->rehome ==
              CleanupDomainRehomeKind::DestinationIsDescendant);
static_assert(safeShortening->cleanup.scope == inner);

constexpr std::array<ValueLifetimeDependency, 1> liveOuterDependent{
    ValueLifetimeDependency{
        ValueInstanceId{200},
        ValueInstanceId{100},
        root,
        true,
    },
};

// A live outer dependent prevents shortening the owner's horizon to inner.
static_assert(!moveAndRehomeCleanupResponsibility(
                   values, cleanup, scopes, domains, activity,
                   liveOuterDependent, rootSource, innerDestination)
                   .has_value());

constexpr std::array<ValueLifetimeDependency, 1> retiredOuterDependent{
    ValueLifetimeDependency{
        ValueInstanceId{200},
        ValueInstanceId{100},
        root,
        false,
    },
};
static_assert(moveAndRehomeCleanupResponsibility(
                  values, cleanup, scopes, domains, activity,
                  retiredOuterDependent, rootSource, innerDestination)
                  .has_value());

constexpr std::array<ValueLifetimeDependency, 2> multipleDependents{
    ValueLifetimeDependency{
        ValueInstanceId{200},
        ValueInstanceId{100},
        deeper,
        true,
    },
    ValueLifetimeDependency{
        ValueInstanceId{201},
        ValueInstanceId{100},
        root,
        true,
    },
};
static_assert(!moveAndRehomeCleanupResponsibility(
                   values, cleanup, scopes, domains, activity,
                   multipleDependents, rootSource, innerDestination)
                   .has_value());

constexpr std::array<CleanupScopeActivity, 4> inactiveInner{
    CleanupScopeActivity{root, true},
    CleanupScopeActivity{inner, false},
    CleanupScopeActivity{deeper, false},
    CleanupScopeActivity{sibling, true},
};
static_assert(!moveAndRehomeCleanupResponsibility(
                   values, cleanup, scopes, domains, inactiveInner,
                   noDependencies, rootSource, innerDestination)
                   .has_value());

// Exercise inner -> ancestor with matching source-domain cleanup authority.
constexpr BindingFact innerSource{
    BindingId{20},
    MvmTypeKind::VectorFloat64,
    InitState::Initialized,
    IdentityState::exact(ValueInstanceId{100}),
};
constexpr std::array<CleanupObligation, 1> innerCleanup{
    CleanupObligation{
        ValueInstanceId{100}, inner, BindingId{20}, true},
};

// A sibling destination is outside ordinary active-path Move authority.
static_assert(!moveAndRehomeCleanupResponsibility(
                   values, innerCleanup, scopes, domains, activity,
                   noDependencies, innerSource, siblingDestination)
                   .has_value());

constexpr auto outward = moveAndRehomeCleanupResponsibility(
    values, innerCleanup, scopes, domains, activity, multipleDependents,
    innerSource, rootDestination);
static_assert(outward.has_value());
static_assert(outward->rehome ==
              CleanupDomainRehomeKind::DestinationIsAncestor);
static_assert(outward->cleanup.scope == root);

} // namespace
