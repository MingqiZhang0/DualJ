#include "DualJ/Source/SourceResultProducer.h"

#include "DualJ/Source/SourceArtifactPromotionOracle.h"

#include "DualJ/Tool/PerfDetail.h"
#include "DualJ/Tool/PerfTrace.h"

#include <algorithm>
#include <chrono>
#include <limits>
#include <optional>
#include <span>
#include <stdexcept>
#include <utility>

#include "DualJ/Semantics/FunctionResultLifetimeProvenance.h"
#include "DualJ/Semantics/NumericClassificationAuthority.h"
#include "DualJ/Semantics/OwnedFunctionResultStaging.h"
#include "DualJ/Source/ExactSqrtIntrinsic.h"
#include "DualJ/Source/ApproximationIntrinsics.h"
#include "DualJ/Source/OutputIntrinsics.h"
#include "DualJ/Source/SourceAggregateConstruction.h"
#include "DualJ/Source/SourceAggregatePublication.h"
#include "DualJ/Source/SourceFieldRead.h"
#include "DualJ/Source/SourceResultInstantiation.h"
#include "DualJ/Source/SourceNominalConstruction.h"
#include "DualJ/Source/StructuredControlAssignmentSummary.h"
#include "DualJ/Source/TypeObservation.h"

namespace dualj::source {
using namespace semantics;

SourceExternalResultSemantic SourceExternalResultSemantic::normal(
    FunctionResultValueType type, FunctionResultOwnership ownership,
    SourceExternalRelationKind relation,
    std::optional<std::size_t> argumentIndex,
    std::optional<SourceExternalOwnedTransferKind> ownedTransfer) {
  return SourceExternalResultSemantic{SourceExternalCompletionKind::Normal,
                                      type,
                                      ownership,
                                      relation,
                                      argumentIndex,
                                      ownedTransfer};
}

SourceExternalResultSemantic SourceExternalResultSemantic::diverges() {
  return SourceExternalResultSemantic{
      SourceExternalCompletionKind::Diverges,
      std::nullopt,
      std::nullopt,
      SourceExternalRelationKind::SemanticallyIndependent,
      std::nullopt,
      std::nullopt};
}

namespace aggregate_world_validation_detail {
class FrameAggregateWorldValidationAccess final {
public:
  [[nodiscard]] static AggregateWorldValidationPermit issue(
      const void *owner, std::uint64_t generation,
      const SourceProgramTypeContext *context, const void *frozenAuthority,
      std::uint64_t authorityDomain, const void *valueData,
      std::size_t valueSize, const void *graphData, std::size_t graphSize,
      std::string_view function, bool valid) {
    return AggregateWorldValidationPermit{
        owner, generation, context, frozenAuthority, authorityDomain,
        valueData, valueSize, graphData, graphSize, function, valid};
  }
};
} // namespace aggregate_world_validation_detail

namespace {
[[nodiscard]] CallableResolution resolveCanonicalDeclaration(
    ResolvedCallableIdentity identity,
    const CanonicalCallableContract &contract,
    std::span<const FunctionResultValueType> arguments) {
  if (!isCanonicalCallableContractWellFormed(contract))
    return {CallableResolutionStatus::InvalidCall, std::nullopt,
            "canonical callable declaration is invalid"};
  if (contract.parameterTypes().size() != arguments.size() ||
      !std::equal(arguments.begin(), arguments.end(),
                  contract.parameterTypes().begin()))
    return {CallableResolutionStatus::InvalidCall, std::nullopt,
            "canonical callable signature mismatch"};
  return {CallableResolutionStatus::Resolved,
          ResolvedCallable{identity, contract}, {}};
}

void appendAuthoritySourceBindings(const ArgumentAuthorityWitness &witness,
                                   std::vector<BindingId> &bindings) {
  if (witness.sourceBinding.has_value())
    bindings.push_back(*witness.sourceBinding);
  if (witness.rootAuthority)
    appendAuthoritySourceBindings(*witness.rootAuthority, bindings);
}
} // namespace

CallableResolution SourceCanonicalCallableAuthority::resolveInternal(
    CallableSymbolId symbol,
    std::span<const FunctionResultValueType> arguments,
    SourceSpan) const {
  for (const auto &declaration : internal_)
    if (declaration.first == symbol)
      return resolveCanonicalDeclaration(
          ResolvedCallableIdentity::internal(symbol), declaration.second,
          arguments);
  return {CallableResolutionStatus::EffectUnavailable, std::nullopt,
          "internal callable has no complete provisional contract"};
}

CallableResolution SourceCanonicalCallableAuthority::resolveExternal(
    std::string_view spelling,
    std::span<const FunctionResultValueType> arguments,
    SourceSpan) const {
  for (const auto &declaration : external_)
    if (declaration.name == spelling)
      return resolveCanonicalDeclaration(
          ResolvedCallableIdentity::external(declaration.identity),
          declaration.contract, arguments);
  return {CallableResolutionStatus::UnknownCallable, std::nullopt,
          "external canonical declaration was not resolved"};
}

SourceIterationResolution SourceIterationResolution::knownFreshOwnedElement(
    FunctionResultValueType type) {
  return SourceIterationResolution{
      SourceIterationResolutionKind::KnownFreshOwnedElement, type};
}

SourceIterationResolution SourceIterationResolution::unknown() {
  return SourceIterationResolution{SourceIterationResolutionKind::Unknown,
                                   std::nullopt};
}

SourceIterationResolution SourceIterationResolution::unsupported() {
  return SourceIterationResolution{SourceIterationResolutionKind::Unsupported,
                                   std::nullopt};
}

SourceIterationResolution SourceIterationResolution::invalid() {
  return SourceIterationResolution{SourceIterationResolutionKind::Invalid,
                                   std::nullopt};
}

bool SourceProgramResultAnalysis::successful() const {
  if (!syntaxDiagnostics.empty() || !programDiagnostics.empty())
    return false;
  return std::all_of(
      functions.begin(), functions.end(), [](const auto &function) {
        return function.diagnostics.empty() && function.evidence.has_value() &&
               function.expectationCheck.has_value() &&
               function.expectationCheck->kind ==
                   FunctionResultExpectationCheckKind::Satisfied;
      });
}

namespace {

class ResultProducerFlowAuthority final : public SourceControlFlowAuthority {
public:
  explicit ResultProducerFlowAuthority(
      const SourceSemanticAuthorities &authorities)
      : authorities_(authorities) {}

  [[nodiscard]] CallableResolution resolveInternal(
      CallableSymbolId symbol,
      std::span<const FunctionResultValueType> arguments,
      SourceSpan) const override {
    for (const auto &declaration : authorities_.canonicalInternalCallables)
      if (declaration.first == symbol)
        return resolveCanonicalDeclaration(
            ResolvedCallableIdentity::internal(symbol), declaration.second,
            arguments);
    return {CallableResolutionStatus::EffectUnavailable, std::nullopt,
            "local callable has no complete provisional contract"};
  }

  [[nodiscard]] CallableResolution resolveExternal(
      std::string_view name,
      std::span<const FunctionResultValueType> arguments,
      SourceSpan) const override {
    for (const auto &declaration : authorities_.canonicalCallables)
      if (declaration.name == name)
        return resolveCanonicalDeclaration(
            ResolvedCallableIdentity::external(declaration.identity),
            declaration.contract, arguments);
    for (std::size_t ordinal = 0; ordinal < authorities_.callables.size();
         ++ordinal) {
      const auto &callable = authorities_.callables[ordinal];
      if (callable.name != name)
        continue;
      if (callable.parameterTypes.size() != arguments.size())
        return {CallableResolutionStatus::InvalidCall, std::nullopt,
                "external declaration arity mismatch"};
      for (std::size_t index = 0; index < arguments.size(); ++index)
        if (callable.parameterTypes[index] != arguments[index])
          return {CallableResolutionStatus::InvalidCall, std::nullopt,
                  "external declaration argument type mismatch"};

      std::vector<ParameterContract> parameters;
      parameters.reserve(arguments.size());
      for (std::size_t i = 0; i < arguments.size(); ++i)
        parameters.push_back(ParameterContract{
            ContractParameterIndex{static_cast<std::uint32_t>(i)},
            BoundaryOwnership::CallerRetains, AccessPermission::Read,
            ShapePermission::ShapeStable, StoragePermission::StorageStable});

      const bool diverges = callable.result.completion ==
                            SourceExternalCompletionKind::Diverges;
      ResultContract resultContract{
          ResultOwnership::Owned, ResultRelation::semanticallyIndependent()};
      std::vector<LifetimeDependency> dependencies;
      std::optional<FunctionResultTransferMode> transfer;
      if (!diverges) {
        if (!callable.result.type.has_value() ||
            !callable.result.ownership.has_value())
          return {CallableResolutionStatus::EffectUnavailable, std::nullopt,
                  "external declaration result summary is incomplete"};
        resultContract.ownership =
            *callable.result.ownership == FunctionResultOwnership::Owned
                ? ResultOwnership::Owned
                : ResultOwnership::Borrowed;
        switch (callable.result.relation) {
        case SourceExternalRelationKind::SemanticallyIndependent:
          resultContract.relation = ResultRelation::semanticallyIndependent();
          break;
        case SourceExternalRelationKind::SameValueAsArgument:
        case SourceExternalRelationKind::ViewOfArgument: {
          if (!callable.result.argumentIndex.has_value() ||
              *callable.result.argumentIndex >= arguments.size())
            return {CallableResolutionStatus::InvalidCall, std::nullopt,
                    "external result parameter relation is invalid"};
          const auto p = ContractParameterIndex{static_cast<std::uint32_t>(
              *callable.result.argumentIndex)};
          resultContract.relation =
              callable.result.relation ==
                      SourceExternalRelationKind::SameValueAsArgument
                  ? ResultRelation::sameValueInstanceAs(p)
                  : ResultRelation::viewOf(p);
          dependencies.push_back(LifetimeDependency{
              ContractEntityRef::result(), ContractEntityRef::parameter(p)});
          break;
        }
        case SourceExternalRelationKind::BorrowedLocal:
          return {CallableResolutionStatus::BorrowedLocalResultInvalid,
                  std::nullopt,
                  "external borrowed result is rooted in a callee local"};
        case SourceExternalRelationKind::BorrowedUnknown:
          return {CallableResolutionStatus::BorrowedResultRootUnavailable,
                  std::nullopt,
                  "external borrowed result root is unavailable"};
        }
        if (resultContract.ownership == ResultOwnership::Owned &&
            callable.result.type->kind == FunctionResultValueTypeKind::Mvm) {
          if (!callable.result.ownedTransfer.has_value())
            return {CallableResolutionStatus::EffectUnavailable, std::nullopt,
                    "external owned result transfer is unavailable"};
          transfer = *callable.result.ownedTransfer ==
                             SourceExternalOwnedTransferKind::Move
                         ? FunctionResultTransferMode::Move
                         : FunctionResultTransferMode::Copy;
        }
      }

      CanonicalCallableContract contract{
          callable.parameterTypes,
          diverges ? std::optional<FunctionResultValueType>{}
                   : callable.result.type,
          std::move(parameters), resultContract, std::move(dependencies), {},
          {}, ObservableSemantics{IoPermission::NoIO, PanicPermission::NoPanic,
                                  NumericContract::Strict},
          diverges ? CallableCompletion::AlwaysDiverges
                   : CallableCompletion::NormalOnly,
          transfer};
      if (!isCanonicalCallableContractWellFormed(contract))
        return {CallableResolutionStatus::InvalidCall, std::nullopt,
                "external declaration does not validate canonically"};
      return {CallableResolutionStatus::Resolved,
              ResolvedCallable{ResolvedCallableIdentity::external(
                                   ExternalCallableId{ordinal + 1}),
                               std::move(contract)},
              {}};
    }
    return {CallableResolutionStatus::UnknownCallable, std::nullopt,
            "external callable declaration was not resolved"};
  }

  [[nodiscard]] SourceFlowIterationResolution
  resolveIteration(SourceFlowValueType iterable,
                   SourceSpan span) const override {
    if (iterable.kind != SourceFlowValueTypeKind::Mvm)
      return {SourceFlowIterationResolutionKind::Invalid, std::nullopt};
    // Match the existing narrow parameter adapter: Copy-semantic values are
    // independently readable; the aggregate fallback is caller-retained.
    // Unknown type semantics are not a permission: they resolve to the
    // caller-retained fallback, never to an owned independent read.
    const auto iterableSemantics =
        semantics::intrinsicTypeSemantics(*iterable.mvmType);
    const auto ownership =
        iterableSemantics.has_value() &&
                iterableSemantics->assignmentMode ==
                    semantics::AssignmentMode::Copy
            ? FunctionResultOwnership::Owned
            : FunctionResultOwnership::Borrowed;
    const auto relation =
        ownership == FunctionResultOwnership::Owned
            ? FunctionResultRelationKind::SemanticallyIndependent
            : FunctionResultRelationKind::SameValueInstanceAs;
    const auto resolved = authorities_.iteration.resolve(
        SourceIterationQuery{FunctionResultValueType::mvm(*iterable.mvmType),
                             ownership, relation, span});
    switch (resolved.kind) {
    case SourceIterationResolutionKind::KnownFreshOwnedElement:
      if (!resolved.elementType.has_value() ||
          resolved.elementType->kind != FunctionResultValueTypeKind::Mvm)
        return {SourceFlowIterationResolutionKind::Invalid, std::nullopt};
      return {SourceFlowIterationResolutionKind::KnownFreshOwnedElement,
              resolved.elementType->mvmType};
    case SourceIterationResolutionKind::Unknown:
      return {SourceFlowIterationResolutionKind::Unknown, std::nullopt};
    case SourceIterationResolutionKind::Unsupported:
      return {SourceFlowIterationResolutionKind::Unsupported, std::nullopt};
    case SourceIterationResolutionKind::Invalid:
      return {SourceFlowIterationResolutionKind::Invalid, std::nullopt};
    }
    return {SourceFlowIterationResolutionKind::Invalid, std::nullopt};
  }

private:
  const SourceSemanticAuthorities &authorities_;
};

enum class TransferKind : std::uint8_t { Unit, Copy, Move, Borrow, Unknown };

struct TypedValue {
  FunctionResultValueType type;
  FunctionResultOwnership ownership;
  FunctionResultRelation relation;
  std::optional<ValueInstanceId> lifetimeSource;
  TransferKind transfer;
  std::optional<BindingId> sourceBinding;
  std::optional<ValueInstanceId> sourceValue;
  SourceSpan span;
  // DualJ STEP236-AFRESH: the semantic authority witness produced by
  // the SAME operation that produced this value (proof artifact).
  ArgumentAuthorityWitness authorityWitness =
      ArgumentAuthorityWitness::evaluationOwned();
  // The abstract flow solver proved a destinationless owned temporary, but
  // deliberately selected no path-dependent concrete identity.
  bool abstractTemporary = false;
};

struct Effect {
  bool normalReachable = false;
  std::vector<TypedValue> normals;
  std::vector<SourceResultObservation> exits;
  bool diverges = false;
  bool breakTransfer = false;
  bool continueTransfer = false;
  bool incomplete = false;
  SourceCallableDiscipline discipline;
  struct UnresolvedResult {
    std::vector<FunctionResultAlternative> alternatives;
    SourceSpan span;
  };
  std::optional<UnresolvedResult> unresolved;
  // TD-05 closure: the ONE canonical declared result-protocol descriptor
  // consumed by the handler adapter. analyzeCall fills it from the callee's
  // canonical contract — never re-synthesized from runtime-produced normals:
  // for a trivial single-NORMAL contract at resolution time, and for a
  // nontrivial contract once the full call application has succeeded. The
  // handler derives triviality from this descriptor itself; no parallel
  // boolean flag or normals-based protocol reconstruction remains.
  std::optional<UnresolvedResult> declaredProtocol;
};

struct Binding {
  std::string name;
  LexicalScopeId lexicalScope;
  BindingFact fact;
  std::optional<UninitializedDiagnosticFact> diagnostic;
  std::optional<FunctionParameterIndex> borrowedParameter;
  std::optional<ValueInstanceId> lastMovedValue;
  CallCapabilityValidity capabilityValidity = CallCapabilityValidity::Valid;
};

enum class AggregateWorldValidationState : std::uint8_t {
  Unknown,
  Valid,
};

// The address of this embedded token identifies exactly one Frame lifetime.
// Frame is constructed once in analyzeFunction, is never copied/moved, and is
// destroyed only after all ConcreteIterationState snapshots.  Snapshots carry
// the pointer as provenance but never own or recreate the token.
struct AggregateWorldOwnerIdentity {
  std::uint8_t privateToken = 0;
};

struct AggregateWorldValidationWitness {
  const void *owner = nullptr;
  std::uint64_t generation = 0;
  const SourceProgramTypeContext *context = nullptr;
  const void *frozenAuthority = nullptr;
  std::uint64_t authorityDomain = 0;
  AggregateWorldValidationState state =
      AggregateWorldValidationState::Unknown;
};

struct Frame {
  Frame() = default;
  Frame(const Frame &) = delete;
  Frame &operator=(const Frame &) = delete;
  Frame(Frame &&) = delete;
  Frame &operator=(Frame &&) = delete;

  std::string name;
  SourceSpan span;
  LexicalCallableId lexicalCallable{0};
  LexicalScopeId lexicalRoot{0};
  FunctionResultExpectation expectation = FunctionResultExpectation::infer();
  std::vector<FunctionResultAlternative> resultAlternatives;
  std::vector<FunctionParameterSemantic> parameters;
  std::vector<Binding> bindings;
  std::vector<std::size_t> bindingIndexByOrdinal;
  IndexedValueRegistry values;
  std::vector<CleanupObligation> cleanup;
  // Phase 5B.2-R: the Frame-owned aggregate graph state — the smallest
  // ValueInstanceId-based concrete-world registry required to consume
  // the frozen Phase-4 aggregate kernels. Authoritative for the
  // current concrete evaluator world only; separate from lexical/
  // source identity and independent of storage/layout. Reuses
  // AggregateValueRecord (no second Struct-specific graph model).
  std::vector<AggregateValueRecord> aggregateGraph;
  // F7-8R2: one bounded witness per concrete Frame world.  No bit or
  // certificate is attached to a ValueRecord, aggregate, Copy result or
  // promoted callable artifact.
  AggregateWorldOwnerIdentity aggregateWorldOwner;
  std::uint64_t aggregateWorldGeneration = 0;
  bool aggregateWorldGenerationExhausted = false;
  const SourceProgramTypeContext *aggregateWorldContext = nullptr;
  AggregateWorldValidationWitness aggregateWorldWitness;
  std::vector<AggregateChildCleanupObligation> aggregateChildCleanup;
  std::vector<ValueLifetimeProvenance> provenance;
  std::vector<SourceAppliedCallEffect> callEffects;
  std::vector<SourceDiagnostic> diagnostics;
  // Phase 5B.2: the staged executions of real source construction
  // expressions encountered during this function's walk.
  std::vector<SourceNominalConstructionExecution> constructions;
  CleanupScopeId scope{1};
  std::uint64_t nextBinding = 1;
  std::uint64_t nextValue = 1;
  std::uint64_t nextStaging = 1;
  int loopDepth = 0;
  int structuredControlDepth = 0;
  const SourceControlFlowFunctionResult *flow = nullptr;
  const SourceSyntaxNode *functionSyntax = nullptr;
  detail::StructuredControlAssignmentSummary structuredAssignments;
  bool abstractFlowMode = false;
};

[[nodiscard]] bool aggregateWorldWitnessMatchesCurrent(const Frame &frame) {
  const auto &witness = frame.aggregateWorldWitness;
  return !frame.aggregateWorldGenerationExhausted &&
         witness.state == AggregateWorldValidationState::Valid &&
         witness.owner == &frame.aggregateWorldOwner &&
         witness.generation == frame.aggregateWorldGeneration &&
         witness.context != nullptr &&
         witness.context == frame.aggregateWorldContext &&
         witness.frozenAuthority ==
             frame.aggregateWorldContext->flowValidationAuthority().get() &&
         witness.authorityDomain == frame.aggregateWorldContext->identity().value();
}

void establishAggregateWorldValid(Frame &frame) {
  if (frame.aggregateWorldGenerationExhausted ||
      frame.aggregateWorldContext == nullptr)
    return;
  const auto frozen = frame.aggregateWorldContext->flowValidationAuthority();
  if (frozen == nullptr)
    return;
  frame.aggregateWorldWitness = AggregateWorldValidationWitness{
      &frame.aggregateWorldOwner, frame.aggregateWorldGeneration,
      frame.aggregateWorldContext, frozen.get(),
      frame.aggregateWorldContext->identity().value(),
      AggregateWorldValidationState::Valid};
  if (tool::PerfDetail::enabled())
    ++tool::PerfDetail::qv011WitnessReestablishments;
}

void bindEmptyAggregateWorld(
    Frame &frame, const SourceProgramTypeContext *context) {
  frame.aggregateWorldContext = context;
  frame.aggregateWorldWitness = {};
  if (const auto initial = tool::PerfDetail::qv011TestInitialGeneration();
      initial.has_value())
    frame.aggregateWorldGeneration = *initial;
  if (tool::PerfDetail::enabled())
    tool::PerfDetail::qv011WitnessSizeBytes =
        sizeof(AggregateWorldValidationWitness);
  if (tool::PerfDetail::enabled())
    tool::PerfDetail::qv011FrameSizeBytes = sizeof(Frame);
  // A non-null frozen authority is issued only after the context's one-shot
  // nominal formation completed.  Empty values/graph then satisfy all four
  // exact predicates vacuously.
  if (context != nullptr && context->nominalFormationSucceeded() &&
      context->flowValidationAuthority() != nullptr &&
      frame.values.empty() && frame.aggregateGraph.empty())
    establishAggregateWorldValid(frame);
}

// Critical ordering law: every predicate-relevant mutation first makes the
// old witness ineligible, then advances the non-wrapping generation, and only
// after the complete delta is visible may a preserving proof republish Valid.
[[nodiscard]] bool beginAggregateWorldMutation(Frame &frame) {
  const bool wasValid = aggregateWorldWitnessMatchesCurrent(frame);
  frame.aggregateWorldWitness.state = AggregateWorldValidationState::Unknown;
  if (wasValid && tool::PerfDetail::enabled())
    ++tool::PerfDetail::qv011WitnessInvalidations;
  if (frame.aggregateWorldGenerationExhausted)
    return false;
  if (frame.aggregateWorldGeneration ==
      std::numeric_limits<std::uint64_t>::max()) {
    frame.aggregateWorldGenerationExhausted = true;
    if (tool::PerfDetail::enabled())
      ++tool::PerfDetail::qv011GenerationExhaustions;
    return false;
  }
  ++frame.aggregateWorldGeneration;
  if (tool::PerfDetail::enabled())
    ++tool::PerfDetail::qv011GenerationIncrements;
  return wasValid;
}

void finishScalarAggregateWorldMutation(Frame &frame, bool wasValid) {
  if (!wasValid)
    return;
  establishAggregateWorldValid(frame);
  if (tool::PerfDetail::enabled())
    ++tool::PerfDetail::qv011ScalarPreservingTransitions;
}

void appendPredicatePreservingScalarValue(Frame &frame,
                                          const ValueRecord &record) {
  const bool wasValid = beginAggregateWorldMutation(frame);
  frame.values.push_back(record);
  finishScalarAggregateWorldMutation(frame, wasValid);
}

void finishValidatedAggregateWorldDelta(Frame &frame) {
  establishAggregateWorldValid(frame);
  if (tool::PerfDetail::enabled())
    ++tool::PerfDetail::qv011ValidatedDeltaTransitions;
}

[[nodiscard]] aggregate_world_validation_detail::AggregateWorldValidationPermit
aggregateWorldCopyPermit(const Frame &frame) {
  const bool valid = aggregateWorldWitnessMatchesCurrent(frame);
  const auto fault = tool::PerfDetail::qv011TestPermitFault();
  static const SourceProgramTypeContext foreignContext;
  const void *owner = fault == "owner" ? nullptr : &frame.aggregateWorldOwner;
  const auto generation = fault == "generation"
                              ? frame.aggregateWorldGeneration - 1
                              : frame.aggregateWorldGeneration;
  const auto *context =
      fault == "context" ? &foreignContext : frame.aggregateWorldContext;
  return aggregate_world_validation_detail::
      FrameAggregateWorldValidationAccess::issue(
      owner, generation, context, frame.aggregateWorldWitness.frozenAuthority,
      frame.aggregateWorldWitness.authorityDomain,
      frame.values.records().data(), frame.values.size(),
      frame.aggregateGraph.data(), frame.aggregateGraph.size(), frame.name,
      valid);
}

// The result adapter evaluates one representative iteration for path-local
// concrete return facts. Diagnostics, abrupt effects, discipline bits, and ID
// counters are intentionally outside this saved registry. This is not loop
// flow authority; SourceControlFlowAnalysis computes the stable head/exit.
struct ConcreteIterationState {
  std::vector<Binding> bindings;
  std::vector<std::size_t> bindingIndexByOrdinal;
  IndexedValueRegistry values;
  std::vector<CleanupObligation> cleanup;
  std::vector<AggregateValueRecord> aggregateGraph;
  const SourceProgramTypeContext *aggregateWorldContext = nullptr;
  std::uint64_t aggregateWorldGeneration = 0;
  bool aggregateWorldGenerationExhausted = false;
  AggregateWorldValidationWitness aggregateWorldWitness;
  std::vector<AggregateChildCleanupObligation> aggregateChildCleanup;
  std::vector<ValueLifetimeProvenance> provenance;
};

[[nodiscard]] ConcreteIterationState
saveConcreteIterationState(const Frame &frame) {
  if (tool::PerfDetail::enabled())
    ++tool::PerfDetail::lm002SaveCalls;
  if (tool::PerfDetail::enabled())
    tool::PerfDetail::qv011IterationStateSizeBytes =
        sizeof(ConcreteIterationState);
  tool::PerfDetail::Timer saveTimer(tool::PerfDetail::lm002SaveNs);
  return ConcreteIterationState{frame.bindings,
                                frame.bindingIndexByOrdinal,
                                frame.values,
                                frame.cleanup,
                                frame.aggregateGraph,
                                frame.aggregateWorldContext,
                                frame.aggregateWorldGeneration,
                                frame.aggregateWorldGenerationExhausted,
                                frame.aggregateWorldWitness,
                                frame.aggregateChildCleanup,
                                frame.provenance};
}

void restoreConcreteIterationState(Frame &frame, ConcreteIterationState state) {
  if (tool::PerfDetail::enabled())
    ++tool::PerfDetail::lm002RestoreCalls;
  tool::PerfDetail::Timer restoreTimer(tool::PerfDetail::lm002RestoreNs);
  const bool savedWitnessValid =
      !state.aggregateWorldGenerationExhausted &&
      state.aggregateWorldContext == frame.aggregateWorldContext &&
      state.aggregateWorldWitness.state ==
          AggregateWorldValidationState::Valid &&
      state.aggregateWorldWitness.owner == &frame.aggregateWorldOwner &&
      state.aggregateWorldWitness.generation ==
          state.aggregateWorldGeneration &&
      state.aggregateWorldWitness.context == state.aggregateWorldContext &&
      state.aggregateWorldContext != nullptr &&
      state.aggregateWorldWitness.frozenAuthority ==
          state.aggregateWorldContext->flowValidationAuthority().get() &&
      state.aggregateWorldWitness.authorityDomain ==
          state.aggregateWorldContext->identity().value();
  // Restore is a new publication in the live Frame.  It never rewinds or
  // reuses the saved generation: invalidate/bump first, install every saved
  // world vector, then translate exact saved provenance to the new generation.
  const bool generationAdvanced =
      !frame.aggregateWorldGenerationExhausted &&
      frame.aggregateWorldGeneration !=
          std::numeric_limits<std::uint64_t>::max();
  (void)beginAggregateWorldMutation(frame);
  frame.bindings = std::move(state.bindings);
  frame.bindingIndexByOrdinal = std::move(state.bindingIndexByOrdinal);
  frame.values = std::move(state.values);
  frame.cleanup = std::move(state.cleanup);
  frame.aggregateGraph = std::move(state.aggregateGraph);
  frame.aggregateChildCleanup = std::move(state.aggregateChildCleanup);
  frame.provenance = std::move(state.provenance);
  if (savedWitnessValid && generationAdvanced) {
    establishAggregateWorldValid(frame);
    if (tool::PerfDetail::enabled())
      ++tool::PerfDetail::qv011RestorePreservingTransitions;
  } else if (tool::PerfDetail::enabled()) {
    ++tool::PerfDetail::qv011RestoreUnknownTransitions;
  }
}

[[nodiscard]] FunctionResultValueType unitType() {
  return FunctionResultValueType::unit();
}


[[nodiscard]] TypedValue unitValue(SourceSpan span) {
  return TypedValue{unitType(),
                    FunctionResultOwnership::Owned,
                    FunctionResultRelation::semanticallyIndependent(),
                    std::nullopt,
                    TransferKind::Unit,
                    std::nullopt,
                    std::nullopt,
                    span};
}

void addDiagnostic(
    Frame &frame, SourceDiagnosticKind kind, SourceSpan span,
    std::string message,
    std::optional<SourceResultOrigin> resultOrigin = std::nullopt) {
  frame.diagnostics.push_back(
      SourceDiagnostic{kind, span, std::move(message), resultOrigin});
}

void mergeAbrupt(Effect &destination, Effect source) {
  destination.exits.insert(destination.exits.end(),
                           std::make_move_iterator(source.exits.begin()),
                           std::make_move_iterator(source.exits.end()));
  destination.diverges = destination.diverges || source.diverges;
  destination.breakTransfer = destination.breakTransfer || source.breakTransfer;
  destination.continueTransfer =
      destination.continueTransfer || source.continueTransfer;
  destination.incomplete = destination.incomplete || source.incomplete;
  destination.discipline.usesExplicitReturn =
      destination.discipline.usesExplicitReturn ||
      source.discipline.usesExplicitReturn;
  destination.discipline.usesExplicitDiscard =
      destination.discipline.usesExplicitDiscard ||
      source.discipline.usesExplicitDiscard;
}

// Records the boundary facts of one successful Step 236 call application as
// raw formation evidence. This observes CallSiteApplication output; it does
// not reinterpret Read/Mutate/Consume, retention, or observable semantics.
void recordAppliedCallEffect(Frame &frame, SourceSpan span,
                             const ResolvedCallable &callable,
                             std::span<const EvaluatedCallArgument> arguments,
                             const CallSiteApplication &application) {
  SourceAppliedCallEffect effect;
  effect.span = span;
  effect.callable = callable.identity;
  const auto &contract = callable.contract;
  const auto &contractParameters = contract.parameters();
  for (std::size_t i = 0; i < application.parameterRelations.size(); ++i) {
    const auto &relation = application.parameterRelations[i];
    const auto position = relation.parameter.value();
    if (position >= contractParameters.size())
      continue; // unreachable: resolution validated canonical well-formedness
    effect.parameters.push_back(SourceAppliedCallParameterEffect{
        relation.parameter, relation.ownership, relation.access,
        contractParameters[position].shapePermission,
        contractParameters[position].storagePermission,
        i < arguments.size() ? arguments[i].ownership
                             : CallArgumentOwnership::Unknown,
        relation.actualRoot.exactValue()});
  }
  for (const auto &retention : contract.capabilityRetentions()) {
    SourceAppliedCallRetentionEffect retentionEffect;
    retentionEffect.access = retention.access;
    retentionEffect.retirement = retention.retirement;
    if (retention.source.kind() == ContractEntityKind::Parameter &&
        retention.source.parameterIndex().has_value()) {
      retentionEffect.sourceParameter = retention.source.parameterIndex();
      for (std::size_t i = 0; i < application.parameterRelations.size(); ++i) {
        if (application.parameterRelations[i].parameter ==
            *retention.source.parameterIndex()) {
          retentionEffect.sourceActualRoot =
              application.parameterRelations[i].actualRoot.exactValue();
          retentionEffect.sourceArgumentOwnership =
              i < arguments.size() ? arguments[i].ownership
                                   : CallArgumentOwnership::Unknown;
        }
      }
    }
    effect.retentions.push_back(retentionEffect);
  }
  effect.observable = contract.publicView().observable;
  frame.callEffects.push_back(std::move(effect));
}

class Analyzer {
public:
  Analyzer(const SourceSemanticAuthorities &authorities,
           const SourceControlFlowAuthority &callAuthority,
           const SourceLexicalResolutionResult &lexical,
           const SourceControlFlowAnalysisResult &controlFlow,
           std::vector<SourceFunctionResultAnalysis> &functions,
           std::vector<SourceDiagnostic> &programDiagnostics,
           bool syntaxComplete,
           const semantics::CanonicalCallableContract *declaredOverride,
           const SourceNominalConstructionResolution *constructions,
           const SourceProgramTypeContext *typeContext,
           SourceAuthorityObservationRecorder *observationRecorder,
           SourceArtifactPromotionResearchState *promotion)
      : discardabilityAuthority_(authorities.discardability),
        iterationAuthority_(authorities.iteration),
        canonicalInternalCallables_(authorities.canonicalInternalCallables),
        callAuthority_(callAuthority),
        lexical_(lexical), controlFlow_(controlFlow), functions_(functions),
        programDiagnostics_(programDiagnostics), syntaxComplete_(syntaxComplete),
        declaredOverride_(declaredOverride), constructions_(constructions),
        typeContext_(typeContext), observationRecorder_(observationRecorder),
        promotion_(promotion) {}

  void analyzeRoots(const SourceParseResult &parsed) {
    for (const auto &root : parsed.roots) {
      if (root->kind == SourceSyntaxKind::Function)
        analyzeFunctionOrPromote(*root);
      else if (promotion_ == nullptr)
        diagnoseOutsideCallable(*root, 0);
      else {
        const auto start = std::chrono::steady_clock::now();
        diagnoseOutsideCallable(*root, 0);
        promotion_->rootOnlyDiagnosticsNs += static_cast<std::uint64_t>(
            std::chrono::duration_cast<std::chrono::nanoseconds>(
                std::chrono::steady_clock::now() - start)
                .count());
      }
    }
  }

  // Per-function entry used by contract formation: analyzes one function as
  // an independent callable and returns its result analysis. Nested
  // callables inside the body are analyzed as independent entries appended
  // after this function's slot, so the entry index is captured up front.
  SourceFunctionResultAnalysis analyzeSingle(const SourceSyntaxNode &function) {
    const auto index = functions_.size();
    analyzeFunction(function);
    return std::move(functions_[index]);
  }

private:
  void analyzeFunctionOrPromote(const SourceSyntaxNode &function) {
    if (promotion_ != nullptr) {
      if (auto *candidate =
              findSourcePromotionCandidate(*promotion_, function.span);
          candidate != nullptr && candidate->promoteEligible &&
          candidate->flowPromoted && candidate->formationResult.has_value()) {
        functions_.push_back(std::move(*candidate->formationResult));
        candidate->formationResult.reset();
        candidate->resultPromoted = true;
        ++promotion_->promotedFunctions;
        promotion_->promotedGrossFormationEstimatedSavingNs +=
            candidate->formationFlowNs + candidate->formationResultNs;
        return;
      }
      ++promotion_->replayedFunctions;
      ++promotion_->productionResultFunctionExecutions;
      const auto start = std::chrono::steady_clock::now();
      analyzeFunction(function);
      promotion_->replayResultNs += static_cast<std::uint64_t>(
          std::chrono::duration_cast<std::chrono::nanoseconds>(
              std::chrono::steady_clock::now() - start)
              .count());
      return;
    }
    analyzeFunction(function);
  }

  [[nodiscard]] const SourceLexicalDeclarationRecord *
  lexicalDeclarationAt(SourceSpan span, SourceLexicalDeclarationKind kind,
                       LexicalCallableId callable) const {
    const bool detail = tool::PerfDetail::enabled();
    tool::PerfDetail::Timer timer(tool::PerfDetail::lexicalDeclScanNs);
    std::uint64_t examined = 0;
    if (detail)
      ++tool::PerfDetail::lexicalDeclScanCalls;
    for (const auto &declaration : lexical_.declarations) {
      if (detail) {
        ++tool::PerfDetail::lexicalDeclScanExamined;
        tool::PerfDetail::lexicalDeclScanMaxExamined = std::max(
            tool::PerfDetail::lexicalDeclScanMaxExamined, ++examined);
      }
      if (declaration.span == span && declaration.kind == kind &&
          declaration.callableOwner == callable)
        return &declaration;
    }
    return nullptr;
  }

  [[nodiscard]] const SourceLexicalResolutionRecord *
  lexicalResolution(const SourceSyntaxNode &node,
                    SourceLexicalUseKind kind) const {
    return lexical_.findResolution(node.nameSpan.value_or(node.span), kind);
  }

  void importLexicalDiagnostics(Frame &frame) {
    for (const auto &diagnostic : lexical_.diagnostics) {
      if (tool::PerfDetail::enabled())
        ++tool::PerfDetail::importDiagScanExamined;
      if (diagnostic.callableOwner != frame.lexicalCallable)
        continue;
      SourceDiagnosticKind kind;
      switch (diagnostic.kind) {
      case SourceLexicalDiagnosticKind::DuplicateBindingInScope:
        kind = SourceDiagnosticKind::DuplicateBindingInScope;
        break;
      case SourceLexicalDiagnosticKind::AssignmentTargetResolutionError:
        kind = SourceDiagnosticKind::AssignmentTargetResolutionError;
        break;
      case SourceLexicalDiagnosticKind::CaptureSemanticsUnavailable:
        kind = SourceDiagnosticKind::CaptureSemanticsUnavailable;
        break;
      case SourceLexicalDiagnosticKind::UnknownQuantityBaseBinding:
        kind = SourceDiagnosticKind::UnknownQuantityBaseBinding;
        break;
      }
      addDiagnostic(frame, kind, diagnostic.span, diagnostic.message);
    }
  }

  void importControlFlowDiagnostics(Frame &frame) {
    if (frame.flow == nullptr)
      return;
    for (const auto &diagnostic : frame.flow->diagnostics) {
      SourceDiagnosticKind kind = SourceDiagnosticKind::AnalysisIncomplete;
      switch (diagnostic.kind) {
      case SourceControlFlowDiagnosticKind::UseOfUninitializedBinding:
        kind = SourceDiagnosticKind::UseOfUninitializedBinding;
        break;
      case SourceControlFlowDiagnosticKind::PossiblyUninitializedUse:
        kind = SourceDiagnosticKind::PossiblyUninitializedUse;
        break;
      case SourceControlFlowDiagnosticKind::UseAfterMove:
        kind = SourceDiagnosticKind::UseAfterMove;
        break;
      case SourceControlFlowDiagnosticKind::PossiblyMovedUse:
        kind = SourceDiagnosticKind::PossiblyMovedUse;
        break;
      case SourceControlFlowDiagnosticKind::LoopCarriedMovedValue:
        kind = SourceDiagnosticKind::LoopCarriedMovedValue;
        break;
      case SourceControlFlowDiagnosticKind::AssignmentTypeMismatch:
        kind = SourceDiagnosticKind::AssignmentTypeMismatch;
        break;
      case SourceControlFlowDiagnosticKind::AssignmentTransferUnavailable:
        kind = SourceDiagnosticKind::AssignmentTransferUnavailable;
        break;
      case SourceControlFlowDiagnosticKind::UnknownCallable:
        kind = SourceDiagnosticKind::UnknownCallable;
        break;
      case SourceControlFlowDiagnosticKind::CallArgumentMismatch:
        kind = SourceDiagnosticKind::CallArgumentMismatch;
        break;
      case SourceControlFlowDiagnosticKind::InvalidOperandType:
        kind = SourceDiagnosticKind::InvalidOperandType;
        break;
      case SourceControlFlowDiagnosticKind::BreakOutsideLoop:
        kind = SourceDiagnosticKind::BreakOutsideLoop;
        break;
      case SourceControlFlowDiagnosticKind::ContinueOutsideLoop:
        kind = SourceDiagnosticKind::ContinueOutsideLoop;
        break;
      case SourceControlFlowDiagnosticKind::ExpressionEffectUnavailable:
        kind = SourceDiagnosticKind::ExpressionEffectUnavailable;
        break;
      case SourceControlFlowDiagnosticKind::IterableEffectUnavailable:
        kind = SourceDiagnosticKind::IterableEffectUnavailable;
        break;
      case SourceControlFlowDiagnosticKind::OwnershipTransferUnavailable:
        kind = SourceDiagnosticKind::OwnershipTransferUnavailable;
        break;
      case SourceControlFlowDiagnosticKind::LifetimeViolation:
        kind = SourceDiagnosticKind::LifetimeViolation;
        break;
      case SourceControlFlowDiagnosticKind::AliasConsumeConflict:
        kind = SourceDiagnosticKind::AliasConsumeConflict;
        break;
      case SourceControlFlowDiagnosticKind::UseAfterConsume:
        kind = SourceDiagnosticKind::UseAfterConsume;
        break;
      case SourceControlFlowDiagnosticKind::ArgumentAuthorityExpired:
        kind = SourceDiagnosticKind::ArgumentAuthorityExpired;
        break;
      case SourceControlFlowDiagnosticKind::
          MissingOwnershipTransferAcknowledgement:
        kind = SourceDiagnosticKind::MissingOwnershipTransferAcknowledgement;
        break;
      case SourceControlFlowDiagnosticKind::
          UnexpectedOwnershipTransferAcknowledgement:
        kind = SourceDiagnosticKind::UnexpectedOwnershipTransferAcknowledgement;
        break;
      case SourceControlFlowDiagnosticKind::ResultRelationUnavailable:
        kind = SourceDiagnosticKind::ResultRelationUnavailable;
        break;
      case SourceControlFlowDiagnosticKind::ConstructionEvaluationUnavailable:
        kind = SourceDiagnosticKind::ConstructionEvaluationUnavailable;
        break;
      case SourceControlFlowDiagnosticKind::AmbiguousCallConstructionHead:
        kind = SourceDiagnosticKind::AmbiguousCallConstructionHead;
        break;
      case SourceControlFlowDiagnosticKind::FieldProjectionUnavailable:
        kind = SourceDiagnosticKind::FieldProjectionUnavailable;
        break;
      case SourceControlFlowDiagnosticKind::InvalidTypeObservation:
        kind = SourceDiagnosticKind::InvalidTypeObservation;
        break;
      case SourceControlFlowDiagnosticKind::EnvironmentDomainMismatch:
      case SourceControlFlowDiagnosticKind::EnvironmentTypeMismatch:
      case SourceControlFlowDiagnosticKind::MissingVisibleBinding:
      case SourceControlFlowDiagnosticKind::FixedPointInvariantFailure:
      case SourceControlFlowDiagnosticKind::AnalysisIncomplete:
        kind = SourceDiagnosticKind::AnalysisIncomplete;
        break;
      }
      addDiagnostic(frame, kind, diagnostic.span, diagnostic.message);
    }
  }

  [[nodiscard]] std::optional<SourceBindingFlowFact>
  flowFactBefore(const SourceSyntaxNode &node, BindingId binding,
                 const Frame &frame) const {
    if (frame.flow == nullptr)
      return std::nullopt;
    const auto *point = frame.flow->findFlowPoint(node.span, node.kind);
    if (point == nullptr || !point->beforeReachable())
      return std::nullopt;
    return frame.flow->findBefore(*point, binding);
  }

  [[nodiscard]] bool flowReachableBefore(const SourceSyntaxNode &node,
                                         const Frame &frame,
                                         bool fallback) const {
    if (frame.flow == nullptr)
      return fallback;
    const auto *point = frame.flow->findFlowPoint(node.span, node.kind);
    return point != nullptr && point->beforeReachable();
  }

  [[nodiscard]] bool flowReachableAfter(const SourceSyntaxNode &node,
                                        const Frame &frame,
                                        bool fallback) const {
    if (frame.flow == nullptr)
      return fallback;
    const auto *point = frame.flow->findFlowPoint(node.span, node.kind);
    return point != nullptr && point->afterReachable();
  }

  [[nodiscard]] bool flowAssignmentAccepted(const SourceSyntaxNode &node,
                                            BindingId binding,
                                            const Frame &frame) const {
    if (frame.flow == nullptr)
      return false;
    const auto *point = frame.flow->findFlowPoint(node.span, node.kind);
    if (point == nullptr || !point->afterReachable())
      return false;
    const auto fact = frame.flow->findAfter(*point, binding);
    return fact.has_value() && fact->core.init == InitState::Initialized;
  }

  [[nodiscard]] BindingId newBinding(Frame &frame) {
    return BindingId{frame.nextBinding++};
  }
  [[nodiscard]] ValueInstanceId newValue(Frame &frame) {
    return ValueInstanceId{frame.nextValue++};
  }
  [[nodiscard]] StagingId newStaging(Frame &frame) {
    return StagingId{frame.nextStaging++};
  }

  // The unified type-semantics query of the evaluator: the program
  // type context (builtins + finalized nominals) when available,
  // otherwise intrinsic builtin semantics only. Unavailable is never
  // a permission and is never guessed.
  [[nodiscard]] std::optional<TypeSemantics>
  authoritativeTypeSemantics(SemanticType type) const {
    if (typeContext_ != nullptr) {
      const auto semantics = typeContext_->typeSemantics(type);
      if (semantics.has_value())
        return semantics;
    }
    return intrinsicTypeSemantics(type);
  }

  [[nodiscard]] TypedValue
  registerOwnedValue(Frame &frame, FunctionResultValueType type,
                     SourceSpan span, TransferKind transfer,
                     FunctionResultRelation relation =
                         FunctionResultRelation::semanticallyIndependent()) {
    if (type.kind == FunctionResultValueTypeKind::Unit)
      return unitValue(span);
    if (type.mvmType.has_value() && type.mvmType->isNominal()) {
      // Struct v0 Closure S3 firewall: a naked nominal ValueRecord must
      // never be minted. Aggregate-typed results flow through the
      // generic aggregate instantiation (instantiateOwnedResult); this
      // builtin-only helper fails closed for nominal types.
      addDiagnostic(frame, SourceDiagnosticKind::ResultTransferUnavailable,
                    span,
                    "nominal aggregate result requires graph-aware "
                    "instantiation");
      return TypedValue{type, FunctionResultOwnership::Owned, relation,
                        std::nullopt, TransferKind::Unknown, std::nullopt,
                        std::nullopt, span,
                        ArgumentAuthorityWitness::evaluationOwned()};
    }
    const auto binding = newBinding(frame);
    const auto value = newValue(frame);
    const auto mvmType = *type.mvmType;
    appendPredicatePreservingScalarValue(
        frame, ValueRecord{value, mvmType, std::nullopt});
    frame.provenance.push_back(ValueLifetimeProvenance::localRoot(value));
    const auto mvmSemantics = semantics::intrinsicTypeSemantics(mvmType);
    if (!mvmSemantics.has_value() || mvmSemantics->requiresCleanup)
      frame.cleanup.push_back(
          CleanupObligation{value, frame.scope, binding, true});
    // STEP236-AFRESH: the fresh produced value owns its own evaluation
    // authority.
    return TypedValue{type,     FunctionResultOwnership::Owned,
                      relation, std::nullopt,
                      transfer, binding,
                      value,    span,
                      ArgumentAuthorityWitness::evaluationOwned()};
  }

  // Struct v0 Closure S3: the ONE generic SemanticallyIndependent
  // call-result instantiation authority. Builtins delegate to the
  // existing registerOwnedValue (byte-identical behavior); nominal
  // aggregate results instantiate a FRESH recursive caller-side graph
  // through the frozen kernels — never a naked parent, never a callee
  // witness id. The external cleanup obligation (iff the authoritative
  // TypeSemantics requires cleanup) is created here with the caller's
  // own synthetic carrier.
  [[nodiscard]] std::optional<TypedValue>
  instantiateOwnedResult(Frame &frame, FunctionResultValueType type,
                         SourceSpan span, TransferKind transfer) {
    if (type.kind == FunctionResultValueTypeKind::Mvm &&
        type.mvmType.has_value() && type.mvmType->isNominal()) {
      if (typeContext_ == nullptr) {
        addDiagnostic(frame, SourceDiagnosticKind::ResultTransferUnavailable,
                      span, "nominal result lacks a type authority");
        return std::nullopt;
      }
      const auto semantics = typeContext_->typeSemantics(*type.mvmType);
      if (!semantics.has_value()) {
        addDiagnostic(frame, SourceDiagnosticKind::ResultTransferUnavailable,
                      span, "nominal result type semantics are unavailable");
        return std::nullopt;
      }
      const auto delta = dualj::source::instantiateAggregateResultValue(
          *typeContext_, frame.values, frame.aggregateGraph,
          frame.aggregateChildCleanup, *type.mvmType,
          [&]() { return newValue(frame); });
      if (!delta.has_value()) {
        addDiagnostic(frame, SourceDiagnosticKind::ResultTransferUnavailable,
                      span, "aggregate call-result instantiation rejected "
                            "state");
        return std::nullopt;
      }
      // Atomic commit: one block, no partially visible graph.
      // F7-3I2: timed opt-in as aggregate_commit_ns (values insertion,
      // graph/child-cleanup append, provenance dedup); disabled costs one
      // branch.
      {
        tool::PerfDetail::Timer commitTimer(
            tool::PerfDetail::aggregateCommitNs);
        (void)beginAggregateWorldMutation(frame);
        frame.values.insert(frame.values.end(), delta->createdValues.begin(),
                            delta->createdValues.end());
        for (const auto &record : delta->createdRecords)
          frame.aggregateGraph.push_back(record);
        finishValidatedAggregateWorldDelta(frame);
        for (const auto &obligation : delta->createdChildObligations)
          frame.aggregateChildCleanup.push_back(obligation);
        for (const auto &record : delta->createdValues) {
          bool seen = false;
          for (const auto &existing : frame.provenance)
            if (existing.value == record.value) {
              seen = true;
              break;
            }
          if (!seen)
            frame.provenance.push_back(
                ValueLifetimeProvenance::localRoot(record.value));
        }
        // F7-4R0 LM-001 evidence: the aggregate commit is always an
        // end-append; the merged identity index length is the O(V) merge
        // work charged per commit.
        tool::PerfDetail::count(tool::PerfDetail::indexedValueMergeCommits, 1);
        tool::PerfDetail::count(tool::PerfDetail::indexedValueMergedElements,
                                frame.values.size());
      }
      // Caller-local provenance only — never CopyOf/MoveOf the callee
      // representative.
      const auto carrier = newBinding(frame);
      if (semantics->requiresCleanup)
        frame.cleanup.push_back(CleanupObligation{
            delta->resultValue, frame.scope, carrier, true});
      // STEP236-AFRESH: the S3-instantiated caller value owns its own
      // evaluation authority (fresh identity + caller-side carrier).
      return TypedValue{type, FunctionResultOwnership::Owned,
                        FunctionResultRelation::semanticallyIndependent(),
                        std::nullopt, transfer, carrier,
                        delta->resultValue, span,
                        ArgumentAuthorityWitness::evaluationOwned()};
    }
    return registerOwnedValue(frame, type, span, transfer);
  }

  // Struct v0 Closure S4: ONE semantic authority creates parameter
  // witnesses. For nominal types the witness is a coherent
  // analysis-world aggregate graph (fresh parent + recursive children
  // + parent-anchored child obligations) birthed by the SAME generic
  // graph-birth primitive S3 result instantiation uses — but authorized
  // by the resolved parameter boundary, never by result semantics.
  // Provenance is the frozen parameterRoot authority only (never
  // LocalRoot, never result provenance); no caller concrete identity
  // enters this frame; witness children carry no provenance entries, so
  // borrowed child escapes fail closed. An external cleanup obligation
  // exists exactly for a Consume (OwnershipTransferred) parameter whose
  // authoritative TypeSemantics require cleanup — a caller-retained
  // witness never gains external cleanup authority over the caller's
  // value.
  [[nodiscard]] Binding
  registerParameter(Frame &frame, const SourceParameterSyntax &parameter,
                    FunctionParameterIndex index, SemanticType type,
                    BindingId binding, LexicalScopeId lexicalScope,
                    FunctionParameterEntryDisposition disposition) {
    const auto parameterSemantics = authoritativeTypeSemantics(type);

    ValueInstanceId value{0};
    BindingFact fact{binding, type, InitState::Initialized,
                     IdentityState::none()};
    if (type.isNominal()) {
      if (typeContext_ == nullptr || !parameterSemantics.has_value()) {
        // Fail closed: a nominal parameter needs the authoritative type
        // context (the shared spelling resolver already rejects
        // context-less nominal signatures; this is the defensive
        // boundary, never a naked nominal parent).
        addDiagnostic(frame, SourceDiagnosticKind::AnalysisIncomplete,
                      parameter.span,
                      "nominal parameter lacks an authoritative type authority");
        return Binding{parameter.name, lexicalScope, fact, std::nullopt,
                       std::nullopt, std::nullopt};
      }
      const auto delta = dualj::source::instantiateAggregateResultValue(
          *typeContext_, frame.values, frame.aggregateGraph,
          frame.aggregateChildCleanup, type,
          [&]() { return newValue(frame); });
      if (!delta.has_value()) {
        addDiagnostic(frame, SourceDiagnosticKind::AnalysisIncomplete,
                      parameter.span,
                      "nominal parameter witness graph rejected state");
        return Binding{parameter.name, lexicalScope, fact, std::nullopt,
                       std::nullopt, std::nullopt};
      }
      value = delta->resultValue;
      // Atomic commit of the witness topology: one block, no partially
      // visible graph.
      (void)beginAggregateWorldMutation(frame);
      frame.values.insert(frame.values.end(), delta->createdValues.begin(),
                          delta->createdValues.end());
      // F7-4R0 LM-001 evidence: same end-append merge accounting as the
      // result-instantiation commit path.
      tool::PerfDetail::count(tool::PerfDetail::indexedValueMergeCommits, 1);
      tool::PerfDetail::count(tool::PerfDetail::indexedValueMergedElements,
                              frame.values.size());
      for (const auto &record : delta->createdRecords)
        frame.aggregateGraph.push_back(record);
      finishValidatedAggregateWorldDelta(frame);
      for (const auto &obligation : delta->createdChildObligations)
        frame.aggregateChildCleanup.push_back(obligation);
      fact = BindingFact{binding, type, InitState::Initialized,
                         IdentityState::exact(value)};
    } else {
      value = newValue(frame);
      appendPredicatePreservingScalarValue(
          frame, ValueRecord{value, type, std::nullopt});
      fact = BindingFact{binding, type, InitState::Initialized,
                         IdentityState::exact(value)};
    }
    // The parameter-root authority: the witness represents the parameter
    // position — never a caller value, never a local result.
    frame.provenance.push_back(
        ValueLifetimeProvenance::parameterRoot(value, index));

    if (disposition == FunctionParameterEntryDisposition::Consume) {
      // A Consume declaration means ownership crossed the boundary at
      // entry: the body owns the value and carries its cleanup
      // responsibility. This is declared boundary semantics, never body
      // inference. Cleanup follows the authoritative requiresCleanup —
      // never "Move type => cleanup" — and unavailable semantics stay
      // conservative (treated as requiring cleanup).
      if (!parameterSemantics.has_value() ||
          parameterSemantics->requiresCleanup)
        frame.cleanup.push_back(
            CleanupObligation{value, frame.scope, binding, true});
      return Binding{parameter.name, lexicalScope, fact,
                     std::nullopt,   std::nullopt, std::nullopt};
    }
    // General value-category rule (replaces the narrow scalar adapter):
    // a caller-retained parameter whose authoritative TypeSemantics are
    // Copy and cleanup-free is readable by value in the body (the frozen
    // scalar model — the body may Copy freely and a by-value tail Copy
    // is legal); every other value category stays caller-retained (Read
    // only; rebinds and Move-out fail closed through the
    // obligation-less frozen kernels). Unknown semantics are never a
    // permission.
    const bool readableByValue =
        parameterSemantics.has_value() &&
        parameterSemantics->assignmentMode == AssignmentMode::Copy &&
        !parameterSemantics->requiresCleanup;
    if (readableByValue)
      return Binding{parameter.name, lexicalScope, fact,
                     std::nullopt,   std::nullopt, std::nullopt};
    return Binding{parameter.name, lexicalScope, fact,
                   std::nullopt,   index,        std::nullopt};
  }

  [[nodiscard]] Binding *findNamedBindingById(Frame &frame, BindingId binding) {
    const auto ordinal = binding.value();
    if (ordinal >= frame.bindingIndexByOrdinal.size())
      return nullptr;
    const auto index =
        frame.bindingIndexByOrdinal[static_cast<std::size_t>(ordinal)];
    if (index == std::numeric_limits<std::size_t>::max())
      return nullptr;
    if (index >= frame.bindings.size() ||
        frame.bindings[index].fact.binding != binding)
      throw std::logic_error("named-binding side index is inconsistent");
    return &frame.bindings[index];
  }

  void appendNamedBinding(Frame &frame, Binding binding) {
    const auto ordinal = binding.fact.binding.value();
    if (ordinal >= frame.bindingIndexByOrdinal.max_size())
      throw std::length_error("BindingId exceeds named-binding index capacity");
    if (ordinal >= frame.bindingIndexByOrdinal.size())
      frame.bindingIndexByOrdinal.resize(
          static_cast<std::size_t>(ordinal) + 1,
          std::numeric_limits<std::size_t>::max());
    const auto index = frame.bindings.size();
    frame.bindings.push_back(std::move(binding));
    auto &indexed =
        frame.bindingIndexByOrdinal[static_cast<std::size_t>(ordinal)];
    if (indexed == std::numeric_limits<std::size_t>::max())
      indexed = index;
  }

  [[nodiscard]] std::optional<TypedValue>
  typedValueForBinding(const Binding &binding, SourceSpan span) {
    // This is the concrete adapter: it may only publish authority for a
    // well-formed exact current value. Structured-control analysis can have
    // an Initialized abstract fact while the representative concrete lane
    // deliberately has no exact identity; that case belongs to the abstract
    // adapter in analyzeIdentifier, never to an unchecked optional access.
    if (binding.fact.init != InitState::Initialized)
      return std::nullopt;
    const auto value = binding.fact.identity.exactValue();
    if (!value.has_value())
      return std::nullopt;
    const auto type = FunctionResultValueType::mvm(binding.fact.type);
    if (binding.borrowedParameter.has_value()) {
      // STEP236-AFRESH: a caller-retained parameter read is a borrowed
      // capability whose root authority is the parameter binding's
      // current authority.
      auto root = std::make_shared<ArgumentAuthorityWitness>(
          ArgumentAuthorityWitness::directSource(binding.fact.binding,
                                                 *value));
      return TypedValue{type,
                        FunctionResultOwnership::Borrowed,
                        FunctionResultRelation::sameValueInstanceAs(*value),
                        *value,
                        TransferKind::Borrow,
                        binding.fact.binding,
                        *value,
                        span,
                        ArgumentAuthorityWitness::borrowed(std::move(root),
                                                          *value)};
    }

    // Narrow v0 result-value adapter. It is intentionally separate from the
    // ordinary assignment kernel used below: result transfer still goes
    // through stageOwnedFunctionResult for both tail and explicit return.
    // Nominal types use their authoritative semantics (Copy nominal ->
    // Copy, Move nominal -> Move); unavailable semantics fail closed as
    // Unknown, never as a guessed lane.
    const auto typeSemantics = authoritativeTypeSemantics(binding.fact.type);
    const auto transfer =
        !typeSemantics.has_value()
            ? TransferKind::Unknown
            : (typeSemantics->assignmentMode == AssignmentMode::Move
                   ? TransferKind::Move
                   : TransferKind::Copy);
    // STEP236-AFRESH: an owned binding read is DIRECT SOURCE authority —
    // the argument still denotes the binding's current value. Never an
    // independent value merely because the type's AssignmentMode is Copy.
    return TypedValue{type,
                      FunctionResultOwnership::Owned,
                      FunctionResultRelation::semanticallyIndependent(),
                      std::nullopt,
                      transfer,
                      binding.fact.binding,
                      *value,
                      span,
                      ArgumentAuthorityWitness::directSource(
                          binding.fact.binding, *value)};
  }

  [[nodiscard]] std::vector<SourceBindingStateSnapshot>
  snapshotBindings(const Frame &frame) const {
    if (tool::PerfDetail::enabled())
      ++tool::PerfDetail::resultSnapshotCalls;
    std::vector<SourceBindingStateSnapshot> snapshots;
    snapshots.reserve(frame.bindings.size());
    for (const auto &binding : frame.bindings) {
      if (binding.lexicalScope != frame.lexicalRoot)
        continue;
      bool ownsCleanup = false;
      const auto value = binding.fact.identity.exactValue();
      if (value.has_value()) {
        for (const auto &obligation : frame.cleanup) {
          if (tool::PerfDetail::enabled())
            ++tool::PerfDetail::resultSnapshotExamined;
          if (obligation.value == *value && obligation.active &&
              std::holds_alternative<BindingId>(obligation.carrier) &&
              std::get<BindingId>(obligation.carrier) == binding.fact.binding) {
            ownsCleanup = true;
            break;
          }
        }
      }
      snapshots.push_back(SourceBindingStateSnapshot{
          binding.name,
          binding.fact.binding,
          binding.fact.type,
          binding.fact.init,
          value,
          binding.lastMovedValue,
          binding.diagnostic.has_value()
              ? std::optional<UninitializedCause>{binding.diagnostic->cause}
              : std::nullopt,
          ownsCleanup,
      });
    }
    std::sort(
        snapshots.begin(), snapshots.end(),
        [](const auto &lhs, const auto &rhs) { return lhs.name < rhs.name; });
    return snapshots;
  }

  [[nodiscard]] std::vector<SourceBindingStateSnapshot>
  snapshotAbstractBindings(const Frame &frame) const {
    if (frame.flow == nullptr || !frame.flow->normal.reachable())
      return {};
    if (tool::PerfDetail::enabled())
      ++tool::PerfDetail::resultSnapshotCalls;
    std::vector<SourceBindingStateSnapshot> snapshots;
    for (const auto &flow : frame.flow->normal.environment->bindings()) {
      const auto *declaration =
          lexical_.findDeclarationForBinding(flow.core.binding);
      if (declaration == nullptr || declaration->scope != frame.lexicalRoot)
        continue;
      const Binding *exact = nullptr;
      for (const auto &candidate : frame.bindings) {
        if (tool::PerfDetail::enabled())
          ++tool::PerfDetail::resultSnapshotExamined;
        if (candidate.fact.binding == flow.core.binding) {
          exact = &candidate;
          break;
        }
      }
      const bool exactPreserved =
          exact != nullptr && frame.functionSyntax != nullptr &&
          !frame.structuredAssignments.bindingAssignedBefore(
              flow.core.binding, frame.functionSyntax->span.begin);
      snapshots.push_back(SourceBindingStateSnapshot{
          declaration->name,
          flow.core.binding,
          flow.core.type,
          flow.core.init,
          exactPreserved ? exact->fact.identity.exactValue()
                         : flow.core.identity.exactValue(),
          exactPreserved ? exact->lastMovedValue : std::nullopt,
          flow.absentCauses.contains(SourceAbsentCause::MovedFrom)
              ? std::optional<UninitializedCause>{
                    UninitializedCause::MovedFrom}
              : flow.absentCauses.contains(
                    SourceAbsentCause::NeverInitialized)
                    ? std::optional<UninitializedCause>{
                          UninitializedCause::NeverInitialized}
                    : std::nullopt,
          exactPreserved
              ? [&]() {
                  const auto value = exact->fact.identity.exactValue();
                  if (!value.has_value()) return false;
                  for (const auto& obligation : frame.cleanup)
                    if (obligation.value == *value && obligation.active &&
                        std::holds_alternative<BindingId>(obligation.carrier) &&
                        std::get<BindingId>(obligation.carrier) ==
                            exact->fact.binding)
                      return true;
                  return false;
                }()
              : [&]() {
                  // Struct v0 Closure S4: abstract snapshot fidelity uses
                  // the authoritative TypeSemantics query (shared program
                  // type context, intrinsic fallback) — nominal abstract
                  // bindings report exact cleanup ownership instead of the
                  // conservative builtin-only guess.
                  const auto semantics =
                      authoritativeTypeSemantics(flow.core.type);
                  return (!semantics.has_value() ||
                          semantics->requiresCleanup) &&
                         flow.ownership !=
                             SourceOwnershipFlowState::Borrowed &&
                         flow.core.init != InitState::Uninitialized;
                }()});
    }
    std::sort(
        snapshots.begin(), snapshots.end(),
        [](const auto &lhs, const auto &rhs) { return lhs.name < rhs.name; });
    return snapshots;
  }

  // The function's own declared/formed canonical contract, when one exists:
  // an explicit per-function override (the formation provisional/public
  // path), otherwise the internal contract table entry for this callable.
  [[nodiscard]] const CanonicalCallableContract *
  ownDeclaredContract(const SourceSyntaxNode &function) const {
    if (declaredOverride_ != nullptr)
      return declaredOverride_;
    const auto *callable = lexical_.findCallable(function.span);
    if (callable == nullptr || !callable->declaration.has_value())
      return nullptr;
    const auto *declaration =
        lexical_.findDeclaration(*callable->declaration);
    if (declaration == nullptr || !declaration->symbol.has_value())
      return nullptr;
    for (const auto &[symbol, contract] :
         canonicalInternalCallables_)
      if (symbol == *declaration->symbol)
        return &contract;
    return nullptr;
  }

  [[nodiscard]] semantics::BoundaryOwnership ownParameterBoundaryOwnership(
      const SourceSyntaxNode &function, std::size_t position,
      semantics::BoundaryOwnership fallback) const {
    auto observed = fallback;
    if (const auto *contract = ownDeclaredContract(function);
        contract != nullptr && position < contract->parameters().size())
      observed = contract->parameters()[position].boundaryOwnership;
    if (observationRecorder_ != nullptr)
      observationRecorder_->observeOwnParameterBoundaryOwnership(
          SourceAuthorityObservationPhase::Result, function.span, position,
          observed);
    return observed;
  }

  [[nodiscard]] semantics::AccessPermission ownParameterRetainedAccess(
      const SourceSyntaxNode &function, std::size_t position,
      semantics::AccessPermission fallback) const {
    auto observed = fallback;
    if (const auto *contract = ownDeclaredContract(function);
        contract != nullptr && position < contract->parameters().size() &&
        contract->parameters()[position].retainedAccess.has_value())
      observed = *contract->parameters()[position].retainedAccess;
    if (observationRecorder_ != nullptr)
      observationRecorder_->observeOwnParameterRetainedAccess(
          SourceAuthorityObservationPhase::Result, function.span, position,
          observed);
    return observed;
  }

  // Phase 5B (source-evaluator integration): shared evaluator frame
  // preparation — the SAME single semantic authority used by ordinary
  // result analysis and by struct-construction execution alike. Returns
  // false when the signature is incomplete.
  [[nodiscard]] bool prepareFrame(const SourceSyntaxNode &function,
                                  Frame &frame) {
    frame.name = function.text;
    frame.span = function.span;
    bindEmptyAggregateWorld(frame, typeContext_);
    const auto *lexicalCallable = lexical_.findCallable(function.span);
    if (lexicalCallable != nullptr) {
      frame.lexicalCallable = lexicalCallable->id;
      frame.lexicalRoot = lexicalCallable->rootScope;
      frame.flow = controlFlow_.findFunction(lexicalCallable->id);
    }
    frame.functionSyntax = &function;
    frame.structuredAssignments =
        detail::StructuredControlAssignmentSummary::build(function, lexical_);
    frame.abstractFlowMode =
        frame.structuredAssignments.containsStructuredControl();
    if (tool::PerfDetail::enabled())
      ++tool::PerfDetail::prepareFrameScanCalls;
    for (const auto &declaration : lexical_.declarations) {
      if (tool::PerfDetail::enabled())
        ++tool::PerfDetail::prepareFrameScanExamined;
      if (declaration.binding.has_value())
        frame.nextBinding =
            std::max(frame.nextBinding, declaration.binding->value() + 1);
    }
    importLexicalDiagnostics(frame);
    importControlFlowDiagnostics(frame);
    bool signatureComplete = true;

    if (!function.resultAlternatives.empty()) {
      for (const auto &syntax : function.resultAlternatives) {
        const auto type =
            resolveSourceSemanticType(syntax.payloadType, typeContext_);
        if (!type.has_value()) {
          addDiagnostic(frame, SourceDiagnosticKind::UnresolvedSourceType,
                        syntax.payloadType.span,
                        "result alternative type has no resolved semantic type");
          signatureComplete = false;
          continue;
        }
        bool duplicate = false;
        for (const auto &existing : frame.resultAlternatives)
          if (existing.payloadType == *type) {
            duplicate = true;
            break;
          }
        if (duplicate) {
          addDiagnostic(frame, SourceDiagnosticKind::DuplicateResultAlternative,
                        syntax.span,
                        "duplicate canonical result payload type in function contract");
          signatureComplete = false;
          continue;
        }
        frame.resultAlternatives.push_back(FunctionResultAlternative{
            *type,
            syntax.role == SourceResultAlternativeRole::Error
                ? FunctionResultAlternativeRole::Error
                : FunctionResultAlternativeRole::Normal,
            syntax.sourceOrder});
      }
      if (frame.resultAlternatives.size() == 1 &&
          frame.resultAlternatives.front().role ==
              FunctionResultAlternativeRole::Normal)
        frame.expectation = FunctionResultExpectation::explicitType(
            frame.resultAlternatives.front().payloadType);
    } else if (function.resultType.has_value()) {
      const auto type =
          resolveSourceSemanticType(*function.resultType, typeContext_);
      if (type.has_value()) {
        frame.expectation = FunctionResultExpectation::explicitType(*type);
        frame.resultAlternatives.push_back(FunctionResultAlternative{
            *type, FunctionResultAlternativeRole::Normal, 0});
      } else {
        addDiagnostic(frame, SourceDiagnosticKind::UnresolvedSourceType,
                      function.resultType->span,
                      "result type reference has no resolved semantic type");
        signatureComplete = false;
      }
    } else {
      // FUNCTION-HEADER MIGRATION 0.0.1: fail closed — the parser always
      // attaches an explicit result type to Function nodes, so this
      // branch is unreachable from ordinary source; it never falls back
      // to source-level result inference.
      addDiagnostic(frame, SourceDiagnosticKind::AnalysisIncomplete,
                    function.span,
                    "function declaration requires an explicit result type");
      signatureComplete = false;
    }

    for (std::size_t i = 0; i < function.parameters.size(); ++i) {
      const auto &parameter = function.parameters[i];
      if (!parameter.type.has_value()) {
        addDiagnostic(frame, SourceDiagnosticKind::MissingParameterType,
                      parameter.span,
                      "source result analysis requires a parameter type");
        signatureComplete = false;
        continue;
      }
      const auto type =
          resolveSourceSemanticType(*parameter.type, typeContext_);
      if (!type.has_value()) {
        addDiagnostic(frame, SourceDiagnosticKind::UnresolvedSourceType,
                      parameter.type->span,
                      "parameter type reference has no resolved semantic type");
        signatureComplete = false;
        continue;
      }
      if (type->kind != FunctionResultValueTypeKind::Mvm) {
        addDiagnostic(frame, SourceDiagnosticKind::UnsupportedSourceType,
                      parameter.type->span,
                      "resolved type is unsupported in parameter position");
        signatureComplete = false;
        continue;
      }
      const auto index = FunctionParameterIndex{static_cast<std::uint32_t>(i)};
      // PARAM-BOUNDARY-SURFACE: when no contract supplies the entry
      // ownership fact, the contextual `consuming` modifier is the
      // declaration evidence (exactly like the parameter type is read
      // from syntax). A contract that supplies the fact remains the
      // authority; contradictions were diagnosed by formation.
      const bool consumed =
          ownParameterBoundaryOwnership(
              function, i,
              parameter.consumingModifier
                  ? BoundaryOwnership::OwnershipTransferred
                  : BoundaryOwnership::CallerRetains) ==
          BoundaryOwnership::OwnershipTransferred;
      const auto disposition =
          consumed ? FunctionParameterEntryDisposition::Consume
                   : FunctionParameterEntryDisposition::Borrow;
      frame.parameters.push_back(FunctionParameterSemantic{
          index, *type->mvmType, disposition});
      const auto *declaration = lexicalDeclarationAt(
          parameter.span, SourceLexicalDeclarationKind::Parameter,
          frame.lexicalCallable);
      if (declaration != nullptr && declaration->valid &&
          declaration->binding.has_value()) {
        appendNamedBinding(
            frame,
            registerParameter(frame, parameter, index, *type->mvmType,
                              *declaration->binding, declaration->scope,
                              disposition));
      }
    }
    return signatureComplete;
  }

  // -----------------------------------------------------------------
  // Phase 5B: struct-construction execution on the SAME evaluator.
  // Every authority coordinate is derived here from the evaluator's
  // own current state; nothing is caller-selectable.
  // -----------------------------------------------------------------

  [[nodiscard]] std::optional<semantics::AggregateFieldSchema>
  authoritativeField(const SourceProgramTypeContext &typeContext,
                     const semantics::AggregateConstructionState &state,
                     std::size_t ordinal) {
    const auto schema =
        deriveAuthoritativeAggregateSchema(typeContext, state.targetType);
    if (!schema.has_value() || ordinal >= schema->size())
      return std::nullopt;
    return (*schema)[ordinal];
  }

  // Derives the positively discriminated root provenance for a source
  // binding from the canonical lexical declaration kind and the
  // function's own declared contract — the same evidence the frozen
  // place-authority layer consumes. A ResultCaseBinder is not authorized by
  // spelling alone: its current concrete payload must still be materialized,
  // locally rooted, and carry the cleanup ownership required by its
  // authoritative type semantics. Never defaulted silently: a retained
  // parameter without contract evidence keeps the frozen Borrow declaration
  // semantics (Read).
  [[nodiscard]] std::optional<SourceRootProvenance>
  deriveProvenance(const SourceSyntaxNode &function, const Binding &current,
                   SourceOwnershipFlowState currentOwnership,
                   const Frame &frame) const {
    if (tool::PerfDetail::enabled())
      ++tool::PerfDetail::resultProvenanceDerives;
    const auto binding = current.fact.binding;
    const auto *declaration = lexical_.findDeclarationForBinding(binding);
    if (declaration == nullptr)
      return std::nullopt;
    if (declaration->kind == SourceLexicalDeclarationKind::ExplicitVariable ||
        declaration->kind == SourceLexicalDeclarationKind::ImplicitVariable)
      // Assignment-introduced and explicitly declared local bindings are
      // locally owned roots (Struct v0 Closure S2-R1 certificate).
      return SourceRootProvenance{SourceLocalRootProvenance{}};
    if (declaration->kind ==
        SourceLexicalDeclarationKind::ResultCaseBinder) {
      if (current.fact.init != InitState::Initialized)
        return std::nullopt;
      const auto value = current.fact.identity.exactValue();
      const auto typeSemantics = authoritativeTypeSemantics(current.fact.type);
      if (!value.has_value() || !typeSemantics.has_value())
        return std::nullopt;

      // The flow attachment must describe exactly the ownership dimension of
      // this materialized payload. Cleanup-free values use NotApplicable;
      // cleanup-bearing payloads must remain uniformly Owned.
      const auto requiredOwnership =
          typeSemantics->requiresCleanup
              ? SourceOwnershipFlowState::Owned
              : SourceOwnershipFlowState::NotApplicable;
      if (currentOwnership != requiredOwnership)
        return std::nullopt;

      std::size_t materializedValues = 0;
      for (const auto &record : frame.values) {
        if (tool::PerfDetail::enabled())
          ++tool::PerfDetail::resultProvenanceExamined;
        if (record.value != *value)
          continue;
        if (record.type != current.fact.type)
          return std::nullopt;
        ++materializedValues;
      }
      if (materializedValues != 1)
        return std::nullopt;

      // A nominal payload must be a graph-backed aggregate, never a naked
      // parent ValueRecord. The field traversal below validates the selected
      // path and every child identity.
      if (current.fact.type.isNominal()) {
        std::size_t aggregateRoots = 0;
        for (const auto &record : frame.aggregateGraph) {
          if (tool::PerfDetail::enabled())
            ++tool::PerfDetail::resultProvenanceExamined;
          if (record.value == *value)
            ++aggregateRoots;
        }
        if (aggregateRoots != 1)
          return std::nullopt;
      }

      std::size_t lifetimeRecords = 0;
      bool localRoot = false;
      for (const auto &record : frame.provenance) {
        if (tool::PerfDetail::enabled())
          ++tool::PerfDetail::resultProvenanceExamined;
        if (record.value != *value)
          continue;
        ++lifetimeRecords;
        localRoot = record.kind == ValueLifetimeProvenanceKind::LocalRoot;
      }
      if (lifetimeRecords != 1 || !localRoot)
        return std::nullopt;

      if (typeSemantics->requiresCleanup) {
        std::size_t owningObligations = 0;
        for (const auto &obligation : frame.cleanup) {
          if (tool::PerfDetail::enabled())
            ++tool::PerfDetail::resultProvenanceExamined;
          if (obligation.active && obligation.value == *value &&
              std::holds_alternative<BindingId>(obligation.carrier) &&
              std::get<BindingId>(obligation.carrier) == binding)
            ++owningObligations;
        }
        if (owningObligations != 1)
          return std::nullopt;
      }
      return SourceRootProvenance{SourceLocalRootProvenance{}};
    }
    if (declaration->kind != SourceLexicalDeclarationKind::Parameter)
      return std::nullopt;
    // Current-value authority (Struct v0 Closure S2-R1): a parameter
    // whose CURRENT flow ownership is Owned denotes a locally-owned
    // value (it was rebound by a successful local assignment), so it is
    // a local root NOW. Provenance is never sticky across a rebind; the
    // frozen caller-retained declaration semantics apply exactly while
    // the binding still denotes the caller's value.
    if (currentOwnership == SourceOwnershipFlowState::Owned)
      return SourceRootProvenance{SourceLocalRootProvenance{}};
    std::size_t parameterPosition = 0;
    for (; parameterPosition < function.parameters.size();
         ++parameterPosition)
      if (function.parameters[parameterPosition].span == declaration->span)
        break;
    if (parameterPosition >= function.parameters.size())
      return std::nullopt;
    if (ownParameterBoundaryOwnership(
            function, parameterPosition,
            semantics::BoundaryOwnership::CallerRetains) ==
        semantics::BoundaryOwnership::OwnershipTransferred)
      return SourceRootProvenance{SourceLocalRootProvenance{}};
    const auto access = ownParameterRetainedAccess(
        function, parameterPosition, semantics::AccessPermission::Read);
    return SourceRootProvenance{SourceCallerRetainedProvenance{access}};
  }

  // -----------------------------------------------------------------
  // Struct v0 Closure S2: concrete field projection. ONE Binding-root
  // Place is built from the flattened chain; deriveFieldReadSemantics
  // runs the frozen L2 classification (PlaceAuthority + terminal field
  // semantics); the current child is traversed through the REAL
  // aggregate graph; the terminal extraction follows the frozen
  // FieldReadRealization law. No intermediate field is evaluated or
  // copied, no child identity is fabricated, and the field is NEVER a
  // BindingId. The flow owns the canonical diagnostics; this handler
  // fails closed without re-emitting them.
  // -----------------------------------------------------------------
  [[nodiscard]] Effect analyzeFieldAccess(const SourceSyntaxNode &node,
                                          bool demanded, bool reachable,
                                          Frame &frame) {
    if (tool::PerfDetail::enabled())
      ++tool::PerfDetail::resultFieldAccesses;
    tool::PerfDetail::countPass(tool::PerfDetail::fieldAccessesContract,
                                tool::PerfDetail::fieldAccessesProduction,
                                tool::PerfDetail::fieldAccessesOther, 1);
    Effect result;
    result.normalReachable = reachable;
    const auto fail = [&]() {
      result.incomplete = true;
      return result;
    };
    std::vector<const SourceSyntaxNode *> segments;
    const SourceSyntaxNode *base = &node;
    while (base->kind == SourceSyntaxKind::FieldAccess) {
      segments.push_back(base);
      base = base->children.front().get();
    }
    // Flattening walks outermost-first; the path resolver consumes
    // segments outer-to-inner (the first field after the root first).
    std::reverse(segments.begin(), segments.end());
    if (base->kind != SourceSyntaxKind::Identifier || typeContext_ == nullptr)
      return fail();
    const auto *resolution =
        lexicalResolution(*base, SourceLexicalUseKind::Identifier);
    if (resolution == nullptr ||
        resolution->kind != SourceLexicalResolutionKind::LocalBinding ||
        !resolution->binding.has_value())
      return fail();
    const auto binding = *resolution->binding;

    // Root currentness: the frozen anti-stale fusion at the BASE node.
    Binding *runtime = findNamedBindingById(frame, binding);
    if (runtime == nullptr) {
      // Abstract lane (Struct v0 Closure S2): inside structured control the
      // representative concrete lane deliberately installs no binding for a
      // path-local declaration (analyzeVariableDeclaration); the fixed-point
      // flow is the authority there. Classify the projection from the
      // authoritative flow fact + program type context under the SAME frozen
      // law the concrete lane realizes: a Copy terminal yields an Owned
      // evaluation-owned abstract temporary (deliberately no representative
      // concrete identity); a Move terminal yields a Borrowed observation
      // rooted in the BASE binding's authority (projection never amplifies
      // and never grants MoveOut).
      if (!frame.abstractFlowMode)
        return fail();
      const auto flowFact = flowFactBefore(*base, binding, frame);
      if (!flowFact.has_value() ||
          flowFact->core.init != InitState::Initialized)
        return fail();
      if (tool::PerfDetail::enabled())
        tool::PerfDetail::resultFieldPathSegments += segments.size();
      const auto abstractPath = resolveSourceFieldPath(
          *typeContext_, flowFact->core.type, segments);
      if (!abstractPath.has_value())
        return fail();
      const auto terminalSemantics =
          authoritativeTypeSemantics(abstractPath->terminalType);
      if (!terminalSemantics.has_value())
        return fail();
      if (terminalSemantics->assignmentMode == AssignmentMode::Copy)
        return valueEffect(
            TypedValue{FunctionResultValueType::mvm(abstractPath->terminalType),
                       FunctionResultOwnership::Owned,
                       FunctionResultRelation::semanticallyIndependent(),
                       std::nullopt, TransferKind::Copy, std::nullopt,
                       std::nullopt, node.span,
                       ArgumentAuthorityWitness::evaluationOwned(), true},
            demanded, reachable);
      auto fieldRoot = std::make_shared<ArgumentAuthorityWitness>(
          ArgumentAuthorityWitness::directSource(binding));
      return valueEffect(
          TypedValue{FunctionResultValueType::mvm(abstractPath->terminalType),
                     FunctionResultOwnership::Borrowed,
                     FunctionResultRelation::semanticallyIndependent(),
                     std::nullopt, TransferKind::Borrow, std::nullopt,
                     std::nullopt, node.span,
                     ArgumentAuthorityWitness::borrowed(std::move(fieldRoot))},
          demanded, reachable);
    }
    const auto flowFact = flowFactBefore(*base, binding, frame);
    if (!flowFact.has_value() || flowFact->core.init != InitState::Initialized ||
        flowFact->core.type != runtime->fact.type)
      return fail();
    const auto parentValue = runtime->fact.identity.exactValue();
    if (!parentValue.has_value())
      return fail();
    bool inWorld = false;
    {
      // F7-4R0: coarse timer over the two world-membership scans of this
      // field access (LS-007 parent scan here + LS-008 per-segment child
      // scans below).
      tool::PerfDetail::Timer fieldWorldScanTimer(
          tool::PerfDetail::resultFieldWorldScanNs);
      std::uint64_t examinedHere = 0;
      for (const auto &record : frame.values) {
        if (tool::PerfDetail::enabled()) {
          ++tool::PerfDetail::resultFieldWorldExamined;
          tool::PerfDetail::resultFieldParentWorldMaxExamined = std::max(
              tool::PerfDetail::resultFieldParentWorldMaxExamined,
              ++examinedHere);
        }
        if (record.value == *parentValue &&
            record.type == runtime->fact.type) {
          inWorld = true;
          break;
        }
      }
    }
    if (!inWorld)
      return fail();
    const auto provenance =
        frame.functionSyntax == nullptr
            ? std::optional<SourceRootProvenance>{}
            : deriveProvenance(*frame.functionSyntax, *runtime,
                               flowFact->ownership, frame);
    if (!provenance.has_value())
      return fail();

    // Field spelling -> FieldId -> FieldPath against the authoritative
    // nominal schema; projected terminal type.
    if (tool::PerfDetail::enabled())
      tool::PerfDetail::resultFieldPathSegments += segments.size();
    const auto pathResolution =
        resolveSourceFieldPath(*typeContext_, runtime->fact.type, segments);
    if (!pathResolution.has_value())
      return fail();

    // Fuse + the frozen L2 field-read classification (authority.read
    // required; projection never amplifies; MoveOut never granted).
    SourceBindingFlowFact fused = *flowFact;
    fused.core.identity = IdentityState::exact(*parentValue);
    semantics::Place place =
        semantics::Place::bindingRoot(binding).extended(
            pathResolution->path.segments().front());
    for (std::size_t i = 1; i < pathResolution->path.segments().size(); ++i)
      place = place.extended(pathResolution->path.segments()[i]);
    if (pathResolution->path.segments().empty())
      return fail(); // unreachable: FieldAccess always has >= 1 segment
    const auto fieldRead = deriveFieldReadSemantics(
        place, fused, *provenance, *typeContext_);
    if (!fieldRead.has_value())
      return fail();

    // Current-child traversal through the REAL aggregate graph; the
    // child identity comes from Field(parentV, FieldId) only — never
    // from storage/layout, never fabricated.
    ValueInstanceId current = *parentValue;
    for (const auto &fieldId : pathResolution->path.segments()) {
      // F7-6R0: LS-009 scan-volume evidence at the call site (opt-in).
      std::uint64_t ls009ExaminedHere = 0;
      const bool ls009Observe = tool::PerfDetail::enabled();
      std::optional<ValueInstanceId> child;
      {
        tool::PerfDetail::Timer ls009Timer(tool::PerfDetail::ls009Ns);
        child = findAggregateChild(frame.aggregateGraph, current, fieldId,
                                   ls009Observe ? &ls009ExaminedHere : nullptr);
      }
      if (ls009Observe) {
        ++tool::PerfDetail::ls009Calls;
        tool::PerfDetail::ls009Examined += ls009ExaminedHere;
        tool::PerfDetail::ls009MaxExamined = std::max(
            tool::PerfDetail::ls009MaxExamined, ls009ExaminedHere);
      }
      if (!child.has_value())
        return fail();
      bool childInWorld = false;
      {
        tool::PerfDetail::Timer fieldWorldScanTimer(
            tool::PerfDetail::resultFieldWorldScanNs);
        std::uint64_t examinedHere = 0;
        for (const auto &record : frame.values) {
          if (tool::PerfDetail::enabled()) {
            ++tool::PerfDetail::resultFieldChildWorldExamined;
            tool::PerfDetail::resultFieldChildWorldMaxExamined = std::max(
                tool::PerfDetail::resultFieldChildWorldMaxExamined,
                ++examinedHere);
          }
          if (record.value == *child) {
            childInWorld = true;
            break;
          }
        }
      }
      if (!childInWorld)
        return fail();
      current = *child;
    }
    const ValueInstanceId terminalChild = current;
    const auto terminalType = pathResolution->terminalType;

    if (fieldRead->read.ownedExtractionAvailable()) {
      // OwnedCopyExtraction: a fresh independent Copy of the terminal
      // child; the source child and the whole chain stay unchanged.
      if (terminalType.asNominal().has_value()) {
        const auto freshParent = newValue(frame);
        tool::PerfDetail::Qv011OriginScope qv011Origin(
            tool::PerfDetail::Qv011Origin::fieldExtraction);
        tool::PerfDetail::Qv011ResearchEligibilityScope qv011Research(
            typeContext_, frame.values.records().data(), frame.values.size(),
            frame.aggregateGraph.data(), frame.aggregateGraph.size());
        const auto validationPermit = aggregateWorldCopyPermit(frame);
        const auto copied =
            dualj::source::aggregate_world_validation_detail::
                copyAggregateValueWithValidationPermit(
            *typeContext_, frame.values, frame.aggregateGraph,
            terminalChild, freshParent, validationPermit,
            &frame.aggregateWorldOwner, frame.aggregateWorldGeneration,
            [&]() { return newValue(frame); });
        if (!copied.has_value())
          return fail();
        (void)beginAggregateWorldMutation(frame);
        frame.values.insert(frame.values.end(),
                            copied->createdValues.begin(),
                            copied->createdValues.end());
        for (const auto &record : copied->records)
          frame.aggregateGraph.push_back(record);
        finishValidatedAggregateWorldDelta(frame);
        appendCopiedAggregateProvenance(frame, copied->records);
        for (const auto &obligation : copied->childObligations)
          frame.aggregateChildCleanup.push_back(obligation);
        // STEP236-AFRESH: the Copy extraction owns its own evaluation
        // authority — the base binding is NOT its freshness authority
        // (frozen S2 realization: fresh independent value).
        return valueEffect(
            TypedValue{FunctionResultValueType::mvm(terminalType),
                       FunctionResultOwnership::Owned,
                       FunctionResultRelation::semanticallyIndependent(),
                       std::nullopt, TransferKind::Copy, newBinding(frame),
                       freshParent, node.span,
                       ArgumentAuthorityWitness::evaluationOwned()},
            demanded, reachable);
      }
      const auto fresh = newValue(frame);
      appendPredicatePreservingScalarValue(
          frame, ValueRecord{fresh, terminalType, std::nullopt});
      frame.provenance.push_back(
          ValueLifetimeProvenance::localRoot(fresh));
      return valueEffect(
          TypedValue{FunctionResultValueType::mvm(terminalType),
                     FunctionResultOwnership::Owned,
                     FunctionResultRelation::semanticallyIndependent(),
                     std::nullopt, TransferKind::Copy, newBinding(frame),
                     fresh, node.span,
                     ArgumentAuthorityWitness::evaluationOwned()},
          demanded, reachable);
    }

    // BorrowedObservation: a whole-value borrow of the SAME current
    // child — no MoveOut, no ownership or cleanup transfer, no parent
    // or field invalidation, no synthetic owning carrier.
    // STEP236-AFRESH: borrowed-capability authority rooted in the BASE
    // binding's current authority; the borrowed child is never an exact
    // result identity (S1-R1).
    auto fieldRoot = std::make_shared<ArgumentAuthorityWitness>(
        ArgumentAuthorityWitness::directSource(binding, *parentValue));
    return valueEffect(
        TypedValue{FunctionResultValueType::mvm(terminalType),
                   FunctionResultOwnership::Borrowed,
                   FunctionResultRelation::sameValueInstanceAs(
                       terminalChild),
                   terminalChild, TransferKind::Borrow, std::nullopt,
                   terminalChild, node.span,
                   ArgumentAuthorityWitness::borrowed(std::move(fieldRoot),
                                                      terminalChild)},
        demanded, reachable);
  }

  // -----------------------------------------------------------------
  // Phase 5B.2: the REAL source-construction evaluator. ONE entry for
  // BOTH source representations (the explicit NominalConstruction AST
  // and the Call-shaped zero-field construction classified by the
  // frozen resolution). Every semantic coordinate is derived from the
  // actual source node + the frozen construction resolution + the
  // current Frame + the matching flow result. NO plan, NO caller
  // targetType/FieldId/staging/ValueInstance.
  //
  // Diagnostic ownership boundary: the FLOW layer owns the canonical
  // diagnostics for static construction failures (unsupported RHS
  // category, uninitialized source, Move authority); this layer never
  // re-emits them. The front-end resolution owns invalidity
  // diagnostics (surfaced once at the program level). This layer
  // records the execution outcome and applies the frozen deltas.
  // -----------------------------------------------------------------
  [[nodiscard]] Effect evaluateConstruction(const SourceSyntaxNode &node,
                                            bool demanded, bool reachable,
                                            Frame &frame) {
    Effect result;
    result.normalReachable = reachable;
    const auto *expr = constructions_ == nullptr
                           ? nullptr
                           : constructions_->findConstruction(&node);
    if (expr == nullptr || typeContext_ == nullptr) {
      // Defensive fail-closed: construction-aware production paths
      // always pass the resolution AND the type context.
      result.incomplete = true;
      return result;
    }

    SourceNominalConstructionExecution execution;
    execution.syntax = &node;
    execution.target = expr->target;
    execution.zeroFieldForm = expr->zeroFieldForm;
    // Evaluator-owned staging identity: the frame's own mint. Never
    // from source syntax, never from a caller.
    execution.staging = StagingId{frame.nextStaging++};

    if (!expr->valid) {
      // Front-end invalidity owns the canonical diagnostic (surfaced
      // once at the program level); the evaluator never starts.
      execution.supported = false;
      result.incomplete = true;
      frame.constructions.push_back(std::move(execution));
      return result;
    }

    execution.supported = true;
    const auto begun = beginAggregateConstruction(
        *typeContext_,
        semantics::SemanticType::nominal(expr->target->instance),
        execution.staging);
    if (!begun.has_value()) {
      execution.supported = false;
      result.incomplete = true;
      frame.constructions.push_back(std::move(execution));
      return result;
    }
    semantics::AggregateConstructionState state = *begun;

    bool failed = false;
    bool abstractConstruction = false;
    for (std::size_t i = 0; i < expr->clauses.size(); ++i) {
      const auto &clause = expr->clauses[i];
      SourceConstructionFieldExecution fieldExecution{clause.field,
                                                      clause.name};
      fieldExecution.phase = state.phase;
      const auto failField = [&](std::string message) {
        failed = true;
        execution.supported = false;
        fieldExecution.failure = std::move(message);
        execution.fields.push_back(std::move(fieldExecution));
      };

      if (clause.initializerIndex >= node.children.size()) {
        failField("malformed initializer shape");
        break;
      }
      const auto &rhs = *node.children[clause.initializerIndex];

      // EO-0: the ordinary evaluator runs the actual RHS exactly once. The
      // construction adapter below consumes that TypedValue and never
      // re-resolves or re-evaluates Identifier syntax.
      Effect rhsEffect = analyzeNode(rhs, true, reachable, frame);
      result.diverges = result.diverges || rhsEffect.diverges;
      result.incomplete = result.incomplete || rhsEffect.incomplete;
      result.breakTransfer = result.breakTransfer || rhsEffect.breakTransfer;
      result.continueTransfer =
          result.continueTransfer || rhsEffect.continueTransfer;
      if (!rhsEffect.normalReachable) {
        failField("initializer is not Initialized or did not produce an "
                  "ordinary value");
        break;
      }
      if (rhsEffect.normals.size() != 1) {
        failField("initializer must produce exactly one ordinary value");
        break;
      }
      const auto expected = authoritativeField(*typeContext_, state, i);
      if (!expected.has_value()) {
        failField("construction has no authoritative next field");
        break;
      }
      const TypedValue &rhsValue = rhsEffect.normals.front();
      if (rhsValue.type.kind != FunctionResultValueTypeKind::Mvm) {
        failField("non-value initializer cannot initialize a field");
        break;
      }
      if (*rhsValue.type.mvmType != expected->type) {
        failField("initializer type does not match the authoritative field "
                  "type");
        break;
      }

      abstractConstruction =
          abstractConstruction || rhsValue.abstractTemporary ||
          (rhsValue.sourceBinding.has_value() &&
           !rhsValue.sourceValue.has_value());
      if (abstractConstruction) {
        const bool copyAccepted =
            expected->semantics.assignmentMode == AssignmentMode::Copy &&
            (rhsValue.transfer == TransferKind::Copy ||
             rhsValue.transfer == TransferKind::Borrow);
        const bool moveAccepted =
            expected->semantics.assignmentMode == AssignmentMode::Move &&
            rhsValue.ownership == FunctionResultOwnership::Owned &&
            rhsValue.transfer == TransferKind::Move;
        if (!copyAccepted && !moveAccepted) {
          failField("initializer transfer does not match authoritative field "
                    "semantics");
          break;
        }
        if (rhsValue.sourceBinding.has_value() &&
            !rhsValue.sourceValue.has_value()) {
          const auto binding = *rhsValue.sourceBinding;
          const auto flowFact = flowFactBefore(rhs, binding, frame);
          if (!flowFact.has_value() ||
              flowFact->core.init != InitState::Initialized ||
              flowFact->core.type != expected->type ||
              flowFact->capabilityValidity != CallCapabilityValidity::Valid) {
            failField("flow-backed initializer lacks a valid current binding "
                      "fact");
            break;
          }
          if (moveAccepted &&
              flowFact->ownership != SourceOwnershipFlowState::Owned) {
            failField("Move initializer lacks current owned flow authority");
            break;
          }
          if (rhsValue.authorityWitness.expectedIdentity.has_value() ||
              (rhsValue.authorityWitness.kind ==
                   ArgumentAuthorityWitness::Kind::DirectSource &&
               rhsValue.authorityWitness.sourceBinding != binding)) {
            failField("flow-backed initializer authority witness is invalid");
            break;
          }
          fieldExecution.flowBacked = true;
          fieldExecution.sourceBinding = binding;
        } else if (rhsValue.abstractTemporary) {
          if (rhsValue.sourceBinding.has_value() ||
              rhsValue.sourceValue.has_value() ||
              rhsValue.ownership != FunctionResultOwnership::Owned ||
              rhsValue.authorityWitness.kind !=
                  ArgumentAuthorityWitness::Kind::EvaluationOwned) {
            failField("abstract temporary initializer authority is invalid");
            break;
          }
        } else if (!rhsValue.sourceValue.has_value()) {
          failField("initializer lacks concrete or flow-backed authority");
          break;
        }
        fieldExecution.supported = true;
        fieldExecution.mode = expected->semantics.assignmentMode;
        fieldExecution.sourceBinding = rhsValue.sourceBinding;
        fieldExecution.sourceValue = rhsValue.sourceValue;
        execution.fields.push_back(std::move(fieldExecution));
        continue;
      }

      std::optional<SourceBindingFlowFact> fused;
      std::optional<SourceRootProvenance> provenance;
      BindingId transferCarrier{1};
      Binding *runtime = nullptr;
      if (rhsValue.authorityWitness.kind ==
              ArgumentAuthorityWitness::Kind::DirectSource &&
          rhsValue.sourceBinding.has_value()) {
        const auto binding = *rhsValue.sourceBinding;
        runtime = findNamedBindingById(frame, binding);
        if (runtime == nullptr) {
          failField("exact direct source has no runtime frame entry");
          break;
        }
        const auto flowFact = flowFactBefore(rhs, binding, frame);
        const auto concrete = runtime->fact.identity.exactValue();
        if (!flowFact.has_value() ||
            flowFact->core.init != InitState::Initialized ||
            flowFact->core.type != runtime->fact.type ||
            !concrete.has_value() || rhsValue.sourceValue != concrete ||
            rhsValue.authorityWitness.expectedIdentity != concrete) {
          failField("exact direct-source authority is inconsistent");
          break;
        }
        bool inWorld = false;
        for (const auto &record : frame.values)
          if (record.value == *concrete && record.type == runtime->fact.type) {
            inWorld = true;
            break;
          }
        if (!inWorld) {
          failField("runtime current value is not in the authoritative world");
          break;
        }
        provenance =
            frame.functionSyntax == nullptr
                ? std::optional<SourceRootProvenance>{}
                : deriveProvenance(*frame.functionSyntax, *runtime,
                                   flowFact->ownership, frame);
        if (!provenance.has_value()) {
          failField("no provenance evidence for the source root");
          break;
        }
        SourceBindingFlowFact fusedFact = *flowFact;
        fusedFact.core.identity = IdentityState::exact(*concrete);
        fused = fusedFact;
        transferCarrier = binding;
      } else {
        std::optional<ValueInstanceId> exact;
        SourceOwnershipFlowState ownership;
        if (rhsValue.ownership == FunctionResultOwnership::Owned) {
          if (!rhsValue.sourceValue.has_value() ||
              !rhsValue.sourceBinding.has_value()) {
            failField("owned initializer lacks exact transfer identity");
            break;
          }
          exact = rhsValue.sourceValue;
          transferCarrier = *rhsValue.sourceBinding;
          ownership = SourceOwnershipFlowState::Owned;
          provenance = SourceRootProvenance{SourceLocalRootProvenance{}};
        } else {
          if (rhsValue.sourceValue.has_value()) {
            exact = rhsValue.sourceValue;
          } else if (rhsValue.relation.kind ==
                         FunctionResultRelationKind::SameValueInstanceAs &&
                     rhsValue.relation.source.has_value()) {
            exact = rhsValue.relation.source;
          } else {
            failField("borrowed view initializer has no exact result identity");
            break;
          }
          transferCarrier = newBinding(frame);
          ownership = SourceOwnershipFlowState::Borrowed;
          provenance = SourceRootProvenance{SourceCallerRetainedProvenance{
              semantics::AccessPermission::Read}};
        }
        bool inWorld = false;
        for (const auto &record : frame.values)
          if (record.value == *exact && record.type == expected->type) {
            inWorld = true;
            break;
          }
        if (!inWorld) {
          failField("initializer value is not in the authoritative world");
          break;
        }
        fused = SourceBindingFlowFact{
            DataflowBindingFact{transferCarrier, expected->type,
                                InitState::Initialized,
                                IdentityState::exact(*exact)},
            {}, rhs.span, ownership, IdentityState::unknown(),
            CallCapabilityValidity::Valid};
      }
      fieldExecution.sourceBinding = rhsValue.sourceBinding;
      fieldExecution.supported = true;

      const std::span<const semantics::ValueRecord> valuesView = frame.values;
      const std::span<const semantics::CleanupObligation> cleanupView =
          frame.cleanup;
      // Struct v0 Closure S1: the REAL Frame aggregate graph — nominal
      // field sources (nested aggregates) are ordinary published values
      // whose records live here; never an empty graph view.
      const std::span<const semantics::AggregateValueRecord> graphView =
          frame.aggregateGraph;
      const auto mint = [&]() { return newValue(frame); };
      const auto concrete = fused->core.identity.exactValue();
      if (!concrete.has_value()) {
        failField("fused initializer evidence has no exact value");
        break;
      }

      if (expected->semantics.assignmentMode == AssignmentMode::Copy) {
        tool::PerfDetail::Qv011OriginScope qv011Origin(
            tool::PerfDetail::Qv011Origin::constructionField);
        tool::PerfDetail::Qv011ResearchEligibilityScope qv011Research(
            typeContext_, frame.values.records().data(), frame.values.size(),
            frame.aggregateGraph.data(), frame.aggregateGraph.size());
        const auto validationPermit = aggregateWorldCopyPermit(frame);
        const auto kernelResult =
            dualj::source::detail::
                copyPrepareAndActivateNextAggregateFieldKernel(
                    *typeContext_, valuesView, cleanupView, graphView, state,
                    *fused, *provenance, mint, &validationPermit,
                    &frame.aggregateWorldOwner,
                    frame.aggregateWorldGeneration);
        if (!kernelResult.has_value()) {
          failField("frozen Copy kernel rejected the source under its "
                    "preconditions");
          break;
        }
        (void)beginAggregateWorldMutation(frame);
        frame.values.insert(frame.values.end(),
                            kernelResult->createdValues.begin(),
                            kernelResult->createdValues.end());
        // A nominal Copy child carries its own recursively fresh
        // aggregate graph and (for cleanup-requiring children, which v0
        // formation makes unreachable) its own obligations.
        for (const auto &record : kernelResult->createdRecords)
          frame.aggregateGraph.push_back(record);
        finishValidatedAggregateWorldDelta(frame);
        for (const auto &obligation :
             kernelResult->createdChildObligations)
          frame.aggregateChildCleanup.push_back(obligation);
        state = kernelResult->state;
        fieldExecution.activated = true;
        fieldExecution.mode = AssignmentMode::Copy;
        fieldExecution.sourceValue = *concrete;
        fieldExecution.child = kernelResult->child;
      } else {
        const auto kernelResult =
            dualj::source::detail::
                movePrepareAndActivateNextAggregateFieldKernel(
                    *typeContext_, valuesView, cleanupView, graphView, state,
                    *fused, *provenance);
        if (!kernelResult.has_value()) {
          failField("frozen Move kernel rejected the source under its "
                    "preconditions");
          break;
        }
        if (kernelResult->rehomedCleanup.has_value())
          for (auto &obligation : frame.cleanup)
            if (obligation.value == *concrete && obligation.active &&
                std::holds_alternative<BindingId>(obligation.carrier) &&
                std::get<BindingId>(obligation.carrier) == transferCarrier) {
              obligation = *kernelResult->rehomedCleanup;
              break;
            }
        // Only a NAMED source binding has a frame entry to update; an
        // evaluator-owned temporary's synthetic carrier is not a
        // binding and needs no transition record.
        if (runtime != nullptr) {
          runtime->fact = kernelResult->sourceAfter;
          runtime->diagnostic = kernelResult->sourceDiagnostic;
          runtime->lastMovedValue = *concrete;
        }
        state = kernelResult->state;
        fieldExecution.activated = true;
        fieldExecution.mode = AssignmentMode::Move;
        fieldExecution.sourceValue = *concrete;
        fieldExecution.child = kernelResult->child;
      }
      execution.fields.push_back(std::move(fieldExecution));
    }

    // Frozen failure path: reverse exactly-once cleanup of the
    // successful prefix; no partially complete aggregate becomes
    // source-visible, and NO parent artifact of any kind exists.
    const auto runFailureCleanup =
        [&](const semantics::AggregateConstructionState &failingState) {
          const auto failing = enterAggregateConstructionFailure(
              failingState,
              AggregateConstructionFailureKind::InvalidConstructionState);
          if (!failing.has_value())
            return;
          const auto cleaned = cleanupFailedAggregateConstruction(
              *typeContext_, frame.values, frame.cleanup,
              frame.aggregateChildCleanup, frame.aggregateGraph, *failing);
          if (!cleaned.has_value())
            return;
          for (const auto &retired : cleaned->retiredExternalCleanup)
            for (auto &obligation : frame.cleanup)
              if (obligation.value == retired.value)
                obligation.active = false;
          for (const auto &retired : cleaned->retiredChildObligations)
            for (auto &obligation : frame.aggregateChildCleanup)
              if (obligation.child == retired.child)
                obligation.active = false;
          execution.state = cleaned->state;
        };

    if (failed) {
      runFailureCleanup(state);
      result.incomplete = true;
      frame.constructions.push_back(std::move(execution));
      return result;
    }

    if (abstractConstruction) {
      // A concrete prefix may already have been activated before a later RHS
      // selected the flow-backed lane. Retire that construction-private
      // prefix exactly once; it cannot be published into an abstract parent.
      // RHS effects themselves are not rolled back or re-evaluated.
      if (!state.activations.empty()) {
        runFailureCleanup(state);
        execution.state.reset();
      }
      execution.flowBackedComplete = true;
      const auto targetType =
          semantics::SemanticType::nominal(expr->target->instance);
      const auto targetSemantics = typeContext_->typeSemantics(targetType);
      if (!targetSemantics.has_value()) {
        result.incomplete = true;
        frame.constructions.push_back(std::move(execution));
        return result;
      }
      if (reachable && demanded)
        result.normals.push_back(TypedValue{
            FunctionResultValueType::mvm(targetType),
            FunctionResultOwnership::Owned,
            FunctionResultRelation::semanticallyIndependent(), std::nullopt,
            targetSemantics->assignmentMode == AssignmentMode::Move
                ? TransferKind::Move
                : TransferKind::Copy,
            std::nullopt, std::nullopt, node.span,
            ArgumentAuthorityWitness::evaluationOwned(), true});
      frame.constructions.push_back(std::move(execution));
      return result;
    }

    execution.stagedComplete = true; // all activations applied

    // ----------------------------------------------------------------
    // FINALIZATION BARRIER -> CompleteUnpublished (5B.2-R).
    //
    // Only now, with every schema field active, may the parent
    // candidate be proposed (CF-R1 deferred parent identity). The
    // candidate is a finalization-local evaluator mint: not a
    // reservation, not a ValueInstance, not registry-visible, granting
    // no authority. No other value-producing operation can interleave
    // (serialized evaluator premise; the barrier below is one
    // synchronous sequence — candidate proposal, freshness, prospective
    // graph/state validation, and publication commit).
    // ----------------------------------------------------------------
    execution.finalization.reached = true;
    const auto candidate = newValue(frame);
    const auto proposal = dualj::source::proposeAggregateFinalization(
        *typeContext_, frame.values, frame.cleanup,
        frame.aggregateChildCleanup, frame.aggregateGraph, state, candidate);
    if (!proposal.has_value()) {
      // Finalization rejection: zero parent delta; the activated
      // fields are cleaned through the frozen failure path exactly
      // once. The candidate never became a ValueInstance.
      execution.finalization.phase = state.phase; // Constructing
      runFailureCleanup(state);
      result.incomplete = true;
      frame.constructions.push_back(std::move(execution));
      return result;
    }
    execution.finalization.completeUnpublished = true;
    execution.finalization.phase = proposal->state.phase;
    execution.finalization.parentCandidate = candidate;
    execution.finalization.prospectiveGraph =
        proposal->prospectiveGraph.record;

    // ----------------------------------------------------------------
    // ATOMIC PUBLICATION -> Published (5B.2-R). One all-or-none delta:
    // parent ValueRecord + AggregateValueRecord + re-anchored child
    // obligations + (iff the authoritative TypeSemantics requires
    // cleanup) exactly one parent external CleanupObligation carried by
    // the evaluator-owned synthetic non-lexical BindingId — never the
    // construction StagingId. Parent V is born exactly here.
    // ----------------------------------------------------------------
    const auto temporaryCarrier = newBinding(frame);
    const auto delta = dualj::source::publishAggregateConstruction(
        *typeContext_, frame.values, frame.cleanup,
        frame.aggregateChildCleanup, frame.aggregateGraph, *proposal,
        temporaryCarrier, frame.scope);
    if (!delta.has_value()) {
      runFailureCleanup(state);
      result.incomplete = true;
      frame.constructions.push_back(std::move(execution));
      return result;
    }

    // Apply the publication delta as ONE block — no observer may see
    // the parent record without the graph, the graph without the
    // record, duplicated child cleanup authority, parent cleanup
    // without the published parent, or a half-applied graph.
    (void)beginAggregateWorldMutation(frame);
    frame.values.push_back(delta->parentRecord);
    frame.aggregateGraph.push_back(delta->graphRecord);
    finishValidatedAggregateWorldDelta(frame);
    for (const auto &obligation : delta->childObligations)
      frame.aggregateChildCleanup.push_back(obligation);
    for (const auto &retired : delta->retiredStagingObligations)
      for (auto &obligation : frame.cleanup)
        if (obligation.value == retired.value && obligation.active &&
            std::holds_alternative<StagingId>(obligation.carrier) &&
            std::get<StagingId>(obligation.carrier) == execution.staging)
          obligation.active = false;
    if (delta->parentExternalCleanup.has_value())
      frame.cleanup.push_back(*delta->parentExternalCleanup);
    frame.provenance.push_back(
        ValueLifetimeProvenance::localRoot(candidate));

    state = delta->state; // Published
    execution.state = state;
    execution.publication.published = true;
    execution.publication.parentValue = candidate;
    execution.publication.temporaryCarrier = temporaryCarrier;
    execution.publication.parentCleanupObligationCreated =
        delta->parentExternalCleanup.has_value();

    const auto targetSemantics =
        typeContext_->typeSemantics(state.targetType);
    if (!targetSemantics.has_value()) {
      // Unreachable (publication derived the same semantics); fail
      // closed rather than guess a result lane.
      result.incomplete = true;
      frame.constructions.push_back(std::move(execution));
      return result;
    }
    // The ordinary published DualJ expression value: nominal
    // SemanticType, Owned, exact sourceValue = parent V, carried by the
    // destinationless synthetic temporary adapter. TypedValue is not
    // registry state; it is the ordinary consumer-facing result.
    const TypedValue published{
        FunctionResultValueType::mvm(state.targetType),
        FunctionResultOwnership::Owned,
        FunctionResultRelation::semanticallyIndependent(),
        std::nullopt,
        targetSemantics->assignmentMode == AssignmentMode::Move
            ? TransferKind::Move
            : TransferKind::Copy,
        temporaryCarrier,
        candidate,
        node.span};

    if (reachable && demanded) {
      result.normals.push_back(published);
    } else {
      // An unconsumed construction temporary: its lifetime ends at
      // this full-expression/discard boundary. Discharge the whole
      // aggregate exactly once through the frozen retirement kernel
      // (external obligation iff required + subtree child
      // obligations). Cleanup-free values create and discharge
      // nothing; no fake no-op responsibility is invented.
      const auto retirement = dualj::source::retireAggregateCleanup(
          *typeContext_, frame.values, frame.cleanup,
          frame.aggregateChildCleanup, frame.aggregateGraph, candidate,
          temporaryCarrier);
      if (!retirement.has_value()) {
        result.incomplete = true;
        frame.constructions.push_back(std::move(execution));
        return result;
      }
      if (retirement->retiredExternalCleanup.has_value())
        for (auto &obligation : frame.cleanup)
          if (obligation.value == candidate)
            obligation.active = false;
      for (const auto &retired : retirement->retiredChildObligations)
        for (auto &obligation : frame.aggregateChildCleanup)
          if (obligation.child == retired.child)
            obligation.active = false;
    }
    frame.constructions.push_back(std::move(execution));
    return result;
  }

private:
  void analyzeFunction(const SourceSyntaxNode &function) {
    if (tool::PerfDetail::enabled())
      ++tool::PerfDetail::resultFunctionCalls;
    tool::PerfDetail::countPass(tool::PerfDetail::analysisFunctionRunsContract,
                                tool::PerfDetail::analysisFunctionRunsProduction,
                                tool::PerfDetail::analysisFunctionRunsOther, 1);
    // F7-4R1: per-function wall time, emitted per pass for the
    // dual-analysis distribution comparison. Manual snapshots (not the
    // RAII Timer) because the emission happens before this scope ends.
    const auto functionStart =
        tool::PerfDetail::enabled()
            ? std::optional{std::chrono::steady_clock::now()}
            : std::nullopt;
    const auto nodesBefore = tool::PerfDetail::resultNodeVisits;
    const auto outputIndex = functions_.size();
    functions_.emplace_back();

    Frame frame;
    bool signatureComplete = false;
    {
      tool::PerfDetail::PassTimer timer(
          tool::PerfDetail::resultPrepareContractNs,
          tool::PerfDetail::resultPrepareProductionNs,
          tool::PerfDetail::resultPrepareOtherNs);
      signatureComplete = prepareFrame(function, frame);
    }

    Effect body;
    {
      tool::PerfDetail::PassTimer timer(
          tool::PerfDetail::resultBodyContractNs,
          tool::PerfDetail::resultBodyProductionNs,
          tool::PerfDetail::resultBodyOtherNs);
      if (!function.children.empty())
        body = analyzeNode(*function.children.front(), true, true, frame);
      else
        body.incomplete = true;
      if (frame.flow != nullptr &&
          (frame.flow->completeness == SourceFlowCompleteness::Unavailable ||
           frame.flow->completeness == SourceFlowCompleteness::Incomplete))
        body.incomplete = true;
    }

    {
      tool::PerfDetail::PassTimer timer(
          tool::PerfDetail::resultExitAggregationContractNs,
          tool::PerfDetail::resultExitAggregationProductionNs,
          tool::PerfDetail::resultExitAggregationOtherNs);
      if (body.unresolved.has_value()) {
        for (const auto &source : body.unresolved->alternatives) {
          bool targetFound = false;
          for (const auto &target : frame.resultAlternatives)
            if (target.payloadType == source.payloadType &&
                target.role == source.role) {
              targetFound = true;
              break;
            }
          if (!targetFound) {
            addDiagnostic(
                frame, SourceDiagnosticKind::DirectResultForwardingMismatch,
                body.unresolved->span,
                "tail direct forwarding requires exact canonical payload and role targets");
            body.incomplete = true;
            continue;
          }
          auto payload = materializeAlternativePayload(
              frame, source.payloadType, body.unresolved->span);
          if (!payload.has_value()) {
            body.incomplete = true;
            continue;
          }
          auto observation =
              adaptResult(*payload, SourceResultOrigin::NormalTail, frame);
          if (!observation.has_value()) {
            body.incomplete = true;
            continue;
          }
          observation->role = source.role;
          body.exits.push_back(std::move(*observation));
        }
        body.normals.clear();
      }

      for (const auto &value : body.normals) {
        const auto observation =
            adaptProducedResult(value, SourceResultOrigin::NormalTail, frame);
        if (observation.has_value())
          body.exits.push_back(*observation);
        else
          body.incomplete = true;
      }
      if (body.diverges) {
        body.exits.push_back(SourceResultObservation{
            SourceResultOrigin::ProvenDivergence, function.span,
            FunctionResultExitObservation::diverges(),
            SourceResultObservation::CarrierKind::None,
            SourceResultObservation::CarrierTransfer::None, std::nullopt,
            std::nullopt});
      }
    }

    if (body.discipline.usesExplicitReturn &&
        body.discipline.usesExplicitDiscard) {
      addDiagnostic(
          frame, SourceDiagnosticKind::MixedExplicitReturnDiscard,
          function.span,
          "one callable frame cannot use explicit return and discard");
    }

    FunctionExitCoverage coverage = FunctionExitCoverage::Incomplete;
    std::optional<FunctionResultEvidence> evidence;
    std::optional<FunctionResultExpectationCheck> check;
    {
      tool::PerfDetail::PassTimer timer(
          tool::PerfDetail::resultEvidenceContractNs,
          tool::PerfDetail::resultEvidenceProductionNs,
          tool::PerfDetail::resultEvidenceOtherNs);
      coverage = syntaxComplete_ && signatureComplete && !body.incomplete
                     ? FunctionExitCoverage::Complete
                     : FunctionExitCoverage::Incomplete;
      std::vector<FunctionResultExitObservation> exitObservations;
      exitObservations.reserve(body.exits.size());
      for (const auto &observation : body.exits)
        exitObservations.push_back(observation.exitObservation);
      evidence =
          analyzeFunctionResultExitObservations(exitObservations, coverage);
      const bool alternativeContract =
          frame.resultAlternatives.size() != 1 ||
          (!frame.resultAlternatives.empty() &&
           frame.resultAlternatives.front().role ==
               FunctionResultAlternativeRole::Error);
      if (evidence.has_value() && !alternativeContract)
        check = checkFunctionResultExpectation(frame.expectation,
                                               evidence->completion);
      if (!alternativeContract)
        diagnoseExpectation(check, frame.expectation, body.exits, frame);

      // TD-04 closure: when the parse is incomplete the syntax stream already
      // owns every user-facing primary; a coverage-derived diagnostic here
      // would be a causally downstream cascade. Likewise a frame that already
      // carries its own primary needs no completeness summary.
      if (coverage == FunctionExitCoverage::Incomplete && syntaxComplete_ &&
          frame.diagnostics.empty())
        addDiagnostic(frame, SourceDiagnosticKind::AnalysisIncomplete,
                      function.span, "source result coverage is incomplete");
    }

    std::vector<SourceBindingStateSnapshot> finalBindings;
    {
      tool::PerfDetail::PassTimer timer(
          tool::PerfDetail::resultSnapshotContractNs,
          tool::PerfDetail::resultSnapshotProductionNs,
          tool::PerfDetail::resultSnapshotOtherNs);
      finalBindings = frame.abstractFlowMode ? snapshotAbstractBindings(frame)
                                            : snapshotBindings(frame);
    }
    std::size_t activeCleanupCount = 0;
    std::size_t retiredCleanupCount = 0;
    for (const auto &obligation : frame.cleanup) {
      if (obligation.active)
        ++activeCleanupCount;
      else
        ++retiredCleanupCount;
    }

    {
      tool::PerfDetail::PassTimer timer(
          tool::PerfDetail::resultAssemblyContractNs,
          tool::PerfDetail::resultAssemblyProductionNs,
          tool::PerfDetail::resultAssemblyOtherNs);
      functions_[outputIndex] =
          SourceFunctionResultAnalysis{function.text,
                                     function.span,
                                     body.discipline,
                                     frame.expectation,
                                     coverage,
                                     std::move(body.exits),
                                     std::move(evidence),
                                     std::move(check),
                                     std::move(frame.diagnostics),
                                     std::move(finalBindings),
                                     std::move(frame.constructions),
                                     std::move(frame.aggregateGraph),
                                     std::move(frame.aggregateChildCleanup),
                                     std::move(frame.cleanup),
                                     activeCleanupCount,
                                     retiredCleanupCount,
                                     frame.values.size(),
                                     std::move(frame.provenance),
                                       std::move(frame.callEffects)};
    }
    if (tool::PerfDetail::enabled()) {
      tool::PerfDetail::emitFunction(
          "result", frame.lexicalCallable.value(), "nodes",
          tool::PerfDetail::resultNodeVisits - nodesBefore);
      // F7-4R1: per-function time, tagged by analysis pass.
      std::string_view component = "result_ns";
      switch (tool::PerfDetail::currentAnalysisPass) {
      case tool::PerfDetail::AnalysisPass::contractFormation:
        component = "result_ns_contract";
        break;
      case tool::PerfDetail::AnalysisPass::resultProduction:
        component = "result_ns_production";
        break;
      case tool::PerfDetail::AnalysisPass::none:
        break;
      }
      tool::PerfDetail::emitFunction(component, frame.lexicalCallable.value(),
                                     "ns",
                                     functionStart.has_value()
                                         ? static_cast<std::uint64_t>(
                                               std::chrono::duration_cast<
                                                   std::chrono::nanoseconds>(
                                                   std::chrono::
                                                       steady_clock::now() -
                                                   *functionStart)
                                                   .count())
                                         : 0);
    }
  }

  void diagnoseExpectation(
      const std::optional<FunctionResultExpectationCheck> &check,
      const FunctionResultExpectation &expectation,
      const std::vector<SourceResultObservation> &observations, Frame &frame) {
    if (!check.has_value())
      return;
    auto span = frame.span;
    std::optional<SourceResultOrigin> resultOrigin;
    if (expectation.valueType.has_value()) {
      for (const auto &observation : observations) {
        if (observation.exitObservation.completion.valueType.has_value() &&
            observation.exitObservation.completion.valueType !=
                expectation.valueType) {
          span = observation.span;
          resultOrigin = observation.origin;
          break;
        }
      }
    } else if (observations.size() > 1) {
      span = observations[1].span;
      resultOrigin = observations[1].origin;
    }
    switch (check->kind) {
    case FunctionResultExpectationCheckKind::InferredTypeConflict:
      addDiagnostic(frame, SourceDiagnosticKind::ResultTypeConflict, span,
                    "function result paths have incompatible exact types",
                    resultOrigin);
      break;
    case FunctionResultExpectationCheckKind::ExplicitTypeMismatch:
      addDiagnostic(frame, SourceDiagnosticKind::ExplicitResultTypeMismatch,
                    span,
                    "source result does not match the explicit result type",
                    resultOrigin);
      break;
    case FunctionResultExpectationCheckKind::InferenceUnavailableAllDiverging:
      addDiagnostic(
          frame, SourceDiagnosticKind::InferenceUnavailableAllDiverging, span,
          "an all-diverging body cannot infer a value result type");
      break;
    case FunctionResultExpectationCheckKind::Incomplete:
    case FunctionResultExpectationCheckKind::Satisfied:
      break;
    }
  }

  [[nodiscard]] std::optional<SourceResultObservation>
  adaptProducedResult(const TypedValue &value, SourceResultOrigin origin,
                      Frame &frame) {
    // Preserve the frozen legacy single-result diagnostic and formation path.
    // A singleton NORMAL contract is not a result-alternatives protocol.
    if (frame.resultAlternatives.size() == 1 &&
        frame.resultAlternatives.front().role ==
            FunctionResultAlternativeRole::Normal)
      return adaptResult(value, origin, frame);
    const FunctionResultAlternative *selected = nullptr;
    for (const auto &alternative : frame.resultAlternatives)
      if (alternative.payloadType == value.type) {
        selected = &alternative;
        break;
      }
    if (selected == nullptr) {
      addDiagnostic(frame, SourceDiagnosticKind::ResultAlternativeTypeMismatch,
                    value.span,
                    "ordinary result payload matches no declared result alternative",
                    origin);
      return std::nullopt;
    }
    auto observation = adaptResult(value, origin, frame);
    if (observation.has_value())
      observation->role = selected->role;
    return observation;
  }

  [[nodiscard]] std::optional<SourceResultObservation>
  adaptResult(const TypedValue &value, SourceResultOrigin origin,
              Frame &frame) {
    auto make = [&](FunctionResultOwnership ownership,
                    FunctionResultRelation relation,
                    std::optional<ValueInstanceId> lifetime) {
      const auto exitObservation = origin == SourceResultOrigin::NormalTail
                               ? FunctionResultExitObservation::normalTail(
                                     value.type, ownership, relation, lifetime)
                               : FunctionResultExitObservation::explicitReturn(
                                     value.type, ownership, relation, lifetime);
      return SourceResultObservation{
          origin,
          value.span,
          exitObservation,
          SourceResultObservation::CarrierKind::None,
          SourceResultObservation::CarrierTransfer::None,
          std::nullopt,
          std::nullopt};
    };

    if (value.transfer == TransferKind::Unit)
      return make(FunctionResultOwnership::Owned,
                  FunctionResultRelation::semanticallyIndependent(),
                  std::nullopt);

    if (value.transfer == TransferKind::Borrow) {
      if (!value.lifetimeSource.has_value()) {
        addDiagnostic(
            frame, SourceDiagnosticKind::BorrowedResultLifetimeUnknown,
            value.span, "borrowed result has no established lifetime root");
        return std::nullopt;
      }
      const FunctionSignatureSemanticView signature{frame.parameters,
                                                    frame.expectation};
      const auto outcome = resolveBorrowedResultLifetime(
          frame.provenance, *value.lifetimeSource, signature);
      if (!outcome.has_value()) {
        addDiagnostic(frame, SourceDiagnosticKind::ResultTransferUnavailable,
                      value.span,
                      "borrowed result lifetime authority rejected input");
        return std::nullopt;
      }
      switch (outcome->kind) {
      case BorrowedResultLifetimeOutcomeKind::InvalidLocalSource:
        addDiagnostic(frame, SourceDiagnosticKind::InvalidBorrowedResultEscape,
                      value.span,
                      "borrowed result cannot escape local storage");
        return std::nullopt;
      case BorrowedResultLifetimeOutcomeKind::ConsumedParameterSource:
        addDiagnostic(
            frame, SourceDiagnosticKind::ConsumedParameterBorrowedResult,
            value.span,
            "borrowed result cannot escape a consumed parameter root");
        return std::nullopt;
      case BorrowedResultLifetimeOutcomeKind::UnknownIncomplete:
        addDiagnostic(frame,
                      SourceDiagnosticKind::BorrowedResultLifetimeUnknown,
                      value.span, "borrowed result lifetime is incomplete");
        return std::nullopt;
      case BorrowedResultLifetimeOutcomeKind::CallerRetainedParameter:
        return make(FunctionResultOwnership::Borrowed, value.relation,
                    value.lifetimeSource);
      }
    }

    if (value.transfer == TransferKind::Unknown) {
      addDiagnostic(
          frame, SourceDiagnosticKind::ResultTransferUnavailable, value.span,
          "path-dependent ownership cannot authorize result transfer");
      return std::nullopt;
    }

    if (value.abstractTemporary) {
      // SourceControlFlowAnalysis proved this destinationless construction
      // temporary and its transfer law on the actual structured edge. It has
      // no lexical carrier and deliberately no representative concrete
      // identity; contract evidence records the transfer without inventing
      // either one.
      if (value.type.kind != FunctionResultValueTypeKind::Mvm ||
          !value.type.mvmType->isNominal() ||
          value.ownership != FunctionResultOwnership::Owned ||
          value.sourceBinding.has_value() || value.sourceValue.has_value() ||
          (value.transfer != TransferKind::Copy &&
           value.transfer != TransferKind::Move) ||
          value.authorityWitness.kind !=
              ArgumentAuthorityWitness::Kind::EvaluationOwned) {
        addDiagnostic(frame, SourceDiagnosticKind::ResultTransferUnavailable,
                      value.span,
                      "abstract construction result authority is invalid");
        return std::nullopt;
      }
      auto observation =
          make(FunctionResultOwnership::Owned,
               FunctionResultRelation::semanticallyIndependent(),
               std::nullopt);
      observation.carrierTransfer =
          value.transfer == TransferKind::Copy
              ? SourceResultObservation::CarrierTransfer::Copy
              : SourceResultObservation::CarrierTransfer::Move;
      return observation;
    }

    if (value.sourceBinding.has_value() && !value.sourceValue.has_value() &&
        value.type.kind == FunctionResultValueTypeKind::Mvm) {
      // SourceControlFlowAnalysis proved definite availability, while the
      // current runtime value is predecessor-dependent. Stage the current
      // binding value on the actual edge. The Step-230 observation records an
      // owned result independent of caller inputs; the source carrier below
      // preserves Move identity without inventing a merged ValueInstanceId.
      auto observation =
          make(FunctionResultOwnership::Owned,
               FunctionResultRelation::semanticallyIndependent(), std::nullopt);
      observation.carrierKind =
          SourceResultObservation::CarrierKind::CurrentBinding;
      observation.carrierTransfer =
          value.transfer == TransferKind::Copy
              ? SourceResultObservation::CarrierTransfer::Copy
              : SourceResultObservation::CarrierTransfer::Move;
      observation.currentBinding = value.sourceBinding;
      return observation;
    }

    if (!value.sourceBinding.has_value() || !value.sourceValue.has_value() ||
        value.type.kind != FunctionResultValueTypeKind::Mvm) {
      addDiagnostic(frame, SourceDiagnosticKind::ResultTransferUnavailable,
                    value.span, "owned result lacks source transfer authority");
      return std::nullopt;
    }
    const auto mode = value.transfer == TransferKind::Copy
                          ? FunctionResultTransferMode::Copy
                          : FunctionResultTransferMode::Move;
    const auto fresh = mode == FunctionResultTransferMode::Copy
                           ? std::optional<ValueInstanceId>{newValue(frame)}
                           : std::nullopt;
    const BindingFact source{*value.sourceBinding, *value.type.mvmType,
                             InitState::Initialized,
                             IdentityState::exact(*value.sourceValue)};
    if (value.type.mvmType->isNominal()) {
      // Phase 5B.2-R: the narrow nominal-acceptance bridge into the
      // existing Step-230 result-staging/lifetime authority. The
      // published nominal TypedValue enters the SAME observation law
      // (normalTail/explicitReturn + expectation check); only the
      // concrete staging adapter is nominal-aware, because
      // stageOwnedFunctionResult is builtin-only. Step 230 is not
      // redesigned: Move keeps the exact parent V and rehomes its
      // external obligation to a dedicated result StagingId (the frozen
      // CalleeStaging shape); Copy mints a fresh aggregate through the
      // frozen whole-aggregate Copy.
      if (typeContext_ == nullptr) {
        addDiagnostic(frame, SourceDiagnosticKind::ResultTransferUnavailable,
                      value.span, "nominal result lacks a type authority");
        return std::nullopt;
      }
      const auto nominalSemantics =
          typeContext_->typeSemantics(*value.type.mvmType);
      if (!nominalSemantics.has_value()) {
        addDiagnostic(frame, SourceDiagnosticKind::ResultTransferUnavailable,
                      value.span,
                      "nominal result type semantics are unavailable");
        return std::nullopt;
      }
      if (mode == FunctionResultTransferMode::Copy) {
        if (nominalSemantics->requiresCleanup) {
          addDiagnostic(
              frame, SourceDiagnosticKind::ResultTransferUnavailable,
              value.span, "cleanup-requiring Copy nominal result is deferred");
          return std::nullopt;
        }
        const auto freshParent = newValue(frame);
        tool::PerfDetail::Qv011OriginScope qv011Origin(
            tool::PerfDetail::Qv011Origin::resultReturn);
        tool::PerfDetail::Qv011ResearchEligibilityScope qv011Research(
            typeContext_, frame.values.records().data(), frame.values.size(),
            frame.aggregateGraph.data(), frame.aggregateGraph.size());
        const auto validationPermit = aggregateWorldCopyPermit(frame);
        const auto copied =
            dualj::source::aggregate_world_validation_detail::
                copyAggregateValueWithValidationPermit(
            *typeContext_, frame.values, frame.aggregateGraph,
            *value.sourceValue, freshParent, validationPermit,
            &frame.aggregateWorldOwner, frame.aggregateWorldGeneration,
            [&]() { return newValue(frame); });
        if (!copied.has_value()) {
          addDiagnostic(
              frame, SourceDiagnosticKind::ResultTransferUnavailable,
              value.span, "whole-aggregate Copy result rejected state");
          return std::nullopt;
        }
        (void)beginAggregateWorldMutation(frame);
        frame.values.insert(frame.values.end(),
                            copied->createdValues.begin(),
                            copied->createdValues.end());
        for (const auto &record : copied->records)
          frame.aggregateGraph.push_back(record);
        finishValidatedAggregateWorldDelta(frame);
        appendCopiedAggregateProvenance(frame, copied->records);
        for (const auto &obligation : copied->childObligations)
          frame.aggregateChildCleanup.push_back(obligation);
        auto observation =
            make(FunctionResultOwnership::Owned,
                 FunctionResultRelation::semanticallyIndependent(),
                 std::nullopt);
        observation.carrierKind =
            SourceResultObservation::CarrierKind::ConcreteValue;
        observation.carrierTransfer =
            SourceResultObservation::CarrierTransfer::Copy;
        observation.concreteValue = freshParent;
        return observation;
      }
      // Move: the exact parent V crosses the boundary as itself. The
      // temporary's external obligation (iff required) rehomes from the
      // synthetic carrier to a dedicated result StagingId; the source
      // adapter is no longer an active owner afterwards.
      if (nominalSemantics->requiresCleanup) {
        bool authorityFound = false;
        for (auto &obligation : frame.cleanup) {
          if (obligation.value != *value.sourceValue)
            continue;
          if (!obligation.active || obligation.scope != frame.scope ||
              !std::holds_alternative<BindingId>(obligation.carrier) ||
              std::get<BindingId>(obligation.carrier) !=
                  *value.sourceBinding) {
            addDiagnostic(
                frame, SourceDiagnosticKind::ResultTransferUnavailable,
                value.span,
                "nominal result lacks active temporary cleanup authority");
            return std::nullopt;
          }
          obligation.carrier = newStaging(frame);
          authorityFound = true;
          break;
        }
        if (!authorityFound) {
          addDiagnostic(
              frame, SourceDiagnosticKind::ResultTransferUnavailable,
              value.span,
              "nominal result has no active external cleanup authority");
          return std::nullopt;
        }
      } else {
        for (const auto &obligation : frame.cleanup)
          if (obligation.value == *value.sourceValue) {
            addDiagnostic(
                frame, SourceDiagnosticKind::ResultTransferUnavailable,
                value.span,
                "cleanup-free nominal result carries a fake obligation");
            return std::nullopt;
          }
      }
      auto observation =
          make(FunctionResultOwnership::Owned,
               FunctionResultRelation::sameValueInstanceAs(
                   *value.sourceValue),
               std::nullopt);
      observation.carrierKind =
          SourceResultObservation::CarrierKind::ConcreteValue;
      observation.carrierTransfer =
          SourceResultObservation::CarrierTransfer::Move;
      observation.concreteValue = *value.sourceValue;
      return observation;
    }
    const auto staged =
        stageOwnedFunctionResult(frame.values, frame.cleanup, source, mode,
                                 newStaging(frame), frame.scope, fresh);
    if (!staged.has_value()) {
      addDiagnostic(frame, SourceDiagnosticKind::ResultTransferUnavailable,
                    value.span,
                    "frozen owned-result staging rejected transfer");
      return std::nullopt;
    }
    if (mode == FunctionResultTransferMode::Copy) {
      auto observation =
          make(FunctionResultOwnership::Owned,
               FunctionResultRelation::semanticallyIndependent(), std::nullopt);
      observation.carrierKind =
          SourceResultObservation::CarrierKind::ConcreteValue;
      observation.carrierTransfer =
          SourceResultObservation::CarrierTransfer::Copy;
      observation.concreteValue = staged->resultValue;
      return observation;
    }
    auto observation =
        make(FunctionResultOwnership::Owned,
             FunctionResultRelation::sameValueInstanceAs(staged->resultValue),
             std::nullopt);
    observation.carrierKind =
        SourceResultObservation::CarrierKind::ConcreteValue;
    observation.carrierTransfer =
        SourceResultObservation::CarrierTransfer::Move;
    observation.concreteValue = staged->resultValue;
    return observation;
  }

  [[nodiscard]] Effect analyzeNode(const SourceSyntaxNode &node, bool demanded,
                                   bool reachable, Frame &frame) {
    if (tool::PerfDetail::enabled())
      ++tool::PerfDetail::resultNodeVisits;
    // F7-4R1: per-pass node-kind evidence (pass-routed; no-op when
    // disabled).
    tool::PerfDetail::countNodeKind(static_cast<std::size_t>(node.kind));
    switch (node.kind) {
    case SourceSyntaxKind::Sequence:
      return analyzeSequence(node, demanded, reachable, frame);
    case SourceSyntaxKind::Function: {
      analyzeFunctionOrPromote(node);
      Effect effect;
      effect.normalReachable = reachable;
      if (reachable && demanded)
        effect.normals.push_back(unitValue(node.span));
      return effect;
    }
    case SourceSyntaxKind::If:
      return analyzeIf(node, demanded, reachable, frame);
    case SourceSyntaxKind::Return:
      return analyzeReturn(node, reachable, frame);
    case SourceSyntaxKind::Discard:
      return analyzeDiscard(node, demanded, reachable, frame);
    case SourceSyntaxKind::Try:
      return analyzeTry(node, demanded, reachable, frame);
    case SourceSyntaxKind::ResultHandler:
      return analyzeResultHandler(node, demanded, reachable, frame);
    case SourceSyntaxKind::ResultCase: {
      Effect effect;
      effect.incomplete = true;
      return effect;
    }
    case SourceSyntaxKind::Assignment:
      if (node.quantityOccurrence.has_value() &&
          node.quantityOccurrence->useKind !=
              MathematicalSymbolUseKind::Variable)
        return analyzeQuantityReferenceAssignment(node, demanded, reachable,
                                                  frame);
      return analyzeAssignment(node, demanded, reachable, frame);
    case SourceSyntaxKind::VariableDeclaration:
      return analyzeVariableDeclaration(node, demanded, reachable, frame);
    case SourceSyntaxKind::ExactClassDeclaration:
      return analyzeExactClassDeclaration(node, demanded, reachable, frame);
    case SourceSyntaxKind::TypeObservation:
    case SourceSyntaxKind::TypePredicate:
      return analyzeTypeObservation(node, demanded, reachable, frame);
    case SourceSyntaxKind::CompoundAssignment:
      return analyzeCompoundAssignment(node, demanded, reachable, frame);
    case SourceSyntaxKind::IncrementStatement:
      return analyzeIncrementStatement(node, demanded, reachable, frame);
    case SourceSyntaxKind::For:
    case SourceSyntaxKind::While:
      return analyzeLoop(node, demanded, reachable, frame);
    case SourceSyntaxKind::Break:
    case SourceSyntaxKind::Continue:
      return analyzeLoopTransfer(node, reachable, frame);
    case SourceSyntaxKind::IntegerLiteral:
      if (!reachable)
        return Effect{};
      return valueEffect(
          registerOwnedValue(frame,
                             FunctionResultValueType::mvm(MvmTypeKind::Int64),
                             node.span, TransferKind::Copy),
          demanded, reachable);
    case SourceSyntaxKind::FloatLiteral:
      if (!reachable)
        return Effect{};
      return valueEffect(
          registerOwnedValue(frame,
                             FunctionResultValueType::mvm(MvmTypeKind::Float64),
                             node.span, TransferKind::Copy),
          demanded, reachable);
    case SourceSyntaxKind::BoolLiteral:
      if (!reachable)
        return Effect{};
      return valueEffect(
          registerOwnedValue(frame,
                             FunctionResultValueType::mvm(MvmTypeKind::Bool),
                             node.span, TransferKind::Copy),
          demanded, reachable);
    // String v0: every literal evaluation produces a FRESH owned String
    // value (no interning in 0.0.1). The payload bytes were already
    // decoded and UTF-8-validated by the lexer; this layer owns the
    // value identity only.
    case SourceSyntaxKind::StringLiteral:
      if (!reachable)
        return Effect{};
      return valueEffect(
          registerOwnedValue(frame,
                             FunctionResultValueType::mvm(
                                 MvmTypeKind::String),
                             node.span, TransferKind::Copy),
          demanded, reachable);
    // N2 Gate C: interpolated String.
    case SourceSyntaxKind::InterpolatedString:
      return analyzeInterpolation(node, demanded, reachable, frame);
    case SourceSyntaxKind::UnitLiteral:
      return valueEffect(unitValue(node.span), demanded, reachable);
    case SourceSyntaxKind::Identifier:
    case SourceSyntaxKind::MathematicalVariable:
      return analyzeIdentifier(node, demanded, reachable, frame);
    case SourceSyntaxKind::MathematicalElementReference:
    case SourceSyntaxKind::MathematicalIterationReference:
      return analyzeQuantityReference(node, demanded, reachable, frame);
    case SourceSyntaxKind::Call:
      return analyzeCall(node, demanded, reachable, frame);
    case SourceSyntaxKind::Unary:
      return analyzeUnary(node, demanded, reachable, frame);
    case SourceSyntaxKind::Binary:
      return analyzeBinary(node, demanded, reachable, frame);
    // Phase 5B.2: the real construction evaluator (explicit
    // NominalConstruction AST form).
    case SourceSyntaxKind::NominalConstruction:
      return evaluateConstruction(node, demanded, reachable, frame);
    // Struct v0 Closure S2: logical field projection (one Binding-root
    // Place, one terminal extraction; no intermediate evaluation).
    case SourceSyntaxKind::FieldAccess:
      return analyzeFieldAccess(node, demanded, reachable, frame);
    case SourceSyntaxKind::StructDeclaration:
    case SourceSyntaxKind::Error: {
      Effect effect;
      effect.incomplete = true;
      return effect;
    }
    }
    Effect effect;
    effect.incomplete = true;
    return effect;
  }

  [[nodiscard]] Effect valueEffect(TypedValue value, bool demanded,
                                   bool reachable) {
    Effect effect;
    effect.normalReachable = reachable;
    if (reachable && demanded)
      effect.normals.push_back(std::move(value));
    return effect;
  }

  [[nodiscard]] Effect analyzeSequence(const SourceSyntaxNode &node,
                                       bool demanded, bool reachable,
                                       Frame &frame) {
    if (node.children.empty())
      return valueEffect(unitValue(node.span), demanded, reachable);
    Effect result;
    bool continuation = reachable;
    for (std::size_t i = 0; i < node.children.size(); ++i) {
      const bool final = i + 1 == node.children.size();
      auto item = analyzeNode(*node.children[i], final && demanded,
                              continuation, frame);
      const bool next = continuation && item.normalReachable;
      if (final && next && demanded) {
        result.normals = std::move(item.normals);
        result.unresolved = std::move(item.unresolved);
      }
      mergeAbrupt(result, std::move(item));
      continuation = next;
    }
    result.normalReachable = continuation;
    return result;
  }

  [[nodiscard]] Effect analyzeIf(const SourceSyntaxNode &node, bool demanded,
                                 bool reachable, Frame &frame) {
    auto condition = analyzeNode(*node.children[0], true, reachable, frame);
    bool conditionValid = requireUniformType(
        condition.normals, FunctionResultValueType::mvm(MvmTypeKind::Bool),
        node.children[0]->span, frame);
    Effect result;
    mergeAbrupt(result, std::move(condition));
    const bool branchReachable = reachable && conditionValid;
    const bool thenReachable =
        branchReachable &&
        flowReachableBefore(*node.children[1], frame, branchReachable);
    Effect thenEffect;
    if (thenReachable) {
      ++frame.structuredControlDepth;
      thenEffect = analyzeNode(*node.children[1], demanded, true, frame);
      --frame.structuredControlDepth;
    }
    const bool thenNormal = thenEffect.normalReachable;
    const auto thenNormals = thenEffect.normals;
    mergeAbrupt(result, std::move(thenEffect));

    if (node.children.size() == 3) {
      const bool elseReachable =
          branchReachable &&
          flowReachableBefore(*node.children[2], frame, branchReachable);
      Effect elseEffect;
      if (elseReachable) {
        ++frame.structuredControlDepth;
        elseEffect = analyzeNode(*node.children[2], demanded, true, frame);
        --frame.structuredControlDepth;
      }
      const bool elseNormal = elseEffect.normalReachable;
      if (demanded) {
        result.normals.insert(result.normals.end(), thenNormals.begin(),
                              thenNormals.end());
        result.normals.insert(result.normals.end(), elseEffect.normals.begin(),
                              elseEffect.normals.end());
      }
      mergeAbrupt(result, std::move(elseEffect));
      result.normalReachable =
          flowReachableAfter(node, frame,
                             branchReachable && (thenNormal || elseNormal));
      return result;
    }

    if (demanded && branchReachable) {
      const bool thenHasNonUnit = std::any_of(
          thenNormals.begin(), thenNormals.end(), [](const TypedValue &value) {
            return value.type.kind != FunctionResultValueTypeKind::Unit;
          });
      if (thenHasNonUnit)
        addDiagnostic(
            frame, SourceDiagnosticKind::MissingValueInDemandedIfBranch,
            node.span, "value-demanded if has an implicit false-path Unit");
      result.normals.insert(result.normals.end(), thenNormals.begin(),
                            thenNormals.end());
      result.normals.push_back(unitValue(node.span));
    }
    result.normalReachable = flowReachableAfter(node, frame, branchReachable);
    return result;
  }

  [[nodiscard]] Effect analyzeReturn(const SourceSyntaxNode &node,
                                     bool reachable, Frame &frame) {
    Effect result;
    result.discipline.usesExplicitReturn = true;
    Effect operand =
        node.children.empty()
            ? valueEffect(unitValue(node.span), true, reachable)
            : analyzeNode(*node.children.front(), true, reachable, frame);
    result.diverges = operand.diverges;
    result.incomplete = operand.incomplete;
    result.breakTransfer = operand.breakTransfer;
    result.continueTransfer = operand.continueTransfer;
    result.discipline.usesExplicitReturn = true;
    result.discipline.usesExplicitDiscard =
        operand.discipline.usesExplicitDiscard;
    result.exits = std::move(operand.exits);
    if (operand.unresolved.has_value() && reachable) {
      for (const auto &source : operand.unresolved->alternatives) {
        const FunctionResultAlternative *target = nullptr;
        for (const auto &candidate : frame.resultAlternatives)
          if (candidate.payloadType == source.payloadType &&
              candidate.role == source.role) {
            target = &candidate;
            break;
          }
        if (target == nullptr) {
          addDiagnostic(
              frame, SourceDiagnosticKind::DirectResultForwardingMismatch,
              operand.unresolved->span,
              "direct result forwarding requires exact canonical payload and role targets");
          result.incomplete = true;
          continue;
        }
        auto payload = materializeAlternativePayload(
            frame, source.payloadType, operand.unresolved->span);
        if (!payload.has_value()) {
          result.incomplete = true;
          continue;
        }
        auto observation = adaptResult(
            *payload, SourceResultOrigin::ExplicitReturn, frame);
        if (!observation.has_value()) {
          result.incomplete = true;
          continue;
        }
        observation->role = source.role;
        result.exits.push_back(std::move(*observation));
      }
      result.normalReachable = false;
      return result;
    }
    if (reachable) {
      for (const auto &value : operand.normals) {
        const auto observation = adaptProducedResult(
            value, SourceResultOrigin::ExplicitReturn, frame);
        if (observation.has_value())
          result.exits.push_back(*observation);
        else
          result.incomplete = true;
      }
    }
    result.normalReachable = false;
    return result;
  }

  [[nodiscard]] Effect analyzeDiscard(const SourceSyntaxNode &node,
                                      bool demanded, bool reachable,
                                      Frame &frame) {
    Effect operand =
        analyzeNode(*node.children.front(), true, reachable, frame);
    // `discard call()` consumes whichever one semantic alternative is active.
    // Static analysis acknowledges the closed set without materializing every
    // payload; the Reference Executor performs the one active cleanup.
    operand.unresolved.reset();
    Effect result;
    mergeAbrupt(result, Effect{false,
                               {},
                               std::move(operand.exits),
                               operand.diverges,
                               operand.breakTransfer,
                               operand.continueTransfer,
                               operand.incomplete,
                               operand.discipline});
    result.discipline.usesExplicitDiscard = true;
    bool allowed = operand.normalReachable;
    for (const auto &value : operand.normals) {
      const auto decision =
          discardabilityAuthority_.query(SourceDiscardQuery{
              value.type, value.ownership, value.relation.kind, value.span});
      if (decision == SourceDiscardabilityDecision::Forbidden) {
        addDiagnostic(frame, SourceDiagnosticKind::DiscardForbidden, value.span,
                      "discardability authority forbids this value");
        allowed = false;
        result.incomplete = true;
      } else if (decision == SourceDiscardabilityDecision::Unknown) {
        addDiagnostic(frame, SourceDiagnosticKind::DiscardabilityUnknown,
                      value.span,
                      "discardability authority has incomplete knowledge");
        allowed = false;
        result.incomplete = true;
      }
    }
    result.normalReachable = reachable && operand.normalReachable && allowed;
    if (result.normalReachable && demanded)
      result.normals.push_back(unitValue(node.span));
    return result;
  }

  [[nodiscard]] std::optional<TypedValue>
  materializeAlternativePayload(Frame &frame, FunctionResultValueType type,
                                SourceSpan span) {
    if (type.kind == FunctionResultValueTypeKind::Unit)
      return unitValue(span);
    if (!type.mvmType.has_value())
      return std::nullopt;
    const auto semantics = authoritativeTypeSemantics(*type.mvmType);
    if (!semantics.has_value()) {
      addDiagnostic(frame, SourceDiagnosticKind::ResultTransferUnavailable,
                    span, "result alternative transport semantics are unavailable");
      return std::nullopt;
    }
    return instantiateOwnedResult(
        frame, type, span,
        semantics->assignmentMode == AssignmentMode::Move
            ? TransferKind::Move
            : TransferKind::Copy);
  }

  [[nodiscard]] Effect analyzeTry(const SourceSyntaxNode &node, bool demanded,
                                  bool reachable, Frame &frame) {
    auto operand = analyzeNode(*node.children.front(), true, reachable, frame);
    if (!operand.unresolved.has_value())
      return operand; // redundant try on an ordinary -> A call is identity

    Effect result;
    result.exits = std::move(operand.exits);
    result.diverges = operand.diverges;
    result.breakTransfer = operand.breakTransfer;
    result.continueTransfer = operand.continueTransfer;
    result.incomplete = operand.incomplete;
    result.discipline = operand.discipline;

    std::vector<FunctionResultAlternative> normals;
    for (const auto &alternative : operand.unresolved->alternatives)
      if (alternative.role == FunctionResultAlternativeRole::Normal)
        normals.push_back(alternative);
    if (normals.size() != 1) {
      addDiagnostic(frame, SourceDiagnosticKind::TryRequiresOneNormalAlternative,
                    node.span,
                    "try requires exactly one NORMAL result alternative");
      result.incomplete = true;
      return result;
    }

    for (const auto &alternative : operand.unresolved->alternatives) {
      if (alternative.role != FunctionResultAlternativeRole::Error)
        continue;
      bool targetFound = false;
      for (const auto &target : frame.resultAlternatives)
        if (target.payloadType == alternative.payloadType &&
            target.role == FunctionResultAlternativeRole::Error) {
          targetFound = true;
          break;
        }
      if (!targetFound) {
        addDiagnostic(frame, SourceDiagnosticKind::MissingErrorPropagationTarget,
                      node.span,
                      "cannot propagate ERROR alternative: enclosing function lacks the exact ERROR target");
        result.incomplete = true;
        continue;
      }
      auto payload = materializeAlternativePayload(
          frame, alternative.payloadType, node.span);
      if (!payload.has_value()) {
        result.incomplete = true;
        continue;
      }
      auto observation =
          adaptResult(*payload, SourceResultOrigin::ExplicitReturn, frame);
      if (!observation.has_value()) {
        result.incomplete = true;
        continue;
      }
      observation->role = FunctionResultAlternativeRole::Error;
      result.exits.push_back(std::move(*observation));
    }

    auto value = materializeAlternativePayload(frame, normals.front().payloadType,
                                               node.span);
    result.normalReachable = reachable && value.has_value();
    if (result.normalReachable && demanded)
      result.normals.push_back(std::move(*value));
    if (!value.has_value())
      result.incomplete = true;
    return result;
  }

  [[nodiscard]] Effect analyzeResultHandler(const SourceSyntaxNode &node,
                                            bool demanded, bool reachable,
                                            Frame &frame) {
    auto invocation = analyzeNode(*node.children.front(), true, reachable, frame);
    // TD-05 closure: the handler adapter consumes exactly ONE canonical
    // declared-protocol descriptor carried by the call analysis. It never
    // re-synthesizes source-declared protocol shape from runtime normals.
    std::vector<FunctionResultAlternative> declared;
    if (invocation.declaredProtocol.has_value())
      declared = invocation.declaredProtocol->alternatives;

    Effect result;
    result.exits = std::move(invocation.exits);
    result.diverges = invocation.diverges;
    result.incomplete = invocation.incomplete;
    result.discipline = invocation.discipline;
    const bool trivialSingleNormalProtocol =
        declared.size() == 1 &&
        declared.front().role == FunctionResultAlternativeRole::Normal;
    if (trivialSingleNormalProtocol) {
      addDiagnostic(
          frame, SourceDiagnosticKind::ResultHandlerTrivialOrdinaryCall,
          node.span,
          "handle requires a nontrivial result protocol; an ordinary single-NORMAL call is used directly");
      result.incomplete = true;
      return result;
    }
    if (declared.empty()) {
      addDiagnostic(frame, SourceDiagnosticKind::UnresolvedResultAlternatives,
                    node.span,
                    "handle operand has no statically declared alternatives");
      result.incomplete = true;
      return result;
    }

    std::vector<bool> covered(declared.size(), false);
    const auto branchEntry = saveConcreteIterationState(frame);
    bool anyFallthrough = false;
    for (std::size_t index = 1; index < node.children.size(); ++index) {
      restoreConcreteIterationState(frame, branchEntry);
      const auto &branch = *node.children[index];
      if (branch.resultAlternatives.size() != 1) {
        result.incomplete = true;
        continue;
      }
      const auto &selector = branch.resultAlternatives.front();
      const auto selectorType =
          resolveSourceSemanticType(selector.payloadType, typeContext_);
      if (!selectorType.has_value()) {
        addDiagnostic(frame, SourceDiagnosticKind::UnresolvedSourceType,
                      selector.span,
                      "handle case payload type is unresolved");
        result.incomplete = true;
        continue;
      }
      const auto selectorRole =
          selector.role == SourceResultAlternativeRole::Error
              ? FunctionResultAlternativeRole::Error
              : FunctionResultAlternativeRole::Normal;
      std::optional<std::size_t> match;
      std::optional<std::size_t> typeOnlyMatch;
      for (std::size_t candidate = 0; candidate < declared.size(); ++candidate) {
        if (declared[candidate].payloadType != *selectorType)
          continue;
        typeOnlyMatch = candidate;
        if (declared[candidate].role == selectorRole)
          match = candidate;
      }
      if (!match.has_value()) {
        addDiagnostic(frame,
                      typeOnlyMatch.has_value()
                          ? SourceDiagnosticKind::ResultHandlerRoleMismatch
                          : SourceDiagnosticKind::ResultHandlerExtraCase,
                      selector.span,
                      typeOnlyMatch.has_value()
                          ? "handle case role does not match the declared alternative"
                          : "handle case is not present in the callable contract");
        result.incomplete = true;
        continue;
      }
      if (covered[*match]) {
        addDiagnostic(frame, SourceDiagnosticKind::ResultHandlerDuplicateCase,
                      selector.span,
                      "result alternative is handled more than once");
        result.incomplete = true;
        continue;
      }
      covered[*match] = true;

      const bool unit = selectorType->kind == FunctionResultValueTypeKind::Unit;
      if (unit && branch.nameSpan.has_value()) {
        addDiagnostic(frame, SourceDiagnosticKind::UnitResultBinder,
                      *branch.nameSpan,
                      "Unit result alternatives do not bind a payload");
        result.incomplete = true;
      }
      if (!unit) {
        auto payload = materializeAlternativePayload(frame, *selectorType,
                                                     selector.span);
        if (!payload.has_value()) {
          result.incomplete = true;
        } else if (branch.nameSpan.has_value()) {
          const auto *declaration = lexicalDeclarationAt(
              *branch.nameSpan,
              SourceLexicalDeclarationKind::ResultCaseBinder,
              frame.lexicalCallable);
          if (declaration == nullptr || !declaration->binding.has_value() ||
              !selectorType->mvmType.has_value()) {
            result.incomplete = true;
          } else {
            if (payload->sourceValue.has_value())
              for (auto &obligation : frame.cleanup)
                if (obligation.value == *payload->sourceValue &&
                    obligation.active)
                  obligation.carrier = *declaration->binding;
            appendNamedBinding(frame, Binding{
                branch.text, declaration->scope,
                BindingFact{*declaration->binding, *selectorType->mvmType,
                            InitState::Initialized,
                            payload->sourceValue.has_value()
                                ? IdentityState::exact(*payload->sourceValue)
                                : IdentityState::unknown()},
                std::nullopt, std::nullopt, std::nullopt});
          }
        } else if (payload->sourceValue.has_value()) {
          // Binderless alternatives are explicitly consumed before the body.
          for (auto &obligation : frame.cleanup)
            if (obligation.value == *payload->sourceValue && obligation.active)
              obligation.active = false;
        }
      }

      auto branchEffect = analyzeNode(*branch.children.front(), false,
                                      reachable, frame);
      anyFallthrough = anyFallthrough || branchEffect.normalReachable;
      mergeAbrupt(result, std::move(branchEffect));
    }
    restoreConcreteIterationState(frame, branchEntry);
    for (std::size_t index = 0; index < covered.size(); ++index)
      if (!covered[index]) {
        addDiagnostic(frame, SourceDiagnosticKind::ResultHandlerMissingCase,
                      node.span,
                      "handle statement is missing a declared alternative");
        result.incomplete = true;
      }
    result.normalReachable = reachable && anyFallthrough;
    if (result.normalReachable && demanded)
      result.normals.push_back(unitValue(node.span));
    return result;
  }

  void appendCopiedValue(Frame &frame, const ValueRecord &value) {
    appendPredicatePreservingScalarValue(frame, value);
    frame.provenance.push_back(ValueLifetimeProvenance::localRoot(value.value));
  }

  // Local-root provenance for a whole-aggregate Copy delta: ONE entry
  // per fresh identity. A nested fresh value appears both as the parent
  // of its own record and as a child of its owner record; the
  // provenance registry records it exactly once (first occurrence).
  void appendCopiedAggregateProvenance(
      Frame &frame, std::span<const AggregateValueRecord> records) {
    const auto recordRoot = [&frame](ValueInstanceId value) {
      for (const auto &existing : frame.provenance) {
        if (tool::PerfDetail::enabled())
          ++tool::PerfDetail::assignAggCopyProvenanceExamined;
        if (existing.value == value)
          return;
      }
      frame.provenance.push_back(
          ValueLifetimeProvenance::localRoot(value));
    };
    for (const auto &record : records) {
      recordRoot(record.value);
      for (const auto &child : record.children)
        recordRoot(child.value);
    }
  }

  [[nodiscard]] bool
  replaceCleanupObligation(Frame &frame, const CleanupObligation &replacement) {
    for (auto &obligation : frame.cleanup) {
      if (obligation.value == replacement.value) {
        obligation = replacement;
        return true;
      }
    }
    return false;
  }

  void updateMovedSource(Frame &frame, const BindingFact &source,
                         const UninitializedDiagnosticFact &diagnostic,
                         ValueInstanceId movedValue) {
    if (auto *named = findNamedBindingById(frame, source.binding)) {
      named->fact = source;
      named->diagnostic = diagnostic;
      named->lastMovedValue = movedValue;
    }
  }

  [[nodiscard]] bool applyCanonicalAssignment(BindingId destinationBinding,
                                              std::string_view destinationName,
                                              LexicalScopeId destinationScope,
                                              const TypedValue &value,
                                              SourceSpan span, Frame &frame,
                                              tool::PerfDetail::Qv011Origin
                                                  qv011OriginKind =
                                                      tool::PerfDetail::
                                                          Qv011Origin::assignment) {
    tool::PerfDetail::Timer assignTimer(tool::PerfDetail::resultAssignNs);
    tool::PerfDetail::Rs009ScalarOverwriteTimer rs009AssignmentTimer;
    // F7-4R1: pass-routed assignment evidence for the dual-analysis
    // reuse study.
    tool::PerfDetail::countPass(tool::PerfDetail::assignmentCallsContract,
                                tool::PerfDetail::assignmentCallsProduction,
                                tool::PerfDetail::assignmentCallsOther, 1);
    tool::PerfDetail::PassTimer assignPassTimer(
        tool::PerfDetail::assignmentNsContract,
        tool::PerfDetail::assignmentNsProduction,
        tool::PerfDetail::assignmentNsOther);
    if (value.type.kind != FunctionResultValueTypeKind::Mvm ||
        !value.sourceBinding.has_value() || !value.sourceValue.has_value()) {
      addDiagnostic(frame, SourceDiagnosticKind::AssignmentTransferUnavailable,
                    span,
                    "assignment source lacks an MVM binding/value authority");
      return false;
    }

    BindingFact source{*value.sourceBinding, *value.type.mvmType,
                       InitState::Initialized,
                       IdentityState::exact(*value.sourceValue)};
    if (auto *namedSource = findNamedBindingById(frame, source.binding)) {
      const auto use =
          classifyBindingUse(namedSource->fact, namedSource->diagnostic);
      if (!use.has_value() || *use != BindingUseStatus::Valid) {
        addDiagnostic(frame,
                      SourceDiagnosticKind::AssignmentTransferUnavailable, span,
                      "assignment source binding is not readable");
        return false;
      }
      // A Gate G singleton read projects the current class while the source
      // binding fact intentionally retains Rational as its path-invariant
      // declared-domain key. Preserve the TypedValue's observed concrete type
      // and identity for this Copy; ordinary bindings keep the canonical fact.
      if (!namedSource->fact.declaredDomain.has_value())
        source = namedSource->fact;
    }

    auto *destinationPosition = findNamedBindingById(frame, destinationBinding);
    const bool firstBinding = destinationPosition == nullptr;
    Binding destination = firstBinding
                              ? Binding{
                                    std::string{destinationName},
                                    destinationScope,
                                    declareUninitializedBinding(
                                        destinationBinding, source.type)
                                        .binding,
                                    std::nullopt,
                                    std::nullopt,
                                    std::nullopt,
                                }
                              : *destinationPosition;
    const bool destinationHadNoCurrentValue =
        destination.fact.init == InitState::Uninitialized &&
        destination.fact.identity.kind() == IdentityState::Kind::None;
    const auto establishInstalledCurrentCapability = [&]() {
      // REPAIR-C: successful initialization/reinitialization establishes a
      // capability for the newly installed current value.  This is narrowly
      // conditioned on the destination's prior no-value state and on the
      // canonical transfer having produced an Initialized, non-None fact;
      // invalid/expired RHS expressions are rejected before this function is
      // reached and therefore cannot be laundered by this transition.
      if (destinationHadNoCurrentValue &&
          destination.fact.init == InitState::Initialized &&
          destination.fact.identity.kind() != IdentityState::Kind::None)
        destination.capabilityValidity = CallCapabilityValidity::Valid;
    };

    if (destination.fact.declaredDomain.has_value()) {
      // Gate D: assignment to a persistent exact-classification binding.
      // The DECLARED DOMAIN is the assignment-compatibility authority
      // (never the binding's path-invariant key type): the source
      // value's own class must be a domain member. Unresolved forks are
      // still rejected by the ordinary unresolved-result authority
      // before this point (target-domain absorption is a later gate).
      if (!semantics::isExactClassDomainMember(source.type)) {
        addDiagnostic(frame, SourceDiagnosticKind::AssignmentTypeMismatch, span,
                      "assigned value's class is outside the declared "
                      "Rational ? Irrational domain");
        return false;
      }
      const auto sourceValue = source.identity.exactValue();
      if (!sourceValue.has_value()) {
        addDiagnostic(frame,
                      SourceDiagnosticKind::AssignmentTransferUnavailable, span,
                      "exact-classification assignment lacks an exact "
                      "source value");
        return false;
      }
      // Exact immutable Copy semantics: ONE fresh ValueInstance identity
      // carrying the source's TRUE class (identity != authority: the
      // value record is the class fact; the binding carries only the
      // declared-domain metadata and its path-invariant key type).
      // U->Q, U->I, Q->Q, Q->I, I->I, I->Q are the ONE transition
      // shape; no Q->U / I->U transition exists. Both classes are
      // {Copy, no-cleanup}, so the previous owned value leaves no
      // semantic cleanup obligation on overwrite.
      const auto fresh = newValue(frame);
      destination.fact = BindingFact{
          destination.fact.binding,
          SemanticType::builtin(BuiltinTypeKind::Rational),
          InitState::Initialized,
          IdentityState::exact(fresh),
          DeclaredExactClassDomain{},
      };
      destination.diagnostic.reset();
      destination.borrowedParameter.reset();
      destination.lastMovedValue.reset();
      appendCopiedValue(frame,
                        ValueRecord{fresh, source.type, std::nullopt});
      establishInstalledCurrentCapability();
      if (firstBinding)
        appendNamedBinding(frame, std::move(destination));
      else
        *destinationPosition = destination;
      return true;
    }

    if (destination.fact.type != source.type) {
      addDiagnostic(frame, SourceDiagnosticKind::AssignmentTypeMismatch, span,
                    "assignment source and destination have different types");
      return false;
    }

    const auto sourceSemantics = authoritativeTypeSemantics(source.type);
    if (!sourceSemantics.has_value()) {
      addDiagnostic(frame, SourceDiagnosticKind::AssignmentTransferUnavailable,
                    span, "assignment source type semantics are unavailable");
      return false;
    }

    const auto mode = sourceSemantics->assignmentMode;
    if (source.type.asNominal().has_value()) {
      // Phase 5B.2-R: whole-aggregate assignment lane. Move preserves
      // the SAME parent V (no fresh aggregate clone; cleanup carrier
      // rehomes through the frozen whole-aggregate Move); Copy mints a
      // fresh aggregate recursively through the frozen whole-aggregate
      // Copy. The published temporary source stays distinct under
      // Copy. No Struct-specific value channel is invented.
      if (tool::PerfDetail::enabled())
        ++tool::PerfDetail::assignNominalLaneCalls;
      tool::PerfDetail::Timer nominalLaneTimer(
          tool::PerfDetail::assignNominalLaneNs);
      const bool selfAssignment =
          source.binding == destination.fact.binding;
      if (selfAssignment && mode == AssignmentMode::Move) {
        // D1: a whole-aggregate Move self-assignment is the nominal form of
        // the frozen SAME-V self-transfer law. It is valid only when the
        // current read carries owned authority. The transition is a semantic
        // no-op over value identity, aggregate topology, and cleanup carriers:
        // do not retire/re-establish the destination and do not run the
        // source!=destination whole-Move kernel.
        if (value.ownership != FunctionResultOwnership::Owned) {
          addDiagnostic(
              frame, SourceDiagnosticKind::AssignmentTransferUnavailable,
              span,
              "aggregate Move self-assignment requires owned source authority");
          return false;
        }
        const auto currentValue = source.identity.exactValue();
        if (!currentValue.has_value()) {
          addDiagnostic(frame,
                        SourceDiagnosticKind::AssignmentTransferUnavailable,
                        span,
                        "aggregate Move self-assignment lacks an exact value");
          return false;
        }
        // Reuse the frozen aggregate-retirement kernel as a PURE validation
        // certificate: it proves that this binding currently owns a coherent
        // aggregate subtree and exactly the cleanup authority required by the
        // authoritative type semantics. The returned retirement delta is
        // intentionally NOT committed because SAME-V self-transfer retires
        // nothing.
        const auto ownershipCertificate = dualj::source::retireAggregateCleanup(
            *typeContext_, frame.values, frame.cleanup,
            frame.aggregateChildCleanup, frame.aggregateGraph, *currentValue,
            source.binding);
        if (!ownershipCertificate.has_value()) {
          addDiagnostic(
              frame, SourceDiagnosticKind::AssignmentTransferUnavailable,
              span,
              "aggregate Move self-assignment cleanup authority is inconsistent");
          return false;
        }
        destination.diagnostic.reset();
        destination.borrowedParameter.reset();
        destination.lastMovedValue.reset();
        establishInstalledCurrentCapability();
        *destinationPosition = destination;
        return true;
      }
      // A cleanup-requiring Copy aggregate would need an authoritative
      // cleanup domain for the fresh parent; v0 formation makes this
      // unreachable (every cleanup-requiring field type is Move-mode).
      // Fail closed — never a guessed obligation.
      if (mode == AssignmentMode::Copy && sourceSemantics->requiresCleanup) {
        addDiagnostic(frame,
                      SourceDiagnosticKind::AssignmentTransferUnavailable,
                      span,
                      "cleanup-requiring Copy aggregate assignment is "
                      "deferred");
        return false;
      }
      // Overwrite: retire the destination's whole aggregate exactly
      // once (external obligation iff required + subtree child
      // obligations), then the destination is uninitialized for the
      // frozen kernels.
      if (destination.fact.init == InitState::Initialized) {
        tool::PerfDetail::Timer retireTimer(
            tool::PerfDetail::resultAssignRetireNs);
        const auto oldValue = destination.fact.identity.exactValue();
        if (!oldValue.has_value()) {
          addDiagnostic(
              frame, SourceDiagnosticKind::AssignmentTransferUnavailable,
              span,
              "initialized aggregate destination lacks an exact value");
          return false;
        }
        const auto retirement = dualj::source::retireAggregateCleanup(
            *typeContext_, frame.values, frame.cleanup,
            frame.aggregateChildCleanup, frame.aggregateGraph, *oldValue,
            destination.fact.binding);
        if (!retirement.has_value()) {
          addDiagnostic(
              frame, SourceDiagnosticKind::AssignmentTransferUnavailable,
              span, "aggregate overwrite retirement rejected state");
          return false;
        }
        if (retirement->retiredExternalCleanup.has_value())
          for (auto &obligation : frame.cleanup)
            if (obligation.value == *oldValue)
              obligation.active = false;
        for (const auto &retired : retirement->retiredChildObligations)
          for (auto &obligation : frame.aggregateChildCleanup)
            if (obligation.child == retired.child)
              obligation.active = false;
        destination.fact =
            declareUninitializedBinding(destination.fact.binding, source.type)
                .binding;
        destination.diagnostic.reset();
        destination.borrowedParameter.reset();
        destination.lastMovedValue.reset();
      }
      if (mode == AssignmentMode::Copy) {
        if (tool::PerfDetail::enabled())
          ++tool::PerfDetail::assignAggregateCopyCalls;
        tool::PerfDetail::Timer aggregateCopyTimer(
            tool::PerfDetail::assignAggregateCopyNs);
        const auto freshParent = newValue(frame);
        std::optional<semantics::detail::AggregateCopyResult> copied;
        {
          tool::PerfDetail::Timer aggregateCopyKernelTimer(
              tool::PerfDetail::assignAggCopyKernelNs);
          tool::PerfDetail::Qv011AssignmentScope qv011AssignmentScope;
          tool::PerfDetail::Qv011OriginScope qv011Origin(qv011OriginKind);
          tool::PerfDetail::Qv011ResearchEligibilityScope qv011Research(
              typeContext_, frame.values.records().data(),
              frame.values.size(), frame.aggregateGraph.data(),
              frame.aggregateGraph.size());
          const auto validationPermit = aggregateWorldCopyPermit(frame);
          copied =
              dualj::source::aggregate_world_validation_detail::
                  copyAggregateValueWithValidationPermit(
              *typeContext_, frame.values, frame.aggregateGraph,
              *source.identity.exactValue(), freshParent, validationPermit,
              &frame.aggregateWorldOwner, frame.aggregateWorldGeneration,
              [&]() { return newValue(frame); });
        }
        if (!copied.has_value()) {
          addDiagnostic(frame,
                        SourceDiagnosticKind::AssignmentTransferUnavailable,
                        span, "frozen whole-aggregate Copy rejected state");
          return false;
        }
        {
          tool::PerfDetail::Timer aggregateCopyInsertTimer(
              tool::PerfDetail::assignAggCopyInsertNs);
          (void)beginAggregateWorldMutation(frame);
          frame.values.insert(frame.values.end(),
                              copied->createdValues.begin(),
                              copied->createdValues.end());
        }
        for (const auto &record : copied->records)
          frame.aggregateGraph.push_back(record);
        finishValidatedAggregateWorldDelta(frame);
        {
          tool::PerfDetail::Timer aggregateCopyProvenanceTimer(
              tool::PerfDetail::assignAggCopyProvenanceNs);
          appendCopiedAggregateProvenance(frame, copied->records);
        }
        for (const auto &obligation : copied->childObligations)
          frame.aggregateChildCleanup.push_back(obligation);
        destination.fact =
            BindingFact{destination.fact.binding, source.type,
                        InitState::Initialized,
                        IdentityState::exact(freshParent)};
      } else {
        if (tool::PerfDetail::enabled())
          ++tool::PerfDetail::assignAggregateMoveCalls;
        tool::PerfDetail::Timer aggregateMoveTimer(
            tool::PerfDetail::assignAggregateMoveNs);
        const auto moved = dualj::source::moveAggregateValue(
            *typeContext_, frame.values, frame.cleanup, frame.aggregateGraph,
            source, destination.fact);
        if (!moved.has_value()) {
          addDiagnostic(frame,
                        SourceDiagnosticKind::AssignmentTransferUnavailable,
                        span, "frozen whole-aggregate Move rejected state");
          return false;
        }
        if (moved->transferredExternalCleanup.has_value() &&
            !replaceCleanupObligation(
                frame, *moved->transferredExternalCleanup)) {
          addDiagnostic(frame,
                        SourceDiagnosticKind::AssignmentTransferUnavailable,
                        span, "aggregate Move cleanup rehoming rejected state");
          return false;
        }
        destination.fact = moved->destination;
        updateMovedSource(frame, moved->source, moved->sourceDiagnostic,
                          moved->movedValue);
      }
      destination.diagnostic.reset();
      destination.borrowedParameter.reset();
      destination.lastMovedValue.reset();
      establishInstalledCurrentCapability();
      if (firstBinding)
        appendNamedBinding(frame, std::move(destination));
      else
        *destinationPosition = destination;
      return true;
    }
    if (destination.fact.init == InitState::Initialized)
      rs009AssignmentTimer.mark();
    if (source.binding == destination.fact.binding) {
      if (tool::PerfDetail::enabled())
        ++tool::PerfDetail::assignScalarSelfCalls;
      tool::PerfDetail::Timer scalarSelfTimer(
          tool::PerfDetail::assignScalarSelfNs);
      if (mode == AssignmentMode::Copy) {
        const auto copied = selfAssignCopyWithFreshValue(
            frame.values, frame.cleanup, destination.fact, newValue(frame));
        if (!copied.has_value()) {
          addDiagnostic(frame,
                        SourceDiagnosticKind::AssignmentTransferUnavailable,
                        span, "canonical Copy self-assignment rejected state");
          return false;
        }
        destination.fact = copied->binding;
        destination.diagnostic.reset();
        destination.borrowedParameter.reset();
        destination.lastMovedValue.reset();
        appendCopiedValue(frame, copied->createdValue);
      } else {
        const auto moved = selfAssignVectorWithStaging(
            frame.values, frame.cleanup, destination.fact, newStaging(frame));
        if (!moved.has_value() ||
            !replaceCleanupObligation(frame, moved->cleanup)) {
          addDiagnostic(frame,
                        SourceDiagnosticKind::AssignmentTransferUnavailable,
                        span, "canonical Move self-assignment rejected state");
          return false;
        }
        destination.fact = moved->binding;
        destination.diagnostic.reset();
        destination.borrowedParameter.reset();
        destination.lastMovedValue.reset();
      }
      establishInstalledCurrentCapability();
      *destinationPosition = destination;
      return true;
    }

    if (destination.fact.init == InitState::Uninitialized) {
      if (tool::PerfDetail::enabled())
        ++tool::PerfDetail::assignScalarInitCalls;
      tool::PerfDetail::Timer scalarInitTimer(
          tool::PerfDetail::assignScalarInitNs);
      if (mode == AssignmentMode::Copy) {
        const auto copied = copyAssignIntoUninitialized(
            frame.values, source, destination.fact, newValue(frame));
        if (!copied.has_value()) {
          addDiagnostic(frame,
                        SourceDiagnosticKind::AssignmentTransferUnavailable,
                        span, "canonical Copy initialization rejected state");
          return false;
        }
        destination.fact = copied->destination;
        destination.diagnostic.reset();
        destination.borrowedParameter.reset();
        destination.lastMovedValue.reset();
        appendCopiedValue(frame, copied->createdValue);
      } else {
        const auto moved = moveAssignIntoUninitialized(
            frame.values, frame.cleanup, source, destination.fact);
        if (!moved.has_value() ||
            !replaceCleanupObligation(frame, moved->cleanup)) {
          addDiagnostic(frame,
                        SourceDiagnosticKind::AssignmentTransferUnavailable,
                        span, "canonical Move initialization rejected state");
          return false;
        }
        destination.fact = moved->destination;
        destination.diagnostic.reset();
        destination.borrowedParameter.reset();
        destination.lastMovedValue.reset();
        updateMovedSource(frame, moved->source, moved->sourceDiagnostic,
                          moved->movedValue);
      }
    } else if (mode == AssignmentMode::Copy) {
      if (tool::PerfDetail::enabled())
        ++tool::PerfDetail::assignScalarOverwriteCalls;
      tool::PerfDetail::Timer scalarOverwriteTimer(
          tool::PerfDetail::assignScalarOverwriteNs);
      const auto copied = copyAssignOverwritingInitializedDestination(
          frame.values, frame.cleanup, source, destination.fact,
          newValue(frame));
      if (!copied.has_value()) {
        addDiagnostic(frame,
                      SourceDiagnosticKind::AssignmentTransferUnavailable, span,
                      "canonical Copy overwrite rejected state");
        return false;
      }
      destination.fact = copied->destination;
      destination.diagnostic.reset();
      destination.borrowedParameter.reset();
      destination.lastMovedValue.reset();
      appendCopiedValue(frame, copied->createdValue);
    } else {
      if (tool::PerfDetail::enabled())
        ++tool::PerfDetail::assignScalarOverwriteCalls;
      tool::PerfDetail::Timer scalarOverwriteTimer(
          tool::PerfDetail::assignScalarOverwriteNs);
      const auto moved = moveAssignOverwritingInitializedDestination(
          frame.values, frame.cleanup, source, destination.fact);
      if (!moved.has_value() ||
          !replaceCleanupObligation(frame, moved->retiredCleanup) ||
          !replaceCleanupObligation(frame, moved->movedCleanup)) {
        addDiagnostic(frame,
                      SourceDiagnosticKind::AssignmentTransferUnavailable, span,
                      "canonical Move overwrite rejected state");
        return false;
      }
      destination.fact = moved->destination;
      destination.diagnostic.reset();
      destination.borrowedParameter.reset();
      destination.lastMovedValue.reset();
      updateMovedSource(frame, moved->source, moved->sourceDiagnostic,
                        moved->movedValue);
    }

    establishInstalledCurrentCapability();
    if (firstBinding)
      appendNamedBinding(frame, std::move(destination));
    else
      *destinationPosition = destination;
    return true;
  }

  [[nodiscard]] Effect analyzeQuantityReference(const SourceSyntaxNode &node,
                                                bool, bool reachable,
                                                Frame &frame) {
    Effect effect;
    if (!reachable)
      return effect;
    const bool element =
        node.quantityOccurrence->useKind == MathematicalSymbolUseKind::Element;
    const auto useKind = element ? SourceLexicalUseKind::ElementReference
                                 : SourceLexicalUseKind::IterationReference;
    const auto *resolution = lexicalResolution(node, useKind);
    if (resolution == nullptr ||
        resolution->kind == SourceLexicalResolutionKind::Unresolved ||
        resolution->kind == SourceLexicalResolutionKind::CaptureCandidate) {
      effect.incomplete = true;
      return effect;
    }
    addDiagnostic(
        frame,
        element ? SourceDiagnosticKind::ElementReferenceSemanticsUnavailable
                : SourceDiagnosticKind::IterationReferenceSemanticsUnavailable,
        node.span,
        element ? "quantity element read awaits place/projection semantics"
                : "quantity iteration-reference execution semantics are "
                  "unavailable");
    effect.incomplete = true;
    return effect;
  }

  [[nodiscard]] Effect
  analyzeQuantityReferenceAssignment(const SourceSyntaxNode &node, bool,
                                     bool reachable, Frame &frame) {
    auto rhs = analyzeNode(*node.children.front(), true, reachable, frame);
    Effect result;
    if (reachable && rhs.normalReachable) {
      const bool element = node.quantityOccurrence->useKind ==
                           MathematicalSymbolUseKind::Element;
      const auto useKind =
          element ? SourceLexicalUseKind::ElementAssignmentTarget
                  : SourceLexicalUseKind::IterationAssignmentTarget;
      const auto *resolution = lexicalResolution(node, useKind);
      if (resolution != nullptr &&
          resolution->kind == SourceLexicalResolutionKind::LocalBinding &&
          resolution->binding.has_value())
        addDiagnostic(
            frame,
            element
                ? SourceDiagnosticKind::ElementAssignmentSemanticsUnavailable
                : SourceDiagnosticKind::IterationAssignmentSemanticsUnavailable,
            node.nameSpan.value_or(node.span),
            element
                ? "quantity element assignment awaits place/mutation semantics"
                : "quantity iteration-reference assignment semantics are "
                  "unavailable");
      result.incomplete = true;
    }
    rhs.normals.clear();
    mergeAbrupt(result, std::move(rhs));
    return result;
  }

  // Gate D (D3): is this unresolved fork's alternative set COVERED by
  // the declared domain? Every alternative must be NORMAL and a domain
  // member (the check is against the domain, never a hardcoded pair).
  [[nodiscard]] bool exactClassForkCoveredByDomain(const Effect &rhs) {
    if (!rhs.unresolved.has_value())
      return false;
    for (const auto &alternative : rhs.unresolved->alternatives) {
      if (alternative.role != FunctionResultAlternativeRole::Normal ||
          alternative.payloadType.kind != FunctionResultValueTypeKind::Mvm ||
          !alternative.payloadType.mvmType.has_value() ||
          !semantics::isExactClassDomainMember(
              *alternative.payloadType.mvmType))
        return false;
    }
    return true;
  }

  // Gate D (D3): is this unresolved exact classification fork
  // absorbable by the destination binding's DECLARED DOMAIN? The set
  // must be covered AND the destination must carry the declared-domain
  // fact (concrete or flow lane).
  [[nodiscard]] bool exactClassForkAbsorbable(
      const SourceSyntaxNode &node, BindingId destinationBinding,
      const Effect &rhs, Frame &frame) {
    if (!exactClassForkCoveredByDomain(rhs))
      return false;
    if (const auto *found = findNamedBindingById(frame, destinationBinding);
        found != nullptr && found->fact.declaredDomain.has_value())
      return true;
    if (frame.abstractFlowMode) {
      const auto flow = flowFactBefore(node, destinationBinding, frame);
      if (flow.has_value() && flow->core.declaredDomain.has_value())
        return true;
    }
    return false;
  }

  // Gate D (D3): commit the absorption. The destination becomes
  // Initialized with an UNKNOWN identity - the runtime commits the
  // actual class at mint time and the static lane NEVER narrows. A
  // domain-to-domain transfer (`y = x`) is more precise: the source's
  // concrete current class is known, so Copy mints ONE fresh
  // ValueInstance identity with the SAME class (frozen exact immutable
  // Copy law; the value record carries the class, the binding only the
  // declared-domain metadata).
  [[nodiscard]] bool absorbExactClassFork(BindingId destinationBinding,
                                          const Effect &rhs,
                                          const SourceSyntaxNode &rhsNode,
                                          Frame &frame) {
    auto *destination = findNamedBindingById(frame, destinationBinding);
    if (destination == nullptr || !destination->fact.declaredDomain.has_value())
      return false;
    IdentityState identity = IdentityState::unknown();
    if (rhsNode.kind == SourceSyntaxKind::Identifier) {
      const auto *use =
          lexicalResolution(rhsNode, SourceLexicalUseKind::Identifier);
      if (use != nullptr && use->binding.has_value()) {
        if (const auto *sourceBinding =
                findNamedBindingById(frame, *use->binding);
            sourceBinding != nullptr &&
            sourceBinding->fact.declaredDomain.has_value()) {
          const auto sourceValue =
              sourceBinding->fact.identity.exactValue();
          if (sourceValue.has_value())
            for (const auto &record : frame.values)
              if (record.value == *sourceValue) {
                const auto fresh = newValue(frame);
                appendCopiedValue(
                    frame, ValueRecord{fresh, record.type, std::nullopt});
                identity = IdentityState::exact(fresh);
                break;
              }
        }
      }
    }
    destination->fact = BindingFact{
        destination->fact.binding,
        SemanticType::builtin(BuiltinTypeKind::Rational),
        InitState::Initialized, identity, DeclaredExactClassDomain{}};
    destination->diagnostic.reset();
    destination->borrowedParameter.reset();
    destination->lastMovedValue.reset();
    return true;
  }

  [[nodiscard]] Effect analyzeAssignment(const SourceSyntaxNode &node,
                                         bool demanded, bool reachable,
                                         Frame &frame) {
    auto rhs = analyzeNode(*node.children.front(), true, reachable, frame);
    if (rhs.unresolved.has_value()) {
      // Gate D (D3): target-domain absorption. An unresolved exact
      // classification fork may initialize/assign ONLY a persistent
      // binding whose DECLARED DOMAIN covers the alternative set; the
      // target domain is the contextual absorption authority. Every
      // other context keeps the frozen ordinary rejection unchanged.
      const auto *resolution =
          lexicalResolution(node, SourceLexicalUseKind::AssignmentTarget);
      if (resolution == nullptr ||
          resolution->kind != SourceLexicalResolutionKind::LocalBinding ||
          !resolution->binding.has_value() ||
          !exactClassForkAbsorbable(node, *resolution->binding, rhs, frame)) {
        addDiagnostic(frame, SourceDiagnosticKind::UnresolvedResultAlternatives,
                      rhs.unresolved->span,
                      "unresolved result computation cannot be assigned as an ordinary value");
        rhs.incomplete = true;
      } else {
        Effect result;
        if (!reachable) {
          rhs.normals.clear();
          mergeAbrupt(result, std::move(rhs));
          return result;
        }
        bool absorbed = true;
        if (!(frame.abstractFlowMode && frame.structuredControlDepth != 0))
          absorbed = absorbExactClassFork(*resolution->binding, rhs,
                                          *node.children.front(), frame);
        result.normalReachable =
            reachable && rhs.normalReachable && absorbed;
        if (result.normalReachable && demanded)
          result.normals.push_back(unitValue(node.span));
        rhs.normals.clear();
        mergeAbrupt(result, std::move(rhs));
        if (!absorbed)
          result.incomplete = true;
        return result;
      }
    }
    Effect result;
    if (!reachable) {
      rhs.normals.clear();
      mergeAbrupt(result, std::move(rhs));
      return result;
    }
    const bool uniform = requireUniform(rhs.normals, node.span, frame);
    bool assigned = false;
    const auto *resolution =
        lexicalResolution(node, SourceLexicalUseKind::AssignmentTarget);
    if (reachable && rhs.normalReachable && uniform) {
      if (resolution == nullptr ||
          resolution->kind != SourceLexicalResolutionKind::LocalBinding ||
          !resolution->binding.has_value()) {
        assigned = false;
      } else if (frame.abstractFlowMode) {
        if (rhs.normals.size() == 1 &&
            rhs.normals.front().transfer == TransferKind::Unknown) {
          addDiagnostic(frame,
                        SourceDiagnosticKind::AssignmentTransferUnavailable,
                        node.span,
                        "path-dependent ownership cannot authorize assignment");
          assigned = false;
        } else {
          const bool structuredDestinationWrite =
              frame.functionSyntax != nullptr &&
              frame.structuredAssignments.bindingAssignedBefore(
                  *resolution->binding, node.span.begin);
          if (frame.structuredControlDepth == 0 &&
              !structuredDestinationWrite && rhs.normals.size() == 1 &&
              rhs.normals.front().sourceValue.has_value())
            assigned = applyCanonicalAssignment(
                *resolution->binding, node.text, resolution->useScope,
                rhs.normals.front(), node.span, frame);
          else
            assigned =
                flowAssignmentAccepted(node, *resolution->binding, frame);
        }
      } else if (rhs.normals.size() != 1) {
        addDiagnostic(
            frame, SourceDiagnosticKind::AssignmentTransferUnavailable,
            node.span, "assignment requires one precise source value fact");
      } else {
        assigned = applyCanonicalAssignment(
            *resolution->binding, node.text, resolution->useScope,
            rhs.normals.front(), node.span, frame);
      }
    }
    result.normalReachable =
        reachable && rhs.normalReachable && uniform && assigned;
    if (result.normalReachable && demanded)
      result.normals.push_back(unitValue(node.span));
    rhs.normals.clear();
    mergeAbrupt(result, std::move(rhs));
    if (!uniform || (reachable && rhs.normalReachable && !assigned))
      result.incomplete = true;
    return result;
  }

  [[nodiscard]] Effect analyzeVariableDeclaration(const SourceSyntaxNode &node,
                                                   bool demanded, bool reachable,
                                                   Frame &frame) {
    // TYPE-FIRST 0.0.1: ONE TypeExpr is resolved once and shared by
    // every declarator. Each declarator then runs the SAME frozen
    // single-variable declaration/initialization authority in source
    // order: its initializer resolves BEFORE its own name is declared,
    // so earlier declarators are visible to later initializers while the
    // declarator's own name is not (unchanged self-reference law).
    std::optional<FunctionResultValueType> type;
    if (node.resultType.has_value())
      type = resolveSourceSemanticType(*node.resultType, typeContext_);
    if (!type.has_value()) {
      addDiagnostic(frame, SourceDiagnosticKind::UnresolvedSourceType,
                    node.resultType.has_value() ? node.resultType->span
                                                : node.span,
                    "variable type reference has no resolved semantic type");
    } else if (type->kind != FunctionResultValueTypeKind::Mvm) {
      addDiagnostic(frame, SourceDiagnosticKind::UnsupportedSourceType,
                    node.resultType->span,
                    "resolved type is unsupported in variable position");
      type.reset();
    }

    Effect result;
    bool continuation = reachable;
    for (const auto &declarator : node.declarators) {
      Effect item;
      const auto *declaration = lexicalDeclarationAt(
          declarator.nameSpan, SourceLexicalDeclarationKind::ExplicitVariable,
          frame.lexicalCallable);
      if (!continuation) {
        if (declarator.initializer) {
          auto initializer =
              analyzeNode(*declarator.initializer, true, false, frame);
          initializer.normals.clear();
          mergeAbrupt(item, std::move(initializer));
        }
        mergeAbrupt(result, std::move(item));
        continue;
      }
      if (declaration == nullptr || !declaration->valid ||
          !declaration->binding.has_value() || !type.has_value()) {
        item.normalReachable = true;
        mergeAbrupt(result, std::move(item));
        continue;
      }
      if (frame.abstractFlowMode && frame.structuredControlDepth != 0) {
        bool itemNormal = true;
        if (declarator.initializer) {
          auto rhs = analyzeNode(*declarator.initializer, true, continuation,
                                 frame);
          if (rhs.unresolved.has_value()) {
            addDiagnostic(frame,
                          SourceDiagnosticKind::UnresolvedResultAlternatives,
                          rhs.unresolved->span,
                          "unresolved result computation cannot initialize an ordinary binding");
            rhs.incomplete = true;
          }
          itemNormal = rhs.normalReachable;
          rhs.normals.clear();
          mergeAbrupt(item, std::move(rhs));
        }
        item.normalReachable = itemNormal;
        continuation = itemNormal;
        mergeAbrupt(result, std::move(item));
        continue;
      }
      if (findNamedBindingById(frame, *declaration->binding) == nullptr) {
        const auto declared =
            declareUninitializedBinding(*declaration->binding, *type->mvmType);
        appendNamedBinding(
            frame, Binding{declarator.name, declaration->scope,
                           declared.binding, declared.diagnostic, std::nullopt,
                           std::nullopt});
      }
      bool initialized = declarator.initializer == nullptr;
      if (declarator.initializer) {
        auto rhs =
            analyzeNode(*declarator.initializer, true, continuation, frame);
        if (rhs.unresolved.has_value()) {
          addDiagnostic(frame,
                        SourceDiagnosticKind::UnresolvedResultAlternatives,
                        rhs.unresolved->span,
                        "unresolved result computation cannot initialize an ordinary binding");
          rhs.incomplete = true;
        }
        const bool uniform = !rhs.unresolved.has_value() &&
            requireUniform(rhs.normals, declarator.nameSpan, frame);
        if (!rhs.unresolved.has_value() && rhs.normalReachable && uniform &&
            rhs.normals.size() == 1) {
          if (frame.abstractFlowMode &&
              !rhs.normals.front().sourceValue.has_value())
            initialized =
                flowAssignmentAccepted(node, *declaration->binding, frame);
          else
            initialized = applyCanonicalAssignment(
                *declaration->binding, declarator.name, declaration->scope,
                rhs.normals.front(), declarator.nameSpan, frame,
                tool::PerfDetail::Qv011Origin::declarationInitialization);
        }
        rhs.normals.clear();
        mergeAbrupt(item, std::move(rhs));
      }
      item.normalReachable = initialized;
      if (!initialized)
        item.incomplete = true;
      continuation = initialized;
      mergeAbrupt(result, std::move(item));
    }
    result.normalReachable = continuation;
    if (result.normalReachable && demanded)
      result.normals.push_back(unitValue(node.span));
    return result;
  }

  // Gate D: dedicated persistent exact-classification declaration
  // (`Rational ? Irrational x`, either spelling order). The declared
  // domain {Rational, Irrational} is validated against the
  // AUTHORITATIVE resolved types - spelling alone is never evidence.
  // Every declarator begins Uninitialized: U is an Empty slot with NO
  // RuntimeValueInstance, and the declared-domain fact rides on the
  // binding fact as metadata (never a third type, never a union).
  [[nodiscard]] Effect analyzeExactClassDeclaration(
      const SourceSyntaxNode &node, bool demanded, bool reachable,
      Frame &frame) {
    const auto resolveDomainMember =
        [&](const std::optional<SourceTypeReferenceSyntax> &spelling)
        -> std::optional<FunctionResultValueType> {
      if (!spelling.has_value())
        return std::nullopt;
      const auto type = resolveSourceSemanticType(*spelling, typeContext_);
      if (!type.has_value() ||
          type->kind != FunctionResultValueTypeKind::Mvm ||
          !type->mvmType.has_value() ||
          !semantics::isExactClassDomainMember(*type->mvmType))
        return std::nullopt;
      return type;
    };
    const auto first = resolveDomainMember(node.resultType);
    const auto second = resolveDomainMember(node.domainType);
    const bool domainValid = first.has_value() && second.has_value() &&
                             *first->mvmType != *second->mvmType;
    // The parser already rejects every non-canonical spelling pair with
    // its own structural diagnostic; this layer reports only the case
    // spelling cannot see (a canonical spelling resolving to something
    // other than the builtin exact classes, e.g. nominal shadowing).
    const bool canonicalSpellingPair =
        node.resultType.has_value() && node.domainType.has_value() &&
        ((node.resultType->spelling == "Rational" &&
          node.domainType->spelling == "Irrational") ||
         (node.resultType->spelling == "Irrational" &&
          node.domainType->spelling == "Rational"));
    if (!domainValid && canonicalSpellingPair)
      addDiagnostic(
          frame, SourceDiagnosticKind::UnsupportedSourceType,
          node.domainType.has_value() ? node.domainType->span : node.span,
          "exact-classification declaration domain is not exactly "
          "Rational ? Irrational");

    Effect result;
    bool continuation = reachable;
    for (const auto &declarator : node.declarators) {
      Effect item;
      const auto *declaration = lexicalDeclarationAt(
          declarator.nameSpan, SourceLexicalDeclarationKind::ExplicitVariable,
          frame.lexicalCallable);
      if (!continuation) {
        if (declarator.initializer) {
          auto initializer =
              analyzeNode(*declarator.initializer, true, false, frame);
          initializer.normals.clear();
          mergeAbrupt(item, std::move(initializer));
        }
        mergeAbrupt(result, std::move(item));
        continue;
      }
      if (declaration == nullptr || !declaration->valid ||
          !declaration->binding.has_value() || !domainValid) {
        item.normalReachable = true;
        mergeAbrupt(result, std::move(item));
        continue;
      }
      if (frame.abstractFlowMode && frame.structuredControlDepth != 0) {
        bool itemNormal = true;
        if (declarator.initializer) {
          auto rhs = analyzeNode(*declarator.initializer, true, continuation,
                                 frame);
          // Gate D (D3): the destination of this initializer is THIS
          // declaration's own validated domain (the flow fact is only
          // installed by this very declaration), so the covered-set
          // check alone is the absorption authority here.
          if (rhs.unresolved.has_value() &&
              !exactClassForkCoveredByDomain(rhs)) {
            addDiagnostic(frame,
                          SourceDiagnosticKind::UnresolvedResultAlternatives,
                          rhs.unresolved->span,
                          "unresolved result computation cannot initialize an ordinary binding");
            rhs.incomplete = true;
          }
          itemNormal = rhs.normalReachable;
          rhs.normals.clear();
          mergeAbrupt(item, std::move(rhs));
        }
        item.normalReachable = itemNormal;
        continuation = itemNormal;
        mergeAbrupt(result, std::move(item));
        continue;
      }
      if (findNamedBindingById(frame, *declaration->binding) == nullptr) {
        const auto declared =
            semantics::declareUninitializedExactClassBinding(
                *declaration->binding);
        appendNamedBinding(
            frame, Binding{declarator.name, declaration->scope,
                           declared.binding, declared.diagnostic, std::nullopt,
                           std::nullopt});
      }
      bool initialized = declarator.initializer == nullptr;
      if (declarator.initializer) {
        auto rhs =
            analyzeNode(*declarator.initializer, true, continuation, frame);
        // Gate D (D3): an unresolved fork initializer is absorbed by
        // THIS declared domain; anything else keeps the frozen
        // ordinary-context rejection.
        const bool absorbFork =
            rhs.unresolved.has_value() &&
            exactClassForkAbsorbable(*declarator.initializer,
                                     *declaration->binding, rhs, frame);
        if (rhs.unresolved.has_value() && !absorbFork) {
          addDiagnostic(frame,
                        SourceDiagnosticKind::UnresolvedResultAlternatives,
                        rhs.unresolved->span,
                        "unresolved result computation cannot initialize an ordinary binding");
          rhs.incomplete = true;
        }
        if (absorbFork) {
          initialized =
              rhs.normalReachable &&
              absorbExactClassFork(*declaration->binding, rhs,
                                   *declarator.initializer, frame);
        } else {
          const bool uniform = !rhs.unresolved.has_value() &&
              requireUniform(rhs.normals, declarator.nameSpan, frame);
          if (!rhs.unresolved.has_value() && rhs.normalReachable && uniform &&
              rhs.normals.size() == 1) {
            if (frame.abstractFlowMode &&
                !rhs.normals.front().sourceValue.has_value())
              initialized =
                  flowAssignmentAccepted(node, *declaration->binding, frame);
            else
              initialized = applyCanonicalAssignment(
                  *declaration->binding, declarator.name, declaration->scope,
                  rhs.normals.front(), declarator.nameSpan, frame);
          }
        }
        rhs.normals.clear();
        mergeAbrupt(item, std::move(rhs));
      }
      item.normalReachable = initialized;
      if (!initialized)
        item.incomplete = true;
      continuation = initialized;
      mergeAbrupt(result, std::move(item));
    }
    result.normalReachable = continuation;
    if (result.normalReachable && demanded)
      result.normals.push_back(unitValue(node.span));
    return result;
  }

  // TYPE-FIRST 0.0.1 `x op= rhs`: one EXISTING initialized assignable
  // binding target (never implicit-first-binding), one frozen underlying
  // operator on the target's fixed type, one exact-type write-back
  // through the frozen canonical assignment authority. Outward Unit —
  // compound assignment is never a value-producing expression. No
  // second arithmetic type checker exists: operand-type legality mirrors
  // the frozen binary authority (matching types, Int64/Float64
  // arithmetic only, String/Bool/Vector/nominal rejected).
  [[nodiscard]] Effect analyzeCompoundAssignment(const SourceSyntaxNode &node,
                                                 bool demanded, bool reachable,
                                                 Frame &frame) {
    auto rhs = analyzeNode(*node.children.front(), true, reachable, frame);
    if (rhs.unresolved.has_value()) {
      addDiagnostic(frame, SourceDiagnosticKind::UnresolvedResultAlternatives,
                    rhs.unresolved->span,
                    "unresolved result computation cannot be a compound-assignment operand");
      rhs.incomplete = true;
    }
    Effect result;
    if (!reachable) {
      rhs.normals.clear();
      mergeAbrupt(result, std::move(rhs));
      return result;
    }
    const bool uniform = requireUniform(rhs.normals, node.span, frame);
    bool assigned = false;
    const auto *resolution =
        lexicalResolution(node, SourceLexicalUseKind::AssignmentTarget);
    if (reachable && rhs.normalReachable && uniform &&
        rhs.normals.size() == 1) {
      if (resolution == nullptr ||
          resolution->kind == SourceLexicalResolutionKind::Unresolved) {
        addDiagnostic(frame, SourceDiagnosticKind::UnknownIdentifier,
                      node.nameSpan.value_or(node.span),
                      "compound assignment target has no visible binding");
      } else if (resolution->kind != SourceLexicalResolutionKind::LocalBinding ||
                 !resolution->binding.has_value()) {
        // InvalidAssignmentTarget / CaptureCandidate were diagnosed by the
        // lexical layer with the authoritative category.
      } else {
        auto *target = findNamedBindingById(frame, *resolution->binding);
        if (target == nullptr && frame.abstractFlowMode) {
          // Abstract lane: a binding declared inside structured control
          // (e.g. a nested loop's one-time header initializer) deliberately
          // has NO concrete binding fact — concrete registries carry one
          // representative iteration only, so the control-flow fixed point
          // is the authoritative fact source there (the SAME law the
          // identifier lane already applies). Init/type legality mirror
          // the concrete checks exactly; a missing or uninitialized flow
          // fact is diagnosed by the control-flow authority, never
          // duplicated here.
          const auto flow = flowFactBefore(node, *resolution->binding, frame);
          if (flow.has_value() && flow->core.init == InitState::Initialized) {
            if (rhs.normals.front().type !=
                FunctionResultValueType::mvm(flow->core.type)) {
              addDiagnostic(frame, SourceDiagnosticKind::InvalidOperandType,
                            node.span,
                            "compound assignment operand type does not match "
                            "the binding's fixed type");
            } else if (flow->core.type != MvmTypeKind::Int64 &&
                       flow->core.type != MvmTypeKind::Float64) {
              addDiagnostic(frame, SourceDiagnosticKind::InvalidOperandType,
                            node.span,
                            "compound assignment has no authorized arithmetic "
                            "for this binding type");
            } else {
              assigned =
                  flowAssignmentAccepted(node, *resolution->binding, frame);
            }
          }
        } else if (target == nullptr) {
          addDiagnostic(frame,
                        SourceDiagnosticKind::AssignmentTransferUnavailable,
                        node.span,
                        "compound assignment target has no concrete binding "
                        "fact");
        } else if (target->fact.init != InitState::Initialized) {
          addDiagnostic(frame, SourceDiagnosticKind::UseOfUninitializedBinding,
                        node.nameSpan.value_or(node.span),
                        "compound assignment target is not initialized");
        } else if (rhs.normals.front().type !=
                   FunctionResultValueType::mvm(target->fact.type)) {
          addDiagnostic(frame, SourceDiagnosticKind::InvalidOperandType,
                        node.span,
                        "compound assignment operand type does not match the "
                        "binding's fixed type");
        } else if (target->fact.type != MvmTypeKind::Int64 &&
                   target->fact.type != MvmTypeKind::Float64) {
          addDiagnostic(frame, SourceDiagnosticKind::InvalidOperandType,
                        node.span,
                        "compound assignment has no authorized arithmetic for "
                        "this binding type");
        } else if (frame.abstractFlowMode) {
          assigned = flowAssignmentAccepted(node, *resolution->binding, frame);
        } else {
          // ONE resolved target identity, one computed fresh value, one
          // assignment-back — never `x = x op rhs` textual re-resolution.
          const auto computed = registerOwnedValue(
              frame, FunctionResultValueType::mvm(target->fact.type),
              node.span, TransferKind::Copy);
          assigned = applyCanonicalAssignment(
              *resolution->binding, node.text, resolution->useScope, computed,
              node.span, frame);
        }
      }
    } else if (reachable && rhs.normalReachable && rhs.normals.size() != 1) {
      addDiagnostic(frame, SourceDiagnosticKind::AssignmentTransferUnavailable,
                    node.span,
                    "compound assignment requires one precise operand value "
                    "fact");
    }
    result.normalReachable =
        reachable && rhs.normalReachable && uniform && assigned;
    if (result.normalReachable && demanded)
      result.normals.push_back(unitValue(node.span));
    rhs.normals.clear();
    mergeAbrupt(result, std::move(rhs));
    if (!uniform || (reachable && rhs.normalReachable && !assigned))
      result.incomplete = true;
    return result;
  }

  // TYPE-FIRST 0.0.1 `i++` / `i--`: statement-only mutation sugar.
  // Increment type domain audit result: Int64 ONLY. The unit increment
  // is the frozen Int64 + Int64 authority applied to the constant 1;
  // Float64 has no exact-type unit-increment authority without
  // inventing numeric-literal conversion, so Float64 ++/-- is Invalid.
  // Outward Unit; never a value expression; chaining is not a form the
  // parser builds.
  [[nodiscard]] Effect analyzeIncrementStatement(const SourceSyntaxNode &node,
                                                 bool demanded, bool reachable,
                                                 Frame &frame) {
    Effect result;
    if (!reachable)
      return result;
    bool mutated = false;
    const auto *resolution =
        lexicalResolution(node, SourceLexicalUseKind::AssignmentTarget);
    if (resolution == nullptr ||
        resolution->kind == SourceLexicalResolutionKind::Unresolved) {
      addDiagnostic(frame, SourceDiagnosticKind::UnknownIdentifier,
                    node.nameSpan.value_or(node.span),
                    "postfix increment target has no visible binding");
    } else if (resolution->kind != SourceLexicalResolutionKind::LocalBinding ||
               !resolution->binding.has_value()) {
      // InvalidAssignmentTarget / CaptureCandidate were diagnosed by the
      // lexical layer with the authoritative category.
    } else {
      auto *target = findNamedBindingById(frame, *resolution->binding);
      if (target == nullptr && frame.abstractFlowMode) {
        // Abstract lane: a binding declared inside structured control
        // (e.g. a nested loop's one-time header initializer) deliberately
        // has NO concrete binding fact — concrete registries carry one
        // representative iteration only, so the control-flow fixed point
        // is the authoritative fact source there (the SAME law the
        // identifier lane already applies). Init/type legality mirror the
        // concrete checks exactly; a missing or uninitialized flow fact
        // is diagnosed by the control-flow authority, never duplicated
        // here.
        const auto flow = flowFactBefore(node, *resolution->binding, frame);
        if (flow.has_value() && flow->core.init == InitState::Initialized) {
          if (flow->core.type != MvmTypeKind::Int64) {
            addDiagnostic(frame, SourceDiagnosticKind::InvalidOperandType,
                          node.nameSpan.value_or(node.span),
                          "postfix increment/decrement requires an Int64 binding");
          } else {
            mutated = flowAssignmentAccepted(node, *resolution->binding, frame);
          }
        }
      } else if (target == nullptr) {
        addDiagnostic(frame,
                      SourceDiagnosticKind::AssignmentTransferUnavailable,
                      node.span,
                      "postfix increment target has no concrete binding fact");
      } else if (target->fact.init != InitState::Initialized) {
        addDiagnostic(frame, SourceDiagnosticKind::UseOfUninitializedBinding,
                      node.nameSpan.value_or(node.span),
                      "postfix increment target is not initialized");
      } else if (target->fact.type != MvmTypeKind::Int64) {
        addDiagnostic(frame, SourceDiagnosticKind::InvalidOperandType,
                      node.nameSpan.value_or(node.span),
                      "postfix increment/decrement requires an Int64 binding");
      } else if (frame.abstractFlowMode) {
        mutated = flowAssignmentAccepted(node, *resolution->binding, frame);
      } else {
        const auto computed = registerOwnedValue(
            frame, FunctionResultValueType::mvm(MvmTypeKind::Int64), node.span,
            TransferKind::Copy);
        mutated = applyCanonicalAssignment(
            *resolution->binding, node.text, resolution->useScope, computed,
            node.span, frame);
      }
    }
    result.normalReachable = reachable && mutated;
    if (result.normalReachable && demanded)
      result.normals.push_back(unitValue(node.span));
    if (reachable && !mutated)
      result.incomplete = true;
    return result;
  }

  [[nodiscard]] bool
  installIterationBinding(BindingId lexicalBinding, LexicalScopeId lexicalScope,
                          std::string_view name,
                          const SourceIterationResolution &resolution,
                          SourceSpan span, Frame &frame) {
    if (resolution.kind !=
            SourceIterationResolutionKind::KnownFreshOwnedElement ||
        !resolution.elementType.has_value() ||
        resolution.elementType->kind != FunctionResultValueTypeKind::Mvm) {
      addDiagnostic(frame, SourceDiagnosticKind::InvalidIterationSemantics,
                    span,
                    "known iteration result cannot initialize a loop binding");
      return false;
    }

    const auto declared = declareUninitializedBinding(
        lexicalBinding, *resolution.elementType->mvmType);
    const auto initialized = initializeFreshValueIntoUninitializedBinding(
        frame.values, frame.cleanup, declared.binding, newValue(frame),
        frame.scope);
    if (!initialized.has_value()) {
      addDiagnostic(frame, SourceDiagnosticKind::InvalidIterationSemantics,
                    span,
                    "canonical fresh element initialization rejected state");
      return false;
    }
    appendPredicatePreservingScalarValue(frame, initialized->createdValue);
    frame.provenance.push_back(
        ValueLifetimeProvenance::localRoot(initialized->createdValue.value));
    if (initialized->cleanup.has_value())
      frame.cleanup.push_back(*initialized->cleanup);
    if (findNamedBindingById(frame, lexicalBinding) != nullptr) {
      addDiagnostic(frame, SourceDiagnosticKind::InvalidIterationSemantics,
                    span, "iteration binding installation failed");
      return false;
    }
    appendNamedBinding(frame,
                       Binding{std::string{name}, lexicalScope,
                               initialized->binding, std::nullopt,
                               std::nullopt, std::nullopt});
    return true;
  }

  [[nodiscard]] Effect analyzeLoop(const SourceSyntaxNode &node, bool demanded,
                                   bool reachable, Frame &frame) {
    Effect result;
    bool loopReachable = reachable;
    if (node.kind == SourceSyntaxKind::While && node.whileInitializer) {
      // One-time header initializer: ORDINARY statement semantics (the
      // Assignment path), evaluated once before the condition. It owns
      // no new binding/assignment rules: first binding vs existing
      // binding, TypeSemantics, Copy/Move, and cleanup follow the
      // frozen analyzeAssignment machinery exactly. If the initializer
      // does not complete normally, the loop never runs.
      auto initializer =
          analyzeNode(*node.whileInitializer, false, reachable, frame);
      const bool initializerNormal = initializer.normalReachable;
      mergeAbrupt(result, std::move(initializer));
      if (!initializerNormal) {
        result.normalReachable = false;
        return result;
      }
    }
    auto header =
        analyzeNode(*node.children.front(), true, loopReachable, frame);
    // Header evaluation belongs to the enclosing callable path. Everything
    // created after this point belongs to one possible body iteration and is
    // removed from callable-persistent normal state when the body scope exits.
    // Concrete registries are evaluated once only to produce expression and
    // result facts. SourceControlFlowAnalysis owns the loop fixed point; this
    // save/restore merely prevents one representative iteration's temporary
    // registry from becoming callable-final concrete state.
    auto bodyState = saveConcreteIterationState(frame);
    bool headerNormal = header.normalReachable;
    bool bodySemanticsKnown = true;
    if (node.kind == SourceSyntaxKind::While) {
      headerNormal =
          headerNormal &&
          requireUniformType(header.normals,
                             FunctionResultValueType::mvm(MvmTypeKind::Bool),
                             node.children.front()->span, frame);
    } else if (headerNormal) {
      if (header.normals.size() != 1) {
        addDiagnostic(frame,
                      SourceDiagnosticKind::IterationSemanticsUnavailable,
                      node.children.front()->span,
                      "iteration requires one precise iterable value fact");
        bodySemanticsKnown = false;
        result.incomplete = true;
      } else {
        const auto &iterable = header.normals.front();
        const auto resolution =
            iterationAuthority_.resolve(SourceIterationQuery{
                iterable.type, iterable.ownership, iterable.relation.kind,
                node.children.front()->span});
        switch (resolution.kind) {
        case SourceIterationResolutionKind::KnownFreshOwnedElement:
          if (const auto *binder =
                  lexicalDeclarationAt(node.nameSpan.value_or(node.span),
                                       SourceLexicalDeclarationKind::LoopBinder,
                                       frame.lexicalCallable);
              binder != nullptr && binder->binding.has_value()) {
            bodySemanticsKnown = installIterationBinding(
                *binder->binding, binder->scope, node.text, resolution,
                node.span, frame);
          } else {
            bodySemanticsKnown = false;
          }
          if (!bodySemanticsKnown)
            result.incomplete = true;
          break;
        case SourceIterationResolutionKind::Unknown:
          addDiagnostic(frame,
                        SourceDiagnosticKind::IterationSemanticsUnavailable,
                        node.children.front()->span,
                        "iteration element semantics are unknown");
          bodySemanticsKnown = false;
          result.incomplete = true;
          break;
        case SourceIterationResolutionKind::Unsupported:
          addDiagnostic(
              frame, SourceDiagnosticKind::IterationSemanticsUnsupported,
              node.children.front()->span,
              "iterable has no supported iteration semantics");
          bodySemanticsKnown = false;
          result.incomplete = true;
          break;
        case SourceIterationResolutionKind::Invalid:
          addDiagnostic(
              frame, SourceDiagnosticKind::InvalidIterationSemantics,
              node.children.front()->span,
              "iteration authority rejected the iterable semantic fact");
          bodySemanticsKnown = false;
          result.incomplete = true;
          break;
        }
      }
    }
    header.normals.clear();
    mergeAbrupt(result, std::move(header));
    ++frame.loopDepth;
    ++frame.structuredControlDepth;
    auto body =
        analyzeNode(*node.children[1], false,
                    reachable && headerNormal && bodySemanticsKnown, frame);
    --frame.structuredControlDepth;
    --frame.loopDepth;
    restoreConcreteIterationState(frame, std::move(bodyState));
    body.breakTransfer = false;
    body.continueTransfer = false;
    mergeAbrupt(result, std::move(body));
    // Ordinary loops have a zero-iteration normal path and produce Unit.
    result.normalReachable = reachable && headerNormal;
    if (result.normalReachable && demanded)
      result.normals.push_back(unitValue(node.span));
    return result;
  }

  [[nodiscard]] Effect analyzeLoopTransfer(const SourceSyntaxNode &node,
                                           bool reachable, Frame &frame) {
    Effect effect;
    if (frame.loopDepth == 0) {
      addDiagnostic(frame,
                    node.kind == SourceSyntaxKind::Break
                        ? SourceDiagnosticKind::BreakOutsideLoop
                        : SourceDiagnosticKind::ContinueOutsideLoop,
                    node.span, "loop transfer has no enclosing loop target");
      effect.incomplete = true;
      return effect;
    }
    if (reachable) {
      effect.breakTransfer = node.kind == SourceSyntaxKind::Break;
      effect.continueTransfer = node.kind == SourceSyntaxKind::Continue;
    }
    return effect;
  }

  // Gate G ordinary-read projection. The full Gate D declaration protocol is
  // always attached as declaredProtocol. A singleton flow set produces one
  // ordinary Copy value; Q|I keeps the pre-Gate-G unresolved-outcome shape.
  // U/Maybe are rejected before this function. Thus flow knowledge changes
  // value reading but never changes handle/direct-forwarding authority.
  [[nodiscard]] Effect exactClassReadEffect(const SourceSyntaxNode &node,
                                            bool demanded, bool reachable,
                                            Frame &frame, BindingId binding,
                                            ExactClassPossibilities
                                                possibilities,
                                            const Binding *concreteBinding) {
    Effect result;
    result.normalReachable = reachable;
    const Effect::UnresolvedResult protocol{
        {FunctionResultAlternative{
             FunctionResultValueType::mvm(MvmTypeKind::Rational),
             FunctionResultAlternativeRole::Normal, 0},
         FunctionResultAlternative{
             FunctionResultValueType::mvm(MvmTypeKind::Irrational),
             FunctionResultAlternativeRole::Normal, 1}},
        node.span};
    result.declaredProtocol = protocol;
    std::optional<SemanticType> narrowedType;
    if (possibilities == ExactClassPossibilities::Rational)
      narrowedType = MvmTypeKind::Rational;
    else if (possibilities == ExactClassPossibilities::Irrational)
      narrowedType = MvmTypeKind::Irrational;
    if (narrowedType.has_value()) {
      if (!demanded)
        return result;
      std::optional<ValueInstanceId> concreteIdentity;
      if (concreteBinding != nullptr) {
        const auto candidate = concreteBinding->fact.identity.exactValue();
        if (candidate.has_value())
          for (const auto &record : frame.values)
            if (record.value == *candidate && record.type == *narrowedType) {
              concreteIdentity = candidate;
              break;
            }
      }
      result.normals.push_back(TypedValue{
          FunctionResultValueType::mvm(*narrowedType),
          FunctionResultOwnership::Owned,
          FunctionResultRelation::semanticallyIndependent(), std::nullopt,
          TransferKind::Copy, binding, concreteIdentity, node.span,
          ArgumentAuthorityWitness::directSource(binding, concreteIdentity)});
      return result;
    }
    if (possibilities != ExactClassPossibilities::Both) {
      addDiagnostic(frame, SourceDiagnosticKind::AnalysisIncomplete, node.span,
                    "classification read has an impossible active-class mask");
      result.incomplete = true;
      return result;
    }
    result.unresolved = protocol;
    if (!demanded) {
      addDiagnostic(
          frame, SourceDiagnosticKind::UnresolvedResultAlternatives, node.span,
          "exact-classification binding read has unresolved result alternatives; use handle, discard, or exact direct forwarding");
      result.incomplete = true;
    }
    return result;
  }

  [[nodiscard]] Effect analyzeIdentifier(const SourceSyntaxNode &node,
                                         bool demanded, bool reachable,
                                         Frame &frame) {
    if (tool::PerfDetail::enabled())
      ++tool::PerfDetail::resultIdentifierReads;
    const auto *resolution =
        lexicalResolution(node, SourceLexicalUseKind::Identifier);
    if (resolution == nullptr ||
        resolution->kind == SourceLexicalResolutionKind::Unresolved) {
      addDiagnostic(frame, SourceDiagnosticKind::UnknownIdentifier, node.span,
                    "identifier has no resolved source binding");
      Effect effect;
      effect.incomplete = true;
      return effect;
    }
    if (resolution->kind == SourceLexicalResolutionKind::CaptureCandidate) {
      Effect effect;
      effect.incomplete = true;
      return effect;
    }
    if (resolution->kind != SourceLexicalResolutionKind::LocalBinding ||
        !resolution->binding.has_value()) {
      addDiagnostic(frame, SourceDiagnosticKind::AnalysisIncomplete, node.span,
                    "lexical symbol has no runtime value semantics");
      Effect effect;
      effect.incomplete = true;
      return effect;
    }
    auto *found = findNamedBindingById(frame, *resolution->binding);
    if (found != nullptr &&
        found->capabilityValidity != CallCapabilityValidity::Valid) {
      addDiagnostic(frame, SourceDiagnosticKind::UseAfterConsume, node.span,
                    "binding alias is rooted in a consumed value");
      Effect effect;
      effect.incomplete = true;
      return effect;
    }
    if (frame.abstractFlowMode) {
      const auto flow = flowFactBefore(node, *resolution->binding, frame);
      if (!flow.has_value() || flow->core.init != InitState::Initialized) {
        Effect effect;
        effect.incomplete = true;
        return effect;
      }
      if (flow->core.declaredDomain.has_value() ||
          (found != nullptr && found->fact.declaredDomain.has_value()))
        return exactClassReadEffect(
            node, demanded, reachable, frame, *resolution->binding,
            flow->core.exactClassPossibilities, found);
      if (found != nullptr && found->fact.type != flow->core.type) {
        addDiagnostic(frame, SourceDiagnosticKind::AnalysisIncomplete,
                      node.span,
                      "abstract and concrete binding types disagree");
        Effect effect;
        effect.incomplete = true;
        return effect;
      }
      if (found != nullptr && frame.functionSyntax != nullptr &&
          !frame.structuredAssignments.bindingAssignedBefore(
              *resolution->binding, node.span.begin)) {
        const auto concrete = typedValueForBinding(*found, node.span);
        if (concrete.has_value())
          return valueEffect(*concrete, demanded, reachable);

        // A concrete representative may legitimately remain
        // Uninitialized(None) when the fixed-point flow has established the
        // binding through an abstract value. Any other missing-exact shape is
        // an internal inconsistency and must fail closed rather than being
        // laundered through the abstract adapter.
        if (found->fact.init != InitState::Uninitialized ||
            found->fact.identity.kind() != IdentityState::Kind::None) {
          addDiagnostic(frame, SourceDiagnosticKind::AnalysisIncomplete,
                        node.span,
                        "concrete binding lacks a valid exact current value");
          Effect effect;
          effect.incomplete = true;
          return effect;
        }
      }
      const auto type = FunctionResultValueType::mvm(flow->core.type);
      // Struct v0 Closure S5: the abstract identifier lane derives the
      // transfer from the AUTHORITATIVE TypeSemantics (shared program
      // type context, intrinsic fallback) — the same law the concrete
      // lane applies (typedValueForBinding). The old hardcoded builtin
      // table misclassified Owned Move-mode NOMINALS as Copy, so a
      // structured-control function reading a Move aggregate would
      // record a Copy carrier transfer against the frozen Move law.
      // Unavailable semantics fail closed as Unknown, never as a
      // guessed lane.
      const auto transferSemantics =
          authoritativeTypeSemantics(flow->core.type);
      const auto transfer =
          !transferSemantics.has_value()
              ? TransferKind::Unknown
              : (transferSemantics->assignmentMode == AssignmentMode::Move
                     ? (flow->ownership == SourceOwnershipFlowState::Owned
                            ? TransferKind::Move
                            : TransferKind::Unknown)
                     : TransferKind::Copy);
      return valueEffect(
          TypedValue{type, FunctionResultOwnership::Owned,
                     FunctionResultRelation::semanticallyIndependent(),
                     std::nullopt, transfer, flow->core.binding, std::nullopt,
                     node.span},
          demanded, reachable);
    }
    if (found == nullptr) {
      addDiagnostic(
          frame, SourceDiagnosticKind::UseOfUninitializedBinding, node.span,
          "resolved lexical binding has no reachable initialized state");
      Effect effect;
      effect.incomplete = true;
      return effect;
    }
    const auto use = classifyBindingUse(found->fact, found->diagnostic);
    if (!use.has_value()) {
      addDiagnostic(frame, SourceDiagnosticKind::AnalysisIncomplete, node.span,
                    "binding state is not well formed for source use");
      Effect effect;
      effect.incomplete = true;
      return effect;
    }
    if (*use == BindingUseStatus::UseAfterMove) {
      addDiagnostic(frame, SourceDiagnosticKind::UseAfterMove, node.span,
                    "source binding was moved and is uninitialized");
      Effect effect;
      effect.incomplete = true;
      return effect;
    }
    if (*use == BindingUseStatus::UseOfUninitialized) {
      addDiagnostic(frame, SourceDiagnosticKind::UseOfUninitializedBinding,
                    node.span, "source binding has not been initialized");
      Effect effect;
      effect.incomplete = true;
      return effect;
    }
    if (found->fact.declaredDomain.has_value()) {
      const auto flow = flowFactBefore(node, *resolution->binding, frame);
      return exactClassReadEffect(
          node, demanded, reachable, frame, *resolution->binding,
          flow.has_value() ? flow->core.exactClassPossibilities
                           : ExactClassPossibilities::Both,
          found);
    }
    const auto concrete = typedValueForBinding(*found, node.span);
    if (!concrete.has_value()) {
      addDiagnostic(frame, SourceDiagnosticKind::AnalysisIncomplete, node.span,
                    "initialized binding lacks an exact concrete value");
      Effect effect;
      effect.incomplete = true;
      return effect;
    }
    return valueEffect(*concrete, demanded, reachable);
  }

  [[nodiscard]] Effect analyzeTypeObservation(const SourceSyntaxNode &node,
                                              bool demanded, bool reachable,
                                              Frame &frame) {
    if (!reachable)
      return Effect{};
    if (node.children.size() != 1 ||
        (node.children.front()->kind != SourceSyntaxKind::Identifier &&
         node.children.front()->kind !=
             SourceSyntaxKind::MathematicalVariable)) {
      addDiagnostic(frame, SourceDiagnosticKind::InvalidTypeObservation,
                    node.span,
                    "type observation requires one stable lexical binding");
      Effect effect;
      effect.incomplete = true;
      return effect;
    }
    const auto &root = *node.children.front();
    const auto *use = lexicalResolution(root, SourceLexicalUseKind::Identifier);
    if (use == nullptr || !use->binding.has_value()) {
      addDiagnostic(frame, SourceDiagnosticKind::InvalidTypeObservation,
                    root.span, "type observation binding is unresolved");
      Effect effect;
      effect.incomplete = true;
      return effect;
    }
    bool classificationBinding = false;
    if (const auto *found = findNamedBindingById(frame, *use->binding))
      classificationBinding = found->fact.declaredDomain.has_value();
    if (frame.abstractFlowMode) {
      const auto flow = flowFactBefore(node, *use->binding, frame);
      classificationBinding =
          classificationBinding ||
          (flow.has_value() && flow->core.declaredDomain.has_value());
    }
    if (!classificationBinding) {
      addDiagnostic(
          frame, SourceDiagnosticKind::InvalidTypeObservation, root.span,
          "type observation requires a persistent exact-classification binding");
      Effect effect;
      effect.incomplete = true;
      return effect;
    }
    SemanticType resultType = MvmTypeKind::TypeInfo;
    if (node.kind == SourceSyntaxKind::TypePredicate) {
      if (!node.typePattern.has_value() ||
          !resolveTypeObservationPattern(*node.typePattern).has_value()) {
        addDiagnostic(frame, SourceDiagnosticKind::InvalidTypeObservation,
                      node.typePattern.has_value() ? node.typePattern->span
                                                   : node.span,
                      "istype() pattern is not a supported static type pattern");
        Effect effect;
        effect.incomplete = true;
        return effect;
      }
      resultType = MvmTypeKind::Bool;
    }
    return valueEffect(registerOwnedValue(
                           frame, FunctionResultValueType::mvm(resultType),
                           node.span, TransferKind::Copy),
                       demanded, reachable);
  }

  [[nodiscard]] Effect analyzeUnary(const SourceSyntaxNode &node,
                                    bool demanded, bool reachable,
                                    Frame &frame) {
    auto operand = analyzeNode(*node.children[0], true, reachable, frame);
    if (operand.unresolved.has_value()) {
      addDiagnostic(frame, SourceDiagnosticKind::UnresolvedResultAlternatives,
                    operand.unresolved->span,
                    "unresolved result computation cannot be a unary operand");
      operand.incomplete = true;
    }
    const bool operandNormal = operand.normalReachable;
    std::optional<FunctionResultValueType> type;
    if (operandNormal && operand.normals.size() == 1 && node.text == "-" &&
        operand.normals[0].type.kind == FunctionResultValueTypeKind::Mvm) {
      const auto mvm = *operand.normals[0].type.mvmType;
      if (mvm == MvmTypeKind::Int64 || mvm == MvmTypeKind::Float64)
        type = operand.normals[0].type;
    }
    Effect result;
    if (operandNormal && !type.has_value()) {
      addDiagnostic(frame, SourceDiagnosticKind::InvalidOperandType, node.span,
                    "unary operand has no authorized scalar negation");
      result.incomplete = true;
    }
    operand.normals.clear();
    mergeAbrupt(result, std::move(operand));
    result.normalReachable = reachable && operandNormal && type.has_value();
    if (result.normalReachable && demanded)
      result.normals.push_back(
          registerOwnedValue(frame, *type, node.span, TransferKind::Copy));
    return result;
  }

  [[nodiscard]] Effect analyzeBinary(const SourceSyntaxNode &node,
                                     bool demanded, bool reachable,
                                     Frame &frame) {
    auto lhs = analyzeNode(*node.children[0], true, reachable, frame);
    if (lhs.unresolved.has_value()) {
      addDiagnostic(frame, SourceDiagnosticKind::UnresolvedResultAlternatives,
                    lhs.unresolved->span,
                    "unresolved result computation cannot be a binary operand");
      lhs.incomplete = true;
    }
    auto rhs = analyzeNode(*node.children[1], true,
                           reachable && lhs.normalReachable, frame);
    if (rhs.unresolved.has_value()) {
      addDiagnostic(frame, SourceDiagnosticKind::UnresolvedResultAlternatives,
                    rhs.unresolved->span,
                    "unresolved result computation cannot be a binary operand");
      rhs.incomplete = true;
    }
    Effect result;
    const bool operandsNormal = lhs.normalReachable && rhs.normalReachable;
    std::optional<FunctionResultValueType> type;
    // Numeric classification fork v0 (N1): a mathematically non-closed
    // operation over the exact-real classification classes is a SECOND
    // producer kind of the unresolved-outcome machinery. Consultation
    // runs BEFORE the ordinary exact-type law (which would reject every
    // classification row, mixed or not); the
    // NumericClassificationAuthority alone decides Ordinary vs Fork vs
    // unauthorized.
    std::optional<Effect::UnresolvedResult> classificationFork;
    if (operandsNormal && lhs.normals.size() == 1 &&
        rhs.normals.size() == 1 &&
        lhs.normals[0].type.kind == FunctionResultValueTypeKind::Mvm &&
        rhs.normals[0].type.kind == FunctionResultValueTypeKind::Mvm &&
        lhs.normals[0].type.mvmType.has_value() &&
        rhs.normals[0].type.mvmType.has_value() &&
        (isNumericClassificationClass(*lhs.normals[0].type.mvmType) ||
         isNumericClassificationClass(*rhs.normals[0].type.mvmType))) {
      const auto operation = [&node]()
          -> std::optional<NumericBinaryArithmeticOperator> {
        if (node.text == "+")
          return NumericBinaryArithmeticOperator::Add;
        if (node.text == "-")
          return NumericBinaryArithmeticOperator::Subtract;
        if (node.text == "*")
          return NumericBinaryArithmeticOperator::Multiply;
        // Division (partiality is a completion question) and comparisons
        // have no classification authority in v0.
        return std::nullopt;
      }();
      const auto verdict =
          operation.has_value()
              ? classifyNumericBinaryOperation(
                    *operation, *lhs.normals[0].type.mvmType,
                    *rhs.normals[0].type.mvmType)
              : std::nullopt;
      if (verdict.has_value()) {
        if (verdict->isOrdinary()) {
          type = FunctionResultValueType::mvm(verdict->ordinaryType());
        } else {
          // Genuine fork: exactly two NORMAL alternatives in the frozen
          // {Rational, Irrational} presentation order; identity is
          // set-like downstream.
          classificationFork = Effect::UnresolvedResult{
              {FunctionResultAlternative{
                   FunctionResultValueType::mvm(verdict->forkFirst()),
                   FunctionResultAlternativeRole::Normal, 0},
               FunctionResultAlternative{
                   FunctionResultValueType::mvm(verdict->forkSecond()),
                   FunctionResultAlternativeRole::Normal, 1}},
              node.span};
        }
      }
      // Unauthorized (nullopt): falls through to the existing
      // InvalidOperandType rejection below.
    } else if (operandsNormal && lhs.normals.size() == 1 &&
               rhs.normals.size() == 1 &&
               lhs.normals[0].type == rhs.normals[0].type &&
               lhs.normals[0].type.kind == FunctionResultValueTypeKind::Mvm) {
      const auto mvm = *lhs.normals[0].type.mvmType;
      const bool comparison = node.text == "<" || node.text == "<=" ||
                              node.text == ">" || node.text == ">=" ||
                              node.text == "==" || node.text == "!=";
      const bool arithmetic = node.text == "+" || node.text == "-" ||
                              node.text == "*" || node.text == "/";
      // String v0 has NO operators: comparison/concatenation fail closed
      // through the ordinary operand-type authority (the flow layer
      // carries the authoritative Invalid verdict). Float32 and TypeInfo
      // likewise have no comparison authority in 0.0.3 (the DLR operator
      // matrix authorizes comparisons only for Int64, Float64, Bool,
      // VectorFloat64, and nominal Struct); excluding them here drops
      // their comparisons into the same InvalidOperandType rejection.
      if (mvm != MvmTypeKind::String && mvm != MvmTypeKind::Float32 &&
          mvm != MvmTypeKind::TypeInfo) {
        if (comparison)
          type = FunctionResultValueType::mvm(MvmTypeKind::Bool);
        else if (arithmetic &&
                 (mvm == MvmTypeKind::Int64 || mvm == MvmTypeKind::Float64))
          type = lhs.normals[0].type;
      }
    }
    if (operandsNormal && !type.has_value() &&
        !classificationFork.has_value()) {
      addDiagnostic(frame, SourceDiagnosticKind::InvalidOperandType, node.span,
                    "binary operands do not have an authorized common type");
      result.incomplete = true;
    }
    lhs.normals.clear();
    rhs.normals.clear();
    mergeAbrupt(result, std::move(lhs));
    mergeAbrupt(result, std::move(rhs));
    if (classificationFork.has_value()) {
      // EXACT mirror of the analyzeCall nontrivial-contract block: every
      // downstream consumer (tail, return, try, handle, discard, and the
      // ordinary value-context rejections) is producer-kind-agnostic and
      // pattern-matches only the alternative set.
      result.normalReachable = reachable && operandsNormal;
      result.unresolved = *classificationFork;
      // TD-05: the same canonical descriptor is what the handler adapter
      // consumes; there is no second protocol representation.
      result.declaredProtocol = result.unresolved;
      if (!demanded) {
        addDiagnostic(
            frame, SourceDiagnosticKind::UnresolvedResultAlternatives,
            node.span,
            "numeric classification fork has unresolved result alternatives; use handle, discard, or exact direct forwarding");
        result.incomplete = true;
      }
      return result;
    }
    result.normalReachable = reachable && operandsNormal && type.has_value();
    if (result.normalReachable && demanded)
      result.normals.push_back(
          registerOwnedValue(frame, *type, node.span, TransferKind::Copy));
    return result;
  }

  // N2 Gate C: interpolated String `$"..."`. Holes are ordinary
  // expressions evaluated strictly left-to-right (EO-0), each demanded.
  // Every hole must produce exactly one NORMAL value of a printable
  // type (the ONE printable domain, shared with the print/println
  // intrinsics); an unresolved fork in a hole is rejected through the
  // SAME UnresolvedResultAlternatives diagnostic family as a nested
  // result call — interpolation never becomes an implicit handler.
  // The interpolation result is one fresh owned String value (ordinary
  // String lifetime; the per-evaluation minting happens at runtime).
  [[nodiscard]] Effect analyzeInterpolation(const SourceSyntaxNode &node,
                                            bool demanded, bool reachable,
                                            Frame &frame) {
    Effect result;
    bool continuation = reachable;
    for (const auto &child : node.children) {
      auto hole = analyzeNode(*child, true, continuation, frame);
      if (hole.unresolved.has_value()) {
        addDiagnostic(frame, SourceDiagnosticKind::UnresolvedResultAlternatives,
                      hole.unresolved->span,
                      "interpolation hole must be resolved at its own "
                      "callable boundary");
        hole.incomplete = true;
      }
      continuation = continuation && hole.normalReachable;
      if (hole.normals.size() == 1) {
        const auto &holeValue = hole.normals.front();
        if (holeValue.type.kind != FunctionResultValueTypeKind::Mvm ||
            !holeValue.type.mvmType.has_value() ||
            !isPrintableV0(*holeValue.type.mvmType)) {
          addDiagnostic(frame, SourceDiagnosticKind::CallArgumentMismatch,
                        child->span,
                        "interpolation hole type is not printable in v0");
          hole.incomplete = true;
        }
        // The interpolation consumes hole TEMPORARIES at runtime (the
        // presentation observes them, then they are discharged) — mirror
        // the CallerRetains call-argument boundary: deactivate the
        // caller-owned cleanup obligation of evaluation-produced holes.
        // Named-binding holes are untouched (interpolation never
        // consumes bindings).
        if (holeValue.sourceValue.has_value()) {
          const bool named =
              holeValue.sourceBinding.has_value() &&
              findNamedBindingById(frame, *holeValue.sourceBinding) !=
                  nullptr;
          if (!named)
            for (auto &obligation : frame.cleanup)
              if (obligation.value == *holeValue.sourceValue &&
                  obligation.active)
                obligation.active = false;
        }
      } else if (hole.normalReachable) {
        hole.incomplete = true;
      }
      hole.normals.clear();
      mergeAbrupt(result, std::move(hole));
    }
    result.normalReachable = continuation;
    // Trivial single-NORMAL String protocol, mirroring an ordinary
    // String-producing expression.
    result.declaredProtocol = Effect::UnresolvedResult{
        {FunctionResultAlternative{
            FunctionResultValueType::mvm(
                SemanticType::builtin(BuiltinTypeKind::String)),
            FunctionResultAlternativeRole::Normal, 0}},
        node.span};
    if (demanded)
      result.normals.push_back(registerOwnedValue(
          frame,
          FunctionResultValueType::mvm(
              SemanticType::builtin(BuiltinTypeKind::String)),
          node.span, TransferKind::Copy));
    return result;
  }

  [[nodiscard]] Effect analyzeCall(const SourceSyntaxNode &node, bool demanded,
                                   bool reachable, Frame &frame) {
    if (tool::PerfDetail::enabled())
      ++tool::PerfDetail::resultCallSites;
    tool::PerfDetail::countPass(tool::PerfDetail::callSitesContract,
                                tool::PerfDetail::callSitesProduction,
                                tool::PerfDetail::callSitesOther, 1);
    tool::PerfDetail::Timer callTimer(tool::PerfDetail::resultCallNs);
    // Phase 5B.1-A + 5B.2: the ONE shared zero-clause classification
    // is authoritative for call RESULT semantics. ZeroFieldConstruction
    // enters the REAL construction evaluator (5B.2); Ambiguous fails
    // closed with the FLOW's canonical diagnostic only (no duplicate
    // here, no call resolution, no stale UnknownCallable).
    if (constructions_ != nullptr && node.children.empty()) {
      const auto classification = constructions_->classifyCallLike(node);
      if (classification ==
          SourceCallLikeClassification::ZeroFieldConstruction)
        return evaluateConstruction(node, demanded, reachable, frame);
      if (classification == SourceCallLikeClassification::Ambiguous) {
        Effect result;
        result.incomplete = true;
        return result;
      }
    }
    Effect result;
    std::vector<TypedValue> arguments;
    // PARAM-BOUNDARY-SURFACE: per-slot acknowledgement facts, parallel
    // to `arguments`. The marker itself is inert during evaluation — it
    // is consumed only by the boundary validation below.
    std::vector<bool> consumeAcknowledgements;
    bool continuation = reachable;
    std::size_t childIndex = 0;
    {
      tool::PerfDetail::Timer argsTimer(tool::PerfDetail::resultCallArgsNs);
      for (const auto &child : node.children) {
        const bool acknowledged =
            childIndex < node.argumentIntents.size() &&
            node.argumentIntents[childIndex].kind ==
                SourceCallBoundaryIntentKind::ConsumeAcknowledged;
        ++childIndex;
        auto argument = analyzeNode(*child, true, continuation, frame);
        if (argument.unresolved.has_value()) {
          addDiagnostic(frame, SourceDiagnosticKind::UnresolvedResultAlternatives,
                        argument.unresolved->span,
                        "nested result call must be resolved at its own callable boundary");
          argument.incomplete = true;
        }
        continuation = continuation && argument.normalReachable;
        if (argument.normals.size() == 1) {
          arguments.push_back(argument.normals[0]);
          consumeAcknowledgements.push_back(acknowledged);
        } else if (argument.normalReachable) {
          result.incomplete = true;
        }
        argument.normals.clear();
        mergeAbrupt(result, std::move(argument));
      }
    }
    if (!continuation) {
      // Earlier argument temporaries remain real side effects, but the outer
      // boundary is unreachable. Discharge their still-caller-owned cleanup
      // responsibilities on the argument abrupt route exactly once.
      for (const auto &argument : arguments) {
        if (!argument.sourceValue.has_value() ||
            !argument.sourceBinding.has_value() ||
            findNamedBindingById(frame, *argument.sourceBinding) != nullptr)
          continue;
        for (auto &obligation : frame.cleanup)
          if (obligation.value == *argument.sourceValue && obligation.active)
            obligation.active = false;
      }
      return result;
    }

    const auto *lexicalCallee =
        lexicalResolution(node, SourceLexicalUseKind::CallCallee);
    if (lexicalCallee != nullptr &&
        lexicalCallee->kind == SourceLexicalResolutionKind::CaptureCandidate) {
      result.incomplete = true;
      return result;
    }
    if (lexicalCallee != nullptr &&
        lexicalCallee->kind == SourceLexicalResolutionKind::LocalBinding) {
      addDiagnostic(frame, SourceDiagnosticKind::NotCallable, node.span,
                    "nearest lexical binding is not callable");
      result.incomplete = true;
      return result;
    }
    std::vector<FunctionResultValueType> argumentTypes;
    argumentTypes.reserve(arguments.size());
    for (const auto &argument : arguments)
      argumentTypes.push_back(argument.type);
    CallableResolution resolved{CallableResolutionStatus::UnknownCallable,
                                std::nullopt, {}};
    if (lexicalCallee != nullptr &&
        lexicalCallee->kind == SourceLexicalResolutionKind::LexicalSymbol &&
        lexicalCallee->symbol.has_value()) {
      tool::PerfDetail::Timer resolveTimer(
          tool::PerfDetail::resultCallResolveNs);
      resolved = callAuthority_.resolveInternal(
          *lexicalCallee->symbol, argumentTypes, node.span);
    } else {
      // N1.4 exact-sqrt construction intrinsic: consulted ONLY when the
      // callee did not resolve to a user-declared function (the
      // host-callable shadowing law). The ONE shared predicate decides;
      // the result class is computed from the literal value by the
      // compiler-owned construction authority — never by any expected
      // type downstream.
      const auto intrinsic = classifyExactSqrtCall(node);
      if (intrinsic.kind ==
          ExactSqrtCallClassification::Kind::Constructible) {
        result.normalReachable = continuation;
        // Trivial single-NORMAL protocol, mirroring an ordinary call:
        // the handler adapter can reject it like any trivial call.
        result.declaredProtocol = Effect::UnresolvedResult{
            {FunctionResultAlternative{
                FunctionResultValueType::mvm(intrinsic.resultClass),
                FunctionResultAlternativeRole::Normal, 0}},
            node.span};
        if (demanded)
          result.normals.push_back(registerOwnedValue(
              frame, FunctionResultValueType::mvm(intrinsic.resultClass),
              node.span, TransferKind::Copy));
        return result;
      }
      if (intrinsic.kind ==
          ExactSqrtCallClassification::Kind::InvalidArgument) {
        addDiagnostic(frame, SourceDiagnosticKind::CallArgumentMismatch,
                      node.span,
                      "exact sqrt construction requires one nonnegative "
                      "Int64 literal argument");
        result.incomplete = true;
        return result;
      }
      // N2 Gate B output intrinsics: print/println with one printable
      // argument produce Unit. The callee did not resolve to a
      // user-declared function (the shadowing law); the ONE shared
      // predicate decides printability from the argument's
      // already-computed result type. The trivial single-NORMAL Unit
      // protocol mirrors an ordinary Unit-returning call.
      const auto output = classifyOutputCall(
          node, argumentTypes.size() == 1 &&
                        argumentTypes.front().kind ==
                            FunctionResultValueTypeKind::Mvm
                    ? argumentTypes.front().mvmType
                    : std::nullopt);
      if (output.kind == OutputCallClassification::Kind::Printable) {
        result.normalReachable = continuation;
        result.declaredProtocol = Effect::UnresolvedResult{
            {FunctionResultAlternative{FunctionResultValueType::unit(),
                                       FunctionResultAlternativeRole::Normal,
                                       0}},
            node.span};
        if (demanded)
          result.normals.push_back(unitValue(node.span));
        return result;
      }
      if (output.kind == OutputCallClassification::Kind::InvalidArity) {
        addDiagnostic(frame, SourceDiagnosticKind::CallArgumentMismatch,
                      node.span,
                      "print/println require exactly one argument");
        result.incomplete = true;
        return result;
      }
      if (output.kind == OutputCallClassification::Kind::NotPrintable) {
        addDiagnostic(frame, SourceDiagnosticKind::CallArgumentMismatch,
                      node.span,
                      "print/println argument type is not printable in v0");
        result.incomplete = true;
        return result;
      }
      // Approximation Gate: approx.float32 / approx.float64 with one
      // exact-domain argument produce the floating target type. The
      // trivial single-NORMAL protocol mirrors an ordinary call. The
      // source value is OBSERVED (CallerRetains), never consumed.
      const auto approx = classifyApproxCall(
          node, argumentTypes.size() == 1 &&
                        argumentTypes.front().kind ==
                            FunctionResultValueTypeKind::Mvm
                    ? argumentTypes.front().mvmType
                    : std::nullopt);
      if (approx.kind == ApproxCallClassification::Kind::Approximable) {
        result.normalReachable = continuation;
        result.declaredProtocol = Effect::UnresolvedResult{
            {FunctionResultAlternative{
                FunctionResultValueType::mvm(approx.target),
                FunctionResultAlternativeRole::Normal, 0}},
            node.span};
        if (demanded)
          result.normals.push_back(registerOwnedValue(
              frame, FunctionResultValueType::mvm(approx.target), node.span,
              TransferKind::Copy));
        return result;
      }
      if (approx.kind == ApproxCallClassification::Kind::InvalidArity) {
        addDiagnostic(frame, SourceDiagnosticKind::CallArgumentMismatch,
                      node.span,
                      "approx.float32/approx.float64 require exactly one "
                      "argument");
        result.incomplete = true;
        return result;
      }
      if (approx.kind == ApproxCallClassification::Kind::NotApproximable) {
        addDiagnostic(frame, SourceDiagnosticKind::CallArgumentMismatch,
                      node.span,
                      "approx.* requires one exact numeric argument "
                      "(Int64, Rational, or Irrational)");
        result.incomplete = true;
        return result;
      }
      resolved = callAuthority_.resolveExternal(node.text, argumentTypes,
                                                node.span);
    }
    if (resolved.status != CallableResolutionStatus::Resolved ||
        !resolved.callable.has_value()) {
      SourceDiagnosticKind resolutionDiagnostic =
          SourceDiagnosticKind::ExpressionEffectUnavailable;
      if (resolved.status == CallableResolutionStatus::UnknownCallable)
        resolutionDiagnostic = SourceDiagnosticKind::UnknownCallable;
      else if (resolved.status ==
               CallableResolutionStatus::BorrowedLocalResultInvalid)
        resolutionDiagnostic = SourceDiagnosticKind::InvalidBorrowedResultEscape;
      else if (resolved.status ==
               CallableResolutionStatus::BorrowedResultRootUnavailable)
        resolutionDiagnostic = SourceDiagnosticKind::BorrowedResultLifetimeUnknown;
      // TD-04 closure: on an incomplete parse a completeness-derived
      // resolution failure ("no complete provisional contract") is causally
      // downstream of the syntax primaries and stays silent; genuine
      // name/lifetime primaries still surface.
      const bool downstreamOfSyntax =
          !syntaxComplete_ &&
          resolutionDiagnostic ==
              SourceDiagnosticKind::ExpressionEffectUnavailable;
      if (!downstreamOfSyntax)
        addDiagnostic(frame, resolutionDiagnostic, node.span,
                      resolved.message.empty()
                          ? "call has no complete canonical callable contract"
                          : resolved.message);
      result.incomplete = true;
      return result;
    }

    // TD-05: a resolved trivial single-NORMAL contract is published to the
    // handler adapter as its canonical declared protocol (the contract
    // constructor normalizes an ordinary result type to exactly one NORMAL
    // alternative). Nontrivial contracts are published below only after the
    // full application succeeds, preserving failure-path diagnostics.
    if (resolved.callable->contract.hasTrivialSingleNormalResultContract())
      result.declaredProtocol = Effect::UnresolvedResult{
          std::vector<FunctionResultAlternative>{
              resolved.callable->contract.resultAlternatives().begin(),
              resolved.callable->contract.resultAlternatives().end()},
          node.span};

    auto ownsCleanup = [&](ValueInstanceId value) {
      for (const auto &obligation : frame.cleanup)
        if (obligation.value == value && obligation.active)
          return true;
      return false;
    };
    const auto appendCallerBinding = [&](const Binding &binding,
                                         auto &callerState) {
      const auto identity = binding.fact.identity;
      const auto cleanup = identity.exactValue().has_value() &&
                           ownsCleanup(*identity.exactValue());
      callerState.push_back(CallCallerBindingState{
          binding.fact.binding, binding.fact.type, binding.fact.init, identity,
          identity,
          binding.borrowedParameter.has_value()
              ? CallArgumentOwnership::Borrowed
              : CallArgumentOwnership::Owned,
          cleanup, binding.capabilityValidity});
    };
    const bool consumesCallerOwnership = std::any_of(
        resolved.callable->contract.parameters().begin(),
        resolved.callable->contract.parameters().end(),
        [](const auto &parameter) {
          return parameter.boundaryOwnership ==
                 BoundaryOwnership::OwnershipTransferred;
        });
    const auto observeStart = std::chrono::steady_clock::now();
    std::vector<CallCallerBindingState> callerState;
    if (consumesCallerOwnership) {
      callerState.reserve(frame.bindings.size());
      for (const auto &binding : frame.bindings)
        appendCallerBinding(binding, callerState);
    } else {
      // Without Consume the kernel cannot expire aliases or mutate unrelated
      // bindings. Its only caller-state reads validate the exact recursively
      // recorded authority-witness roots, matching the abstract-flow caller.
      std::vector<BindingId> authorityBindings;
      for (const auto &argument : arguments)
        appendAuthoritySourceBindings(argument.authorityWitness,
                                      authorityBindings);
      std::sort(authorityBindings.begin(), authorityBindings.end());
      authorityBindings.erase(
          std::unique(authorityBindings.begin(), authorityBindings.end()),
          authorityBindings.end());
      callerState.reserve(authorityBindings.size());
      for (const auto binding : authorityBindings)
        if (const auto *named = findNamedBindingById(frame, binding))
          appendCallerBinding(*named, callerState);
    }
    std::vector<EvaluatedCallArgument> observations;
    observations.reserve(arguments.size());
    for (std::size_t i = 0; i < arguments.size(); ++i) {
      const auto &argument = arguments[i];
      const auto value = argument.sourceValue.has_value()
                             ? IdentityState::exact(*argument.sourceValue)
                             : IdentityState::unknown();
      const auto root = argument.lifetimeSource.has_value()
                            ? IdentityState::exact(*argument.lifetimeSource)
                            : value;
      const bool named = argument.sourceBinding.has_value() &&
                         findNamedBindingById(frame,
                                              *argument.sourceBinding) != nullptr;
      // Struct v0 Closure S4: the caller layer supplies the
      // authoritative TypeSemantics (shared program type context,
      // intrinsic fallback) with each argument.
      // STEP236-AFRESH: the semantic authority witness produced by the
      // same operation that produced the argument value.
      observations.push_back(EvaluatedCallArgument{
          argument.type, value, root, argument.sourceBinding,
          argument.ownership == FunctionResultOwnership::Owned
              ? CallArgumentOwnership::Owned
              : CallArgumentOwnership::Borrowed,
          argument.sourceValue.has_value() &&
              ownsCleanup(*argument.sourceValue),
          !named, CallCapabilityValidity::Valid, argument.span,
          argument.type.kind == FunctionResultValueTypeKind::Mvm
              ? authoritativeTypeSemantics(*argument.type.mvmType)
              : std::optional<TypeSemantics>{},
          std::make_shared<ArgumentAuthorityWitness>(
              argument.authorityWitness),
          i < consumeAcknowledgements.size() && consumeAcknowledgements[i]});
    }
    // DualJ PARAM-BOUNDARY-SURFACE: the unexpected-acknowledgement
    // check is a pure contract-vs-intent predicate and runs BEFORE the
    // kernel (frozen §15). No authority facts, no state change; the
    // marker is never a request to select another callable.
    if (const auto violation = checkUnexpectedTransferAcknowledgement(
            resolved.callable->contract, observations)) {
      addDiagnostic(
          frame,
          SourceDiagnosticKind::UnexpectedOwnershipTransferAcknowledgement,
          violation->span, violation->message);
      result.incomplete = true;
      return result;
    }
    const auto kernelStart = std::chrono::steady_clock::now();
    const auto applied = applyCanonicalCallSite(
        *resolved.callable, observations, callerState, node.span);
    if (tool::PerfDetail::enabled()) {
      const auto kernelStop = std::chrono::steady_clock::now();
      tool::PerfDetail::resultCallObserveNs +=
          std::chrono::duration_cast<std::chrono::nanoseconds>(kernelStart -
                                                               observeStart)
              .count();
      tool::PerfDetail::resultCallKernelNs +=
          std::chrono::duration_cast<std::chrono::nanoseconds>(kernelStop -
                                                               kernelStart)
              .count();
    }
    if (!applied.application.has_value()) {
      const auto &diagnostic = *applied.diagnostic;
      SourceDiagnosticKind kind = SourceDiagnosticKind::ExpressionEffectUnavailable;
      switch (diagnostic.kind) {
      case CallSiteDiagnosticKind::InvalidCall:
        kind = SourceDiagnosticKind::CallArgumentMismatch;
        break;
      case CallSiteDiagnosticKind::EffectUnavailable:
        break;
      case CallSiteDiagnosticKind::OwnershipTransferUnavailable:
        kind = SourceDiagnosticKind::OwnershipTransferUnavailable;
        break;
      case CallSiteDiagnosticKind::LifetimeViolation:
        kind = SourceDiagnosticKind::LifetimeViolation;
        break;
      case CallSiteDiagnosticKind::AliasConsumeConflict:
        kind = SourceDiagnosticKind::AliasConsumeConflict;
        break;
      case CallSiteDiagnosticKind::UseAfterConsume:
        kind = SourceDiagnosticKind::UseAfterConsume;
        break;
      case CallSiteDiagnosticKind::ArgumentAuthorityExpired:
        kind = SourceDiagnosticKind::ArgumentAuthorityExpired;
        break;
      case CallSiteDiagnosticKind::ResultRelationUnavailable:
        kind = SourceDiagnosticKind::ResultRelationUnavailable;
        break;
      }
      addDiagnostic(frame, kind, diagnostic.span, diagnostic.message);
      result.incomplete = true;
      return result;
    }

    // DualJ PARAM-BOUNDARY-SURFACE: the missing-acknowledgement law runs
    // ONLY after the kernel's Phase A succeeded (frozen §13/§14): every
    // independent transfer-authority blocker already produced its own
    // diagnostic inside the kernel. The successful kernel result is
    // discarded on violation, so the rejection changes zero caller state.
    if (const auto violation = checkMissingTransferAcknowledgement(
            resolved.callable->contract, observations)) {
      addDiagnostic(
          frame,
          SourceDiagnosticKind::MissingOwnershipTransferAcknowledgement,
          violation->span, violation->message);
      result.incomplete = true;
      return result;
    }

    const auto &application = *applied.application;
    tool::PerfDetail::Timer resultSectionTimer(
        tool::PerfDetail::resultCallResultNs);
    recordAppliedCallEffect(frame, node.span, *resolved.callable, observations,
                            application);
    if (application.result.has_value() &&
        application.result->contract.relation.kind() !=
            ResultRelation::Kind::SemanticallyIndependent &&
        (!application.result->actualRoot.has_value() ||
         !application.result->actualRoot->exactValue().has_value())) {
      addDiagnostic(frame, SourceDiagnosticKind::ResultRelationUnavailable,
                    node.span,
                    "call result relation has no concrete actual root");
      result.incomplete = true;
      return result;
    }
    for (const auto &post : application.postCallerState) {
      auto *binding = findNamedBindingById(frame, post.binding);
      if (binding == nullptr)
        continue;
      if (binding->fact.init == InitState::Initialized &&
          post.init == InitState::Uninitialized) {
        const auto moved = binding->fact.identity.exactValue();
        binding->fact.init = InitState::Uninitialized;
        binding->fact.identity = IdentityState::none();
        binding->diagnostic = UninitializedDiagnosticFact{
            binding->fact.binding, UninitializedCause::MovedFrom};
        binding->lastMovedValue = moved;
      }
      binding->capabilityValidity = post.capabilityValidity;
    }
    for (const auto &transfer : application.ownershipTransfers) {
      const auto transferred = transfer.value.exactValue();
      if (!transferred.has_value())
        continue;
      for (auto &obligation : frame.cleanup)
        if (obligation.value == *transferred && obligation.active)
          obligation.active = false;
    }
    for (std::size_t i = 0; i < observations.size(); ++i) {
      if (!observations[i].temporary ||
          !arguments[i].sourceValue.has_value())
        continue;
      const bool consumed =
          resolved.callable->contract.parameters()[i].boundaryOwnership ==
          BoundaryOwnership::OwnershipTransferred;
      if (consumed)
        continue;
      for (auto &obligation : frame.cleanup)
        if (obligation.value == *arguments[i].sourceValue && obligation.active)
          obligation.active = false;
    }

    if (resolved.callable->contract.hasNontrivialResultContract()) {
      result.normalReachable = true;
      result.unresolved = Effect::UnresolvedResult{
          std::vector<FunctionResultAlternative>{
              resolved.callable->contract.resultAlternatives().begin(),
              resolved.callable->contract.resultAlternatives().end()},
          node.span};
      // TD-05: the same canonical descriptor is what the handler adapter
      // consumes; there is no second protocol representation.
      result.declaredProtocol = result.unresolved;
      if (!demanded) {
        addDiagnostic(
            frame, SourceDiagnosticKind::UnresolvedResultAlternatives,
            node.span,
            "call has unresolved result alternatives; use try, handle, discard, or exact direct forwarding");
        result.incomplete = true;
      }
      return result;
    }

    if (application.completion != CallableCompletion::NormalOnly)
      result.diverges = true;
    if (application.completion == CallableCompletion::AlwaysDiverges)
      return result;

    TypedValue value = unitValue(node.span);
    const auto &produced = *application.result;
    if (produced.type.kind == FunctionResultValueTypeKind::Unit) {
      value = unitValue(node.span);
    } else if (produced.contract.ownership == ResultOwnership::Owned &&
               produced.contract.relation.kind() ==
                   ResultRelation::Kind::SemanticallyIndependent) {
      // Struct v0 Closure S3: the ONE generic call-result instantiation
      // authority (builtin delegates to registerOwnedValue; nominal
      // aggregates instantiate a fresh caller graph).
      const auto instantiated = instantiateOwnedResult(
          frame, produced.type, node.span,
          produced.transfer == FunctionResultTransferMode::Move
              ? TransferKind::Move
              : TransferKind::Copy);
      if (!instantiated.has_value()) {
        result.incomplete = true;
        return result;
      }
      value = *instantiated;
    } else if (produced.contract.ownership == ResultOwnership::Owned) {
      const auto root = produced.actualRoot->exactValue();
      if (!root.has_value()) {
        addDiagnostic(frame, SourceDiagnosticKind::ResultRelationUnavailable,
                      node.span,
                      "owned pass-through result has no concrete root");
        result.incomplete = true;
        return result;
      }
      const auto carrier = newBinding(frame);
      for (auto &obligation : frame.cleanup)
        if (obligation.value == *root) {
          obligation.active = true;
          obligation.carrier = carrier;
        }
      value = TypedValue{produced.type, FunctionResultOwnership::Owned,
                         FunctionResultRelation::sameValueInstanceAs(*root),
                         std::nullopt, TransferKind::Move, carrier, *root,
                         node.span,
                         ArgumentAuthorityWitness::evaluationOwned()};
    } else {
      const auto root = produced.actualRoot->exactValue();
      if (!root.has_value()) {
        result.incomplete = true;
        return result;
      }
      // STEP236-AFRESH: a borrowed call result folds the producer
      // argument's OWN witness transitively from the producer
      // application's relation facts — derived, never a manual list.
      // S1-R1: the root is never an exact result identity for ViewOf.
      std::shared_ptr<ArgumentAuthorityWitness> folded;
      if (const auto parameter =
              produced.contract.relation.parameterIndex();
          parameter.has_value() &&
          parameter->value() < observations.size())
        folded = observations[parameter->value()].authorityWitness;
      const auto borrowedWitness =
          folded
              ? ArgumentAuthorityWitness::borrowed(std::move(folded), *root)
              : ArgumentAuthorityWitness::evaluationOwned();
      value = TypedValue{
          produced.type, FunctionResultOwnership::Borrowed,
          produced.contract.relation.kind() ==
                  ResultRelation::Kind::SameValueInstanceAsParameter
              ? FunctionResultRelation::sameValueInstanceAs(*root)
              : FunctionResultRelation::viewOf(*root),
          *root, TransferKind::Borrow, std::nullopt, std::nullopt, node.span,
          borrowedWitness};
    }
    result.normalReachable = true;
    if (demanded)
      result.normals.push_back(std::move(value));
    return result;
  }

  [[nodiscard]] bool requireUniform(const std::vector<TypedValue> &values,
                                    SourceSpan span, Frame &frame) {
    if (values.empty())
      return false;
    const auto type = values.front().type;
    if (std::all_of(values.begin(), values.end(), [&](const TypedValue &value) {
          return value.type == type;
        }))
      return true;
    addDiagnostic(frame, SourceDiagnosticKind::InvalidOperandType, span,
                  "local value demand has incompatible branch types");
    return false;
  }

  [[nodiscard]] bool requireUniformType(const std::vector<TypedValue> &values,
                                        FunctionResultValueType expected,
                                        SourceSpan span, Frame &frame) {
    if (!requireUniform(values, span, frame))
      return false;
    if (values.front().type == expected)
      return true;
    addDiagnostic(frame, SourceDiagnosticKind::InvalidOperandType, span,
                  "source value has the wrong exact type for this context");
    return false;
  }

  void diagnoseOutsideCallable(const SourceSyntaxNode &node, int loopDepth) {
    if (node.kind == SourceSyntaxKind::Function) {
      analyzeFunctionOrPromote(node);
      return;
    }
    if (node.kind == SourceSyntaxKind::Return)
      programDiagnostics_.push_back(SourceDiagnostic{
          SourceDiagnosticKind::ReturnOutsideCallable, node.span,
          "return has no enclosing callable target"});
    if (node.kind == SourceSyntaxKind::Break && loopDepth == 0)
      programDiagnostics_.push_back(
          SourceDiagnostic{SourceDiagnosticKind::BreakOutsideLoop, node.span,
                           "break has no enclosing loop target"});
    if (node.kind == SourceSyntaxKind::Continue && loopDepth == 0)
      programDiagnostics_.push_back(
          SourceDiagnostic{SourceDiagnosticKind::ContinueOutsideLoop, node.span,
                           "continue has no enclosing loop target"});
    const int childLoopDepth =
        loopDepth + (node.kind == SourceSyntaxKind::For ||
                             node.kind == SourceSyntaxKind::While
                         ? 1
                         : 0);
    for (const auto &child : node.children)
      diagnoseOutsideCallable(*child, childLoopDepth);
  }

  // Deliberately do not retain the open-ended SourceSemanticAuthorities bag.
  // Every pass-varying authority available to Analyzer is either an
  // interface that formation decorates or this narrow own-contract table,
  // whose actually consumed coordinates go through the recorder above.
  const SourceDiscardabilityAuthority &discardabilityAuthority_;
  const SourceIterationAuthority &iterationAuthority_;
  std::span<const std::pair<CallableSymbolId,
                           semantics::CanonicalCallableContract>>
      canonicalInternalCallables_;
  const SourceControlFlowAuthority &callAuthority_;
  const SourceLexicalResolutionResult &lexical_;
  const SourceControlFlowAnalysisResult &controlFlow_;
  std::vector<SourceFunctionResultAnalysis> &functions_;
  std::vector<SourceDiagnostic> &programDiagnostics_;
  bool syntaxComplete_;
  const semantics::CanonicalCallableContract *declaredOverride_ = nullptr;
  const SourceNominalConstructionResolution *constructions_ = nullptr;
  const SourceProgramTypeContext *typeContext_ = nullptr;
  SourceAuthorityObservationRecorder *observationRecorder_ = nullptr;
  SourceArtifactPromotionResearchState *promotion_ = nullptr;
};

} // namespace

CallableResolution SourceResultProducerFlowAuthority::resolveInternal(
    CallableSymbolId symbol,
    std::span<const FunctionResultValueType> arguments,
    SourceSpan span) const {
  return ResultProducerFlowAuthority{authorities_}.resolveInternal(
      symbol, arguments, span);
}

CallableResolution SourceResultProducerFlowAuthority::resolveExternal(
    std::string_view spelling,
    std::span<const FunctionResultValueType> arguments,
    SourceSpan span) const {
  return ResultProducerFlowAuthority{authorities_}.resolveExternal(
      spelling, arguments, span);
}

SourceFlowIterationResolution
SourceResultProducerFlowAuthority::resolveIteration(
    SourceFlowValueType iterable, SourceSpan span) const {
  return ResultProducerFlowAuthority{authorities_}.resolveIteration(iterable,
                                                                    span);
}

std::optional<FunctionResultValueType>
resolveSourceSemanticType(const SourceTypeReferenceSyntax &type,
                          const SourceProgramTypeContext *typeContext) {
  if (type.spelling == "Unit")
    return FunctionResultValueType::unit();
  if (typeContext != nullptr) {
    const auto semantic = typeContext->resolveTypeSpelling(type.spelling);
    if (!semantic.has_value())
      return std::nullopt;
    return FunctionResultValueType::mvm(*semantic);
  }
  // Context-less consumers keep the legacy builtin-only evidence path:
  // nominal spellings resolve to nothing and the signature fails closed.
  const auto builtin = resolveBuiltinTypeSpelling(type.spelling);
  if (!builtin.has_value())
    return std::nullopt;
  return FunctionResultValueType::mvm(*builtin);
}

namespace detail {

SourceFunctionResultAnalysis analyzeDualJSourceFunctionResultImpl(
    const SourceSemanticAuthorities &authorities,
    const SourceControlFlowAuthority &callAuthority,
    const SourceLexicalResolutionResult &lexical,
    const SourceControlFlowAnalysisResult &controlFlow,
    const SourceSyntaxNode &function, bool syntaxComplete,
    const semantics::CanonicalCallableContract *declared,
    const SourceNominalConstructionResolution *constructions,
    const SourceProgramTypeContext *typeContext,
    SourceAuthorityObservationRecorder *observationRecorder) {
  std::vector<SourceFunctionResultAnalysis> functions;
  std::vector<SourceDiagnostic> programDiagnostics;
  return Analyzer{authorities, callAuthority, lexical, controlFlow, functions,
                  programDiagnostics, syntaxComplete, declared, constructions,
                  typeContext, observationRecorder, nullptr}
      .analyzeSingle(function);
}

SourceProgramResultAnalysis
analyzeDualJSourceResultsImpl(
    const SourceParseResult &parsed,
    SourceLexicalResolutionResult lexical,
    const SourceSemanticAuthorities &authorities,
    const SourceNominalConstructionResolution *constructions,
    const SourceProgramTypeContext *typeContext) {
  SourceProgramResultAnalysis result;
  result.syntaxDiagnostics = parsed.diagnostics;
  result.lexical = std::move(lexical);
  // Front-end construction invalidity is surfaced ONCE here at the
  // program level (the evaluator and flow never re-emit it). The S()
  // ambiguity stays flow-owned and is deliberately NOT copied here.
  if (constructions != nullptr)
    for (const auto &construction : constructions->constructions)
      for (const auto &diagnostic : construction.diagnostics)
        result.programDiagnostics.push_back(SourceDiagnostic{
            SourceDiagnosticKind::InvalidConstruction, diagnostic.span,
            diagnostic.message});
  const SourceResultProducerFlowAuthority flowAuthority{authorities};
  {
    tool::PerfTrace::Scope controlFlowTimer("control_flow");
    const tool::PerfDetail::AnalysisPassScope passScope(
        tool::PerfDetail::AnalysisPass::resultProduction);
    result.controlFlow =
        detail::analyzeSourceControlFlowImpl(parsed, result.lexical,
                                             flowAuthority,
                                             authorities.canonicalInternalCallables,
                                             constructions, typeContext);
  }
  {
    tool::PerfTrace::Scope resultProductionTimer("result_production");
    // F7-4R0: mark the production analysis pass so aggregate
    // instantiation accounting is routed away from contract formation.
    const tool::PerfDetail::AnalysisPassScope passScope(
        tool::PerfDetail::AnalysisPass::resultProduction);
    Analyzer{authorities, flowAuthority, result.lexical, result.controlFlow,
             result.functions, result.programDiagnostics, parsed.complete(),
             nullptr, constructions, typeContext, nullptr, nullptr}
        .analyzeRoots(parsed);
  }
  return result;
}

SourceProgramResultAnalysis analyzeDualJSourceResultsWithPromotionImpl(
    const SourceParseResult &parsed,
    SourceLexicalResolutionResult lexical,
    const SourceSemanticAuthorities &authorities,
    const SourceNominalConstructionResolution *constructions,
    const SourceProgramTypeContext *typeContext,
    SourceArtifactPromotionResearchState &promotion) {
  const auto assemblyStart = std::chrono::steady_clock::now();
  SourceProgramResultAnalysis result;
  result.syntaxDiagnostics = parsed.diagnostics;
  result.lexical = std::move(lexical);
  if (constructions != nullptr)
    for (const auto &construction : constructions->constructions)
      for (const auto &diagnostic : construction.diagnostics)
        result.programDiagnostics.push_back(SourceDiagnostic{
            SourceDiagnosticKind::InvalidConstruction, diagnostic.span,
            diagnostic.message});

  const SourceResultProducerFlowAuthority flowAuthority{authorities};
  {
    tool::PerfTrace::Scope controlFlowTimer("control_flow");
    const tool::PerfDetail::AnalysisPassScope passScope(
        tool::PerfDetail::AnalysisPass::resultProduction);
    for (const auto &root : parsed.roots) {
      if (root->kind != SourceSyntaxKind::Function)
        continue;
      const auto *callable = result.lexical.findCallable(root->span);
      if (callable == nullptr)
        continue;
      auto *candidate = findSourcePromotionCandidate(promotion, root->span);
      if (candidate != nullptr && candidate->promoteEligible &&
          candidate->formationFlow.has_value()) {
        result.controlFlow.functions.push_back(
            std::move(*candidate->formationFlow));
        candidate->formationFlow.reset();
        candidate->flowPromoted = true;
        continue;
      }

      const semantics::CanonicalCallableContract *declared = nullptr;
      if (callable->declaration.has_value())
        if (const auto *declaration =
                result.lexical.findDeclaration(*callable->declaration))
          if (declaration->symbol.has_value())
            for (const auto &[symbol, contract] :
                 authorities.canonicalInternalCallables)
              if (symbol == *declaration->symbol) {
                declared = &contract;
                break;
              }
      const auto start = std::chrono::steady_clock::now();
      if (auto flow = detail::analyzeSourceFunctionControlFlowImpl(
              *root, result.lexical, flowAuthority, declared, constructions,
              typeContext))
        result.controlFlow.functions.push_back(std::move(*flow));
      ++promotion.productionFlowFunctionExecutions;
      promotion.replayFlowNs += static_cast<std::uint64_t>(
          std::chrono::duration_cast<std::chrono::nanoseconds>(
              std::chrono::steady_clock::now() - start)
              .count());
    }
  }
  {
    tool::PerfTrace::Scope resultProductionTimer("result_production");
    const tool::PerfDetail::AnalysisPassScope passScope(
        tool::PerfDetail::AnalysisPass::resultProduction);
    Analyzer{authorities, flowAuthority, result.lexical, result.controlFlow,
             result.functions, result.programDiagnostics, parsed.complete(),
             nullptr, constructions, typeContext, nullptr, &promotion}
        .analyzeRoots(parsed);
  }
  promotion.assemblyNs += static_cast<std::uint64_t>(
      std::chrono::duration_cast<std::chrono::nanoseconds>(
          std::chrono::steady_clock::now() - assemblyStart)
          .count());
  return result;
}

} // namespace detail

SourceFunctionResultAnalysis analyzeDualJSourceFunctionResult(
    const SourceSemanticAuthorities &authorities,
    const SourceControlFlowAuthority &callAuthority,
    const SourceLexicalResolutionResult &lexical,
    const SourceControlFlowAnalysisResult &controlFlow,
    const SourceSyntaxNode &function, bool syntaxComplete,
    const semantics::CanonicalCallableContract *declared,
    const SourceNominalConstructionResolution *constructions,
    const SourceProgramTypeContext &typeContext) {
  return detail::analyzeDualJSourceFunctionResultImpl(
      authorities, callAuthority, lexical, controlFlow, function,
      syntaxComplete, declared, constructions, &typeContext);
}

SourceFunctionResultAnalysis analyzeDualJSourceFunctionResultIntrinsicOnly(
    const SourceSemanticAuthorities &authorities,
    const SourceControlFlowAuthority &callAuthority,
    const SourceLexicalResolutionResult &lexical,
    const SourceControlFlowAnalysisResult &controlFlow,
    const SourceSyntaxNode &function, bool syntaxComplete,
    const semantics::CanonicalCallableContract *declared,
    const SourceNominalConstructionResolution *constructions) {
  return detail::analyzeDualJSourceFunctionResultImpl(
      authorities, callAuthority, lexical, controlFlow, function,
      syntaxComplete, declared, constructions, nullptr);
}

SourceProgramResultAnalysis
analyzeDualJSourceResults(
    const SourceParseResult &parsed,
    SourceLexicalResolutionResult lexical,
    const SourceSemanticAuthorities &authorities,
    const SourceNominalConstructionResolution *constructions,
    const SourceProgramTypeContext &typeContext) {
  return detail::analyzeDualJSourceResultsImpl(parsed, std::move(lexical),
                                               authorities, constructions,
                                               &typeContext);
}

SourceProgramResultAnalysis
analyzeDualJSourceResultsIntrinsicOnly(
    const SourceParseResult &parsed,
    SourceLexicalResolutionResult lexical,
    const SourceSemanticAuthorities &authorities,
    const SourceNominalConstructionResolution *constructions) {
  return detail::analyzeDualJSourceResultsImpl(parsed, std::move(lexical),
                                               authorities, constructions,
                                               nullptr);
}

SourceProgramResultAnalysis
analyzeDualJSourceResults(
    std::string_view source, const SourceSemanticAuthorities &authorities,
    const SourceNominalConstructionResolution *constructions,
    const SourceProgramTypeContext &typeContext) {
  auto parsed = parseDualJSource(source);
  return detail::analyzeDualJSourceResultsImpl(
      parsed, resolveSourceSyntaxLexically(parsed), authorities,
      constructions, &typeContext);
}

SourceProgramResultAnalysis
analyzeDualJSourceResultsIntrinsicOnly(
    std::string_view source, const SourceSemanticAuthorities &authorities,
    const SourceNominalConstructionResolution *constructions) {
  auto parsed = parseDualJSource(source);
  return detail::analyzeDualJSourceResultsImpl(
      parsed, resolveSourceSyntaxLexically(parsed), authorities,
      constructions, nullptr);
}

} // namespace dualj::source
