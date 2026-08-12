#include "DualJ/Semantics/FunctionResultProjectionBridge.h"

#include <array>
#include <cstdlib>
#include <span>
#include <variant>

using namespace dualj::semantics;

namespace {

constexpr auto vectorResultType =
    FunctionResultValueType::mvm(MvmTypeKind::VectorFloat64);

constexpr std::array<FunctionParameterSemantic, 3> semanticParameters{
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
    FunctionParameterSemantic{
        FunctionParameterIndex{2},
        MvmTypeKind::VectorFloat64,
        FunctionParameterEntryDisposition::Borrow,
    },
};

constexpr FunctionSignatureSemanticView signature{
    std::span<const FunctionParameterSemantic>{semanticParameters},
    FunctionResultExpectation::explicitType(vectorResultType),
};

constexpr std::array<ValueLifetimeProvenance, 5> provenance{
    ValueLifetimeProvenance::parameterRoot(
        ValueInstanceId{10}, FunctionParameterIndex{0}),
    ValueLifetimeProvenance::derived(
        ValueInstanceId{11}, ValueInstanceId{10}),
    ValueLifetimeProvenance::parameterRoot(
        ValueInstanceId{20}, FunctionParameterIndex{1}),
    ValueLifetimeProvenance::localRoot(ValueInstanceId{30}),
    ValueLifetimeProvenance::parameterRoot(
        ValueInstanceId{40}, FunctionParameterIndex{2}),
};

constexpr std::array<ParameterBodySummary, 3> bodyParameters{
    ParameterBodySummary{
        ContractParameterIndex{0},
        AnalysisFact<AccessPermission>::known(AccessPermission::Read),
        AnalysisFact<ShapePermission>::known(ShapePermission::ShapeStable),
        AnalysisFact<StoragePermission>::known(
            StoragePermission::StorageStable),
    },
    ParameterBodySummary{
        ContractParameterIndex{1},
        AnalysisFact<AccessPermission>::unknown(),
        AnalysisFact<ShapePermission>::known(ShapePermission::ShapeStable),
        AnalysisFact<StoragePermission>::known(
            StoragePermission::StorageStable),
    },
    ParameterBodySummary{
        ContractParameterIndex{2},
        AnalysisFact<AccessPermission>::known(AccessPermission::Read),
        AnalysisFact<ShapePermission>::known(ShapePermission::ShapeStable),
        AnalysisFact<StoragePermission>::known(
            StoragePermission::StorageStable),
    },
};

constexpr std::array<ParameterBoundarySummary, 3> boundaryParameters{
    ParameterBoundarySummary{
        ContractParameterIndex{0},
        AnalysisFact<BoundaryOwnership>::known(
            BoundaryOwnership::CallerRetains),
    },
    ParameterBoundarySummary{
        ContractParameterIndex{1},
        AnalysisFact<BoundaryOwnership>::known(
            BoundaryOwnership::OwnershipTransferred),
    },
    ParameterBoundarySummary{
        ContractParameterIndex{2},
        AnalysisFact<BoundaryOwnership>::known(
            BoundaryOwnership::CallerRetains),
    },
};

constexpr std::array<LifetimeDependency, 0> noDependencies{};
constexpr std::array<CapabilityRetention, 0> noRetentions{};
constexpr std::array<CallableUseContract, 0> noCallableUses{};

constexpr FunctionBodySummaryView baseBody{
    std::span<const ParameterBodySummary>{bodyParameters},
    ResultBodySummary{
        ResultOwnershipAnalysis::unknown(),
        ResultRelationAnalysis::unknown(),
    },
    AnalysisSetView<LifetimeDependency>::known(noDependencies),
    AnalysisSetView<CapabilityRetention>::known(noRetentions),
    AnalysisSetView<CallableUseContract>::known(noCallableUses),
    ObservableBodySummary{
        AnalysisFact<IoPermission>::known(IoPermission::NoIO),
        AnalysisFact<PanicPermission>::known(PanicPermission::NoPanic),
        AnalysisFact<NumericContract>::known(NumericContract::Strict),
    },
};

constexpr FunctionContractProjectionInputView baseInput{
    std::span<const ParameterBoundarySummary>{boundaryParameters},
    baseBody,
    // Replaced by the authoritative evidence bridge output, like the
    // result and lifetime facts.
    AnalysisFact<CallableCompletion>::unknown(),
};

constexpr FunctionCompletionAnalysis completeCompletion{
    FunctionExitCoverage::Complete,
    FunctionResultTypeAnalysis::uniform(vectorResultType),
    false,
};

constexpr FunctionResultEvidence completeOwned(
    FunctionResultRelation relation) {
  return FunctionResultEvidence{
      completeCompletion,
      FunctionResultOwnershipAnalysis::uniform(
          FunctionExitCoverage::Complete,
          FunctionResultOwnership::Owned),
      FunctionResultRelationAnalysis::uniform(
          FunctionExitCoverage::Complete,
          relation),
      FunctionResultLifetimeAnalysis::noProducedResult(),
  };
}

constexpr FunctionResultEvidence completeBorrowed(
    FunctionResultRelation relation,
    ValueInstanceId lifetime) {
  return FunctionResultEvidence{
      completeCompletion,
      FunctionResultOwnershipAnalysis::uniform(
          FunctionExitCoverage::Complete,
          FunctionResultOwnership::Borrowed),
      FunctionResultRelationAnalysis::uniform(
          FunctionExitCoverage::Complete,
          relation),
      FunctionResultLifetimeAnalysis::uniform(
          FunctionExitCoverage::Complete,
          lifetime),
  };
}

[[nodiscard]] bool hasFailure(
    const FunctionResultBridgeResult& result,
    ContractProjectionFailureKind kind) {
  return std::holds_alternative<ContractProjectionFailure>(result) &&
         std::get<ContractProjectionFailure>(result).kind == kind &&
         isContractProjectionFailureWellFormed(
             std::get<ContractProjectionFailure>(result));
}

[[nodiscard]] bool hasProjectionFailure(
    const ContractProjectionResult& result,
    ContractProjectionFailureKind kind) {
  return std::holds_alternative<ContractProjectionFailure>(result) &&
         std::get<ContractProjectionFailure>(result).kind == kind;
}

bool runBridgeTests() {
  const auto ownedIndependent = completeOwned(
      FunctionResultRelation::semanticallyIndependent());
  const auto independentProjection =
      projectCanonicalFunctionContractWithResultEvidence(
          baseInput, ownedIndependent, signature, provenance);
  if (!std::holds_alternative<ProjectedCanonicalFunctionContract>(
          independentProjection))
    return false;
  const auto independentContract =
      std::get<ProjectedCanonicalFunctionContract>(independentProjection)
          .view();
  if (independentContract.result.ownership != ResultOwnership::Owned ||
      independentContract.result.relation.kind() !=
          ResultRelation::Kind::SemanticallyIndependent ||
      !independentContract.lifetimeDependencies.empty())
    return false;

  // Owned + SameValue is valid only for a consumed parameter root.
  const auto ownedSameConsumed = completeOwned(
      FunctionResultRelation::sameValueInstanceAs(ValueInstanceId{20}));
  const auto ownedSameProjection =
      projectCanonicalFunctionContractWithResultEvidence(
          baseInput, ownedSameConsumed, signature, provenance);
  if (!std::holds_alternative<ProjectedCanonicalFunctionContract>(
          ownedSameProjection))
    return false;
  const auto ownedSameContract =
      std::get<ProjectedCanonicalFunctionContract>(ownedSameProjection)
          .view();
  if (ownedSameContract.result.relation.parameterIndex() !=
      ContractParameterIndex{1})
    return false;

  const auto ownedSameBorrowed = completeOwned(
      FunctionResultRelation::sameValueInstanceAs(ValueInstanceId{10}));
  if (!hasFailure(
          bridgeFunctionResultEvidenceToBodySummary(
              ownedSameBorrowed, signature, provenance),
          ContractProjectionFailureKind::ProjectedContractInvalid))
    return false;

  // Transitive borrowed provenance resolves to caller parameter 0 and emits
  // only public parameter attribution.
  const auto borrowedView = completeBorrowed(
      FunctionResultRelation::viewOf(ValueInstanceId{11}),
      ValueInstanceId{11});
  const auto borrowedProjection =
      projectCanonicalFunctionContractWithResultEvidence(
          baseInput, borrowedView, signature, provenance);
  if (!std::holds_alternative<ProjectedCanonicalFunctionContract>(
          borrowedProjection))
    return false;
  const auto borrowedContract =
      std::get<ProjectedCanonicalFunctionContract>(borrowedProjection)
          .view();
  if (borrowedContract.result.ownership != ResultOwnership::Borrowed ||
      borrowedContract.result.relation.kind() !=
          ResultRelation::Kind::ViewOfParameter ||
      borrowedContract.result.relation.parameterIndex() !=
          ContractParameterIndex{0} ||
      borrowedContract.lifetimeDependencies.size() != 1 ||
      borrowedContract.lifetimeDependencies[0].source !=
          ContractEntityRef::parameter(ContractParameterIndex{0}))
    return false;

  const auto borrowedLocal = completeBorrowed(
      FunctionResultRelation::viewOf(ValueInstanceId{30}),
      ValueInstanceId{30});
  if (!hasFailure(
          bridgeFunctionResultEvidenceToBodySummary(
              borrowedLocal, signature, provenance),
          ContractProjectionFailureKind::ProjectedContractInvalid))
    return false;

  const auto borrowedConsumed = completeBorrowed(
      FunctionResultRelation::viewOf(ValueInstanceId{20}),
      ValueInstanceId{20});
  if (!hasFailure(
          bridgeFunctionResultEvidenceToBodySummary(
              borrowedConsumed, signature, provenance),
          ContractProjectionFailureKind::ProjectedContractInvalid))
    return false;

  const auto borrowedMismatchedRoots = completeBorrowed(
      FunctionResultRelation::viewOf(ValueInstanceId{10}),
      ValueInstanceId{11});
  // Both resolve to the same root and are therefore consistent.
  if (std::holds_alternative<ContractProjectionFailure>(
          bridgeFunctionResultEvidenceToBodySummary(
              borrowedMismatchedRoots, signature, provenance)))
    return false;

  const auto unknownBorrowedSource = completeBorrowed(
      FunctionResultRelation::viewOf(ValueInstanceId{999}),
      ValueInstanceId{999});
  if (!hasFailure(
          bridgeFunctionResultEvidenceToBodySummary(
              unknownBorrowedSource, signature, provenance),
          ContractProjectionFailureKind::KnowledgeIncomplete))
    return false;

  // Proven non-uniform relation becomes public Unspecified only here.
  const FunctionResultEvidence nonUniformOwned{
      completeCompletion,
      FunctionResultOwnershipAnalysis::uniform(
          FunctionExitCoverage::Complete,
          FunctionResultOwnership::Owned),
      FunctionResultRelationAnalysis::provenNonUniform(
          FunctionExitCoverage::Complete),
      FunctionResultLifetimeAnalysis::noProducedResult(),
  };
  const auto nonUniformProjection =
      projectCanonicalFunctionContractWithResultEvidence(
          baseInput, nonUniformOwned, signature, provenance);
  if (!std::holds_alternative<ProjectedCanonicalFunctionContract>(
          nonUniformProjection) ||
      std::get<ProjectedCanonicalFunctionContract>(nonUniformProjection)
              .view()
              .result.relation.kind() != ResultRelation::Kind::Unspecified)
    return false;

  // Multiple precise borrowed lifetime roots survive the join and become
  // multiple public parameter dependencies alongside Unspecified relation.
  const FunctionResultEvidence multiRootBorrowed{
      completeCompletion,
      FunctionResultOwnershipAnalysis::uniform(
          FunctionExitCoverage::Complete,
          FunctionResultOwnership::Borrowed),
      FunctionResultRelationAnalysis::provenNonUniform(
          FunctionExitCoverage::Complete),
      FunctionResultLifetimeAnalysis::provenNonUniform(
          FunctionExitCoverage::Complete,
          {ValueInstanceId{10}, ValueInstanceId{40}}),
  };
  const auto multiRootProjection =
      projectCanonicalFunctionContractWithResultEvidence(
          baseInput, multiRootBorrowed, signature, provenance);
  if (!std::holds_alternative<ProjectedCanonicalFunctionContract>(
          multiRootProjection))
    return false;
  const auto multiRootContract =
      std::get<ProjectedCanonicalFunctionContract>(multiRootProjection)
          .view();
  if (multiRootContract.result.ownership != ResultOwnership::Borrowed ||
      multiRootContract.result.relation.kind() !=
          ResultRelation::Kind::Unspecified ||
      multiRootContract.lifetimeDependencies.size() != 2)
    return false;

  // Complete AllDiverging remains known upstream; this result-bearing
  // projection layer still has no result contract for it and reports
  // NotRepresentable, even though canonical CCIR can name AlwaysDiverges.
  if (!isFunctionResultEvidenceWellFormed(
          FunctionResultEvidence::allDiverging()) ||
      !hasProjectionFailure(
          projectCanonicalFunctionContractWithResultEvidence(
              baseInput,
              FunctionResultEvidence::allDiverging(),
              signature,
              provenance),
          ContractProjectionFailureKind::NotRepresentable))
    return false;

  // Completion is projected from the authoritative upstream completion
  // analysis: complete non-diverging evidence publishes NormalOnly.
  if (independentContract.completion !=
      CallableCompletion::NormalOnly)
    return false;

  // Complete divergence-observing evidence publishes MayDiverge; no path
  // narrows it to NormalOnly.
  const FunctionResultEvidence mayDivergeOwned{
      FunctionCompletionAnalysis{
          FunctionExitCoverage::Complete,
          FunctionResultTypeAnalysis::uniform(vectorResultType),
          true,
      },
      FunctionResultOwnershipAnalysis::uniform(
          FunctionExitCoverage::Complete,
          FunctionResultOwnership::Owned),
      FunctionResultRelationAnalysis::uniform(
          FunctionExitCoverage::Complete,
          FunctionResultRelation::semanticallyIndependent()),
      FunctionResultLifetimeAnalysis::noProducedResult(),
  };
  const auto mayDivergeProjection =
      projectCanonicalFunctionContractWithResultEvidence(
          baseInput, mayDivergeOwned, signature, provenance);
  if (!std::holds_alternative<ProjectedCanonicalFunctionContract>(
          mayDivergeProjection))
    return false;
  if (std::get<ProjectedCanonicalFunctionContract>(
          mayDivergeProjection)
          .view()
          .completion != CallableCompletion::MayDiverge)
    return false;

  // Incomplete completion evidence is unavailable knowledge, never an
  // optimistic NormalOnly contract.
  if (!hasProjectionFailure(
          projectCanonicalFunctionContractWithResultEvidence(
              baseInput,
              FunctionResultEvidence::unknown(),
              signature,
              provenance),
          ContractProjectionFailureKind::KnowledgeIncomplete))
    return false;

  // Decisive ownership conflict survives incomplete coverage.
  const FunctionResultEvidence incompleteOwnershipConflict{
      FunctionCompletionAnalysis{
          FunctionExitCoverage::Incomplete,
          FunctionResultTypeAnalysis::uniform(vectorResultType),
          true,
      },
      FunctionResultOwnershipAnalysis::provenConflict(
          FunctionExitCoverage::Incomplete),
      FunctionResultRelationAnalysis::unknown(),
      FunctionResultLifetimeAnalysis::unknown(),
  };
  if (!hasFailure(
          bridgeFunctionResultEvidenceToBodySummary(
              incompleteOwnershipConflict, signature, provenance),
          ContractProjectionFailureKind::NotRepresentable))
    return false;

  // A well-formed but conflicting produced result type is semantic invalidity,
  // not incomplete knowledge.
  const FunctionResultEvidence typeConflict{
      FunctionCompletionAnalysis{
          FunctionExitCoverage::Complete,
          FunctionResultTypeAnalysis::provenConflict(),
          false,
      },
      FunctionResultOwnershipAnalysis::uniform(
          FunctionExitCoverage::Complete,
          FunctionResultOwnership::Owned),
      FunctionResultRelationAnalysis::uniform(
          FunctionExitCoverage::Complete,
          FunctionResultRelation::semanticallyIndependent()),
      FunctionResultLifetimeAnalysis::noProducedResult(),
  };
  if (!hasFailure(
          bridgeFunctionResultEvidenceToBodySummary(
              typeConflict, signature, provenance),
          ContractProjectionFailureKind::ProjectedContractInvalid))
    return false;

  return true;
}

struct BridgeRuntimeGuard {
  BridgeRuntimeGuard() {
    if (!runBridgeTests())
      std::abort();
  }
};

const BridgeRuntimeGuard bridgeRuntimeGuard{};

} // namespace
