#include "DualJ/Source/SourceCallableContractFormation.h"

#include "DualJ/Source/SourceArtifactPromotionOracle.h"

#include "DualJ/Tool/PerfDetail.h"

#include <algorithm>
#include <limits>
#include <map>
#include <utility>
#include <variant>

#include "DualJ/Semantics/ContractProjection.h"
#include "DualJ/Semantics/ContractProjectionReadiness.h"
#include "DualJ/Semantics/FunctionBoundaryAnalysis.h"
#include "DualJ/Source/SourceNominalConstruction.h"
#include "DualJ/Semantics/FunctionCompletionAnalysis.h"
#include "DualJ/Semantics/FunctionResultProjectionBridge.h"
#include "DualJ/Semantics/NumericContractAnalysis.h"
#include "DualJ/Semantics/NumericSemantics.h"
#include "DualJ/Semantics/ParameterAccessAnalysis.h"
#include "DualJ/Semantics/ResultAnalysis.h"

namespace dualj::source {

const SourceCallableContractFormationRecord *
SourceCallableContractFormationResult::find(CallableSymbolId symbol) const {
  for (const auto &record : records)
    if (record.symbol == symbol)
      return &record;
  return nullptr;
}

namespace {

// One work item per source function node, parallel to the public records.
struct FormationWorkItem {
  const SourceSyntaxNode *node = nullptr;
  semantics::FunctionSignatureSemantic signature{{}};
  std::vector<semantics::FunctionResultAlternative> resultAlternatives;
  bool sourceAlternativeContract = false;
  bool declarationComplete = false;
};

void collectFunctionNodes(const SourceSyntaxNode &node,
                          std::vector<const SourceSyntaxNode *> &output) {
  if (node.kind == SourceSyntaxKind::Function)
    output.push_back(&node);
  for (const auto &child : node.children)
    collectFunctionNodes(*child, output);
}

// Resolves a value to its caller-visible root through the lifetime
// provenance registry. Bounded: at most one step per registry entry.
enum class RootResolutionKind : std::uint8_t { Parameter, Local, Unknown };

struct RootResolution {
  RootResolutionKind kind;
  std::optional<semantics::FunctionParameterIndex> parameter;
};

[[nodiscard]] RootResolution
resolveCallerVisibleRoot(std::span<const semantics::ValueLifetimeProvenance>
                             provenance,
                         semantics::ValueInstanceId value) {
  semantics::ValueInstanceId current = value;
  for (std::size_t steps = 0; steps <= provenance.size(); ++steps) {
    const semantics::ValueLifetimeProvenance *record = nullptr;
    for (const auto &entry : provenance)
      if (entry.value == current) {
        record = &entry;
        break;
      }
    if (record == nullptr)
      return {RootResolutionKind::Unknown, std::nullopt};
    switch (record->kind) {
    case semantics::ValueLifetimeProvenanceKind::ParameterRoot:
      return {RootResolutionKind::Parameter, record->parameter};
    case semantics::ValueLifetimeProvenanceKind::LocalRoot:
      return {RootResolutionKind::Local, std::nullopt};
    case semantics::ValueLifetimeProvenanceKind::Derived:
      if (!record->source.has_value())
        return {RootResolutionKind::Unknown, std::nullopt};
      current = *record->source;
      continue;
    case semantics::ValueLifetimeProvenanceKind::Unknown:
      return {RootResolutionKind::Unknown, std::nullopt};
    }
  }
  return {RootResolutionKind::Unknown, std::nullopt};
}

class ContractFormer;

class FormationObservedDiscardabilityAuthority final
    : public SourceDiscardabilityAuthority {
public:
  FormationObservedDiscardabilityAuthority(
      ContractFormer &former, const SourceDiscardabilityAuthority &delegate)
      : former_(former), delegate_(delegate) {}

  [[nodiscard]] SourceDiscardabilityDecision
  query(const SourceDiscardQuery &query) const override;

private:
  ContractFormer &former_;
  const SourceDiscardabilityAuthority &delegate_;
};

class FormationObservedIterationAuthority final
    : public SourceIterationAuthority {
public:
  FormationObservedIterationAuthority(
      ContractFormer &former, const SourceIterationAuthority &delegate)
      : former_(former), delegate_(delegate) {}

  [[nodiscard]] SourceIterationResolution
  resolve(const SourceIterationQuery &query) const override;

private:
  ContractFormer &former_;
  const SourceIterationAuthority &delegate_;
};

// The formation-time call authority: internal callables resolve through the
// formation state machine (Complete contracts and provisional recursive
// contracts only); external and iteration resolution delegate to the
// existing production authority.
class FormationFlowAuthority final : public SourceControlFlowAuthority {
public:
  FormationFlowAuthority(ContractFormer &former,
                         const SourceSemanticAuthorities &authorities)
      : former_(former), delegate_(authorities) {}

  [[nodiscard]] CallableResolution
  resolveInternal(CallableSymbolId symbol,
                  std::span<const semantics::FunctionResultValueType> arguments,
                  SourceSpan span) const override;
  [[nodiscard]] CallableResolution
  resolveExternal(std::string_view spelling,
                  std::span<const semantics::FunctionResultValueType> arguments,
                  SourceSpan span) const override;
  [[nodiscard]] SourceFlowIterationResolution
  resolveIteration(SourceFlowValueType iterable, SourceSpan span) const override;

private:
  ContractFormer &former_;
  SourceResultProducerFlowAuthority delegate_;
};

class ContractFormer final : public SourceAuthorityObservationRecorder {
public:
  ContractFormer(
      const SourceParseResult &parsed,
      const SourceLexicalResolutionResult &lexical,
      const SourceSemanticAuthorities &authorities,
      std::span<const std::pair<CallableSymbolId,
                                semantics::CanonicalCallableContract>>
          declaredContracts,
      const SourceNominalConstructionResolution *constructions,
      const SourceProgramTypeContext *typeContext,
      SourceCallableContractFormationResult &result)
      : parsed_(parsed), lexical_(lexical), authorities_(authorities),
        constructions_(constructions), typeContext_(typeContext),
        result_(result), authority_(*this, authorities) {
    const auto researchMode = sourcePromotionResearchMode();
    const auto executionMode = sourcePromotionExecutionMode();
    if (researchMode != SourcePromotionResearchMode::Disabled ||
        executionMode != SourcePromotionExecutionMode::Reference) {
      result_.promotionResearch =
          std::make_shared<SourceArtifactPromotionResearchState>();
      result_.promotionResearch->mode = researchMode;
      result_.promotionResearch->executionMode = executionMode;
      result_.promotionResearch->retentionBudgetBytes =
          executionMode == SourcePromotionExecutionMode::Reference
              ? std::numeric_limits<std::size_t>::max()
              : sourcePromotionRetentionBudgetBytes();
    }
    seed(declaredContracts);
    candidateByRecord_.resize(result_.records.size());
    if (result_.promotionResearch != nullptr)
      result_.promotionResearch->candidates.reserve(result_.records.size());
  }

  void run() {
    for (std::size_t index = 0; index < result_.records.size(); ++index)
      formContract(index);
    publishCompleteContracts();
  }

  CallableResolution
  resolveInternal(CallableSymbolId symbol,
                  std::span<const semantics::FunctionResultValueType> arguments,
                  SourceSpan) {
    const auto index = indexOf(symbol);
    if (!index.has_value())
      return {CallableResolutionStatus::EffectUnavailable, std::nullopt,
              "internal callable has no formation record"};
    auto &record = result_.records[*index];
    switch (record.state) {
    case SourceContractFormationState::Complete:
      return resolveFormed(symbol, *record.contract, arguments);
    case SourceContractFormationState::AnalyzingWithProvisional:
      record.selfCallObserved = true;
      return resolveFormed(symbol, *record.declared, arguments);
    case SourceContractFormationState::Analyzing:
      record.cyclicContractDemand = true;
      return {CallableResolutionStatus::EffectUnavailable, std::nullopt,
              "recursive callable has no complete provisional contract"};
    case SourceContractFormationState::Unanalyzed:
    case SourceContractFormationState::Declared:
      formContract(*index);
      if (record.state == SourceContractFormationState::Complete)
        return resolveFormed(symbol, *record.contract, arguments);
      if (record.state == SourceContractFormationState::Invalid)
        return {CallableResolutionStatus::InvalidCall, std::nullopt,
                "callee contract formation is invalid"};
      return {CallableResolutionStatus::EffectUnavailable, std::nullopt,
              "callee contract formation did not complete"};
    case SourceContractFormationState::Incomplete:
      return {CallableResolutionStatus::EffectUnavailable, std::nullopt,
              "callee contract formation is incomplete"};
    case SourceContractFormationState::Invalid:
      return {CallableResolutionStatus::InvalidCall, std::nullopt,
              "callee contract formation is invalid"};
    case SourceContractFormationState::Unavailable:
      return {CallableResolutionStatus::EffectUnavailable, std::nullopt,
              "callee contract formation is unavailable"};
    }
    return {CallableResolutionStatus::EffectUnavailable, std::nullopt,
            "internal callable has no formation record"};
  }

  CallableResolution resolveInternalObserved(
      CallableSymbolId symbol,
      std::span<const semantics::FunctionResultValueType> arguments,
      SourceSpan span) {
    const auto before = stateOf(symbol);
    auto resolved = resolveInternal(symbol, arguments, span);
    auto origin = SourceFormationObservationOrigin::Missing;
    if (before.has_value()) {
      switch (*before) {
      case SourceContractFormationState::Complete:
        origin = SourceFormationObservationOrigin::Complete;
        break;
      case SourceContractFormationState::AnalyzingWithProvisional:
        origin = SourceFormationObservationOrigin::Provisional;
        break;
      case SourceContractFormationState::Analyzing:
        origin =
            SourceFormationObservationOrigin::CyclicWithoutProvisional;
        break;
      case SourceContractFormationState::Unanalyzed:
      case SourceContractFormationState::Declared:
        origin = stateOf(symbol) == SourceContractFormationState::Complete
                     ? SourceFormationObservationOrigin::DemandFormedComplete
                     : SourceFormationObservationOrigin::DemandFormationFailed;
        break;
      case SourceContractFormationState::Incomplete:
      case SourceContractFormationState::Invalid:
      case SourceContractFormationState::Unavailable:
        origin = SourceFormationObservationOrigin::AlreadyFailed;
        break;
      }
    }
    SourceAuthorityObservation observation{
        SourceAuthorityQueryKind::ResolveInternalCallable,
        currentPhase_, currentFunctionSpan(), span, origin};
    observation.internalSymbol = symbol;
    observation.argumentTypes.assign(arguments.begin(), arguments.end());
    observation.callableResolution = resolved;
    appendObservation(std::move(observation));
    return resolved;
  }

  void recordExternal(
      std::string_view spelling,
      std::span<const semantics::FunctionResultValueType> arguments,
      SourceSpan span, const CallableResolution &resolved) {
    SourceAuthorityObservation observation{
        SourceAuthorityQueryKind::ResolveExternalCallable,
        currentPhase_, currentFunctionSpan(), span};
    observation.externalSpelling = std::string{spelling};
    observation.argumentTypes.assign(arguments.begin(), arguments.end());
    observation.callableResolution = resolved;
    appendObservation(std::move(observation));
  }

  void recordFlowIteration(SourceFlowValueType iterable, SourceSpan span,
                           SourceFlowIterationResolution resolved) {
    SourceAuthorityObservation observation{
        SourceAuthorityQueryKind::ResolveFlowIteration,
        currentPhase_, currentFunctionSpan(), span};
    observation.flowIterable = iterable;
    observation.flowIterationResolution = resolved;
    appendObservation(std::move(observation));
  }

  void recordResultIteration(const SourceIterationQuery &query,
                             const SourceIterationResolution &resolved) {
    SourceAuthorityObservation observation{
        SourceAuthorityQueryKind::ResolveResultIteration,
        currentPhase_, currentFunctionSpan(), query.span};
    observation.resultIterationQuery = query;
    observation.resultIterationResolution = resolved;
    appendObservation(std::move(observation));
  }

  void recordDiscard(const SourceDiscardQuery &query,
                     SourceDiscardabilityDecision decision) {
    SourceAuthorityObservation observation{
        SourceAuthorityQueryKind::QueryDiscardability,
        currentPhase_, currentFunctionSpan(), query.span};
    observation.discardQuery = query;
    observation.discardDecision = decision;
    appendObservation(std::move(observation));
  }

  void observeOwnParameterBoundaryOwnership(
      SourceAuthorityObservationPhase phase, SourceSpan functionSpan,
      std::size_t parameterIndex,
      semantics::BoundaryOwnership observed) override {
    SourceAuthorityObservation observation{
        SourceAuthorityQueryKind::OwnParameterBoundaryOwnership, phase,
        functionSpan, functionSpan};
    observation.parameterIndex = parameterIndex;
    observation.boundaryOwnership = observed;
    appendObservation(std::move(observation));
  }

  void observeOwnParameterRetainedAccess(
      SourceAuthorityObservationPhase phase, SourceSpan functionSpan,
      std::size_t parameterIndex,
      semantics::AccessPermission observed) override {
    SourceAuthorityObservation observation{
        SourceAuthorityQueryKind::OwnParameterRetainedAccess, phase,
        functionSpan, functionSpan};
    observation.parameterIndex = parameterIndex;
    observation.retainedAccess = observed;
    appendObservation(std::move(observation));
  }

private:
  [[nodiscard]] std::optional<SourceContractFormationState>
  stateOf(CallableSymbolId symbol) const {
    const auto index = indexOf(symbol);
    if (!index.has_value())
      return std::nullopt;
    return result_.records[*index].state;
  }

  [[nodiscard]] SourceSpan currentFunctionSpan() const {
    if (activeCandidateRecords_.empty())
      return {};
    return result_.records[activeCandidateRecords_.back()].span;
  }

  void appendObservation(SourceAuthorityObservation observation) {
    if (result_.promotionResearch == nullptr ||
        activeCandidateRecords_.empty())
      return;
    const auto recordIndex = activeCandidateRecords_.back();
    if (recordIndex >= candidateByRecord_.size() ||
        !candidateByRecord_[recordIndex].has_value())
      return;
    result_.promotionResearch
        ->candidates[*candidateByRecord_[recordIndex]]
        .witness.observations.push_back(std::move(observation));
  }

  SourcePromotionCandidate *beginCandidate(std::size_t recordIndex) {
    if (result_.promotionResearch == nullptr)
      return nullptr;
    if (!candidateByRecord_[recordIndex].has_value()) {
      const auto &record = result_.records[recordIndex];
      SourcePromotionCandidate candidate;
      candidate.function = record.symbol;
      candidate.callable = record.callable;
      candidate.name = record.name;
      candidate.span = record.span;
      candidate.witness.function = record.symbol;
      candidate.witness.callable = record.callable;
      candidate.witness.functionSpan = record.span;
      candidate.witness.syntaxComplete = parsed_.complete();
      candidate.witness.typeContextPresent = typeContext_ != nullptr;
      candidate.witness.constructionAuthorityPresent = constructions_ != nullptr;
      candidateByRecord_[recordIndex] =
          result_.promotionResearch->candidates.size();
      result_.promotionResearch->candidates.push_back(std::move(candidate));
    }
    phaseStack_.push_back(currentPhase_);
    activeCandidateRecords_.push_back(recordIndex);
    return &result_.promotionResearch
                ->candidates[*candidateByRecord_[recordIndex]];
  }

  void endCandidate() {
    if (!activeCandidateRecords_.empty())
      activeCandidateRecords_.pop_back();
    if (!phaseStack_.empty()) {
      currentPhase_ = phaseStack_.back();
      phaseStack_.pop_back();
    }
  }

  void retainOwningArtifacts(
      SourcePromotionCandidate *candidate,
      SourceControlFlowAnalysisResult &flowSet,
      SourceFunctionResultAnalysis &analysis,
      std::uint64_t flowNs, std::uint64_t resultNs) {
    if (candidate == nullptr || result_.promotionResearch == nullptr)
      return;
    auto &state = *result_.promotionResearch;
    candidate->formationFlowNs = flowNs;
    candidate->formationResultNs = resultNs;
    candidate->witnessObservationsRecorded =
        candidate->witness.observations.size();
    candidate->witnessBytes =
        estimateAuthorityWitnessBytes(candidate->witness);

    const bool r2aOracle =
        state.mode == SourcePromotionResearchMode::DifferentialOracle;
    const bool productionCandidate =
        state.executionMode != SourcePromotionExecutionMode::Reference;
    if (!r2aOracle && !productionCandidate)
      return;
    if (!candidate->formationComplete && !r2aOracle)
      return;
    if (flowSet.functions.empty()) {
      candidate->witness.unsupportedDependencies.push_back(
          "formation flow artifact unavailable");
      return;
    }

    candidate->retainedFlowBytes =
        estimateFlowArtifactBytes(flowSet.functions.front());
    candidate->retainedResultBytes = estimateResultArtifactBytes(analysis);
    const auto required = candidate->witnessBytes +
                          candidate->retainedFlowBytes +
                          candidate->retainedResultBytes;
    const bool budgetPermits =
        required <= state.retentionBudgetBytes &&
        state.accountedRetainedBytes <=
            state.retentionBudgetBytes - required;
    if (!budgetPermits) {
      candidate->droppedByBudget = true;
      candidate->witness.unsupportedDependencies.push_back(
          "retention accounting budget miss");
      ++state.candidatesDroppedByBudget;
      // A budget miss is performance-only. Release the memory-heavy ordered
      // evidence and retain only the deterministic miss record.
      std::vector<SourceAuthorityObservation>{}.swap(
          candidate->witness.observations);
      candidate->witnessBytes =
          estimateAuthorityWitnessBytes(candidate->witness);
      candidate->retainedFlowBytes = 0;
      candidate->retainedResultBytes = 0;
      return;
    }

    candidate->accountedRetainedBytes = required;
    candidate->retentionAvailable = true;
    candidate->formationFlow = std::move(flowSet.functions.front());
    candidate->formationResult = std::move(analysis);
    state.accountedRetainedBytes += required;
    state.peakAccountedRetainedBytes =
        std::max(state.peakAccountedRetainedBytes,
                 state.accountedRetainedBytes);
    ++state.candidatesRetained;
  }

  [[nodiscard]] std::optional<std::size_t>
  indexOf(CallableSymbolId symbol) const {
    const auto it = indexBySymbol_.find(symbol.value());
    if (it == indexBySymbol_.end())
      return std::nullopt;
    return it->second;
  }

  void diagnose(SourceCallableContractFormationRecord &record,
                SourceContractFormationDiagnosticKind kind,
                std::string message) {
    record.diagnostics.push_back(
        SourceContractFormationDiagnostic{kind, record.span, std::move(message)});
  }

  // TD-04 closure: a completeness-derived formation diagnostic is PRIMARY
  // evidence only when nothing upstream already explained the gap — the
  // parse is complete AND the body analysis reported no diagnostic of its
  // own. Otherwise the record still becomes Incomplete, but the syntax or
  // function stream already owns the user-facing primary and the formation
  // stream stays silent instead of cascading "knowledge-incomplete" noise.
  [[nodiscard]] bool bodyEvidenceGapIsPrimary(
      const SourceFunctionResultAnalysis &analysis) const {
    return parsed_.complete() && analysis.diagnostics.empty();
  }

  void seed(
      std::span<const std::pair<CallableSymbolId,
                                semantics::CanonicalCallableContract>>
          declaredContracts) {
    std::vector<const SourceSyntaxNode *> nodes;
    for (const auto &root : parsed_.roots)
      collectFunctionNodes(*root, nodes);
    for (const auto *node : nodes) {
      const auto *callable = lexical_.findCallable(node->span);
      if (callable == nullptr || !callable->declaration.has_value())
        continue;
      const auto *declaration =
          lexical_.findDeclaration(*callable->declaration);
      if (declaration == nullptr || !declaration->symbol.has_value())
        continue;
      SourceCallableContractFormationRecord record;
      record.symbol = *declaration->symbol;
      record.callable = callable->id;
      record.name = callable->name;
      record.span = callable->span;
      // The declared contract (when present) is declaration evidence:
      // its boundary ownership supplies the signature entry disposition,
      // exactly like prepareFrame. The frozen default for an undeclared
      // parameter remains Borrow.
      const semantics::CanonicalCallableContract *declaredHere = nullptr;
      for (const auto &[symbol, contract] : declaredContracts)
        if (symbol == record.symbol &&
            semantics::isCanonicalCallableContractWellFormed(contract))
          declaredHere = &contract;
      FormationWorkItem item;
      item.node = node;
      seedDeclarationEvidence(record, item, declaredHere);
      indexBySymbol_[record.symbol.value()] = result_.records.size();
      result_.records.push_back(std::move(record));
      items_.push_back(std::move(item));
    }
    for (const auto &[symbol, contract] : declaredContracts) {
      const auto index = indexOf(symbol);
      if (!index.has_value())
        continue;
      auto &record = result_.records[*index];
      if (!semantics::isCanonicalCallableContractWellFormed(contract)) {
        record.state = SourceContractFormationState::Invalid;
        diagnose(record,
                 SourceContractFormationDiagnosticKind::ContractViolation,
                 "declared callable contract is not canonically well-formed");
        continue;
      }
      record.declared = contract;
    }
    for (auto &record : result_.records)
      if (record.state == SourceContractFormationState::Unanalyzed)
        record.state = SourceContractFormationState::Declared;
  }

  // Declaration evidence comes from the source signature plus the
  // declared canonical contract when one exists: parameter types resolve
  // through the shared type authority, and every parameter carries the
  // frozen source declaration semantics that an unmarked parameter is a
  // Borrow (caller-retained) entry. A declared contract's
  // OwnershipTransferred boundary supplies the Consume entry disposition
  // — declaration evidence, never inference, never a source default.
  void seedDeclarationEvidence(
      SourceCallableContractFormationRecord &record, FormationWorkItem &item,
      const semantics::CanonicalCallableContract *declaredContract) {
    bool complete = true;
    std::vector<semantics::FunctionParameterSemantic> parameters;
    for (std::size_t i = 0; i < item.node->parameters.size(); ++i) {
      const auto &parameter = item.node->parameters[i];
      if (!parameter.type.has_value()) {
        diagnose(record,
                 SourceContractFormationDiagnosticKind::
                     MissingDeclarationEvidence,
                 "contract formation requires a parameter type declaration");
        complete = false;
        continue;
      }
      const auto type =
          resolveSourceSemanticType(*parameter.type, typeContext_);
      if (!type.has_value() ||
          type->kind != semantics::FunctionResultValueTypeKind::Mvm) {
        diagnose(record,
                 SourceContractFormationDiagnosticKind::
                     MissingDeclarationEvidence,
                 "parameter type reference has no resolved semantic type");
        complete = false;
        continue;
      }
      // PARAM-BOUNDARY-SURFACE: the contextual `consuming` modifier
      // is declaration evidence exactly like a declared contract's
      // OwnershipTransferred boundary. The frozen unmarked default
      // remains Borrow and the typed declared-contract path remains
      // valid (a declared contract may still supply Consume for an
      // unmarked source parameter). An EXPLICIT source assertion and an
      // explicit declared fact must agree — never two competing
      // ownership authorities.
      const bool declaredConsume =
          declaredContract != nullptr &&
          i < declaredContract->parameters().size() &&
          declaredContract->parameters()[i].boundaryOwnership ==
              semantics::BoundaryOwnership::OwnershipTransferred;
      const bool declaredRetains =
          declaredContract != nullptr &&
          i < declaredContract->parameters().size() &&
          declaredContract->parameters()[i].boundaryOwnership ==
              semantics::BoundaryOwnership::CallerRetains;
      if (parameter.consumingModifier && declaredRetains) {
        diagnose(record,
                 SourceContractFormationDiagnosticKind::
                     BoundaryOwnershipDeclarationMismatch,
                 "source declares a consuming parameter but the declared "
                 "contract keeps caller ownership of this slot");
        complete = false;
      }
      const auto disposition =
          parameter.consumingModifier || declaredConsume
              ? semantics::FunctionParameterEntryDisposition::Consume
              : semantics::FunctionParameterEntryDisposition::Borrow;
      parameters.push_back(semantics::FunctionParameterSemantic{
          semantics::FunctionParameterIndex{static_cast<std::uint32_t>(i)},
          *type->mvmType, disposition});
    }
    semantics::FunctionResultExpectation expectation =
        semantics::FunctionResultExpectation::infer();
    if (!item.node->resultAlternatives.empty()) {
      for (const auto &syntax : item.node->resultAlternatives) {
        const auto type =
            resolveSourceSemanticType(syntax.payloadType, typeContext_);
        if (!type.has_value()) {
          diagnose(record,
                   SourceContractFormationDiagnosticKind::
                       MissingDeclarationEvidence,
                   "result alternative type has no resolved semantic type");
          complete = false;
          continue;
        }
        bool duplicate = false;
        for (const auto &existing : item.resultAlternatives)
          if (existing.payloadType == *type) {
            duplicate = true;
            break;
          }
        if (duplicate) {
          diagnose(record,
                   SourceContractFormationDiagnosticKind::ContractViolation,
                   "duplicate canonical result payload type in function contract");
          complete = false;
          continue;
        }
        item.resultAlternatives.push_back(
            semantics::FunctionResultAlternative{
                *type,
                syntax.role == SourceResultAlternativeRole::Error
                    ? semantics::FunctionResultAlternativeRole::Error
                    : semantics::FunctionResultAlternativeRole::Normal,
                syntax.sourceOrder});
      }
      if (item.resultAlternatives.size() == 1 &&
          item.resultAlternatives.front().role ==
              semantics::FunctionResultAlternativeRole::Normal)
        expectation = semantics::FunctionResultExpectation::explicitType(
            item.resultAlternatives.front().payloadType);
      item.sourceAlternativeContract =
          item.resultAlternatives.size() != 1 ||
          (!item.resultAlternatives.empty() &&
           item.resultAlternatives.front().role ==
               semantics::FunctionResultAlternativeRole::Error);
    } else if (item.node->resultType.has_value()) {
      const auto type =
          resolveSourceSemanticType(*item.node->resultType, typeContext_);
      if (type.has_value()) {
        expectation = semantics::FunctionResultExpectation::explicitType(*type);
        item.resultAlternatives.push_back(
            semantics::FunctionResultAlternative{
                *type, semantics::FunctionResultAlternativeRole::Normal, 0});
      } else {
        diagnose(record,
                 SourceContractFormationDiagnosticKind::
                     MissingDeclarationEvidence,
                 "result type reference has no resolved semantic type");
        complete = false;
      }
    } else {
      // FUNCTION-HEADER MIGRATION 0.0.1: every ordinary function requires
      // an explicit result type. This branch is defensive — the parser
      // always attaches a result TypeExpr to Function nodes, so it is
      // unreachable from ordinary source — and it fails closed instead
      // of falling back to source-level result inference.
      diagnose(record,
               SourceContractFormationDiagnosticKind::
                   MissingDeclarationEvidence,
               "function declaration requires an explicit result type");
      complete = false;
    }
    item.signature =
        semantics::FunctionSignatureSemantic{std::move(parameters), expectation};
    item.declarationComplete = complete;
  }

  [[nodiscard]] std::optional<semantics::CanonicalCallableContract>
  sourceAlternativeContract(const FormationWorkItem &item) const {
    if (!item.sourceAlternativeContract || item.resultAlternatives.empty())
      return std::nullopt;
    std::vector<semantics::FunctionResultValueType> parameterTypes;
    std::vector<semantics::ParameterContract> parameters;
    const auto signature = item.signature.view();
    for (const auto &parameter : signature.parameters) {
      parameterTypes.push_back(
          semantics::FunctionResultValueType::mvm(parameter.type));
      const bool consumed = parameter.entryDisposition ==
                            semantics::FunctionParameterEntryDisposition::Consume;
      parameters.push_back(semantics::ParameterContract{
          semantics::ContractParameterIndex{parameter.parameter.value()},
          consumed ? semantics::BoundaryOwnership::OwnershipTransferred
                   : semantics::BoundaryOwnership::CallerRetains,
          consumed ? std::optional<semantics::AccessPermission>{}
                   : std::optional<semantics::AccessPermission>{
                         semantics::AccessPermission::Mutate},
          semantics::ShapePermission::MayChangeShape,
          semantics::StoragePermission::MayReplaceStorage});
    }
    semantics::CanonicalCallableContract contract{
        std::move(parameterTypes), std::nullopt, std::move(parameters),
        semantics::ResultContract{
            semantics::ResultOwnership::Owned,
            semantics::ResultRelation::semanticallyIndependent()},
        {}, {}, {},
        semantics::ObservableSemantics{
            semantics::IoPermission::MayIO,
            semantics::PanicPermission::MayPanic,
            semantics::NumericContract::Strict},
        semantics::CallableCompletion::NormalOnly, std::nullopt,
        item.resultAlternatives};
    if (!semantics::isCanonicalCallableContractWellFormed(contract))
      return std::nullopt;
    return contract;
  }

  [[nodiscard]] CallableResolution
  resolveFormed(CallableSymbolId symbol,
                const semantics::CanonicalCallableContract &contract,
                std::span<const semantics::FunctionResultValueType> arguments)
      const {
    if (!semantics::isCanonicalCallableContractWellFormed(contract))
      return {CallableResolutionStatus::InvalidCall, std::nullopt,
              "formed callable contract is invalid"};
    if (contract.parameterTypes().size() != arguments.size() ||
        !std::equal(arguments.begin(), arguments.end(),
                    contract.parameterTypes().begin()))
      return {CallableResolutionStatus::InvalidCall, std::nullopt,
              "formed callable signature mismatch"};
    return {CallableResolutionStatus::Resolved,
            ResolvedCallable{ResolvedCallableIdentity::internal(symbol),
                             contract},
            {}};
  }

  void formContract(std::size_t index) {
    auto &record = result_.records[index];
    if (record.state != SourceContractFormationState::Unanalyzed &&
        record.state != SourceContractFormationState::Declared)
      return;
    if (tool::PerfDetail::enabled())
      ++tool::PerfDetail::contractFunctions;
    auto *promotionCandidate = beginCandidate(index);
    auto &item = items_[index];
    if (!item.declarationComplete) {
      record.state = SourceContractFormationState::Incomplete;
      if (promotionCandidate != nullptr)
        promotionCandidate->witness.unsupportedDependencies.push_back(
            "formation declaration evidence incomplete");
      endCandidate();
      return;
    }
    if (item.sourceAlternativeContract && !record.declared.has_value()) {
      record.declared = sourceAlternativeContract(item);
      if (!record.declared.has_value()) {
        record.state = SourceContractFormationState::Incomplete;
        // TD-04: on an incomplete parse the syntax stream already owns the
        // primary; this stays silent instead of cascading.
        if (parsed_.complete())
          diagnose(record,
                   SourceContractFormationDiagnosticKind::
                       MissingDeclarationEvidence,
                   "result-alternative contract transport could not be formed");
        if (promotionCandidate != nullptr)
          promotionCandidate->witness.unsupportedDependencies.push_back(
              "provisional result protocol unavailable");
        endCandidate();
        return;
      }
    }
    activeStack_.push_back(record.symbol);
    record.state = record.declared.has_value()
                       ? SourceContractFormationState::AnalyzingWithProvisional
                       : SourceContractFormationState::Analyzing;

    // Phase 5B.2-R1: the SAME construction resolution and type context
    // lineage flows into per-function contract formation. A production
    // construction-aware caller always passes both; without them,
    // construction bodies stay fail-closed (never silently downgraded).
    // TD-01: the mode was validated at the public formSourceCallableContracts
    // boundary; the machinery forwards it through the detail entries.
    SourceControlFlowAnalysisResult flowSet;
    const auto flowNsBefore = tool::PerfDetail::contractFlowNs;
    {
      tool::PerfDetail::Timer flowTimer(tool::PerfDetail::contractFlowNs);
      currentPhase_ = SourceAuthorityObservationPhase::Flow;
      if (auto flow = detail::analyzeSourceFunctionControlFlowImpl(
              *item.node, lexical_, authority_,
              record.declared.has_value() ? &*record.declared : nullptr,
              constructions_, typeContext_, this))
        flowSet.functions.push_back(std::move(*flow));
    }
    const auto flowNs = tool::PerfDetail::contractFlowNs - flowNsBefore;
    const auto resultNsBefore = tool::PerfDetail::contractResultNs;
    FormationObservedDiscardabilityAuthority observedDiscardability{
        *this, authorities_.discardability};
    FormationObservedIterationAuthority observedIteration{
        *this, authorities_.iteration};
    SourceSemanticAuthorities observedAuthorities{
        authorities_.callables, observedDiscardability, observedIteration,
        authorities_.canonicalCallables,
        authorities_.canonicalInternalCallables};
    auto analysis = [&] {
      tool::PerfDetail::Timer resultTimer(tool::PerfDetail::contractResultNs);
      currentPhase_ = SourceAuthorityObservationPhase::Result;
      return detail::analyzeDualJSourceFunctionResultImpl(
          observedAuthorities, authority_, lexical_, flowSet, *item.node,
          parsed_.complete(),
          record.declared.has_value() ? &*record.declared : nullptr,
          constructions_, typeContext_, this);
    }();
    const auto resultNs = tool::PerfDetail::contractResultNs - resultNsBefore;
    if (tool::PerfDetail::enabled()) {
      tool::PerfDetail::emitFunction("contract", record.symbol.value(),
                                     "flow_ns", flowNs);
      tool::PerfDetail::emitFunction("contract", record.symbol.value(),
                                     "result_ns", resultNs);
    }

    activeStack_.pop_back();
    endCandidate();

    const auto finishFormation = [&]() {
    if (record.cyclicContractDemand && !record.declared.has_value()) {
      record.state = SourceContractFormationState::Unavailable;
      diagnose(record,
               SourceContractFormationDiagnosticKind::RecursiveContractRequired,
               "recursive callable requires a complete provisional contract "
               "before body analysis");
      return;
    }

    // A body diagnostic from the Step 236 call-application family is
    // contradictory evidence (the body attempts something its evidence
    // forbids), not missing knowledge: formation is Invalid, never
    // Incomplete, and never an inferred Consume upgrade.
    for (const auto &diagnostic : analysis.diagnostics) {
      // When a self-call already consumed the provisional contract, a
      // body-level contradiction is evidence against the provisional: the
      // contract is never upgraded after recursive call sites consumed it.
      const bool provisionalContradicted =
          record.declared.has_value() && record.selfCallObserved;
      switch (diagnostic.kind) {
      case SourceDiagnosticKind::OwnershipTransferUnavailable:
      case SourceDiagnosticKind::AliasConsumeConflict:
      case SourceDiagnosticKind::UseAfterConsume:
        record.state = SourceContractFormationState::Invalid;
        diagnose(record,
                 provisionalContradicted
                     ? SourceContractFormationDiagnosticKind::
                           RecursiveContractMismatch
                     : SourceContractFormationDiagnosticKind::
                           OwnershipRequirementViolation,
                 diagnostic.message);
        return;
      case SourceDiagnosticKind::LifetimeViolation:
      case SourceDiagnosticKind::CallArgumentMismatch:
      // DualJ STEP236-AFRESH: a body that applies a stale argument
      // authority contradicts its own evidence (the Step-236 family).
      case SourceDiagnosticKind::ArgumentAuthorityExpired:
      case SourceDiagnosticKind::ResultRelationUnavailable:
      case SourceDiagnosticKind::InvalidBorrowedResultEscape:
      case SourceDiagnosticKind::ConsumedParameterBorrowedResult:
      case SourceDiagnosticKind::ExplicitResultTypeMismatch:
      case SourceDiagnosticKind::ResultTypeConflict:
      case SourceDiagnosticKind::DuplicateResultAlternative:
      case SourceDiagnosticKind::ResultAlternativeTypeMismatch:
      case SourceDiagnosticKind::UnresolvedResultAlternatives:
      case SourceDiagnosticKind::TryRequiresOneNormalAlternative:
      case SourceDiagnosticKind::MissingErrorPropagationTarget:
      case SourceDiagnosticKind::ResultHandlerMissingCase:
      case SourceDiagnosticKind::ResultHandlerExtraCase:
      case SourceDiagnosticKind::ResultHandlerDuplicateCase:
      case SourceDiagnosticKind::ResultHandlerRoleMismatch:
      // TD-04 closure: the trivial-protocol rejection is the SAME class of
      // body-level contract contradiction as its sibling handler diagnostics
      // above. Keeping it out of this switch used to let formation fall
      // through to a causally downstream "knowledge-incomplete" cascade.
      case SourceDiagnosticKind::ResultHandlerTrivialOrdinaryCall:
      case SourceDiagnosticKind::UnitResultBinder:
      case SourceDiagnosticKind::DirectResultForwardingMismatch:
        record.state = SourceContractFormationState::Invalid;
        diagnose(record,
                 provisionalContradicted
                     ? SourceContractFormationDiagnosticKind::
                           RecursiveContractMismatch
                     : SourceContractFormationDiagnosticKind::ContractViolation,
                 diagnostic.message);
        return;
      default:
        break;
      }
    }
    if (!analysis.evidence.has_value()) {
      record.state = SourceContractFormationState::Incomplete;
      if (bodyEvidenceGapIsPrimary(analysis))
        diagnose(record,
                 SourceContractFormationDiagnosticKind::IncompleteBodyEvidence,
                 "function body result evidence is unavailable");
      return;
    }

    if (item.sourceAlternativeContract) {
      if (analysis.coverage != semantics::FunctionExitCoverage::Complete) {
        record.state = SourceContractFormationState::Incomplete;
        if (bodyEvidenceGapIsPrimary(analysis))
          diagnose(record,
                   SourceContractFormationDiagnosticKind::IncompleteBodyEvidence,
                   "result-alternative body coverage is incomplete");
        return;
      }
      record.contract = *record.declared;
      record.state = SourceContractFormationState::Complete;
      return;
    }

    auto candidate = projectBodyContract(record, item, analysis);
    if (record.state != SourceContractFormationState::Analyzing &&
        record.state != SourceContractFormationState::AnalyzingWithProvisional)
      return; // projection already assigned a failure state
    if (!candidate.has_value())
      return; // unreachable guard: failure states are assigned inside

    if (record.declared.has_value()) {
      const auto violation = checkConformance(*record.declared, *candidate);
      if (violation.has_value()) {
        record.state = SourceContractFormationState::Invalid;
        diagnose(record,
                 record.selfCallObserved
                     ? SourceContractFormationDiagnosticKind::
                           RecursiveContractMismatch
                     : SourceContractFormationDiagnosticKind::ContractViolation,
                 std::move(*violation));
        return;
      }
      // Declared/provisional semantics: the final canonical contract is the
      // declared contract exactly; body evidence validated conformance but
      // never rewrites the declaration.
      record.contract = *record.declared;
    } else {
      record.contract = std::move(*candidate);
    }
    record.state = SourceContractFormationState::Complete;
    };
    finishFormation();
    if (promotionCandidate != nullptr) {
      promotionCandidate->formationComplete =
          record.state == SourceContractFormationState::Complete &&
          record.contract.has_value();
      retainOwningArtifacts(promotionCandidate, flowSet, analysis, flowNs,
                            resultNs);
    }
  }

  // Composes body evidence into the existing projection machinery. On
  // success returns the candidate canonical contract and leaves the record
  // in its analyzing state; on failure assigns Incomplete/Invalid and
  // returns nullopt.
  [[nodiscard]] std::optional<semantics::CanonicalCallableContract>
  projectBodyContract(SourceCallableContractFormationRecord &record,
                      const FormationWorkItem &item,
                      const SourceFunctionResultAnalysis &analysis) {
    const auto &signature = item.signature;
    const auto signatureView = signature.view();
    const auto parameterCount = signatureView.parameters.size();
    const auto &evidence = *analysis.evidence;
    const bool completeCoverage =
        analysis.coverage == semantics::FunctionExitCoverage::Complete;

    // Transitive callee-effect composition: a callee contract requirement on
    // an argument is attributed to this function's parameter only when the
    // argument travels the caller-retained borrow channel and its provenance
    // root resolves to that parameter position. Owned arguments are local
    // values/copies; unknown roots downgrade coverage instead of inventing
    // per-parameter facts.
    std::vector<bool> mutationObserved(parameterCount, false);
    std::vector<bool> shapeChangeObserved(parameterCount, false);
    std::vector<bool> storageReplaceObserved(parameterCount, false);
    bool unknownEffectRoot = false;
    std::vector<semantics::CapabilityRetention> retentions;
    bool retentionsKnown = true;
    bool ioObserved = false;
    bool panicObserved = false;

    for (const auto &call : analysis.callEffects) {
      ioObserved = ioObserved || call.observable.io == semantics::IoPermission::MayIO;
      panicObserved =
          panicObserved || call.observable.panic == semantics::PanicPermission::MayPanic;
      for (const auto &parameter : call.parameters) {
        const bool demanding = parameter.access == semantics::AccessPermission::Mutate ||
                               parameter.shape == semantics::ShapePermission::MayChangeShape ||
                               parameter.storage == semantics::StoragePermission::MayReplaceStorage;
        if (!demanding)
          continue;
        if (parameter.argumentOwnership == CallArgumentOwnership::Owned)
          continue; // local value/copy: no caller-visible parameter effect
        if (!parameter.actualRoot.has_value()) {
          unknownEffectRoot = true;
          continue;
        }
        const auto root = resolveCallerVisibleRoot(analysis.provenance,
                                                   *parameter.actualRoot);
        if (root.kind == RootResolutionKind::Parameter && root.parameter.has_value() &&
            root.parameter->value() < parameterCount) {
          const auto position = root.parameter->value();
          if (parameter.access == semantics::AccessPermission::Mutate)
            mutationObserved[position] = true;
          if (parameter.shape == semantics::ShapePermission::MayChangeShape)
            shapeChangeObserved[position] = true;
          if (parameter.storage == semantics::StoragePermission::MayReplaceStorage)
            storageReplaceObserved[position] = true;
        } else if (root.kind == RootResolutionKind::Unknown) {
          unknownEffectRoot = true;
        }
      }
      for (const auto &retention : call.retentions) {
        if (retention.sourceArgumentOwnership == CallArgumentOwnership::Owned)
          continue; // retaining a local copy is not caller-visible
        if (!retention.sourceParameter.has_value() ||
            !retention.sourceActualRoot.has_value() ||
            !retention.retirement.has_value()) {
          retentionsKnown = false;
          continue;
        }
        const auto root = resolveCallerVisibleRoot(analysis.provenance,
                                                   *retention.sourceActualRoot);
        if (root.kind != RootResolutionKind::Parameter ||
            !root.parameter.has_value() ||
            root.parameter->value() >= parameterCount) {
          if (root.kind == RootResolutionKind::Local)
            continue; // retained local is a body-local lifetime matter
          retentionsKnown = false;
          continue;
        }
        const auto sourcePosition = root.parameter->value();
        const auto mappedAnchor = mapRetirementAnchor(
            *retention.retirement, call, analysis, parameterCount);
        if (!mappedAnchor.has_value()) {
          retentionsKnown = false;
          continue;
        }
        semantics::CapabilityRetention candidate{
            semantics::ContractEntityRef::parameter(
                semantics::ContractParameterIndex{
                    static_cast<std::uint32_t>(sourcePosition)}),
            retention.access, *mappedAnchor};
        auto *existing = findRetention(retentions, candidate.source);
        if (existing == nullptr) {
          retentions.push_back(candidate);
        } else {
          if (!(existing->retirement == candidate.retirement)) {
            retentionsKnown = false;
            continue;
          }
          if (existing->access == semantics::AccessPermission::Read &&
              candidate.access == semantics::AccessPermission::Mutate)
            existing->access = semantics::AccessPermission::Mutate;
        }
      }
    }

    const auto accessCoverage =
        completeCoverage && !unknownEffectRoot
            ? semantics::ParameterAccessCoverage::Complete
            : semantics::ParameterAccessCoverage::Incomplete;

    // Boundary ownership is a declaration axis. Without a declared contract
    // it comes from the source signature (ordinary parameters are Borrow by
    // the frozen declaration rule); with a declared contract the declared
    // ownership IS the declaration evidence and the body was already
    // analyzed under it.
    std::vector<semantics::ParameterBoundarySummary> boundaryStorage;
    std::span<const semantics::ParameterBoundarySummary> boundarySpan;
    std::optional<semantics::FunctionBoundaryAnalysis> boundary;
    if (record.declared.has_value()) {
      boundaryStorage.reserve(parameterCount);
      for (std::size_t i = 0; i < parameterCount; ++i)
        boundaryStorage.push_back(semantics::ParameterBoundarySummary{
            semantics::ContractParameterIndex{static_cast<std::uint32_t>(i)},
            semantics::AnalysisFact<semantics::BoundaryOwnership>::known(
                record.declared->parameters()[i].boundaryOwnership)});
      boundarySpan = boundaryStorage;
    } else {
      boundary = semantics::analyzeFunctionBoundary(signatureView);
      if (!boundary.has_value()) {
        record.state = SourceContractFormationState::Invalid;
        diagnose(record,
                 SourceContractFormationDiagnosticKind::
                     ProjectedContractInvalid,
                 "function boundary evidence is malformed");
        return std::nullopt;
      }
      boundarySpan = boundary->parameters();
    }

    std::vector<semantics::ParameterBodySummary> bodyParameters;
    bodyParameters.reserve(parameterCount);
    for (std::size_t i = 0; i < parameterCount; ++i) {
      const bool consumedParameter =
          record.declared.has_value() &&
          record.declared->parameters()[i].boundaryOwnership ==
              semantics::BoundaryOwnership::OwnershipTransferred;
      // A Consume parameter has no caller-retained access axis; its access
      // fact stays unknown exactly like the boundary-access analysis.
      semantics::AnalysisFact<semantics::AccessPermission> accessFact =
          semantics::AnalysisFact<semantics::AccessPermission>::unknown();
      if (!consumedParameter) {
        const auto analyzed = semantics::analyzeParameterAccess(
            semantics::ParameterAccessEvidence{accessCoverage,
                                               mutationObserved[i]});
        if (!analyzed.has_value()) {
          record.state = SourceContractFormationState::Invalid;
          diagnose(record,
                   SourceContractFormationDiagnosticKind::
                       ProjectedContractInvalid,
                   "parameter access evidence is malformed");
          return std::nullopt;
        }
        accessFact = *analyzed;
      }
      bodyParameters.push_back(semantics::ParameterBodySummary{
          semantics::ContractParameterIndex{static_cast<std::uint32_t>(i)},
          accessFact,
          shapeChangeObserved[i]
              ? semantics::AnalysisFact<semantics::ShapePermission>::known(
                    semantics::ShapePermission::MayChangeShape)
              : (completeCoverage && !unknownEffectRoot
                     ? semantics::AnalysisFact<semantics::ShapePermission>::known(
                           semantics::ShapePermission::ShapeStable)
                     : semantics::AnalysisFact<
                           semantics::ShapePermission>::unknown()),
          storageReplaceObserved[i]
              ? semantics::AnalysisFact<semantics::StoragePermission>::known(
                    semantics::StoragePermission::MayReplaceStorage)
              : (completeCoverage && !unknownEffectRoot
                     ? semantics::AnalysisFact<semantics::StoragePermission>::known(
                           semantics::StoragePermission::StorageStable)
                     : semantics::AnalysisFact<
                           semantics::StoragePermission>::unknown())});
    }

    const auto ioFact =
        ioObserved
            ? semantics::AnalysisFact<semantics::IoPermission>::known(
                  semantics::IoPermission::MayIO)
            : (completeCoverage
                   ? semantics::AnalysisFact<semantics::IoPermission>::known(
                         semantics::IoPermission::NoIO)
                   : semantics::AnalysisFact<semantics::IoPermission>::unknown());
    const auto panicFact =
        panicObserved
            ? semantics::AnalysisFact<semantics::PanicPermission>::known(
                  semantics::PanicPermission::MayPanic)
            : (completeCoverage
                   ? semantics::AnalysisFact<semantics::PanicPermission>::known(
                         semantics::PanicPermission::NoPanic)
                   : semantics::AnalysisFact<semantics::PanicPermission>::unknown());
    const auto numericsFact = semantics::analyzeNumericContractFromSemanticMode(
        semantics::NumericSemanticMode::Strict);
    if (!numericsFact.has_value()) {
      record.state = SourceContractFormationState::Invalid;
      diagnose(record,
               SourceContractFormationDiagnosticKind::ProjectedContractInvalid,
               "numeric contract evidence is malformed");
      return std::nullopt;
    }

    if (!retentionsKnown)
      retentions.clear();

    lifetimeStorage_.clear();
    callableUseStorage_.clear();
    semantics::FunctionBodySummaryView body{
        std::span<const semantics::ParameterBodySummary>(bodyParameters),
        semantics::ResultBodySummary{semantics::ResultOwnershipAnalysis::unknown(),
                                     semantics::ResultRelationAnalysis::unknown()},
        semantics::AnalysisSetView<semantics::LifetimeDependency>::known(
            lifetimeStorage_),
        retentionsKnown
            ? semantics::AnalysisSetView<semantics::CapabilityRetention>::known(
                  std::span<const semantics::CapabilityRetention>(retentions))
            : semantics::AnalysisSetView<semantics::CapabilityRetention>::unknown(),
        semantics::AnalysisSetView<semantics::CallableUseContract>::known(
            callableUseStorage_),
        semantics::ObservableBodySummary{ioFact, panicFact, *numericsFact}};
    semantics::FunctionContractProjectionInputView input{
        boundarySpan, body,
        semantics::AnalysisFact<semantics::CallableCompletion>::unknown()};

    auto projected = semantics::projectCanonicalFunctionContractWithResultEvidence(
        input, evidence, signatureView, analysis.provenance);
    if (const auto *contract =
            std::get_if<semantics::ProjectedCanonicalFunctionContract>(&projected))
      return assembleTypedContract(record, item, analysis, *contract);

    const auto &failure = std::get<semantics::ContractProjectionFailure>(projected);
    const bool recursiveMismatch =
        record.declared.has_value() && record.selfCallObserved;
    const auto failureKind =
        recursiveMismatch
            ? SourceContractFormationDiagnosticKind::RecursiveContractMismatch
            : SourceContractFormationDiagnosticKind::ContractNotRepresentable;
    switch (failure.kind) {
    case semantics::ContractProjectionFailureKind::KnowledgeIncomplete:
      record.state = SourceContractFormationState::Incomplete;
      // TD-04: silent when the syntax or function stream already owns the
      // primary; only a genuinely unexplained knowledge gap is diagnosed.
      if (bodyEvidenceGapIsPrimary(analysis))
        diagnose(record,
                 SourceContractFormationDiagnosticKind::IncompleteBodyEvidence,
                 "callable body evidence is knowledge-incomplete");
      return std::nullopt;
    case semantics::ContractProjectionFailureKind::NotRepresentable:
      if (semantics::isFunctionCompletionAllDiverging(evidence.completion))
        return assembleAllDivergingContract(record, item, bodyParameters,
                                            retentions, retentionsKnown, ioFact,
                                            panicFact, *numericsFact);
      record.state = SourceContractFormationState::Invalid;
      diagnose(record, failureKind,
               recursiveMismatch
                   ? "body evidence contradicts the provisional recursive "
                     "contract"
                   : "callable body evidence is not representable as a "
                     "canonical contract");
      return std::nullopt;
    case semantics::ContractProjectionFailureKind::ProjectedContractInvalid:
      record.state = SourceContractFormationState::Invalid;
      diagnose(record,
               recursiveMismatch
                   ? SourceContractFormationDiagnosticKind::
                         RecursiveContractMismatch
                   : SourceContractFormationDiagnosticKind::
                         ProjectedContractInvalid,
               recursiveMismatch
                   ? "body evidence contradicts the provisional recursive "
                     "contract"
                   : "projected callable contract is invalid");
      return std::nullopt;
    case semantics::ContractProjectionFailureKind::InvalidInput:
      record.state = SourceContractFormationState::Invalid;
      diagnose(record,
               SourceContractFormationDiagnosticKind::ProjectedContractInvalid,
               "callable projection input is malformed");
      return std::nullopt;
    }
    return std::nullopt;
  }

  [[nodiscard]] semantics::CapabilityRetention *
  findRetention(std::vector<semantics::CapabilityRetention> &retentions,
                semantics::ContractEntityRef source) {
    for (auto &retention : retentions)
      if (retention.source == source)
        return &retention;
    return nullptr;
  }

  // Maps a callee retention anchor through actual-root substitution. Only
  // anchors that remain expressible in this function's contract survive.
  [[nodiscard]] std::optional<semantics::RetirementAnchor>
  mapRetirementAnchor(const semantics::RetirementAnchor &anchor,
                      const SourceAppliedCallEffect &call,
                      const SourceFunctionResultAnalysis &analysis,
                      std::size_t parameterCount) {
    if (anchor.kind() == semantics::RetirementAnchorKind::CallBoundary)
      return std::nullopt; // ill-formed in a callee contract; never expected
    if (!anchor.entity().has_value())
      return std::nullopt;
    const auto entity = *anchor.entity();
    if (entity.kind() == semantics::ContractEntityKind::Result)
      return semantics::RetirementAnchor::entityLifetime(
          semantics::ContractEntityRef::result());
    if (!entity.parameterIndex().has_value())
      return std::nullopt;
    const auto calleeParameter = *entity.parameterIndex();
    for (const auto &parameter : call.parameters) {
      if (!(parameter.parameter == calleeParameter))
        continue;
      if (!parameter.actualRoot.has_value())
        return std::nullopt;
      const auto root = resolveCallerVisibleRoot(analysis.provenance,
                                                 *parameter.actualRoot);
      if (root.kind != RootResolutionKind::Parameter ||
          !root.parameter.has_value() ||
          root.parameter->value() >= parameterCount)
        return std::nullopt;
      return semantics::RetirementAnchor::entityLifetime(
          semantics::ContractEntityRef::parameter(
              semantics::ContractParameterIndex{
                  static_cast<std::uint32_t>(root.parameter->value())}));
    }
    return std::nullopt;
  }

  // Assembles the owning typed contract from a projected public view plus
  // the signature/result bridge facts. No new semantic facts are created
  // here; types come from the declaration and the transfer mode from the
  // Step 230/232 exit observations.
  [[nodiscard]] std::optional<semantics::CanonicalCallableContract>
  assembleTypedContract(SourceCallableContractFormationRecord &record,
                        const FormationWorkItem &item,
                        const SourceFunctionResultAnalysis &analysis,
                        const semantics::ProjectedCanonicalFunctionContract
                            &projected) {
    const auto view = projected.view();
    std::vector<semantics::FunctionResultValueType> parameterTypes;
    for (const auto &parameter : item.signature.view().parameters)
      parameterTypes.push_back(
          semantics::FunctionResultValueType::mvm(parameter.type));

    std::optional<semantics::FunctionResultValueType> resultType;
    if (semantics::callableCompletionAllowsNormal(view.completion)) {
      if (analysis.evidence->completion.resultType.evidence !=
              semantics::FunctionResultTypeEvidenceKind::Uniform ||
          !analysis.evidence->completion.resultType.witness.has_value()) {
        record.state = SourceContractFormationState::Incomplete;
        diagnose(record,
                 SourceContractFormationDiagnosticKind::IncompleteBodyEvidence,
                 "callable result type evidence is not uniform");
        return std::nullopt;
      }
      resultType = *analysis.evidence->completion.resultType.witness;
    }

    std::optional<semantics::FunctionResultTransferMode> transfer;
    if (resultType.has_value() &&
        resultType->kind == semantics::FunctionResultValueTypeKind::Mvm &&
        view.result.ownership == semantics::ResultOwnership::Owned) {
      std::optional<semantics::FunctionResultTransferMode> observed;
      for (const auto &observation : analysis.observations) {
        using CarrierTransfer =
            SourceResultObservation::CarrierTransfer;
        if (observation.carrierTransfer != CarrierTransfer::Copy &&
            observation.carrierTransfer != CarrierTransfer::Move)
          continue;
        const auto mode = observation.carrierTransfer == CarrierTransfer::Copy
                              ? semantics::FunctionResultTransferMode::Copy
                              : semantics::FunctionResultTransferMode::Move;
        if (!observed.has_value())
          observed = mode;
        else if (*observed != mode) {
          record.state = SourceContractFormationState::Invalid;
          diagnose(record,
                   SourceContractFormationDiagnosticKind::
                       ProjectedContractInvalid,
                   "callable result transfer evidence is not uniform");
          return std::nullopt;
        }
      }
      if (!observed.has_value()) {
        record.state = SourceContractFormationState::Incomplete;
        diagnose(record,
                 SourceContractFormationDiagnosticKind::IncompleteBodyEvidence,
                 "callable result transfer evidence is unavailable");
        return std::nullopt;
      }
      transfer = observed;
    }

    std::vector<semantics::ParameterContract> parameters(view.parameters.begin(),
                                                         view.parameters.end());
    std::vector<semantics::LifetimeDependency>
        lifetimeDependencies(view.lifetimeDependencies.begin(),
                             view.lifetimeDependencies.end());
    std::vector<semantics::CapabilityRetention>
        retentions(view.capabilityRetentions.begin(),
                   view.capabilityRetentions.end());
    std::vector<semantics::CallableUseContract>
        callableUses(view.callableUses.begin(), view.callableUses.end());
    semantics::CanonicalCallableContract contract{
        std::move(parameterTypes), resultType, std::move(parameters),
        view.result, std::move(lifetimeDependencies), std::move(retentions),
        std::move(callableUses), view.observable, view.completion, transfer};
    if (!semantics::isCanonicalCallableContractWellFormed(contract)) {
      record.state = SourceContractFormationState::Invalid;
      diagnose(record,
               SourceContractFormationDiagnosticKind::ProjectedContractInvalid,
               "assembled callable contract is not canonically well-formed");
      return std::nullopt;
    }
    return contract;
  }

  // The no-result formation path for a callable with no normal exit. The
  // result-bearing projection bridge legitimately cannot represent this
  // case; canonical CCIR can. Result axes take their no-result values and
  // the completion is AlwaysDiverges from the existing completion evidence.
  [[nodiscard]] std::optional<semantics::CanonicalCallableContract>
  assembleAllDivergingContract(
      SourceCallableContractFormationRecord &record,
      const FormationWorkItem &item,
      const std::vector<semantics::ParameterBodySummary> &bodyParameters,
      const std::vector<semantics::CapabilityRetention> &retentions,
      bool retentionsKnown,
      semantics::AnalysisFact<semantics::IoPermission> ioFact,
      semantics::AnalysisFact<semantics::PanicPermission> panicFact,
      semantics::AnalysisFact<semantics::NumericContract> numericsFact) {
    std::vector<semantics::FunctionResultValueType> parameterTypes;
    std::vector<semantics::ParameterContract> parameters;
    const auto signatureView = item.signature.view();
    for (std::size_t i = 0; i < signatureView.parameters.size(); ++i) {
      parameterTypes.push_back(semantics::FunctionResultValueType::mvm(
          signatureView.parameters[i].type));
      const auto &facts = bodyParameters[i];
      if (!facts.access.isKnown() || !facts.shape.isKnown() ||
          !facts.storage.isKnown() || !retentionsKnown || !ioFact.isKnown() ||
          !panicFact.isKnown() || !numericsFact.isKnown()) {
        record.state = SourceContractFormationState::Incomplete;
        diagnose(record,
                 SourceContractFormationDiagnosticKind::IncompleteBodyEvidence,
                 "all-diverging callable body evidence is incomplete");
        return std::nullopt;
      }
      parameters.push_back(semantics::ParameterContract{
          facts.parameter, semantics::BoundaryOwnership::CallerRetains,
          *facts.access.value(), *facts.shape.value(), *facts.storage.value()});
    }
    semantics::CanonicalCallableContract contract{
        std::move(parameterTypes), std::nullopt, std::move(parameters),
        semantics::ResultContract{
            semantics::ResultOwnership::Owned,
            semantics::ResultRelation::semanticallyIndependent()},
        {}, retentions, {},
        semantics::ObservableSemantics{*ioFact.value(), *panicFact.value(),
                                       *numericsFact.value()},
        semantics::CallableCompletion::AlwaysDiverges, std::nullopt};
    if (!semantics::isCanonicalCallableContractWellFormed(contract)) {
      record.state = SourceContractFormationState::Invalid;
      diagnose(record,
               SourceContractFormationDiagnosticKind::ProjectedContractInvalid,
               "all-diverging callable contract is not well-formed");
      return std::nullopt;
    }
    return contract;
  }

  // Declared/provisional conformance. Axis semantics differ deliberately:
  // access/shape/storage/observable are permission ceilings, boundary
  // ownership and result facts are exact, completion is an allowed-behavior
  // envelope, and Consume is a guaranteed entry transition that needs no
  // body "move proof".
  [[nodiscard]] std::optional<std::string>
  checkConformance(const semantics::CanonicalCallableContract &declared,
                   const semantics::CanonicalCallableContract &candidate)
      const {
    if (declared.parameterTypes().size() != candidate.parameterTypes().size() ||
        !std::equal(declared.parameterTypes().begin(),
                    declared.parameterTypes().end(),
                    candidate.parameterTypes().begin()))
      return std::string{"declared parameter types differ from body evidence"};
    const auto &declaredParameters = declared.parameters();
    const auto &candidateParameters = candidate.parameters();
    if (declaredParameters.size() != candidateParameters.size())
      return std::string{"declared parameter count differs from body evidence"};
    for (std::size_t i = 0; i < declaredParameters.size(); ++i) {
      const auto &declaredParameter = declaredParameters[i];
      const auto &candidateParameter = candidateParameters[i];
      if (declaredParameter.boundaryOwnership !=
          candidateParameter.boundaryOwnership)
        return std::string{"declared boundary ownership differs from body "
                           "evidence"};
      if (declaredParameter.retainedAccess.has_value() &&
          candidateParameter.retainedAccess.has_value() &&
          *declaredParameter.retainedAccess ==
              semantics::AccessPermission::Read &&
          *candidateParameter.retainedAccess ==
              semantics::AccessPermission::Mutate)
        return std::string{"declared Read ceiling is exceeded by body "
                           "mutation evidence"};
      if (declaredParameter.shapePermission ==
              semantics::ShapePermission::ShapeStable &&
          candidateParameter.shapePermission ==
              semantics::ShapePermission::MayChangeShape)
        return std::string{"declared shape stability is exceeded by body "
                           "evidence"};
      if (declaredParameter.storagePermission ==
              semantics::StoragePermission::StorageStable &&
          candidateParameter.storagePermission ==
              semantics::StoragePermission::MayReplaceStorage)
        return std::string{"declared storage stability is exceeded by body "
                           "evidence"};
    }
    if (!(declared.result() == candidate.result()))
      return std::string{"declared result contract differs from body "
                         "evidence"};
    if (!sameLifetimeDependencies(declared, candidate))
      return std::string{"declared lifetime dependencies differ from body "
                         "evidence"};
    for (const auto &retention : candidate.capabilityRetentions()) {
      bool covered = false;
      for (const auto &declaredRetention : declared.capabilityRetentions()) {
        if (!(declaredRetention.source == retention.source))
          continue;
        if (!(declaredRetention.retirement == retention.retirement))
          continue;
        if (declaredRetention.access == semantics::AccessPermission::Mutate ||
            declaredRetention.access == retention.access)
          covered = true;
      }
      if (!covered)
        return std::string{"body retention evidence exceeds the declared "
                           "contract"};
    }
    if (declared.publicView().observable.io == semantics::IoPermission::NoIO &&
        candidate.publicView().observable.io == semantics::IoPermission::MayIO)
      return std::string{"declared NoIO is exceeded by body evidence"};
    if (declared.publicView().observable.panic ==
            semantics::PanicPermission::NoPanic &&
        candidate.publicView().observable.panic ==
            semantics::PanicPermission::MayPanic)
      return std::string{"declared NoPanic is exceeded by body evidence"};
    if (!(declared.publicView().observable.numerics ==
          candidate.publicView().observable.numerics))
      return std::string{"declared numeric contract differs from body "
                         "evidence"};
    const bool normalWithinEnvelope =
        !semantics::callableCompletionAllowsNormal(candidate.completion()) ||
        semantics::callableCompletionAllowsNormal(declared.completion());
    const bool divergenceWithinEnvelope =
        !semantics::callableCompletionAllowsDivergence(candidate.completion()) ||
        semantics::callableCompletionAllowsDivergence(declared.completion());
    if (!normalWithinEnvelope || !divergenceWithinEnvelope)
      return std::string{"declared completion envelope is exceeded by body "
                         "evidence"};
    if (declared.hasNontrivialResultContract() ||
        candidate.hasNontrivialResultContract()) {
      if (!declared.hasNontrivialResultContract() ||
          !candidate.hasNontrivialResultContract() ||
          !declared.hasSameResultProtocol(candidate))
        return std::string{
            "declared result alternatives differ from body evidence"};
    } else {
      if (declared.ordinaryResultType() != candidate.ordinaryResultType())
        return std::string{"declared result type differs from body evidence"};
      if (declared.ordinaryResultTransfer() !=
          candidate.ordinaryResultTransfer())
        return std::string{"declared result transfer differs from body "
                           "evidence"};
    }
    return std::nullopt;
  }

  [[nodiscard]] bool
  sameLifetimeDependencies(const semantics::CanonicalCallableContract &a,
                           const semantics::CanonicalCallableContract &b) const {
    const auto &dependenciesA = a.publicView().lifetimeDependencies;
    const auto &dependenciesB = b.publicView().lifetimeDependencies;
    if (dependenciesA.size() != dependenciesB.size())
      return false;
    for (const auto &dependency : dependenciesA)
      if (std::find(dependenciesB.begin(), dependenciesB.end(), dependency) ==
          dependenciesB.end())
        return false;
    return true;
  }

  void publishCompleteContracts() {
    for (const auto &record : result_.records)
      if (record.state == SourceContractFormationState::Complete &&
          record.contract.has_value())
        result_.completeContracts.emplace_back(record.symbol, *record.contract);
    if (result_.promotionResearch != nullptr)
      for (auto &candidate : result_.promotionResearch->candidates) {
        const auto *record = result_.find(candidate.function);
        candidate.formationComplete =
            record != nullptr &&
            record->state == SourceContractFormationState::Complete &&
            record->contract.has_value();
        candidate.witnessBytes =
            estimateAuthorityWitnessBytes(candidate.witness);
      }
  }

  const SourceParseResult &parsed_;
  const SourceLexicalResolutionResult &lexical_;
  const SourceSemanticAuthorities &authorities_;
  const SourceNominalConstructionResolution *constructions_ = nullptr;
  const SourceProgramTypeContext *typeContext_ = nullptr;
  SourceCallableContractFormationResult &result_;
  FormationFlowAuthority authority_;
  std::vector<FormationWorkItem> items_;
  std::map<std::uint64_t, std::size_t> indexBySymbol_;
  std::vector<CallableSymbolId> activeStack_;
  std::vector<std::optional<std::size_t>> candidateByRecord_;
  std::vector<std::size_t> activeCandidateRecords_;
  std::vector<SourceAuthorityObservationPhase> phaseStack_;
  SourceAuthorityObservationPhase currentPhase_ =
      SourceAuthorityObservationPhase::Flow;
  std::vector<semantics::LifetimeDependency> lifetimeStorage_;
  std::vector<semantics::CallableUseContract> callableUseStorage_;
};

CallableResolution FormationFlowAuthority::resolveInternal(
    CallableSymbolId symbol,
    std::span<const semantics::FunctionResultValueType> arguments,
    SourceSpan span) const {
  return former_.resolveInternalObserved(symbol, arguments, span);
}

CallableResolution FormationFlowAuthority::resolveExternal(
    std::string_view spelling,
    std::span<const semantics::FunctionResultValueType> arguments,
    SourceSpan span) const {
  auto resolved = delegate_.resolveExternal(spelling, arguments, span);
  former_.recordExternal(spelling, arguments, span, resolved);
  return resolved;
}

SourceFlowIterationResolution FormationFlowAuthority::resolveIteration(
    SourceFlowValueType iterable, SourceSpan span) const {
  auto resolved = delegate_.resolveIteration(iterable, span);
  former_.recordFlowIteration(iterable, span, resolved);
  return resolved;
}

SourceDiscardabilityDecision FormationObservedDiscardabilityAuthority::query(
    const SourceDiscardQuery &query) const {
  const auto decision = delegate_.query(query);
  former_.recordDiscard(query, decision);
  return decision;
}

SourceIterationResolution FormationObservedIterationAuthority::resolve(
    const SourceIterationQuery &query) const {
  auto resolved = delegate_.resolve(query);
  former_.recordResultIteration(query, resolved);
  return resolved;
}

} // namespace

namespace {

// TD-01: the formation core keeps the validated mode as a pointer; the
// public boundary exposes only the reference-taking production form and
// the explicitly named IntrinsicOnly form.
SourceCallableContractFormationResult formSourceCallableContractsCore(
    const SourceParseResult &parsed,
    const SourceLexicalResolutionResult &lexical,
    const SourceSemanticAuthorities &authorities,
    std::span<const std::pair<CallableSymbolId,
                              semantics::CanonicalCallableContract>>
        declaredContracts,
    const SourceNominalConstructionResolution *constructions,
    const SourceProgramTypeContext *typeContext) {
  SourceCallableContractFormationResult result;
  // F7-4R0: mark the whole contract-formation run so aggregate
  // instantiation accounting is routed to the contract pass.
  const tool::PerfDetail::AnalysisPassScope passScope(
      tool::PerfDetail::AnalysisPass::contractFormation);
  ContractFormer{parsed, lexical, authorities, declaredContracts,
                 constructions, typeContext, result}
      .run();
  return result;
}

} // namespace

SourceCallableContractFormationResult formSourceCallableContracts(
    const SourceParseResult &parsed,
    const SourceLexicalResolutionResult &lexical,
    const SourceSemanticAuthorities &authorities,
    std::span<const std::pair<CallableSymbolId,
                              semantics::CanonicalCallableContract>>
        declaredContracts,
    const SourceNominalConstructionResolution *constructions,
    const SourceProgramTypeContext &typeContext) {
  return formSourceCallableContractsCore(parsed, lexical, authorities,
                                         declaredContracts, constructions,
                                         &typeContext);
}

SourceCallableContractFormationResult formSourceCallableContractsIntrinsicOnly(
    const SourceParseResult &parsed,
    const SourceLexicalResolutionResult &lexical,
    const SourceSemanticAuthorities &authorities,
    std::span<const std::pair<CallableSymbolId,
                              semantics::CanonicalCallableContract>>
        declaredContracts,
    const SourceNominalConstructionResolution *constructions) {
  return formSourceCallableContractsCore(parsed, lexical, authorities,
                                         declaredContracts, constructions,
                                         nullptr);
}

SourceProgramContractAnalysis analyzeDualJSourceProgram(
    std::string_view source, const SourceSemanticAuthorities &authorities,
    std::span<const std::pair<CallableSymbolId,
                              semantics::CanonicalCallableContract>>
        declaredContracts) {
  auto parsed = parseDualJSource(source);
  SourceProgramContractAnalysis result;
  // One analysis = one fresh process-unique semantic identity domain =
  // one coherent TypeUniverse authority. Nominal type formation runs
  // before any consuming stage. The context is formed once here and
  // then shared read-only through the result.
  auto typeContext = std::make_unique<SourceProgramTypeContext>();
  typeContext->formNominalTypes(parsed);
  result.typeContext = std::move(typeContext);
  auto lexical = resolveSourceSyntaxLexically(parsed);
  // Phase 5B.1-A: the ONE shared zero-clause classification, computed
  // once from this lineage (parse + lexical + type context) and handed
  // down to flow and result analysis — call semantics never re-derive
  // the frozen S() rule.
  const auto constructions =
      resolveSourceNominalConstructions(parsed, lexical, *result.typeContext);
  // Phase 5B.2-R1: the SAME resolution + type context lineage reaches
  // callable-contract formation AND whole-program result analysis. TD-01:
  // the production path passes the context by reference; no construction-
  // aware production path can rely on a defaulted nullptr parameter.
  result.formation = formSourceCallableContracts(
      parsed, lexical, authorities, declaredContracts, &constructions,
      *result.typeContext);
  // The formation table is the sole internal-callable owner on this path;
  // host-injected internal contracts are retired here.
  SourceSemanticAuthorities effective{authorities.callables,
                                      authorities.discardability,
                                      authorities.iteration,
                                      authorities.canonicalCallables,
                                      result.formation.completeContractsSpan()};
  result.program = produceSourceProgramWithArtifactPromotion(
      parsed, std::move(lexical), effective, &constructions,
      result.typeContext.get(), result.formation.promotionResearch.get());
  if (result.formation.promotionResearch != nullptr &&
      result.formation.promotionResearch->mode !=
          SourcePromotionResearchMode::Disabled &&
      result.formation.promotionResearch->executionMode ==
          SourcePromotionExecutionMode::Reference) {
    const auto report = evaluateSourcePromotionCandidates(
        *result.formation.promotionResearch, result.program, effective,
        result.typeContext.get());
    emitSourcePromotionOracleReport(report);
  }
  return result;
}

} // namespace dualj::source
