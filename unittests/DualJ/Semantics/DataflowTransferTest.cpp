#include "DualJ/Semantics/DataflowTransfer.h"
#include "DualJ/Semantics/DataflowBridge.h"

using namespace dualj::semantics;

namespace {

[[nodiscard]] constexpr bool
dataflowAssignmentTransferTestsHold() {
  // ----------------------------------------------------------
  // Scalar Copy: fresh runtime identity becomes abstract Unknown.
  // ----------------------------------------------------------

  const BindingId scalarSource{3200};
  const BindingId scalarDestination{3201};

  const DataflowEnvironment scalarEntry{{
      DataflowBindingFact{
          scalarSource,
          MvmTypeKind::Float64,
          InitState::Initialized,
          IdentityState::exact(ValueInstanceId{8700}),
      },
      DataflowBindingFact{
          scalarDestination,
          MvmTypeKind::Float64,
          InitState::Uninitialized,
          IdentityState::none(),
      },
  }};

  const auto scalarCopy =
      transferDataflowAssignment(
          scalarEntry,
          scalarSource,
          scalarDestination);

  if (!scalarCopy.has_value())
    return false;

  const auto* copiedSource =
      findDataflowBindingFact(
          *scalarCopy,
          scalarSource);

  const auto* copiedDestination =
      findDataflowBindingFact(
          *scalarCopy,
          scalarDestination);

  if (copiedSource == nullptr ||
      copiedDestination == nullptr)
    return false;

  if (*copiedSource != scalarEntry.bindings[0])
    return false;

  if (copiedDestination->init !=
          InitState::Initialized ||
      copiedDestination->identity !=
          IdentityState::unknown())
    return false;

  // Re-visiting the same static Copy transfer must not fabricate
  // another concrete ValueInstanceId or weaken indefinitely.
  const auto scalarCopyAgain =
      transferDataflowAssignment(
          *scalarCopy,
          scalarSource,
          scalarDestination);

  if (!scalarCopyAgain.has_value() ||
      !dataflowEnvironmentsEquivalent(
          *scalarCopy,
          *scalarCopyAgain))
    return false;

  // ----------------------------------------------------------
  // Vector Move: preserve identity, invalidate source.
  // ----------------------------------------------------------

  const BindingId vectorSource{3210};
  const BindingId vectorDestination{3211};

  const DataflowEnvironment vectorEntry{{
      DataflowBindingFact{
          vectorSource,
          MvmTypeKind::VectorFloat64,
          InitState::Initialized,
          IdentityState::exact(ValueInstanceId{8710}),
      },
      DataflowBindingFact{
          vectorDestination,
          MvmTypeKind::VectorFloat64,
          InitState::Uninitialized,
          IdentityState::none(),
      },
  }};

  const auto vectorMove =
      transferDataflowAssignment(
          vectorEntry,
          vectorSource,
          vectorDestination);

  if (!vectorMove.has_value())
    return false;

  const auto* movedSource =
      findDataflowBindingFact(
          *vectorMove,
          vectorSource);

  const auto* movedDestination =
      findDataflowBindingFact(
          *vectorMove,
          vectorDestination);

  if (movedSource == nullptr ||
      movedDestination == nullptr)
    return false;

  if (*movedSource !=
      DataflowBindingFact{
          vectorSource,
          MvmTypeKind::VectorFloat64,
          InitState::Uninitialized,
          IdentityState::none(),
      })
    return false;

  if (*movedDestination !=
      DataflowBindingFact{
          vectorDestination,
          MvmTypeKind::VectorFloat64,
          InitState::Initialized,
          IdentityState::exact(
              ValueInstanceId{8710}),
      })
    return false;

  // ----------------------------------------------------------
  // Abstract Move preserves Choice.
  // ----------------------------------------------------------

  const DataflowEnvironment choiceEntry{{
      DataflowBindingFact{
          vectorSource,
          MvmTypeKind::VectorFloat64,
          InitState::Initialized,
          IdentityState::choice(),
      },
      DataflowBindingFact{
          vectorDestination,
          MvmTypeKind::VectorFloat64,
          InitState::Initialized,
          IdentityState::unknown(),
      },
  }};

  const auto choiceMove =
      transferDataflowAssignment(
          choiceEntry,
          vectorSource,
          vectorDestination);

  if (!choiceMove.has_value())
    return false;

  const auto* choiceDestination =
      findDataflowBindingFact(
          *choiceMove,
          vectorDestination);

  if (choiceDestination == nullptr ||
      choiceDestination->identity !=
          IdentityState::choice())
    return false;

  // ----------------------------------------------------------
  // Move self-assignment preserves the same abstract identity.
  // ----------------------------------------------------------

  const auto vectorSelfMove =
      transferDataflowAssignment(
          vectorEntry,
          vectorSource,
          vectorSource);

  if (!vectorSelfMove.has_value() ||
      !dataflowEnvironmentsEquivalent(
          *vectorSelfMove,
          vectorEntry))
    return false;

  // ----------------------------------------------------------
  // Copy self-assignment creates a fresh dynamic identity,
  // represented abstractly as Unknown.
  // ----------------------------------------------------------

  const auto scalarSelfCopy =
      transferDataflowAssignment(
          scalarEntry,
          scalarSource,
          scalarSource);

  if (!scalarSelfCopy.has_value())
    return false;

  const auto* scalarSelf =
      findDataflowBindingFact(
          *scalarSelfCopy,
          scalarSource);

  if (scalarSelf == nullptr ||
      scalarSelf->init != InitState::Initialized ||
      scalarSelf->identity != IdentityState::unknown())
    return false;

  const auto scalarSelfAgain =
      transferDataflowAssignment(
          *scalarSelfCopy,
          scalarSource,
          scalarSource);

  if (!scalarSelfAgain.has_value() ||
      !dataflowEnvironmentsEquivalent(
          *scalarSelfCopy,
          *scalarSelfAgain))
    return false;

  // ----------------------------------------------------------
  // A source that may be uninitialized is not a legal read.
  // ----------------------------------------------------------

  const DataflowEnvironment maybeSource{{
      DataflowBindingFact{
          BindingId{3220},
          MvmTypeKind::Float64,
          InitState::MaybeInitialized,
          IdentityState::exact(
              ValueInstanceId{8720}),
      },
      DataflowBindingFact{
          BindingId{3221},
          MvmTypeKind::Float64,
          InitState::Uninitialized,
          IdentityState::none(),
      },
  }};

  if (transferDataflowAssignment(
          maybeSource,
          BindingId{3220},
          BindingId{3221})
          .has_value())
    return false;

  // Definitely uninitialized source is also illegal.
  const DataflowEnvironment uninitializedSource{{
      DataflowBindingFact{
          BindingId{3230},
          MvmTypeKind::Float64,
          InitState::Uninitialized,
          IdentityState::none(),
      },
      DataflowBindingFact{
          BindingId{3231},
          MvmTypeKind::Float64,
          InitState::Uninitialized,
          IdentityState::none(),
      },
  }};

  if (transferDataflowAssignment(
          uninitializedSource,
          BindingId{3230},
          BindingId{3231})
          .has_value())
    return false;

  // Type mismatch is illegal.
  const DataflowEnvironment mismatchedTypes{{
      DataflowBindingFact{
          BindingId{3240},
          MvmTypeKind::Float64,
          InitState::Initialized,
          IdentityState::exact(
              ValueInstanceId{8740}),
      },
      DataflowBindingFact{
          BindingId{3241},
          MvmTypeKind::Int64,
          InitState::Uninitialized,
          IdentityState::none(),
      },
  }};

  if (transferDataflowAssignment(
          mismatchedTypes,
          BindingId{3240},
          BindingId{3241})
          .has_value())
    return false;

  // Missing bindings are illegal.
  if (transferDataflowAssignment(
          scalarEntry,
          BindingId{99999},
          scalarDestination)
          .has_value())
    return false;

  return true;
}

static_assert(
    dataflowAssignmentTransferTestsHold());

[[nodiscard]] constexpr bool
gateGNarrowedExactClassReadCopyTestsHold() {
  constexpr BindingId sourceId{3242};
  constexpr BindingId destinationId{3243};
  constexpr DataflowBindingFact rationalSource{
      sourceId, MvmTypeKind::Rational, InitState::Initialized,
      IdentityState::unknown(), DeclaredExactClassDomain{},
      ExactClassPossibilities::Rational};
  constexpr DataflowBindingFact rationalDestination{
      destinationId, MvmTypeKind::Rational, InitState::Uninitialized,
      IdentityState::none()};
  constexpr auto rationalCopy = transferNarrowedExactClassReadCopy(
      rationalSource, rationalDestination, MvmTypeKind::Rational);
  if (!rationalCopy.has_value() || rationalCopy->source != rationalSource ||
      rationalCopy->destination !=
          DataflowBindingFact{destinationId, MvmTypeKind::Rational,
                              InitState::Initialized,
                              IdentityState::unknown()})
    return false;

  constexpr DataflowBindingFact irrationalSource{
      sourceId, MvmTypeKind::Rational, InitState::Initialized,
      IdentityState::unknown(), DeclaredExactClassDomain{},
      ExactClassPossibilities::Irrational};
  constexpr DataflowBindingFact irrationalDestination{
      destinationId, MvmTypeKind::Irrational, InitState::Uninitialized,
      IdentityState::none()};
  constexpr auto irrationalCopy = transferNarrowedExactClassReadCopy(
      irrationalSource, irrationalDestination, MvmTypeKind::Irrational);
  if (!irrationalCopy.has_value() ||
      irrationalCopy->source != irrationalSource ||
      irrationalCopy->destination !=
          DataflowBindingFact{destinationId, MvmTypeKind::Irrational,
                              InitState::Initialized,
                              IdentityState::unknown()})
    return false;

  auto bothSource = rationalSource;
  bothSource.exactClassPossibilities = ExactClassPossibilities::Both;
  auto maybeSource = rationalSource;
  maybeSource.init = InitState::MaybeInitialized;
  auto classificationDestination = rationalDestination;
  classificationDestination.declaredDomain = DeclaredExactClassDomain{};
  classificationDestination.exactClassPossibilities =
      ExactClassPossibilities::None;

  return !transferNarrowedExactClassReadCopy(
              bothSource, rationalDestination, MvmTypeKind::Rational)
              .has_value() &&
         !transferNarrowedExactClassReadCopy(
              maybeSource, rationalDestination, MvmTypeKind::Rational)
              .has_value() &&
         !transferNarrowedExactClassReadCopy(
              rationalSource, irrationalDestination,
              MvmTypeKind::Irrational)
              .has_value() &&
         !transferNarrowedExactClassReadCopy(
              rationalSource, classificationDestination,
              MvmTypeKind::Rational)
              .has_value();
}

static_assert(gateGNarrowedExactClassReadCopyTestsHold());

[[nodiscard]] constexpr bool
sparseAssignmentFactTransferTestsHold() {
  const BindingId sourceId{3250};
  const BindingId destinationId{3251};
  const DataflowBindingFact destination{
      destinationId,
      MvmTypeKind::Float64,
      InitState::MaybeInitialized,
      IdentityState::choice(),
  };

  const std::array<IdentityState, 3> readableIdentities{{
      IdentityState::exact(ValueInstanceId{8750}),
      IdentityState::choice(),
      IdentityState::unknown(),
  }};

  for (const IdentityState identity : readableIdentities) {
    const DataflowBindingFact source{
        sourceId,
        MvmTypeKind::Float64,
        InitState::Initialized,
        identity,
    };

    const auto copy = transferDataflowAssignmentFacts(
        source,
        destination,
        TypeSemantics{AssignmentMode::Copy, false});
    if (!copy.has_value() || copy->source != source ||
        copy->destination !=
            DataflowBindingFact{
                destinationId,
                MvmTypeKind::Float64,
                InitState::Initialized,
                IdentityState::unknown(),
            })
      return false;

    const auto move = transferDataflowAssignmentFacts(
        source,
        destination,
        TypeSemantics{AssignmentMode::Move, true});
    if (!move.has_value() ||
        move->source !=
            DataflowBindingFact{
                sourceId,
                MvmTypeKind::Float64,
                InitState::Uninitialized,
                IdentityState::none(),
            } ||
        move->destination !=
            DataflowBindingFact{
                destinationId,
                MvmTypeKind::Float64,
                InitState::Initialized,
                identity,
            })
      return false;
  }

  const DataflowBindingFact self{
      sourceId,
      MvmTypeKind::Float64,
      InitState::Initialized,
      IdentityState::exact(ValueInstanceId{8751}),
  };
  const auto selfCopy = transferDataflowAssignmentFacts(
      self,
      self,
      TypeSemantics{AssignmentMode::Copy, false});
  if (!selfCopy.has_value() ||
      selfCopy->source != selfCopy->destination ||
      selfCopy->source.identity != IdentityState::unknown())
    return false;

  const auto selfMove = transferDataflowAssignmentFacts(
      self,
      self,
      TypeSemantics{AssignmentMode::Move, true});
  if (!selfMove.has_value() || selfMove->source != self ||
      selfMove->destination != self)
    return false;

  const DataflowBindingFact unreadable{
      sourceId,
      MvmTypeKind::Float64,
      InitState::MaybeInitialized,
      IdentityState::unknown(),
  };
  if (transferDataflowAssignmentFacts(
          unreadable,
          destination,
          TypeSemantics{AssignmentMode::Copy, false})
          .has_value())
    return false;

  const DataflowBindingFact wrongType{
      destinationId,
      MvmTypeKind::Int64,
      InitState::Uninitialized,
      IdentityState::none(),
  };
  return !transferDataflowAssignmentFacts(
              self,
              wrongType,
              TypeSemantics{AssignmentMode::Copy, false})
              .has_value();
}

static_assert(sparseAssignmentFactTransferTestsHold());


[[nodiscard]] constexpr bool
abstractAssignmentSoundnessTestsHold() {
  // ----------------------------------------------------------
  // Concrete scalar Copy -> Exact(fresh V)
  // Abstract scalar Copy -> Unknown
  //
  // The abstract result must subsume the concrete one.
  // ----------------------------------------------------------

  const BindingFact copySource{
      BindingId{3300},
      MvmTypeKind::Float64,
      InitState::Initialized,
      IdentityState::exact(ValueInstanceId{8800}),
  };

  const BindingFact copyDestination{
      BindingId{3301},
      MvmTypeKind::Float64,
      InitState::Uninitialized,
      IdentityState::none(),
  };

  const std::array<ValueRecord, 1> copyValues{{
      ValueRecord{
          ValueInstanceId{8800},
          MvmTypeKind::Float64,
          std::nullopt,
      },
  }};

  const auto concreteCopy =
      copyAssignIntoUninitialized(
          std::span<const ValueRecord>{copyValues},
          copySource,
          copyDestination,
          ValueInstanceId{8801});

  if (!concreteCopy.has_value())
    return false;

  const std::array<BindingFact, 2>
      concreteCopyBindings{{
          concreteCopy->source,
          concreteCopy->destination,
      }};

  const auto liftedConcreteCopy =
      liftStraightLineEnvironmentToDataflow(
          std::span<const BindingFact>{
              concreteCopyBindings});

  if (!liftedConcreteCopy.has_value())
    return false;

  const std::array<BindingFact, 2>
      copyEntryBindings{{
          copySource,
          copyDestination,
      }};

  const auto copyEntry =
      liftStraightLineEnvironmentToDataflow(
          std::span<const BindingFact>{
              copyEntryBindings});

  if (!copyEntry.has_value())
    return false;

  const auto abstractCopy =
      transferDataflowAssignment(
          *copyEntry,
          BindingId{3300},
          BindingId{3301});

  if (!abstractCopy.has_value())
    return false;

  if (!dataflowEnvironmentSubsumes(
          *abstractCopy,
          *liftedConcreteCopy))
    return false;

  // The abstraction must genuinely be less precise here:
  // Exact(fresh V) must not subsume Unknown.
  if (dataflowEnvironmentSubsumes(
          *liftedConcreteCopy,
          *abstractCopy))
    return false;

  // ----------------------------------------------------------
  // Concrete Vector Move preserves the same ValueInstance.
  // The abstract transfer should therefore be exactly equal.
  // ----------------------------------------------------------

  const BindingFact moveSource{
      BindingId{3310},
      MvmTypeKind::VectorFloat64,
      InitState::Initialized,
      IdentityState::exact(ValueInstanceId{8810}),
  };

  const BindingFact moveDestination{
      BindingId{3311},
      MvmTypeKind::VectorFloat64,
      InitState::Uninitialized,
      IdentityState::none(),
  };

  const std::array<ValueRecord, 1> moveValues{{
      ValueRecord{
          ValueInstanceId{8810},
          MvmTypeKind::VectorFloat64,
          std::nullopt,
      },
  }};

  const std::array<CleanupObligation, 1> moveCleanup{{
      CleanupObligation{
          ValueInstanceId{8810},
          CleanupScopeId{88},
          BindingId{3310},
          true,
      },
  }};

  const auto concreteMove =
      moveAssignIntoUninitialized(
          std::span<const ValueRecord>{moveValues},
          std::span<const CleanupObligation>{moveCleanup},
          moveSource,
          moveDestination);

  if (!concreteMove.has_value())
    return false;

  const std::array<BindingFact, 2>
      concreteMoveBindings{{
          concreteMove->source,
          concreteMove->destination,
      }};

  const auto liftedConcreteMove =
      liftStraightLineEnvironmentToDataflow(
          std::span<const BindingFact>{
              concreteMoveBindings});

  if (!liftedConcreteMove.has_value())
    return false;

  const std::array<BindingFact, 2>
      moveEntryBindings{{
          moveSource,
          moveDestination,
      }};

  const auto moveEntry =
      liftStraightLineEnvironmentToDataflow(
          std::span<const BindingFact>{
              moveEntryBindings});

  if (!moveEntry.has_value())
    return false;

  const auto abstractMove =
      transferDataflowAssignment(
          *moveEntry,
          BindingId{3310},
          BindingId{3311});

  if (!abstractMove.has_value())
    return false;

  if (!dataflowEnvironmentsEquivalent(
          *abstractMove,
          *liftedConcreteMove))
    return false;

  return true;
}

static_assert(
    abstractAssignmentSoundnessTestsHold());

} // namespace
