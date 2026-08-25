#include "DualJ/Semantics/DataflowState.h"
#include "DualJ/Semantics/DataflowBridge.h"

#include <array>

using namespace dualj::semantics;

constexpr DataflowBindingFact flowUninitialized{
    BindingId{2000},
    MvmTypeKind::Float64,
    InitState::Uninitialized,
    IdentityState::none(),
};

static_assert(
    isDataflowBindingFactWellFormed(flowUninitialized));

constexpr DataflowBindingFact flowInitializedExact{
    BindingId{2001},
    MvmTypeKind::Float64,
    InitState::Initialized,
    IdentityState::exact(ValueInstanceId{7000}),
};

static_assert(
    isDataflowBindingFactWellFormed(flowInitializedExact));

constexpr DataflowBindingFact flowInitializedChoice{
    BindingId{2002},
    MvmTypeKind::Float64,
    InitState::Initialized,
    IdentityState::choice(),
};

static_assert(
    isDataflowBindingFactWellFormed(flowInitializedChoice));

constexpr DataflowBindingFact flowInitializedUnknown{
    BindingId{2003},
    MvmTypeKind::Float64,
    InitState::Initialized,
    IdentityState::unknown(),
};

static_assert(
    isDataflowBindingFactWellFormed(flowInitializedUnknown));

constexpr DataflowBindingFact flowMaybeExact{
    BindingId{2004},
    MvmTypeKind::Float64,
    InitState::MaybeInitialized,
    IdentityState::exact(ValueInstanceId{7001}),
};

static_assert(
    isDataflowBindingFactWellFormed(flowMaybeExact));

constexpr DataflowBindingFact flowMaybeChoice{
    BindingId{2005},
    MvmTypeKind::Float64,
    InitState::MaybeInitialized,
    IdentityState::choice(),
};

static_assert(
    isDataflowBindingFactWellFormed(flowMaybeChoice));

constexpr DataflowBindingFact flowMaybeUnknown{
    BindingId{2006},
    MvmTypeKind::Float64,
    InitState::MaybeInitialized,
    IdentityState::unknown(),
};

static_assert(
    isDataflowBindingFactWellFormed(flowMaybeUnknown));

constexpr DataflowBindingFact invalidUninitializedExact{
    BindingId{2010},
    MvmTypeKind::Float64,
    InitState::Uninitialized,
    IdentityState::exact(ValueInstanceId{7010}),
};

static_assert(
    !isDataflowBindingFactWellFormed(
        invalidUninitializedExact));

constexpr DataflowBindingFact invalidInitializedNone{
    BindingId{2011},
    MvmTypeKind::Float64,
    InitState::Initialized,
    IdentityState::none(),
};

static_assert(
    !isDataflowBindingFactWellFormed(
        invalidInitializedNone));

constexpr DataflowBindingFact invalidMaybeNone{
    BindingId{2012},
    MvmTypeKind::Float64,
    InitState::MaybeInitialized,
    IdentityState::none(),
};

static_assert(
    !isDataflowBindingFactWellFormed(
        invalidMaybeNone));


constexpr BindingId joinBinding{2100};

constexpr DataflowBindingFact joinU{
    joinBinding,
    MvmTypeKind::Float64,
    InitState::Uninitialized,
    IdentityState::none(),
};

constexpr DataflowBindingFact joinIV1{
    joinBinding,
    MvmTypeKind::Float64,
    InitState::Initialized,
    IdentityState::exact(ValueInstanceId{7100}),
};

constexpr DataflowBindingFact joinIV1Again{
    joinBinding,
    MvmTypeKind::Float64,
    InitState::Initialized,
    IdentityState::exact(ValueInstanceId{7100}),
};

constexpr DataflowBindingFact joinIV2{
    joinBinding,
    MvmTypeKind::Float64,
    InitState::Initialized,
    IdentityState::exact(ValueInstanceId{7101}),
};

constexpr DataflowBindingFact joinIChoice{
    joinBinding,
    MvmTypeKind::Float64,
    InitState::Initialized,
    IdentityState::choice(),
};

constexpr DataflowBindingFact joinIUnknown{
    joinBinding,
    MvmTypeKind::Float64,
    InitState::Initialized,
    IdentityState::unknown(),
};

constexpr DataflowBindingFact joinMaybeV1{
    joinBinding,
    MvmTypeKind::Float64,
    InitState::MaybeInitialized,
    IdentityState::exact(ValueInstanceId{7100}),
};

constexpr auto joinedUU =
    joinDataflowBindingFacts(joinU, joinU);

static_assert(joinedUU.has_value());
static_assert(
    *joinedUU ==
    DataflowBindingFact{
        joinBinding,
        MvmTypeKind::Float64,
        InitState::Uninitialized,
        IdentityState::none(),
    });

constexpr auto joinedUI =
    joinDataflowBindingFacts(joinU, joinIV1);

static_assert(joinedUI.has_value());
static_assert(
    *joinedUI ==
    DataflowBindingFact{
        joinBinding,
        MvmTypeKind::Float64,
        InitState::MaybeInitialized,
        IdentityState::exact(ValueInstanceId{7100}),
    });

constexpr auto joinedIU =
    joinDataflowBindingFacts(joinIV1, joinU);

static_assert(joinedIU == joinedUI);

constexpr auto joinedSameExact =
    joinDataflowBindingFacts(joinIV1, joinIV1Again);

static_assert(joinedSameExact.has_value());
static_assert(
    *joinedSameExact ==
    joinIV1);

constexpr auto joinedDifferentExact =
    joinDataflowBindingFacts(joinIV1, joinIV2);

static_assert(joinedDifferentExact.has_value());
static_assert(
    joinedDifferentExact->init ==
    InitState::Initialized);
static_assert(
    joinedDifferentExact->identity ==
    IdentityState::choice());

constexpr auto joinedChoiceExact =
    joinDataflowBindingFacts(joinIChoice, joinIV1);

static_assert(joinedChoiceExact.has_value());
static_assert(
    joinedChoiceExact->identity ==
    IdentityState::choice());

constexpr auto joinedUnknownChoice =
    joinDataflowBindingFacts(joinIUnknown, joinIChoice);

static_assert(joinedUnknownChoice.has_value());
static_assert(
    joinedUnknownChoice->identity ==
    IdentityState::unknown());

constexpr auto joinedMaybeSameExact =
    joinDataflowBindingFacts(joinMaybeV1, joinIV1);

static_assert(joinedMaybeSameExact.has_value());
static_assert(
    *joinedMaybeSameExact ==
    DataflowBindingFact{
        joinBinding,
        MvmTypeKind::Float64,
        InitState::MaybeInitialized,
        IdentityState::exact(ValueInstanceId{7100}),
    });

constexpr auto joinedMaybeDifferentExact =
    joinDataflowBindingFacts(joinMaybeV1, joinIV2);

static_assert(joinedMaybeDifferentExact.has_value());
static_assert(
    joinedMaybeDifferentExact->init ==
    InitState::MaybeInitialized);
static_assert(
    joinedMaybeDifferentExact->identity ==
    IdentityState::choice());

constexpr DataflowBindingFact wrongJoinBinding{
    BindingId{2101},
    MvmTypeKind::Float64,
    InitState::Initialized,
    IdentityState::exact(ValueInstanceId{7100}),
};

static_assert(
    !joinDataflowBindingFacts(
         joinIV1,
         wrongJoinBinding)
         .has_value());

constexpr DataflowBindingFact wrongJoinType{
    joinBinding,
    MvmTypeKind::Int64,
    InitState::Initialized,
    IdentityState::exact(ValueInstanceId{7100}),
};

static_assert(
    !joinDataflowBindingFacts(
         joinIV1,
         wrongJoinType)
         .has_value());

static_assert(
    !joinDataflowBindingFacts(
         joinIV1,
         invalidInitializedNone)
         .has_value());


static_assert(
    dataflowBindingFactSubsumes(
        *joinedUI,
        joinU));

static_assert(
    dataflowBindingFactSubsumes(
        *joinedUI,
        joinIV1));

static_assert(
    !dataflowBindingFactSubsumes(
        *joinedUI,
        joinIV2));

static_assert(
    dataflowBindingFactSubsumes(
        *joinedDifferentExact,
        joinIV1));

static_assert(
    dataflowBindingFactSubsumes(
        *joinedDifferentExact,
        joinIV2));

static_assert(
    dataflowBindingFactSubsumes(
        *joinedUnknownChoice,
        joinIUnknown));

static_assert(
    dataflowBindingFactSubsumes(
        *joinedUnknownChoice,
        joinIChoice));

constexpr std::array<DataflowBindingFact, 8>
    joinLawStates{{
        joinU,
        joinIV1,
        joinIV2,
        joinIChoice,
        joinIUnknown,
        joinMaybeV1,
        DataflowBindingFact{
            joinBinding,
            MvmTypeKind::Float64,
            InitState::MaybeInitialized,
            IdentityState::choice(),
        },
        DataflowBindingFact{
            joinBinding,
            MvmTypeKind::Float64,
            InitState::MaybeInitialized,
            IdentityState::unknown(),
        },
    }};

[[nodiscard]] constexpr bool
joinLawsHold() {
  for (const auto& state : joinLawStates) {
    const auto joined =
        joinDataflowBindingFacts(state, state);

    if (!joined.has_value() ||
        *joined != state)
      return false;
  }

  for (const auto& lhs : joinLawStates) {
    for (const auto& rhs : joinLawStates) {
      const auto lhsRhs =
          joinDataflowBindingFacts(lhs, rhs);
      const auto rhsLhs =
          joinDataflowBindingFacts(rhs, lhs);

      if (!lhsRhs.has_value() ||
          !rhsLhs.has_value() ||
          *lhsRhs != *rhsLhs)
        return false;

      if (!dataflowBindingFactSubsumes(
              *lhsRhs,
              lhs) ||
          !dataflowBindingFactSubsumes(
              *lhsRhs,
              rhs))
        return false;
    }
  }

  for (const auto& a : joinLawStates) {
    for (const auto& b : joinLawStates) {
      for (const auto& c : joinLawStates) {
        const auto ab =
            joinDataflowBindingFacts(a, b);
        const auto bc =
            joinDataflowBindingFacts(b, c);

        if (!ab.has_value() ||
            !bc.has_value())
          return false;

        const auto left =
            joinDataflowBindingFacts(*ab, c);
        const auto right =
            joinDataflowBindingFacts(a, *bc);

        if (!left.has_value() ||
            !right.has_value() ||
            *left != *right)
          return false;
      }
    }
  }

  return true;
}

static_assert(joinLawsHold());


[[nodiscard]] constexpr bool
dataflowEnvironmentJoinTestsHold() {
  const BindingId x{2200};
  const BindingId y{2201};

  const DataflowEnvironment lhs{{
      DataflowBindingFact{
          x,
          MvmTypeKind::Float64,
          InitState::Initialized,
          IdentityState::exact(ValueInstanceId{7200}),
      },
      DataflowBindingFact{
          y,
          MvmTypeKind::VectorFloat64,
          InitState::Uninitialized,
          IdentityState::none(),
      },
  }};

  // Deliberately reverse the binding order.
  const DataflowEnvironment rhs{{
      DataflowBindingFact{
          y,
          MvmTypeKind::VectorFloat64,
          InitState::Initialized,
          IdentityState::exact(ValueInstanceId{7202}),
      },
      DataflowBindingFact{
          x,
          MvmTypeKind::Float64,
          InitState::Initialized,
          IdentityState::exact(ValueInstanceId{7201}),
      },
  }};

  if (!isDataflowEnvironmentWellFormed(lhs) ||
      !isDataflowEnvironmentWellFormed(rhs))
    return false;

  const auto joined =
      joinDataflowEnvironments(lhs, rhs);

  if (!joined.has_value())
    return false;

  const DataflowEnvironment expected{{
      DataflowBindingFact{
          x,
          MvmTypeKind::Float64,
          InitState::Initialized,
          IdentityState::choice(),
      },
      DataflowBindingFact{
          y,
          MvmTypeKind::VectorFloat64,
          InitState::MaybeInitialized,
          IdentityState::exact(ValueInstanceId{7202}),
      },
  }};

  if (*joined != expected)
    return false;

  const DataflowEnvironment duplicateBinding{{
      lhs.bindings[0],
      lhs.bindings[0],
  }};

  if (isDataflowEnvironmentWellFormed(
          duplicateBinding))
    return false;

  const DataflowEnvironment missingBinding{{
      rhs.bindings[0],
  }};

  if (joinDataflowEnvironments(
          lhs,
          missingBinding)
          .has_value())
    return false;

  const DataflowEnvironment wrongType{{
      DataflowBindingFact{
          y,
          MvmTypeKind::VectorFloat64,
          InitState::Initialized,
          IdentityState::exact(ValueInstanceId{7202}),
      },
      DataflowBindingFact{
          x,
          MvmTypeKind::Int64,
          InitState::Initialized,
          IdentityState::exact(ValueInstanceId{7201}),
      },
  }};

  if (joinDataflowEnvironments(
          lhs,
          wrongType)
          .has_value())
    return false;

  return true;
}

static_assert(dataflowEnvironmentJoinTestsHold());


[[nodiscard]] constexpr bool
dataflowEnvironmentSemanticComparisonTestsHold() {
  const BindingId x{2300};
  const BindingId y{2301};

  const DataflowEnvironment branchA{{
      DataflowBindingFact{
          x,
          MvmTypeKind::Float64,
          InitState::Initialized,
          IdentityState::exact(ValueInstanceId{7300}),
      },
      DataflowBindingFact{
          y,
          MvmTypeKind::VectorFloat64,
          InitState::Uninitialized,
          IdentityState::none(),
      },
  }};

  const DataflowEnvironment branchAReversed{{
      branchA.bindings[1],
      branchA.bindings[0],
  }};

  if (!dataflowEnvironmentsEquivalent(
          branchA,
          branchAReversed))
    return false;

  if (!dataflowEnvironmentSubsumes(
          branchA,
          branchAReversed))
    return false;

  if (!dataflowEnvironmentSubsumes(
          branchAReversed,
          branchA))
    return false;

  const DataflowEnvironment branchB{{
      DataflowBindingFact{
          y,
          MvmTypeKind::VectorFloat64,
          InitState::Initialized,
          IdentityState::exact(ValueInstanceId{7302}),
      },
      DataflowBindingFact{
          x,
          MvmTypeKind::Float64,
          InitState::Initialized,
          IdentityState::exact(ValueInstanceId{7301}),
      },
  }};

  const auto joinedAB =
      joinDataflowEnvironments(
          branchA,
          branchB);

  const auto joinedBA =
      joinDataflowEnvironments(
          branchB,
          branchA);

  if (!joinedAB.has_value() ||
      !joinedBA.has_value())
    return false;

  // Physical vector ordering differs because each join inherits
  // the left-hand environment's ordering. Semantic equality must
  // nevertheless hold.
  if (!dataflowEnvironmentsEquivalent(
          *joinedAB,
          *joinedBA))
    return false;

  // A join must be an upper bound of both incoming states.
  if (!dataflowEnvironmentSubsumes(
          *joinedAB,
          branchA))
    return false;

  if (!dataflowEnvironmentSubsumes(
          *joinedAB,
          branchB))
    return false;

  // The original branch is more precise than the join, so it
  // must not subsume the joined state.
  if (dataflowEnvironmentSubsumes(
          branchA,
          *joinedAB))
    return false;

  const DataflowEnvironment differentDomain{{
      DataflowBindingFact{
          BindingId{9999},
          MvmTypeKind::Float64,
          InitState::Initialized,
          IdentityState::exact(ValueInstanceId{7300}),
      },
      branchA.bindings[1],
  }};

  if (dataflowEnvironmentsEquivalent(
          branchA,
          differentDomain))
    return false;

  if (dataflowEnvironmentSubsumes(
          branchA,
          differentDomain))
    return false;

  return true;
}

static_assert(
    dataflowEnvironmentSemanticComparisonTestsHold());


[[nodiscard]] constexpr bool
dataflowEnvironmentChangeDetectionTestsHold() {
  const BindingId x{2400};
  const BindingId y{2401};

  const DataflowEnvironment exactState{{
      DataflowBindingFact{
          x,
          MvmTypeKind::Float64,
          InitState::Initialized,
          IdentityState::exact(ValueInstanceId{7400}),
      },
      DataflowBindingFact{
          y,
          MvmTypeKind::VectorFloat64,
          InitState::Initialized,
          IdentityState::exact(ValueInstanceId{7401}),
      },
  }};

  const DataflowEnvironment exactStateReversed{{
      exactState.bindings[1],
      exactState.bindings[0],
  }};

  if (!dataflowEnvironmentsHaveSameDomain(
          exactState,
          exactStateReversed))
    return false;

  const auto reorderedChange =
      classifyDataflowEnvironmentChange(
          exactState,
          exactStateReversed);

  if (!reorderedChange.has_value() ||
      *reorderedChange !=
          DataflowEnvironmentChange::Unchanged)
    return false;

  const DataflowEnvironment weakenedState{{
      DataflowBindingFact{
          x,
          MvmTypeKind::Float64,
          InitState::Initialized,
          IdentityState::choice(),
      },
      DataflowBindingFact{
          y,
          MvmTypeKind::VectorFloat64,
          InitState::MaybeInitialized,
          IdentityState::exact(ValueInstanceId{7401}),
      },
  }};

  const auto weakenedChange =
      classifyDataflowEnvironmentChange(
          exactState,
          weakenedState);

  if (!weakenedChange.has_value() ||
      *weakenedChange !=
          DataflowEnvironmentChange::Weakened)
    return false;

  // A fixed-point iteration must not silently accept a state that
  // becomes more precise again.
  if (classifyDataflowEnvironmentChange(
          weakenedState,
          exactState)
          .has_value())
    return false;

  const auto unchangedChange =
      classifyDataflowEnvironmentChange(
          weakenedState,
          weakenedState);

  if (!unchangedChange.has_value() ||
      *unchangedChange !=
          DataflowEnvironmentChange::Unchanged)
    return false;

  const DataflowEnvironment wrongBindingDomain{{
      DataflowBindingFact{
          BindingId{9998},
          MvmTypeKind::Float64,
          InitState::Initialized,
          IdentityState::exact(ValueInstanceId{7400}),
      },
      exactState.bindings[1],
  }};

  if (dataflowEnvironmentsHaveSameDomain(
          exactState,
          wrongBindingDomain))
    return false;

  if (classifyDataflowEnvironmentChange(
          exactState,
          wrongBindingDomain)
          .has_value())
    return false;

  const DataflowEnvironment wrongTypeDomain{{
      DataflowBindingFact{
          x,
          MvmTypeKind::Int64,
          InitState::Initialized,
          IdentityState::exact(ValueInstanceId{7400}),
      },
      exactState.bindings[1],
  }};

  if (dataflowEnvironmentsHaveSameDomain(
          exactState,
          wrongTypeDomain))
    return false;

  if (classifyDataflowEnvironmentChange(
          exactState,
          wrongTypeDomain)
          .has_value())
    return false;

  const DataflowEnvironment missingBindingDomain{{
      exactState.bindings[0],
  }};

  if (dataflowEnvironmentsHaveSameDomain(
          exactState,
          missingBindingDomain))
    return false;

  return true;
}

static_assert(
    dataflowEnvironmentChangeDetectionTestsHold());


[[nodiscard]] constexpr bool
dataflowEnvironmentAccumulationTestsHold() {
  const BindingId x{2500};
  const BindingId y{2501};

  const DataflowEnvironment loopEntry{{
      DataflowBindingFact{
          x,
          MvmTypeKind::Float64,
          InitState::Initialized,
          IdentityState::exact(ValueInstanceId{7500}),
      },
      DataflowBindingFact{
          y,
          MvmTypeKind::VectorFloat64,
          InitState::Initialized,
          IdentityState::exact(ValueInstanceId{7501}),
      },
  }};

  // Simulated backedge:
  // x carries a different exact identity.
  // y may have been moved/uninitialized on this path.
  const DataflowEnvironment backedge{{
      DataflowBindingFact{
          y,
          MvmTypeKind::VectorFloat64,
          InitState::Uninitialized,
          IdentityState::none(),
      },
      DataflowBindingFact{
          x,
          MvmTypeKind::Float64,
          InitState::Initialized,
          IdentityState::exact(ValueInstanceId{7502}),
      },
  }};

  const auto first =
      accumulateDataflowEnvironment(
          loopEntry,
          backedge);

  if (!first.has_value() ||
      first->change !=
          DataflowEnvironmentChange::Weakened)
    return false;

  const auto* firstX =
      findDataflowBindingFact(
          first->environment,
          x);

  const auto* firstY =
      findDataflowBindingFact(
          first->environment,
          y);

  if (firstX == nullptr ||
      firstY == nullptr)
    return false;

  if (firstX->init != InitState::Initialized ||
      firstX->identity != IdentityState::choice())
    return false;

  if (firstY->init != InitState::MaybeInitialized ||
      firstY->identity !=
          IdentityState::exact(ValueInstanceId{7501}))
    return false;

  // Feed the same backedge again. The lattice state should now
  // be stable: no additional information can be lost.
  const auto second =
      accumulateDataflowEnvironment(
          first->environment,
          backedge);

  if (!second.has_value() ||
      second->change !=
          DataflowEnvironmentChange::Unchanged)
    return false;

  if (!dataflowEnvironmentsEquivalent(
          first->environment,
          second->environment))
    return false;

  // Reordered but semantically identical incoming state must
  // also leave the accumulator unchanged.
  const DataflowEnvironment stableIncoming{{
      backedge.bindings[1],
      backedge.bindings[0],
  }};

  const auto third =
      accumulateDataflowEnvironment(
          second->environment,
          stableIncoming);

  if (!third.has_value() ||
      third->change !=
          DataflowEnvironmentChange::Unchanged)
    return false;

  const DataflowEnvironment wrongDomain{{
      DataflowBindingFact{
          BindingId{9997},
          MvmTypeKind::Float64,
          InitState::Initialized,
          IdentityState::exact(ValueInstanceId{7502}),
      },
      backedge.bindings[0],
  }};

  if (accumulateDataflowEnvironment(
          loopEntry,
          wrongDomain)
          .has_value())
    return false;

  return true;
}

static_assert(
    dataflowEnvironmentAccumulationTestsHold());


[[nodiscard]] constexpr bool
dataflowFixedPointRunnerTestsHold() {
  const BindingId x{2600};
  const BindingId y{2601};

  const DataflowEnvironment entry{{
      DataflowBindingFact{
          x,
          MvmTypeKind::Float64,
          InitState::Initialized,
          IdentityState::exact(ValueInstanceId{7600}),
      },
      DataflowBindingFact{
          y,
          MvmTypeKind::VectorFloat64,
          InitState::Initialized,
          IdentityState::exact(ValueInstanceId{7601}),
      },
  }};

  const auto transfer =
      [x, y](const DataflowEnvironment& current)
          constexpr
          -> std::optional<DataflowEnvironment> {
    const auto* currentX =
        findDataflowBindingFact(
            current,
            x);

    const auto* currentY =
        findDataflowBindingFact(
            current,
            y);

    if (currentX == nullptr ||
        currentY == nullptr)
      return std::nullopt;

    return DataflowEnvironment{{
        DataflowBindingFact{
            y,
            MvmTypeKind::VectorFloat64,
            InitState::Uninitialized,
            IdentityState::none(),
        },
        DataflowBindingFact{
            x,
            MvmTypeKind::Float64,
            InitState::Initialized,
            IdentityState::exact(ValueInstanceId{7602}),
        },
    }};
  };

  const auto converged =
      runDataflowFixedPoint(
          entry,
          transfer,
          8);

  if (!converged.has_value())
    return false;

  // First iteration weakens the state.
  // Second iteration observes no further change.
  if (converged->iterations != 2)
    return false;

  const auto* finalX =
      findDataflowBindingFact(
          converged->environment,
          x);

  const auto* finalY =
      findDataflowBindingFact(
          converged->environment,
          y);

  if (finalX == nullptr ||
      finalY == nullptr)
    return false;

  if (finalX->init != InitState::Initialized ||
      finalX->identity != IdentityState::choice())
    return false;

  if (finalY->init != InitState::MaybeInitialized ||
      finalY->identity !=
          IdentityState::exact(ValueInstanceId{7601}))
    return false;

  // Zero iteration budget is invalid.
  if (runDataflowFixedPoint(
          entry,
          transfer,
          0)
          .has_value())
    return false;

  // A budget of one iteration is insufficient for this loop
  // because the first iteration only reaches the weakened state.
  if (runDataflowFixedPoint(
          entry,
          transfer,
          1)
          .has_value())
    return false;

  const auto badTransfer =
      [x](const DataflowEnvironment&)
          constexpr
          -> std::optional<DataflowEnvironment> {
    return DataflowEnvironment{{
        DataflowBindingFact{
            x,
            MvmTypeKind::Float64,
            InitState::Initialized,
            IdentityState::exact(ValueInstanceId{7600}),
        },
    }};
  };

  // Transfer changing the binding domain is illegal.
  if (runDataflowFixedPoint(
          entry,
          badTransfer,
          8)
          .has_value())
    return false;

  return true;
}

static_assert(
    dataflowFixedPointRunnerTestsHold());


[[nodiscard]] constexpr bool
straightLineToDataflowBridgeTestsHold() {
  // ----------------------------------------------------------
  // Scalar Copy from the real I2-A transition.
  // ----------------------------------------------------------

  const BindingFact copySource{
      BindingId{2700},
      MvmTypeKind::Float64,
      InitState::Initialized,
      IdentityState::exact(ValueInstanceId{8000}),
  };

  const BindingFact copyDestination{
      BindingId{2701},
      MvmTypeKind::Float64,
      InitState::Uninitialized,
      IdentityState::none(),
  };

  const std::array<ValueRecord, 1> copyValues{{
      ValueRecord{
          ValueInstanceId{8000},
          MvmTypeKind::Float64,
          std::nullopt,
      },
  }};

  const auto copied =
      copyAssignIntoUninitialized(
          std::span<const ValueRecord>{copyValues},
          copySource,
          copyDestination,
          ValueInstanceId{8001});

  if (!copied.has_value())
    return false;

  const auto flowCopySource =
      liftStraightLineBindingFactToDataflow(
          copied->source);

  const auto flowCopyDestination =
      liftStraightLineBindingFactToDataflow(
          copied->destination);

  if (!flowCopySource.has_value() ||
      !flowCopyDestination.has_value())
    return false;

  if (*flowCopySource !=
      DataflowBindingFact{
          BindingId{2700},
          MvmTypeKind::Float64,
          InitState::Initialized,
          IdentityState::exact(ValueInstanceId{8000}),
      })
    return false;

  if (*flowCopyDestination !=
      DataflowBindingFact{
          BindingId{2701},
          MvmTypeKind::Float64,
          InitState::Initialized,
          IdentityState::exact(ValueInstanceId{8001}),
      })
    return false;

  // ----------------------------------------------------------
  // Vector Move from the real I2-A transition.
  // ----------------------------------------------------------

  const BindingFact moveSource{
      BindingId{2710},
      MvmTypeKind::VectorFloat64,
      InitState::Initialized,
      IdentityState::exact(ValueInstanceId{8100}),
  };

  const BindingFact moveDestination{
      BindingId{2711},
      MvmTypeKind::VectorFloat64,
      InitState::Uninitialized,
      IdentityState::none(),
  };

  const std::array<ValueRecord, 1> moveValues{{
      ValueRecord{
          ValueInstanceId{8100},
          MvmTypeKind::VectorFloat64,
          std::nullopt,
      },
  }};

  const std::array<CleanupObligation, 1> moveCleanup{{
      CleanupObligation{
          ValueInstanceId{8100},
          CleanupScopeId{81},
          BindingId{2710},
          true,
      },
  }};

  const auto moved =
      moveAssignIntoUninitialized(
          std::span<const ValueRecord>{moveValues},
          std::span<const CleanupObligation>{moveCleanup},
          moveSource,
          moveDestination);

  if (!moved.has_value())
    return false;

  const auto flowMoveSource =
      liftStraightLineBindingFactToDataflow(
          moved->source);

  const auto flowMoveDestination =
      liftStraightLineBindingFactToDataflow(
          moved->destination);

  if (!flowMoveSource.has_value() ||
      !flowMoveDestination.has_value())
    return false;

  if (*flowMoveSource !=
      DataflowBindingFact{
          BindingId{2710},
          MvmTypeKind::VectorFloat64,
          InitState::Uninitialized,
          IdentityState::none(),
      })
    return false;

  if (*flowMoveDestination !=
      DataflowBindingFact{
          BindingId{2711},
          MvmTypeKind::VectorFloat64,
          InitState::Initialized,
          IdentityState::exact(ValueInstanceId{8100}),
      })
    return false;

  // A CFG-only MaybeInitialized state must never masquerade as
  // an I2-A straight-line fact.
  const BindingFact illegalStraightLineMaybe{
      BindingId{2720},
      MvmTypeKind::Float64,
      InitState::MaybeInitialized,
      IdentityState::exact(ValueInstanceId{8200}),
  };

  if (liftStraightLineBindingFactToDataflow(
          illegalStraightLineMaybe)
          .has_value())
    return false;

  return true;
}

static_assert(
    straightLineToDataflowBridgeTestsHold());


[[nodiscard]] constexpr bool
straightLineEnvironmentBridgeTestsHold() {
  const BindingFact copySource{
      BindingId{2800},
      MvmTypeKind::Float64,
      InitState::Initialized,
      IdentityState::exact(ValueInstanceId{8300}),
  };

  const BindingFact copyDestination{
      BindingId{2801},
      MvmTypeKind::Float64,
      InitState::Uninitialized,
      IdentityState::none(),
  };

  const std::array<ValueRecord, 1> copyValues{{
      ValueRecord{
          ValueInstanceId{8300},
          MvmTypeKind::Float64,
          std::nullopt,
      },
  }};

  const auto copied =
      copyAssignIntoUninitialized(
          std::span<const ValueRecord>{copyValues},
          copySource,
          copyDestination,
          ValueInstanceId{8301});

  if (!copied.has_value())
    return false;

  const std::array<BindingFact, 2>
      straightLineState{{
          copied->source,
          copied->destination,
      }};

  const auto lifted =
      liftStraightLineEnvironmentToDataflow(
          std::span<const BindingFact>{
              straightLineState});

  if (!lifted.has_value())
    return false;

  const DataflowEnvironment expected{{
      DataflowBindingFact{
          BindingId{2800},
          MvmTypeKind::Float64,
          InitState::Initialized,
          IdentityState::exact(ValueInstanceId{8300}),
      },
      DataflowBindingFact{
          BindingId{2801},
          MvmTypeKind::Float64,
          InitState::Initialized,
          IdentityState::exact(ValueInstanceId{8301}),
      },
  }};

  if (!dataflowEnvironmentsEquivalent(
          *lifted,
          expected))
    return false;

  // Duplicate BindingId is not a valid program-state domain.
  const std::array<BindingFact, 2>
      duplicateBindings{{
          copied->source,
          copied->source,
      }};

  if (liftStraightLineEnvironmentToDataflow(
          std::span<const BindingFact>{
              duplicateBindings})
          .has_value())
    return false;

  // CFG-only state is forbidden as a straight-line input.
  const std::array<BindingFact, 1>
      illegalMaybeEnvironment{{
          BindingFact{
              BindingId{2810},
              MvmTypeKind::Float64,
              InitState::MaybeInitialized,
              IdentityState::exact(
                  ValueInstanceId{8310}),
          },
      }};

  if (liftStraightLineEnvironmentToDataflow(
          std::span<const BindingFact>{
              illegalMaybeEnvironment})
          .has_value())
    return false;

  return true;
}

static_assert(
    straightLineEnvironmentBridgeTestsHold());


[[nodiscard]] constexpr bool
realStraightLineBranchJoinTestsHold() {
  const BindingFact source{
      BindingId{2900},
      MvmTypeKind::Float64,
      InitState::Initialized,
      IdentityState::exact(ValueInstanceId{8400}),
  };

  const BindingFact destination{
      BindingId{2901},
      MvmTypeKind::Float64,
      InitState::Uninitialized,
      IdentityState::none(),
  };

  const std::array<ValueRecord, 1> values{{
      ValueRecord{
          ValueInstanceId{8400},
          MvmTypeKind::Float64,
          std::nullopt,
      },
  }};

  // ----------------------------------------------------------
  // Both branches initialize destination, but with different
  // fresh semantic ValueInstances.
  // ----------------------------------------------------------

  const auto thenCopy =
      copyAssignIntoUninitialized(
          std::span<const ValueRecord>{values},
          source,
          destination,
          ValueInstanceId{8401});

  const auto elseCopy =
      copyAssignIntoUninitialized(
          std::span<const ValueRecord>{values},
          source,
          destination,
          ValueInstanceId{8402});

  if (!thenCopy.has_value() ||
      !elseCopy.has_value())
    return false;

  const std::array<BindingFact, 2> thenBindings{{
      thenCopy->source,
      thenCopy->destination,
  }};

  const std::array<BindingFact, 2> elseBindings{{
      elseCopy->destination,
      elseCopy->source,
  }};

  const auto thenEnvironment =
      liftStraightLineEnvironmentToDataflow(
          std::span<const BindingFact>{thenBindings});

  const auto elseEnvironment =
      liftStraightLineEnvironmentToDataflow(
          std::span<const BindingFact>{elseBindings});

  if (!thenEnvironment.has_value() ||
      !elseEnvironment.has_value())
    return false;

  const auto bothInitializedJoin =
      joinDataflowEnvironments(
          *thenEnvironment,
          *elseEnvironment);

  if (!bothInitializedJoin.has_value())
    return false;

  const auto* joinedSource =
      findDataflowBindingFact(
          *bothInitializedJoin,
          BindingId{2900});

  const auto* joinedDestination =
      findDataflowBindingFact(
          *bothInitializedJoin,
          BindingId{2901});

  if (joinedSource == nullptr ||
      joinedDestination == nullptr)
    return false;

  if (*joinedSource !=
      DataflowBindingFact{
          BindingId{2900},
          MvmTypeKind::Float64,
          InitState::Initialized,
          IdentityState::exact(ValueInstanceId{8400}),
      })
    return false;

  if (*joinedDestination !=
      DataflowBindingFact{
          BindingId{2901},
          MvmTypeKind::Float64,
          InitState::Initialized,
          IdentityState::choice(),
      })
    return false;

  // ----------------------------------------------------------
  // Only one branch initializes destination.
  // ----------------------------------------------------------

  const std::array<BindingFact, 2> untouchedElseBindings{{
      destination,
      source,
  }};

  const auto untouchedElseEnvironment =
      liftStraightLineEnvironmentToDataflow(
          std::span<const BindingFact>{
              untouchedElseBindings});

  if (!untouchedElseEnvironment.has_value())
    return false;

  const auto maybeInitializedJoin =
      joinDataflowEnvironments(
          *thenEnvironment,
          *untouchedElseEnvironment);

  if (!maybeInitializedJoin.has_value())
    return false;

  const auto* maybeDestination =
      findDataflowBindingFact(
          *maybeInitializedJoin,
          BindingId{2901});

  if (maybeDestination == nullptr)
    return false;

  if (*maybeDestination !=
      DataflowBindingFact{
          BindingId{2901},
          MvmTypeKind::Float64,
          InitState::MaybeInitialized,
          IdentityState::exact(ValueInstanceId{8401}),
      })
    return false;

  return true;
}

static_assert(
    realStraightLineBranchJoinTestsHold());

[[nodiscard]] constexpr DataflowBindingFact classificationFact(
    InitState init, ExactClassPossibilities possibilities,
    BindingId binding = BindingId{2990}) {
  return DataflowBindingFact{
      binding, MvmTypeKind::Rational, init,
      init == InitState::Uninitialized ? IdentityState::none()
                                       : IdentityState::unknown(),
      DeclaredExactClassDomain{}, possibilities};
}

[[nodiscard]] constexpr bool gateGClassificationStateLawsHold() {
  constexpr std::array<ClassificationTypestate, 7> states{{
      {InitState::Uninitialized, ExactClassPossibilities::None},
      {InitState::Initialized, ExactClassPossibilities::Rational},
      {InitState::Initialized, ExactClassPossibilities::Irrational},
      {InitState::Initialized, ExactClassPossibilities::Both},
      {InitState::MaybeInitialized, ExactClassPossibilities::Rational},
      {InitState::MaybeInitialized, ExactClassPossibilities::Irrational},
      {InitState::MaybeInitialized, ExactClassPossibilities::Both},
  }};
  constexpr std::array<ClassificationConcreteStates, 7> concrete{{
      ClassificationConcreteStates::Unclarified,
      ClassificationConcreteStates::Rational,
      ClassificationConcreteStates::Irrational,
      static_cast<ClassificationConcreteStates>(6),
      static_cast<ClassificationConcreteStates>(3),
      static_cast<ClassificationConcreteStates>(5),
      static_cast<ClassificationConcreteStates>(7),
  }};

  for (std::size_t index = 0; index < states.size(); ++index) {
    if (!isClassificationTypestateWellFormed(states[index]) ||
        concretizeClassificationTypestate(states[index]) != concrete[index])
      return false;
    const auto roundTrip = abstractClassificationStates(concrete[index]);
    if (!roundTrip.has_value() || *roundTrip != states[index])
      return false;
    if (!isDataflowBindingFactWellFormed(
            classificationFact(states[index].init, states[index].active)))
      return false;
  }

  // The impossible InitState/mask combinations fail closed, and ordinary
  // facts cannot silently acquire classification possibilities.
  if (isClassificationTypestateWellFormed(
          {InitState::Uninitialized, ExactClassPossibilities::Rational}) ||
      isClassificationTypestateWellFormed(
          {InitState::Initialized, ExactClassPossibilities::None}) ||
      isClassificationTypestateWellFormed(
          {InitState::MaybeInitialized, ExactClassPossibilities::None}) ||
      abstractClassificationStates(ClassificationConcreteStates::None)
          .has_value())
    return false;
  auto ordinaryWithMask = DataflowBindingFact{
      BindingId{2991}, MvmTypeKind::Rational, InitState::Initialized,
      IdentityState::unknown()};
  ordinaryWithMask.exactClassPossibilities =
      ExactClassPossibilities::Rational;
  if (isDataflowBindingFactWellFormed(ordinaryWithMask))
    return false;
  const auto wrongRepresentative = DataflowBindingFact{
      BindingId{2992}, MvmTypeKind::Irrational, InitState::Initialized,
      IdentityState::unknown(), DeclaredExactClassDomain{},
      ExactClassPossibilities::Irrational};
  if (isDataflowBindingFactWellFormed(wrongRepresentative))
    return false;

  // Join is exactly alpha(gamma(a) union gamma(b)); this exhaustive finite
  // certificate proves idempotence, commutativity, associativity, result
  // well-formedness, and subsumption of both operands.
  for (const auto a : states) {
    const auto aFact = classificationFact(a.init, a.active);
    const auto aa = joinDataflowBindingFacts(aFact, aFact);
    if (!aa.has_value() || *aa != aFact)
      return false;
    for (const auto b : states) {
      const auto bFact = classificationFact(b.init, b.active);
      const auto ab = joinDataflowBindingFacts(aFact, bFact);
      const auto ba = joinDataflowBindingFacts(bFact, aFact);
      if (!ab.has_value() || !ba.has_value() || *ab != *ba ||
          !isDataflowBindingFactWellFormed(*ab) ||
          !dataflowBindingFactSubsumes(*ab, aFact) ||
          !dataflowBindingFactSubsumes(*ab, bFact))
        return false;
      for (const auto c : states) {
        const auto cFact = classificationFact(c.init, c.active);
        const auto ab_c = joinDataflowBindingFacts(*ab, cFact);
        const auto bc = joinDataflowBindingFacts(bFact, cFact);
        if (!bc.has_value())
          return false;
        const auto a_bc = joinDataflowBindingFacts(aFact, *bc);
        if (!ab_c.has_value() || !a_bc.has_value() || *ab_c != *a_bc)
          return false;
      }
    }
  }

  // Static domain identity is part of compatibility, never borrowed from one
  // input. The same BindingId/type with ordinary metadata cannot join.
  const auto classification = classificationFact(
      InitState::Initialized, ExactClassPossibilities::Rational);
  const DataflowBindingFact ordinary{
      classification.binding, classification.type, InitState::Initialized,
      IdentityState::unknown()};
  if (joinDataflowBindingFacts(classification, ordinary).has_value() ||
      dataflowBindingFactSubsumes(classification, ordinary) ||
      dataflowEnvironmentsHaveSameDomain({{classification}}, {{ordinary}}))
    return false;

  // Straight-line lifting preserves Gate D metadata. Its representation has
  // no active-class analysis, so an initialized binding is conservatively
  // materialized as Q|I, never as U.
  const auto straightU = declareUninitializedExactClassBinding(BindingId{2993});
  const auto liftedU = liftStraightLineBindingFactToDataflow(straightU.binding);
  if (!liftedU.has_value() ||
      liftedU->exactClassPossibilities != ExactClassPossibilities::None ||
      !liftedU->declaredDomain.has_value())
    return false;
  BindingFact straightI{BindingId{2994}, MvmTypeKind::Rational,
                        InitState::Initialized,
                        IdentityState::exact(ValueInstanceId{8994}),
                        DeclaredExactClassDomain{}};
  const auto liftedI = liftStraightLineBindingFactToDataflow(straightI);
  return liftedI.has_value() && liftedI->declaredDomain.has_value() &&
         liftedI->exactClassPossibilities == ExactClassPossibilities::Both;
}

static_assert(gateGClassificationStateLawsHold());

[[nodiscard]] constexpr bool gateGRefinementSetLawsHold() {
  constexpr std::array<ClassificationTypestate, 7> states{{
      {InitState::Uninitialized, ExactClassPossibilities::None},
      {InitState::Initialized, ExactClassPossibilities::Rational},
      {InitState::Initialized, ExactClassPossibilities::Irrational},
      {InitState::Initialized, ExactClassPossibilities::Both},
      {InitState::MaybeInitialized, ExactClassPossibilities::Rational},
      {InitState::MaybeInitialized, ExactClassPossibilities::Irrational},
      {InitState::MaybeInitialized, ExactClassPossibilities::Both},
  }};
  constexpr std::array<TypePattern, 5> patterns{{
      TypePattern::concreteType(BuiltinTypeKind::Rational),
      TypePattern::concreteType(BuiltinTypeKind::Irrational),
      TypePattern::unclarifiedFamily(),
      TypePattern::unclarifiedExact(),
      TypePattern::unclarifiedExact(DeclaredExactClassDomain{}),
  }};
  for (const auto state : states) {
    const auto incoming = static_cast<std::uint8_t>(
        concretizeClassificationTypestate(state));
    for (const auto pattern : patterns) {
      const auto refined =
          refineClassificationTypestate(state, {}, pattern);
      const auto trueBits = refined.whenTrue.has_value()
                                ? static_cast<std::uint8_t>(
                                      concretizeClassificationTypestate(
                                          *refined.whenTrue))
                                : 0;
      const auto falseBits = refined.whenFalse.has_value()
                                 ? static_cast<std::uint8_t>(
                                       concretizeClassificationTypestate(
                                           *refined.whenFalse))
                                 : 0;
      if ((trueBits & falseBits) != 0 ||
          (trueBits | falseBits) != incoming)
        return false;
    }
  }

  const auto all = ClassificationTypestate{
      InitState::MaybeInitialized, ExactClassPossibilities::Both};
  const auto rational = refineClassificationTypestate(
      all, {}, TypePattern::concreteType(BuiltinTypeKind::Rational));
  if (rational.whenTrue !=
          ClassificationTypestate{InitState::Initialized,
                                  ExactClassPossibilities::Rational} ||
      rational.whenFalse !=
          ClassificationTypestate{InitState::MaybeInitialized,
                                  ExactClassPossibilities::Irrational})
    return false;
  const auto unclarified = refineClassificationTypestate(
      all, {}, TypePattern::unclarifiedFamily());
  if (unclarified.whenTrue !=
          ClassificationTypestate{InitState::Uninitialized,
                                  ExactClassPossibilities::None} ||
      unclarified.whenFalse !=
          ClassificationTypestate{InitState::Initialized,
                                  ExactClassPossibilities::Both})
    return false;
  return refineClassificationTypestate(
             all, {}, TypePattern::unclarifiedFamily()) ==
             refineClassificationTypestate(
                 all, {}, TypePattern::unclarifiedExact()) &&
         classificationStatesMatchingPattern(
             {}, TypePattern::unclarifiedFamily()) ==
             classificationStatesMatchingPattern(
                 {}, TypePattern::unclarifiedExact());
}

static_assert(gateGRefinementSetLawsHold());


[[nodiscard]] constexpr bool
finiteHeightConvergenceCertificateTestsHold() {
  static_assert(kMaxStrictBindingWeakenings == 4);

  const BindingId x{3000};
  const BindingId y{3001};

  const DataflowEnvironment entry{{
      DataflowBindingFact{
          x,
          MvmTypeKind::Float64,
          InitState::Initialized,
          IdentityState::exact(ValueInstanceId{8500}),
      },
      DataflowBindingFact{
          y,
          MvmTypeKind::VectorFloat64,
          InitState::Initialized,
          IdentityState::exact(ValueInstanceId{8501}),
      },
  }};

  const auto budget =
      guaranteedDataflowFixedPointIterationBudget(entry);

  if (!budget.has_value() ||
      *budget != 9)
    return false;

  const auto transfer =
      [x, y](const DataflowEnvironment&)
          constexpr
          -> std::optional<DataflowEnvironment> {
    return DataflowEnvironment{{
        DataflowBindingFact{
            y,
            MvmTypeKind::VectorFloat64,
            InitState::Uninitialized,
            IdentityState::none(),
        },
        DataflowBindingFact{
            x,
            MvmTypeKind::Float64,
            InitState::Initialized,
            IdentityState::exact(ValueInstanceId{8502}),
        },
    }};
  };

  const auto converged =
      runDataflowFixedPointToConvergence(
          entry,
          transfer);

  if (!converged.has_value())
    return false;

  if (converged->iterations > *budget)
    return false;

  const DataflowEnvironment malformed{{
      entry.bindings[0],
      entry.bindings[0],
  }};

  if (guaranteedDataflowFixedPointIterationBudget(
          malformed)
          .has_value())
    return false;

  if (runDataflowFixedPointToConvergence(
          malformed,
          transfer)
          .has_value())
    return false;

  return true;
}

static_assert(
    finiteHeightConvergenceCertificateTestsHold());
