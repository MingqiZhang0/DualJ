#include "DualJ/Source/SourceResultProducer.h"

#include <algorithm>
#include <optional>
#include <span>
#include <utility>

#include "DualJ/Semantics/FunctionResultLifetimeProvenance.h"
#include "DualJ/Semantics/OwnedFunctionResultStaging.h"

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

struct Frame {
  std::string name;
  SourceSpan span;
  LexicalCallableId lexicalCallable{0};
  LexicalScopeId lexicalRoot{0};
  FunctionResultExpectation expectation = FunctionResultExpectation::infer();
  std::vector<FunctionParameterSemantic> parameters;
  std::vector<Binding> bindings;
  std::vector<ValueRecord> values;
  std::vector<CleanupObligation> cleanup;
  std::vector<ValueLifetimeProvenance> provenance;
  std::vector<SourceAppliedCallEffect> callEffects;
  std::vector<SourceDiagnostic> diagnostics;
  CleanupScopeId scope{1};
  std::uint64_t nextBinding = 1;
  std::uint64_t nextValue = 1;
  std::uint64_t nextStaging = 1;
  int loopDepth = 0;
  int structuredControlDepth = 0;
  const SourceControlFlowFunctionResult *flow = nullptr;
  const SourceSyntaxNode *functionSyntax = nullptr;
  bool abstractFlowMode = false;
};

// The result adapter evaluates one representative iteration for path-local
// concrete return facts. Diagnostics, abrupt effects, discipline bits, and ID
// counters are intentionally outside this saved registry. This is not loop
// flow authority; SourceControlFlowAnalysis computes the stable head/exit.
struct ConcreteIterationState {
  std::vector<Binding> bindings;
  std::vector<ValueRecord> values;
  std::vector<CleanupObligation> cleanup;
  std::vector<ValueLifetimeProvenance> provenance;
};

[[nodiscard]] ConcreteIterationState
saveConcreteIterationState(const Frame &frame) {
  return ConcreteIterationState{frame.bindings, frame.values, frame.cleanup,
                                frame.provenance};
}

void restoreConcreteIterationState(Frame &frame, ConcreteIterationState state) {
  frame.bindings = std::move(state.bindings);
  frame.values = std::move(state.values);
  frame.cleanup = std::move(state.cleanup);
  frame.provenance = std::move(state.provenance);
}

[[nodiscard]] FunctionResultValueType unitType() {
  return FunctionResultValueType::unit();
}

[[nodiscard]] std::optional<FunctionResultValueType>
resolveSemanticType(const SourceTypeReferenceSyntax &type) {
  if (type.spelling == "Unit")
    return FunctionResultValueType::unit();
  const auto builtin = resolveBuiltinTypeSpelling(type.spelling);
  if (!builtin.has_value())
    return std::nullopt;
  return FunctionResultValueType::mvm(*builtin);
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
           const semantics::CanonicalCallableContract *declaredOverride =
               nullptr)
      : authorities_(authorities), callAuthority_(callAuthority),
        lexical_(lexical), controlFlow_(controlFlow), functions_(functions),
        programDiagnostics_(programDiagnostics), syntaxComplete_(syntaxComplete),
        declaredOverride_(declaredOverride) {}

  void analyzeRoots(const SourceParseResult &parsed) {
    for (const auto &root : parsed.roots) {
      if (root->kind == SourceSyntaxKind::Function)
        analyzeFunction(*root);
      else
        diagnoseOutsideCallable(*root, 0);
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
  [[nodiscard]] const SourceLexicalDeclarationRecord *
  lexicalDeclarationAt(SourceSpan span, SourceLexicalDeclarationKind kind,
                       LexicalCallableId callable) const {
    for (const auto &declaration : lexical_.declarations) {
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
      case SourceControlFlowDiagnosticKind::ResultRelationUnavailable:
        kind = SourceDiagnosticKind::ResultRelationUnavailable;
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

  [[nodiscard]] const SourceBindingFlowFact *
  flowFactBefore(const SourceSyntaxNode &node, BindingId binding,
                 const Frame &frame) const {
    if (frame.flow == nullptr)
      return nullptr;
    const auto *point = frame.flow->findFlowPoint(node.span, node.kind);
    if (point == nullptr || !point->before.reachable())
      return nullptr;
    for (const auto &fact : point->before.environment->bindings)
      if (fact.core.binding == binding)
        return &fact;
    return nullptr;
  }

  [[nodiscard]] bool flowAssignmentAccepted(const SourceSyntaxNode &node,
                                            BindingId binding,
                                            const Frame &frame) const {
    if (frame.flow == nullptr)
      return false;
    const auto *point = frame.flow->findFlowPoint(node.span, node.kind);
    if (point == nullptr || !point->after.reachable())
      return false;
    for (const auto &fact : point->after.environment->bindings)
      if (fact.core.binding == binding)
        return fact.core.init == InitState::Initialized;
    return false;
  }

  [[nodiscard]] bool
  bindingAssignedInStructuredControl(const SourceSyntaxNode &node,
                                     BindingId binding, SourceSpan use,
                                     bool insideControl = false) const {
    const bool childInside = insideControl ||
                             node.kind == SourceSyntaxKind::If ||
                             node.kind == SourceSyntaxKind::For ||
                             node.kind == SourceSyntaxKind::While;
    if (node.kind == SourceSyntaxKind::Assignment && insideControl &&
        node.span.begin.offset < use.begin.offset) {
      const auto *target =
          lexicalResolution(node, SourceLexicalUseKind::AssignmentTarget);
      if (target != nullptr && target->binding == binding)
        return true;
    }
    for (const auto &child : node.children)
      if (bindingAssignedInStructuredControl(*child, binding, use, childInside))
        return true;
    return false;
  }

  [[nodiscard]] static bool
  containsStructuredControl(const SourceSyntaxNode &node) {
    if (node.kind == SourceSyntaxKind::If ||
        node.kind == SourceSyntaxKind::For ||
        node.kind == SourceSyntaxKind::While)
      return true;
    for (const auto &child : node.children)
      if (containsStructuredControl(*child))
        return true;
    return false;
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

  [[nodiscard]] TypedValue
  registerOwnedValue(Frame &frame, FunctionResultValueType type,
                     SourceSpan span, TransferKind transfer,
                     FunctionResultRelation relation =
                         FunctionResultRelation::semanticallyIndependent()) {
    if (type.kind == FunctionResultValueTypeKind::Unit)
      return unitValue(span);
    const auto binding = newBinding(frame);
    const auto value = newValue(frame);
    const auto mvmType = *type.mvmType;
    frame.values.push_back(ValueRecord{value, mvmType, std::nullopt});
    frame.provenance.push_back(ValueLifetimeProvenance::localRoot(value));
    const auto mvmSemantics = semantics::intrinsicTypeSemantics(mvmType);
    if (!mvmSemantics.has_value() || mvmSemantics->requiresCleanup)
      frame.cleanup.push_back(
          CleanupObligation{value, frame.scope, binding, true});
    return TypedValue{type,     FunctionResultOwnership::Owned,
                      relation, std::nullopt,
                      transfer, binding,
                      value,    span};
  }

  [[nodiscard]] Binding
  registerParameter(Frame &frame, const SourceParameterSyntax &parameter,
                    FunctionParameterIndex index, SemanticType type,
                    BindingId binding, LexicalScopeId lexicalScope,
                    FunctionParameterEntryDisposition disposition) {
    const auto value = newValue(frame);
    frame.values.push_back(ValueRecord{value, type, std::nullopt});
    frame.provenance.push_back(
        ValueLifetimeProvenance::parameterRoot(value, index));
    const BindingFact fact{binding, type, InitState::Initialized,
                           IdentityState::exact(value)};
    if (disposition == FunctionParameterEntryDisposition::Consume) {
      // A Consume declaration means ownership crossed the boundary at
      // entry: the body owns the value and carries its cleanup
      // responsibility. This is declared boundary semantics, never body
      // inference.
      const auto parameterSemantics =
          semantics::intrinsicTypeSemantics(type);
      if (!parameterSemantics.has_value() ||
          parameterSemantics->requiresCleanup)
        frame.cleanup.push_back(
            CleanupObligation{value, frame.scope, binding, true});
      return Binding{parameter.name, lexicalScope, fact,
                     std::nullopt,   std::nullopt, std::nullopt};
    }
    // Narrow v0 adapter: the current closed scalar set is Copy-readable at a
    // Borrow parameter boundary, while VectorFloat64 remains caller-retained.
    // This is source-semantic parameter knowledge, not assignment semantics,
    // and must be replaced when a general value-category query is frozen.
    if (type == MvmTypeKind::Float64 || type == MvmTypeKind::Int64 ||
        type == MvmTypeKind::Bool)
      return Binding{parameter.name, lexicalScope, fact,
                     std::nullopt,   std::nullopt, std::nullopt};
    return Binding{parameter.name, lexicalScope, fact,
                   std::nullopt,   index,        std::nullopt};
  }

  [[nodiscard]] Binding *findNamedBindingById(Frame &frame, BindingId binding) {
    for (auto &state : frame.bindings) {
      if (state.fact.binding == binding)
        return &state;
    }
    return nullptr;
  }

  [[nodiscard]] TypedValue typedValueForBinding(const Binding &binding,
                                                SourceSpan span) {
    const auto value = *binding.fact.identity.exactValue();
    const auto type = FunctionResultValueType::mvm(binding.fact.type);
    if (binding.borrowedParameter.has_value()) {
      return TypedValue{type,
                        FunctionResultOwnership::Borrowed,
                        FunctionResultRelation::sameValueInstanceAs(value),
                        value,
                        TransferKind::Borrow,
                        binding.fact.binding,
                        value,
                        span};
    }

    // Narrow v0 result-value adapter. It is intentionally separate from the
    // ordinary assignment kernel used below: result transfer still goes
    // through stageOwnedFunctionResult for both tail and explicit return.
    const auto transfer = binding.fact.type == MvmTypeKind::VectorFloat64
                              ? TransferKind::Move
                              : TransferKind::Copy;
    return TypedValue{type,
                      FunctionResultOwnership::Owned,
                      FunctionResultRelation::semanticallyIndependent(),
                      std::nullopt,
                      transfer,
                      binding.fact.binding,
                      value,
                      span};
  }

  [[nodiscard]] std::vector<SourceBindingStateSnapshot>
  snapshotBindings(const Frame &frame) const {
    std::vector<SourceBindingStateSnapshot> snapshots;
    snapshots.reserve(frame.bindings.size());
    for (const auto &binding : frame.bindings) {
      if (binding.lexicalScope != frame.lexicalRoot)
        continue;
      bool ownsCleanup = false;
      const auto value = binding.fact.identity.exactValue();
      if (value.has_value()) {
        for (const auto &obligation : frame.cleanup) {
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
    std::vector<SourceBindingStateSnapshot> snapshots;
    for (const auto &flow : frame.flow->normal.environment->bindings) {
      const auto *declaration =
          lexical_.findDeclarationForBinding(flow.core.binding);
      if (declaration == nullptr || declaration->scope != frame.lexicalRoot)
        continue;
      const Binding *exact = nullptr;
      for (const auto &candidate : frame.bindings)
        if (candidate.fact.binding == flow.core.binding) {
          exact = &candidate;
          break;
        }
      const bool exactPreserved =
          exact != nullptr && frame.functionSyntax != nullptr &&
          !bindingAssignedInStructuredControl(*frame.functionSyntax,
                                              flow.core.binding,
                                              frame.functionSyntax->span);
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
                  const auto semantics =
                      semantics::intrinsicTypeSemantics(flow.core.type);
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
         authorities_.canonicalInternalCallables)
      if (symbol == *declaration->symbol)
        return &contract;
    return nullptr;
  }

  void analyzeFunction(const SourceSyntaxNode &function) {
    const auto outputIndex = functions_.size();
    functions_.emplace_back();

    Frame frame;
    frame.name = function.text;
    frame.span = function.span;
    const auto *lexicalCallable = lexical_.findCallable(function.span);
    if (lexicalCallable != nullptr) {
      frame.lexicalCallable = lexicalCallable->id;
      frame.lexicalRoot = lexicalCallable->rootScope;
      frame.flow = controlFlow_.findFunction(lexicalCallable->id);
    }
    frame.abstractFlowMode = containsStructuredControl(function);
    frame.functionSyntax = &function;
    for (const auto &declaration : lexical_.declarations) {
      if (declaration.binding.has_value())
        frame.nextBinding =
            std::max(frame.nextBinding, declaration.binding->value() + 1);
    }
    importLexicalDiagnostics(frame);
    importControlFlowDiagnostics(frame);
    bool signatureComplete = true;
    const auto *ownContract = ownDeclaredContract(function);

    if (function.resultType.has_value()) {
      const auto type = resolveSemanticType(*function.resultType);
      if (type.has_value()) {
        frame.expectation = FunctionResultExpectation::explicitType(*type);
      } else {
        addDiagnostic(frame, SourceDiagnosticKind::UnresolvedSourceType,
                      function.resultType->span,
                      "result type reference has no resolved semantic type");
        signatureComplete = false;
      }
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
      const auto type = resolveSemanticType(*parameter.type);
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
      const auto disposition =
          ownContract != nullptr && i < ownContract->parameters().size() &&
                  ownContract->parameters()[i].boundaryOwnership ==
                      BoundaryOwnership::OwnershipTransferred
              ? FunctionParameterEntryDisposition::Consume
              : FunctionParameterEntryDisposition::Borrow;
      frame.parameters.push_back(FunctionParameterSemantic{
          index, *type->mvmType, disposition});
      const auto *declaration = lexicalDeclarationAt(
          parameter.span, SourceLexicalDeclarationKind::Parameter,
          frame.lexicalCallable);
      if (declaration != nullptr && declaration->valid &&
          declaration->binding.has_value()) {
        frame.bindings.push_back(
            registerParameter(frame, parameter, index, *type->mvmType,
                              *declaration->binding, declaration->scope,
                              disposition));
      }
    }

    Effect body;
    if (!function.children.empty())
      body = analyzeNode(*function.children.front(), true, true, frame);
    else
      body.incomplete = true;
    if (frame.flow != nullptr &&
        (frame.flow->completeness == SourceFlowCompleteness::Unavailable ||
         frame.flow->completeness == SourceFlowCompleteness::Incomplete))
      body.incomplete = true;

    for (const auto &value : body.normals) {
      const auto observation =
          adaptResult(value, SourceResultOrigin::NormalTail, frame);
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

    if (body.discipline.usesExplicitReturn &&
        body.discipline.usesExplicitDiscard) {
      addDiagnostic(
          frame, SourceDiagnosticKind::MixedExplicitReturnDiscard,
          function.span,
          "one callable frame cannot use explicit return and discard");
    }

    const auto coverage =
        syntaxComplete_ && signatureComplete && !body.incomplete
            ? FunctionExitCoverage::Complete
            : FunctionExitCoverage::Incomplete;
    std::vector<FunctionResultExitObservation> step230;
    step230.reserve(body.exits.size());
    for (const auto &observation : body.exits)
      step230.push_back(observation.step230);
    auto evidence = analyzeFunctionResultExitObservations(step230, coverage);
    std::optional<FunctionResultExpectationCheck> check;
    if (evidence.has_value())
      check = checkFunctionResultExpectation(frame.expectation,
                                             evidence->completion);
    diagnoseExpectation(check, frame.expectation, body.exits, frame);

    if (coverage == FunctionExitCoverage::Incomplete &&
        frame.diagnostics.empty())
      addDiagnostic(frame, SourceDiagnosticKind::AnalysisIncomplete,
                    function.span, "source result coverage is incomplete");

    auto finalBindings = frame.abstractFlowMode
                             ? snapshotAbstractBindings(frame)
                             : snapshotBindings(frame);
    std::size_t activeCleanupCount = 0;
    std::size_t retiredCleanupCount = 0;
    for (const auto &obligation : frame.cleanup) {
      if (obligation.active)
        ++activeCleanupCount;
      else
        ++retiredCleanupCount;
    }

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
                                     activeCleanupCount,
                                     retiredCleanupCount,
                                     frame.values.size(),
                                     std::move(frame.provenance),
                                     std::move(frame.callEffects)};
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
        if (observation.step230.completion.valueType.has_value() &&
            observation.step230.completion.valueType != expectation.valueType) {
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
  adaptResult(const TypedValue &value, SourceResultOrigin origin,
              Frame &frame) {
    auto make = [&](FunctionResultOwnership ownership,
                    FunctionResultRelation relation,
                    std::optional<ValueInstanceId> lifetime) {
      const auto step230 = origin == SourceResultOrigin::NormalTail
                               ? FunctionResultExitObservation::normalTail(
                                     value.type, ownership, relation, lifetime)
                               : FunctionResultExitObservation::explicitReturn(
                                     value.type, ownership, relation, lifetime);
      return SourceResultObservation{
          origin,
          value.span,
          step230,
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
    switch (node.kind) {
    case SourceSyntaxKind::Sequence:
      return analyzeSequence(node, demanded, reachable, frame);
    case SourceSyntaxKind::Function: {
      analyzeFunction(node);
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
    case SourceSyntaxKind::Assignment:
      if (node.quantityOccurrence.has_value() &&
          node.quantityOccurrence->useKind !=
              MathematicalSymbolUseKind::Variable)
        return analyzeQuantityReferenceAssignment(node, demanded, reachable,
                                                  frame);
      return analyzeAssignment(node, demanded, reachable, frame);
    case SourceSyntaxKind::VariableDeclaration:
      return analyzeVariableDeclaration(node, demanded, reachable, frame);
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
    case SourceSyntaxKind::Binary:
      return analyzeBinary(node, demanded, reachable, frame);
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
      if (final && next && demanded)
        result.normals = std::move(item.normals);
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
    ++frame.structuredControlDepth;
    auto thenEffect =
        analyzeNode(*node.children[1], demanded, branchReachable, frame);
    --frame.structuredControlDepth;
    const bool thenNormal = thenEffect.normalReachable;
    const auto thenNormals = thenEffect.normals;
    mergeAbrupt(result, std::move(thenEffect));

    if (node.children.size() == 3) {
      ++frame.structuredControlDepth;
      auto elseEffect =
          analyzeNode(*node.children[2], demanded, branchReachable, frame);
      --frame.structuredControlDepth;
      const bool elseNormal = elseEffect.normalReachable;
      if (demanded) {
        result.normals.insert(result.normals.end(), thenNormals.begin(),
                              thenNormals.end());
        result.normals.insert(result.normals.end(), elseEffect.normals.begin(),
                              elseEffect.normals.end());
      }
      mergeAbrupt(result, std::move(elseEffect));
      result.normalReachable = branchReachable && (thenNormal || elseNormal);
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
    result.normalReachable = branchReachable;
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
    if (reachable) {
      for (const auto &value : operand.normals) {
        const auto observation =
            adaptResult(value, SourceResultOrigin::ExplicitReturn, frame);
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
          authorities_.discardability.query(SourceDiscardQuery{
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

  void appendCopiedValue(Frame &frame, const ValueRecord &value) {
    frame.values.push_back(value);
    frame.provenance.push_back(ValueLifetimeProvenance::localRoot(value.value));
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
                                              SourceSpan span, Frame &frame) {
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

    if (destination.fact.type != source.type) {
      addDiagnostic(frame, SourceDiagnosticKind::AssignmentTypeMismatch, span,
                    "assignment source and destination have different types");
      return false;
    }

    const auto sourceSemantics =
        semantics::intrinsicTypeSemantics(source.type);
    if (!sourceSemantics.has_value()) {
      addDiagnostic(frame, SourceDiagnosticKind::AssignmentTransferUnavailable,
                    span, "assignment source type semantics are unavailable");
      return false;
    }

    const auto mode = sourceSemantics->assignmentMode;
    if (source.binding == destination.fact.binding) {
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
      *destinationPosition = destination;
      return true;
    }

    if (destination.fact.init == InitState::Uninitialized) {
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

    if (firstBinding)
      frame.bindings.push_back(std::move(destination));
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

  [[nodiscard]] Effect analyzeAssignment(const SourceSyntaxNode &node,
                                         bool demanded, bool reachable,
                                         Frame &frame) {
    auto rhs = analyzeNode(*node.children.front(), true, reachable, frame);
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
              bindingAssignedInStructuredControl(
                  *frame.functionSyntax, *resolution->binding, node.span);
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
    const auto *declaration = lexicalDeclarationAt(
        node.nameSpan.value_or(node.span),
        SourceLexicalDeclarationKind::ExplicitVariable, frame.lexicalCallable);
    std::optional<FunctionResultValueType> type;
    if (node.resultType.has_value())
      type = resolveSemanticType(*node.resultType);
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
    if (!reachable) {
      if (!node.children.empty()) {
        auto initializer =
            analyzeNode(*node.children.front(), true, false, frame);
        initializer.normals.clear();
        mergeAbrupt(result, std::move(initializer));
      }
      return result;
    }

    if (declaration == nullptr || !declaration->valid ||
        !declaration->binding.has_value() || !type.has_value()) {
      result.normalReachable = true;
      if (demanded)
        result.normals.push_back(unitValue(node.span));
      return result;
    }

    if (frame.abstractFlowMode && frame.structuredControlDepth != 0) {
      bool continuation = true;
      if (!node.children.empty()) {
        auto rhs = analyzeNode(*node.children.front(), true, reachable, frame);
        continuation = rhs.normalReachable;
        rhs.normals.clear();
        mergeAbrupt(result, std::move(rhs));
      }
      result.normalReachable = continuation;
      if (result.normalReachable && demanded)
        result.normals.push_back(unitValue(node.span));
      return result;
    }

    if (findNamedBindingById(frame, *declaration->binding) == nullptr) {
      const auto declared =
          declareUninitializedBinding(*declaration->binding, *type->mvmType);
      frame.bindings.push_back(Binding{node.text, declaration->scope,
                                       declared.binding, declared.diagnostic,
                                       std::nullopt, std::nullopt});
    }

    bool initialized = node.children.empty();
    if (!node.children.empty()) {
      auto rhs = analyzeNode(*node.children.front(), true, reachable, frame);
      const bool uniform = requireUniform(rhs.normals, node.span, frame);
      if (rhs.normalReachable && uniform && rhs.normals.size() == 1) {
        if (frame.abstractFlowMode &&
            !rhs.normals.front().sourceValue.has_value())
          initialized =
              flowAssignmentAccepted(node, *declaration->binding, frame);
        else
          initialized = applyCanonicalAssignment(
              *declaration->binding, node.text, declaration->scope,
              rhs.normals.front(), node.span, frame);
      }
      rhs.normals.clear();
      mergeAbrupt(result, std::move(rhs));
    }
    result.normalReachable = initialized;
    if (result.normalReachable && demanded)
      result.normals.push_back(unitValue(node.span));
    if (!initialized)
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
    frame.values.push_back(initialized->createdValue);
    frame.provenance.push_back(
        ValueLifetimeProvenance::localRoot(initialized->createdValue.value));
    if (initialized->cleanup.has_value())
      frame.cleanup.push_back(*initialized->cleanup);
    if (findNamedBindingById(frame, lexicalBinding) != nullptr) {
      addDiagnostic(frame, SourceDiagnosticKind::InvalidIterationSemantics,
                    span, "iteration binding installation failed");
      return false;
    }
    frame.bindings.push_back(Binding{std::string{name}, lexicalScope,
                                     initialized->binding, std::nullopt,
                                     std::nullopt, std::nullopt});
    return true;
  }

  [[nodiscard]] Effect analyzeLoop(const SourceSyntaxNode &node, bool demanded,
                                   bool reachable, Frame &frame) {
    auto header = analyzeNode(*node.children.front(), true, reachable, frame);
    Effect result;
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
            authorities_.iteration.resolve(SourceIterationQuery{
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
              "iterable has no supported Step 232 iteration semantics");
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

  [[nodiscard]] Effect analyzeIdentifier(const SourceSyntaxNode &node,
                                         bool demanded, bool reachable,
                                         Frame &frame) {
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
      const auto *flow = flowFactBefore(node, *resolution->binding, frame);
      if (flow == nullptr || flow->core.init != InitState::Initialized) {
        Effect effect;
        effect.incomplete = true;
        return effect;
      }
      if (found != nullptr && frame.functionSyntax != nullptr &&
          !bindingAssignedInStructuredControl(*frame.functionSyntax,
                                              *resolution->binding, node.span))
        return valueEffect(typedValueForBinding(*found, node.span), demanded,
                           reachable);
      const auto type = FunctionResultValueType::mvm(flow->core.type);
      const auto transfer =
          flow->core.type == MvmTypeKind::VectorFloat64
              ? flow->ownership == SourceOwnershipFlowState::Owned
                    ? TransferKind::Move
                    : TransferKind::Unknown
              : TransferKind::Copy;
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
    return valueEffect(typedValueForBinding(*found, node.span), demanded,
                       reachable);
  }

  [[nodiscard]] Effect analyzeBinary(const SourceSyntaxNode &node,
                                     bool demanded, bool reachable,
                                     Frame &frame) {
    auto lhs = analyzeNode(*node.children[0], true, reachable, frame);
    auto rhs = analyzeNode(*node.children[1], true,
                           reachable && lhs.normalReachable, frame);
    Effect result;
    const bool operandsNormal = lhs.normalReachable && rhs.normalReachable;
    std::optional<FunctionResultValueType> type;
    if (operandsNormal && lhs.normals.size() == 1 && rhs.normals.size() == 1 &&
        lhs.normals[0].type == rhs.normals[0].type &&
        lhs.normals[0].type.kind == FunctionResultValueTypeKind::Mvm) {
      const auto mvm = *lhs.normals[0].type.mvmType;
      const bool comparison = node.text == "<" || node.text == "<=" ||
                              node.text == "==" || node.text == "!=";
      const bool arithmetic = node.text == "+" || node.text == "-" ||
                              node.text == "*" || node.text == "/";
      if (comparison)
        type = FunctionResultValueType::mvm(MvmTypeKind::Bool);
      else if (arithmetic &&
               (mvm == MvmTypeKind::Int64 || mvm == MvmTypeKind::Float64))
        type = lhs.normals[0].type;
    }
    if (operandsNormal && !type.has_value()) {
      addDiagnostic(frame, SourceDiagnosticKind::InvalidOperandType, node.span,
                    "binary operands do not have an authorized common type");
      result.incomplete = true;
    }
    lhs.normals.clear();
    rhs.normals.clear();
    mergeAbrupt(result, std::move(lhs));
    mergeAbrupt(result, std::move(rhs));
    result.normalReachable = reachable && operandsNormal && type.has_value();
    if (result.normalReachable && demanded)
      result.normals.push_back(
          registerOwnedValue(frame, *type, node.span, TransferKind::Copy));
    return result;
  }

  [[nodiscard]] Effect analyzeCall(const SourceSyntaxNode &node, bool demanded,
                                   bool reachable, Frame &frame) {
    Effect result;
    std::vector<TypedValue> arguments;
    bool continuation = reachable;
    for (const auto &child : node.children) {
      auto argument = analyzeNode(*child, true, continuation, frame);
      continuation = continuation && argument.normalReachable;
      if (argument.normals.size() == 1)
        arguments.push_back(argument.normals[0]);
      else if (argument.normalReachable)
        result.incomplete = true;
      argument.normals.clear();
      mergeAbrupt(result, std::move(argument));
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
        lexicalCallee->symbol.has_value())
      resolved = callAuthority_.resolveInternal(
          *lexicalCallee->symbol, argumentTypes, node.span);
    else
      resolved = callAuthority_.resolveExternal(
          node.text, argumentTypes, node.span);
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
      addDiagnostic(frame, resolutionDiagnostic, node.span,
                    resolved.message.empty()
                        ? "call has no complete canonical callable contract"
                        : resolved.message);
      result.incomplete = true;
      return result;
    }

    auto ownsCleanup = [&](ValueInstanceId value) {
      for (const auto &obligation : frame.cleanup)
        if (obligation.value == value && obligation.active)
          return true;
      return false;
    };
    std::vector<CallCallerBindingState> callerState;
    callerState.reserve(frame.bindings.size());
    for (const auto &binding : frame.bindings) {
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
    }
    std::vector<EvaluatedCallArgument> observations;
    observations.reserve(arguments.size());
    for (const auto &argument : arguments) {
      const auto value = argument.sourceValue.has_value()
                             ? IdentityState::exact(*argument.sourceValue)
                             : IdentityState::unknown();
      const auto root = argument.lifetimeSource.has_value()
                            ? IdentityState::exact(*argument.lifetimeSource)
                            : value;
      const bool named = argument.sourceBinding.has_value() &&
                         findNamedBindingById(frame,
                                              *argument.sourceBinding) != nullptr;
      observations.push_back(EvaluatedCallArgument{
          argument.type, value, root, argument.sourceBinding,
          argument.ownership == FunctionResultOwnership::Owned
              ? CallArgumentOwnership::Owned
              : CallArgumentOwnership::Borrowed,
          argument.sourceValue.has_value() &&
              ownsCleanup(*argument.sourceValue),
          !named, CallCapabilityValidity::Valid, argument.span});
    }
    const auto applied = applyCanonicalCallSite(
        *resolved.callable, observations, callerState, node.span);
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
      case CallSiteDiagnosticKind::ResultRelationUnavailable:
        kind = SourceDiagnosticKind::ResultRelationUnavailable;
        break;
      }
      addDiagnostic(frame, kind, diagnostic.span, diagnostic.message);
      result.incomplete = true;
      return result;
    }

    const auto &application = *applied.application;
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
      value = registerOwnedValue(
          frame, produced.type, node.span,
          produced.transfer == FunctionResultTransferMode::Move
              ? TransferKind::Move
              : TransferKind::Copy);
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
                         node.span};
    } else {
      const auto root = produced.actualRoot->exactValue();
      if (!root.has_value()) {
        result.incomplete = true;
        return result;
      }
      value = TypedValue{
          produced.type, FunctionResultOwnership::Borrowed,
          produced.contract.relation.kind() ==
                  ResultRelation::Kind::SameValueInstanceAsParameter
              ? FunctionResultRelation::sameValueInstanceAs(*root)
              : FunctionResultRelation::viewOf(*root),
          *root, TransferKind::Borrow, std::nullopt, std::nullopt, node.span};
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
      analyzeFunction(node);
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

  const SourceSemanticAuthorities &authorities_;
  const SourceControlFlowAuthority &callAuthority_;
  const SourceLexicalResolutionResult &lexical_;
  const SourceControlFlowAnalysisResult &controlFlow_;
  std::vector<SourceFunctionResultAnalysis> &functions_;
  std::vector<SourceDiagnostic> &programDiagnostics_;
  bool syntaxComplete_;
  const semantics::CanonicalCallableContract *declaredOverride_ = nullptr;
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
resolveSourceSemanticType(const SourceTypeReferenceSyntax &type) {
  return resolveSemanticType(type);
}

SourceFunctionResultAnalysis analyzeDualJSourceFunctionResult(
    const SourceSemanticAuthorities &authorities,
    const SourceControlFlowAuthority &callAuthority,
    const SourceLexicalResolutionResult &lexical,
    const SourceControlFlowAnalysisResult &controlFlow,
    const SourceSyntaxNode &function, bool syntaxComplete,
    const semantics::CanonicalCallableContract *declared) {
  std::vector<SourceFunctionResultAnalysis> functions;
  std::vector<SourceDiagnostic> programDiagnostics;
  return Analyzer{authorities, callAuthority, lexical, controlFlow, functions,
                  programDiagnostics, syntaxComplete, declared}
      .analyzeSingle(function);
}

SourceProgramResultAnalysis
analyzeDualJSourceResults(const SourceParseResult &parsed,
                          SourceLexicalResolutionResult lexical,
                          const SourceSemanticAuthorities &authorities) {
  SourceProgramResultAnalysis result;
  result.syntaxDiagnostics = parsed.diagnostics;
  result.lexical = std::move(lexical);
  const SourceResultProducerFlowAuthority flowAuthority{authorities};
  result.controlFlow =
      analyzeSourceControlFlow(parsed, result.lexical, flowAuthority,
                               authorities.canonicalInternalCallables);
  Analyzer{authorities, flowAuthority, result.lexical, result.controlFlow,
           result.functions, result.programDiagnostics, parsed.complete()}
      .analyzeRoots(parsed);
  return result;
}

SourceProgramResultAnalysis
analyzeDualJSourceResults(std::string_view source,
                          const SourceSemanticAuthorities &authorities) {
  auto parsed = parseDualJSource(source);
  return analyzeDualJSourceResults(
      parsed, resolveSourceSyntaxLexically(parsed), authorities);
}

} // namespace dualj::source
