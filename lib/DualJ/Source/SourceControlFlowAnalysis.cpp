#include "DualJ/Source/SourceControlFlowAnalysis.h"

#include <algorithm>
#include <optional>
#include <utility>

#include "DualJ/Semantics/DataflowTransfer.h"

namespace dualj::source {
using namespace semantics;

std::optional<SourceCleanupGuardKind>
classifySourceOwnedCurrentCleanupGuard(const SourceBindingFlowFact &binding) {
  // Unknown type semantics are not a permission: an unresolvable type
  // yields no guard classification rather than a guessed cleanup-free one.
  const auto semantics = intrinsicTypeSemantics(binding.core.type);
  if (!semantics.has_value() || !semantics->requiresCleanup ||
      binding.core.init == InitState::Uninitialized ||
      binding.ownership == SourceOwnershipFlowState::Borrowed ||
      binding.ownership == SourceOwnershipFlowState::NotApplicable)
    return std::nullopt;

  const bool valuePresenceIsConditional =
      binding.core.init == InitState::MaybeInitialized;
  const bool responsibilityIsConditional =
      binding.ownership == SourceOwnershipFlowState::MaybeOwned;
  if (valuePresenceIsConditional && responsibilityIsConditional)
    return SourceCleanupGuardKind::
        CurrentValueAndOwnedCleanupResponsibilityPresent;
  if (valuePresenceIsConditional)
    return SourceCleanupGuardKind::CurrentValuePresent;
  if (responsibilityIsConditional)
    return SourceCleanupGuardKind::OwnedCleanupResponsibilityPresent;
  return SourceCleanupGuardKind::Always;
}

namespace {

// Cleanup-driven ownership classification. Unknown type semantics are not
// a permission: an unresolvable type is conservatively treated as
// requiring cleanup ownership tracking, never as cleanup-free.
[[nodiscard]] SourceOwnershipFlowState
cleanupOwnershipForType(
    SemanticType type,
    SourceOwnershipFlowState whenRequiresCleanup) {
  const auto semantics = intrinsicTypeSemantics(type);
  const bool requiresCleanup =
      !semantics.has_value() || semantics->requiresCleanup;
  return requiresCleanup ? whenRequiresCleanup
                         : SourceOwnershipFlowState::NotApplicable;
}

// Assignment-mode query over a semantic type. Unknown/unavailable type
// semantics never authorize either mode.
[[nodiscard]] bool hasAssignmentMode(SemanticType type,
                                     AssignmentMode mode) {
  const auto semantics = intrinsicTypeSemantics(type);
  return semantics.has_value() && semantics->assignmentMode == mode;
}

// Cleanup query for claiming cleanup authority. Unknown type semantics
// are not a permission: they never authorize claiming known cleanup
// behavior.
[[nodiscard]] bool knownToRequireCleanup(SemanticType type) {
  const auto semantics = intrinsicTypeSemantics(type);
  return semantics.has_value() && semantics->requiresCleanup;
}

// Conservative cleanup query for obligation installation: unknown type
// semantics are treated as requiring cleanup, never as cleanup-free.
[[nodiscard]] bool conservativelyRequiresCleanup(SemanticType type) {
  const auto semantics = intrinsicTypeSemantics(type);
  return !semantics.has_value() || semantics->requiresCleanup;
}

[[nodiscard]] bool earlier(SourceSpan lhs, SourceSpan rhs) {
  return lhs.begin.offset < rhs.begin.offset;
}

[[nodiscard]] SourceAbsentCauseSummary cause(SourceAbsentCause value,
                                             SourceSpan witness) {
  SourceAbsentCauseSummary result;
  result.bits = static_cast<std::uint8_t>(value);
  if (value == SourceAbsentCause::NeverInitialized)
    result.neverInitializedWitness = witness;
  else
    result.movedFromWitness = witness;
  return result;
}

[[nodiscard]] std::optional<SourceSpan>
earliest(std::optional<SourceSpan> lhs, std::optional<SourceSpan> rhs) {
  if (!lhs.has_value())
    return rhs;
  if (!rhs.has_value())
    return lhs;
  return earlier(*rhs, *lhs) ? rhs : lhs;
}

[[nodiscard]] SourceAbsentCauseSummary
joinCauses(const SourceAbsentCauseSummary &lhs,
           const SourceAbsentCauseSummary &rhs) {
  return SourceAbsentCauseSummary{
      static_cast<std::uint8_t>(lhs.bits | rhs.bits),
      earliest(lhs.neverInitializedWitness, rhs.neverInitializedWitness),
      earliest(lhs.movedFromWitness, rhs.movedFromWitness)};
}

[[nodiscard]] SourceOwnershipFlowState
joinOwnership(SourceOwnershipFlowState lhs, SourceOwnershipFlowState rhs) {
  if (lhs == rhs)
    return lhs;
  if (lhs == SourceOwnershipFlowState::NotApplicable ||
      rhs == SourceOwnershipFlowState::NotApplicable)
    return SourceOwnershipFlowState::NotApplicable;
  return SourceOwnershipFlowState::MaybeOwned;
}

[[nodiscard]] CallCapabilityValidity
joinCapabilityValidity(CallCapabilityValidity lhs,
                       CallCapabilityValidity rhs) {
  if (lhs == rhs)
    return lhs;
  return CallCapabilityValidity::MaybeExpiredConsumedRoot;
}

[[nodiscard]] DataflowEnvironment
coreEnvironment(const SourceFlowEnvironment &environment) {
  DataflowEnvironment result;
  result.bindings.reserve(environment.bindings.size());
  for (const auto &binding : environment.bindings)
    result.bindings.push_back(binding.core);
  return result;
}

[[nodiscard]] SourceBindingFlowFact *find(SourceFlowEnvironment &environment,
                                          BindingId binding) {
  for (auto &fact : environment.bindings)
    if (fact.core.binding == binding)
      return &fact;
  return nullptr;
}

[[nodiscard]] const SourceBindingFlowFact *
find(const SourceFlowEnvironment &environment, BindingId binding) {
  for (const auto &fact : environment.bindings)
    if (fact.core.binding == binding)
      return &fact;
  return nullptr;
}

[[nodiscard]] std::optional<SemanticType>
resolveType(const SourceTypeReferenceSyntax &type) {
  const auto builtin = resolveBuiltinTypeSpelling(type.spelling);
  if (!builtin.has_value())
    return std::nullopt;
  return SemanticType::builtin(*builtin);
}

struct Value {
  SourceFlowValueType type = SourceFlowValueType::unit();
  std::optional<BindingId> sourceBinding;
  IdentityState value = IdentityState::unknown();
  IdentityState lifetimeRoot = IdentityState::unknown();
  CallArgumentOwnership ownership = CallArgumentOwnership::Owned;
  bool ownsCleanupResponsibility = false;
  bool temporary = true;
  CallCapabilityValidity capabilityValidity = CallCapabilityValidity::Valid;
};

struct Effect {
  SourceNormalFlow normal;
  std::optional<Value> value;
  std::vector<SourceAbruptFlow> abrupt;
  SourceFlowCompleteness completeness = SourceFlowCompleteness::Complete;
};

[[nodiscard]] SourceFlowCompleteness
mergeCompleteness(SourceFlowCompleteness lhs, SourceFlowCompleteness rhs) {
  return static_cast<std::uint8_t>(lhs) >= static_cast<std::uint8_t>(rhs) ? lhs
                                                                          : rhs;
}

void appendAbrupt(std::vector<SourceAbruptFlow> &destination,
                  std::vector<SourceAbruptFlow> source) {
  destination.insert(destination.end(), std::make_move_iterator(source.begin()),
                     std::make_move_iterator(source.end()));
}

[[nodiscard]] bool sameSourceEnvironment(const SourceFlowEnvironment &lhs,
                                         const SourceFlowEnvironment &rhs) {
  return lhs == rhs;
}

[[nodiscard]] bool ownershipSubsumes(SourceOwnershipFlowState general,
                                     SourceOwnershipFlowState specific) {
  return general == specific ||
         (general == SourceOwnershipFlowState::MaybeOwned &&
          (specific == SourceOwnershipFlowState::Borrowed ||
           specific == SourceOwnershipFlowState::Owned));
}

[[nodiscard]] bool
sourceEnvironmentSubsumes(const SourceFlowEnvironment &general,
                          const SourceFlowEnvironment &specific) {
  if (!dataflowEnvironmentSubsumes(coreEnvironment(general),
                                   coreEnvironment(specific)))
    return false;
  for (const auto &specificFact : specific.bindings) {
    const auto *generalFact = find(general, specificFact.core.binding);
    if (generalFact == nullptr ||
        (generalFact->absentCauses.bits | specificFact.absentCauses.bits) !=
            generalFact->absentCauses.bits ||
        !ownershipSubsumes(generalFact->ownership, specificFact.ownership) ||
        (generalFact->capabilityValidity !=
             CallCapabilityValidity::MaybeExpiredConsumedRoot &&
         generalFact->capabilityValidity !=
             specificFact.capabilityValidity))
      return false;
  }
  return true;
}

class FunctionAnalyzer {
public:
  FunctionAnalyzer(const SourceLexicalResolutionResult &lexical,
                   const SourceControlFlowAuthority &authority,
                   const SourceSyntaxNode &function,
                   const SourceLexicalCallableRecord &callable,
                   const semantics::CanonicalCallableContract *declared =
                       nullptr)
      : lexical_(lexical), authority_(authority), function_(function),
        callable_(callable), declared_(declared) {
    collectLoopTargets(function_);
    result_.callable = callable_.id;
    result_.span = function_.span;
  }

  // A declared/formed canonical contract supplies the entry ownership
  // semantics for one parameter position: OwnershipTransferred (Consume)
  // means ownership crossed the boundary at entry and the body owns the
  // value with cleanup responsibility; anything else keeps the frozen
  // Borrow declaration semantics.
  [[nodiscard]] bool parameterIsConsumed(std::size_t position) const {
    return declared_ != nullptr && position < declared_->parameters().size() &&
           declared_->parameters()[position].boundaryOwnership ==
               semantics::BoundaryOwnership::OwnershipTransferred;
  }

  [[nodiscard]] SourceControlFlowFunctionResult run() {
    SourceFlowEnvironment entry;
    for (std::size_t position = 0; position < function_.parameters.size();
         ++position) {
      const auto &parameter = function_.parameters[position];
      const auto *declaration = declarationAt(
          parameter.span, SourceLexicalDeclarationKind::Parameter);
      if (declaration == nullptr || !declaration->binding.has_value() ||
          !parameter.type.has_value())
        continue;
      const auto type = resolveType(*parameter.type);
      if (!type.has_value())
        continue;
      entry.bindings.push_back(SourceBindingFlowFact{
          DataflowBindingFact{*declaration->binding, *type,
                              InitState::Initialized, IdentityState::unknown()},
          {},
          declaration->span,
          cleanupOwnershipForType(
              *type,
              parameterIsConsumed(position)
                  ? SourceOwnershipFlowState::Owned
                  : SourceOwnershipFlowState::Borrowed),
          IdentityState::unknown(), CallCapabilityValidity::Valid});
    }
    sortEnvironment(entry);
    auto body = function_.children.empty()
                    ? unavailable(SourceNormalFlow::reachable(entry))
                    : analyze(*function_.children.front(),
                              SourceNormalFlow::reachable(entry), true);
    std::optional<BindingId> stagedTail;
    if (body.normal.reachable() && body.value.has_value() &&
        body.value->sourceBinding.has_value() &&
        body.value->type.kind == SourceFlowValueTypeKind::Mvm &&
        hasAssignmentMode(*body.value->type.mvmType,
                          AssignmentMode::Move)) {
      const auto *source =
          find(*body.normal.environment, *body.value->sourceBinding);
      if (source != nullptr &&
          source->ownership == SourceOwnershipFlowState::Owned) {
        stagedTail = body.value->sourceBinding;
        cleanup(SourceCleanupFlowActionKind::StageCurrentResult,
                SourceCleanupFlowEdgeKind::Normal, *stagedTail, function_.span);
      } else if (source != nullptr &&
                 source->ownership == SourceOwnershipFlowState::MaybeOwned) {
        diagnose(SourceControlFlowDiagnosticKind::AssignmentTransferUnavailable,
                 function_.span,
                 "path-dependent borrowed/owned result transfer is unavailable",
                 source->core.binding);
        body.completeness = SourceFlowCompleteness::Unavailable;
      }
    }
    if (body.normal.reachable()) {
      for (const auto &binding : body.normal.environment->bindings) {
        if (binding.core.binding == stagedTail)
          continue;
        cleanupOwnedCurrent(SourceCleanupFlowActionKind::DischargeCurrent,
                            SourceCleanupFlowEdgeKind::ScopeExit, binding,
                            function_.span);
      }
    }
    result_.normal = body.normal;
    result_.abrupt = body.abrupt;
    result_.completeness = body.completeness;
    // This producer is purely abstract and is forbidden to allocate semantic
    // values. Keep the certificate explicit in the public result.
    result_.valueInstanceAllocations = 0;
    return std::move(result_);
  }

private:
  void collectLoopTargets(const SourceSyntaxNode &node) {
    if (node.kind == SourceSyntaxKind::For ||
        node.kind == SourceSyntaxKind::While)
      loopTargets_.push_back(
          {node.span, SourceLoopTargetId{loopTargets_.size() + 1}});
    for (const auto &child : node.children)
      collectLoopTargets(*child);
  }

  [[nodiscard]] SourceLoopTargetId loopTarget(SourceSpan span) const {
    for (const auto &item : loopTargets_)
      if (item.first == span)
        return item.second;
    return SourceLoopTargetId{0};
  }

  [[nodiscard]] const SourceLexicalDeclarationRecord *
  declarationAt(SourceSpan span, SourceLexicalDeclarationKind kind) const {
    for (const auto &declaration : lexical_.declarations)
      if (declaration.span == span && declaration.kind == kind &&
          declaration.callableOwner == callable_.id)
        return &declaration;
    return nullptr;
  }

  [[nodiscard]] const SourceLexicalResolutionRecord *
  resolution(const SourceSyntaxNode &node, SourceLexicalUseKind kind) const {
    return lexical_.findResolution(node.nameSpan.value_or(node.span), kind);
  }

  void diagnose(SourceControlFlowDiagnosticKind kind, SourceSpan span,
                std::string message,
                std::optional<BindingId> binding = std::nullopt) {
    if (!record_)
      return;
    result_.diagnostics.push_back(
        SourceControlFlowDiagnostic{kind, span, std::move(message), binding});
  }

  void cleanup(SourceCleanupFlowActionKind action,
               SourceCleanupFlowEdgeKind edge, BindingId binding,
               SourceSpan span,
               std::optional<BindingId> destination = std::nullopt,
               std::optional<SourceLoopTargetId> target = std::nullopt,
               SourceCleanupGuardKind guard = SourceCleanupGuardKind::Always) {
    if (!record_)
      return;
    result_.cleanup.push_back(SourceCleanupFlowAction{
        action, guard, edge, binding, destination, target, span});
  }

  void cleanupOwnedCurrent(SourceCleanupFlowActionKind action,
                           SourceCleanupFlowEdgeKind edge,
                           const SourceBindingFlowFact &binding,
                           SourceSpan span) {
    const auto guard = classifySourceOwnedCurrentCleanupGuard(binding);
    if (!guard.has_value())
      return;
    cleanup(action, edge, binding.core.binding, span, std::nullopt,
            std::nullopt, *guard);
  }

  void point(const SourceSyntaxNode &node, const SourceNormalFlow &before,
             const SourceNormalFlow &after) {
    if (!record_)
      return;
    result_.flowPoints.push_back(
        SourceFlowPoint{node.kind, node.span, before, after});
  }

  [[nodiscard]] Effect unavailable(SourceNormalFlow normal) {
    return Effect{std::move(normal),
                  std::nullopt,
                  {},
                  SourceFlowCompleteness::Unavailable};
  }

  static void sortEnvironment(SourceFlowEnvironment &environment) {
    std::sort(environment.bindings.begin(), environment.bindings.end(),
              [](const auto &lhs, const auto &rhs) {
                return lhs.core.binding < rhs.core.binding;
              });
  }

  [[nodiscard]] SourceFlowEnvironment project(
      const SourceFlowEnvironment &source, const SourceFlowEnvironment &domain,
      SourceSpan exitSpan,
      SourceCleanupFlowEdgeKind edge = SourceCleanupFlowEdgeKind::ScopeExit) {
    SourceFlowEnvironment result;
    result.bindings.reserve(domain.bindings.size());
    for (const auto &wanted : domain.bindings) {
      const auto *present = find(source, wanted.core.binding);
      if (present == nullptr) {
        diagnose(SourceControlFlowDiagnosticKind::MissingVisibleBinding,
                 exitSpan, "visible BindingId is absent from predecessor",
                 wanted.core.binding);
        result.bindings.push_back(wanted);
      } else if (present->core.type != wanted.core.type) {
        diagnose(SourceControlFlowDiagnosticKind::EnvironmentTypeMismatch,
                 exitSpan, "one BindingId has inconsistent flow types",
                 wanted.core.binding);
        result.bindings.push_back(wanted);
      } else {
        result.bindings.push_back(*present);
      }
    }
    for (const auto &dropped : source.bindings) {
      if (find(domain, dropped.core.binding) != nullptr)
        continue;
      cleanupOwnedCurrent(SourceCleanupFlowActionKind::DischargeCurrent, edge,
                          dropped, exitSpan);
    }
    return result;
  }

  [[nodiscard]] Effect analyze(const SourceSyntaxNode &node,
                               SourceNormalFlow incoming, bool demanded) {
    const auto before = incoming;
    if (!incoming.reachable()) {
      point(node, before, incoming);
      Effect unreachable;
      unreachable.normal = std::move(incoming);
      return unreachable;
    }
    Effect result;
    switch (node.kind) {
    case SourceSyntaxKind::Sequence:
      result = analyzeSequence(node, std::move(incoming), demanded);
      break;
    case SourceSyntaxKind::If:
      result = analyzeIf(node, std::move(incoming), demanded);
      break;
    case SourceSyntaxKind::While:
    case SourceSyntaxKind::For:
      result = analyzeLoop(node, std::move(incoming));
      result.value = demanded && result.normal.reachable()
                         ? std::optional<Value>{Value{
                               SourceFlowValueType::unit(), std::nullopt}}
                         : std::nullopt;
      break;
    case SourceSyntaxKind::Return:
      result = analyzeReturn(node, std::move(incoming));
      break;
    case SourceSyntaxKind::Break:
    case SourceSyntaxKind::Continue:
      result = analyzeLoopTransfer(node, std::move(incoming));
      break;
    case SourceSyntaxKind::Assignment:
      result = analyzeAssignment(node, std::move(incoming));
      if (demanded && result.normal.reachable())
        result.value = Value{SourceFlowValueType::unit(), std::nullopt};
      break;
    case SourceSyntaxKind::VariableDeclaration:
      result = analyzeDeclaration(node, std::move(incoming));
      if (demanded && result.normal.reachable())
        result.value = Value{SourceFlowValueType::unit(), std::nullopt};
      break;
    case SourceSyntaxKind::Discard:
      result = analyzeDiscard(node, std::move(incoming), demanded);
      break;
    case SourceSyntaxKind::Function:
      result.normal = std::move(incoming);
      if (demanded)
        result.value = Value{SourceFlowValueType::unit(), std::nullopt};
      break;
    case SourceSyntaxKind::IntegerLiteral:
      result.normal = std::move(incoming);
      result.value =
          Value{SourceFlowValueType::mvm(MvmTypeKind::Int64), std::nullopt};
      break;
    case SourceSyntaxKind::FloatLiteral:
      result.normal = std::move(incoming);
      result.value =
          Value{SourceFlowValueType::mvm(MvmTypeKind::Float64), std::nullopt};
      break;
    case SourceSyntaxKind::BoolLiteral:
      result.normal = std::move(incoming);
      result.value =
          Value{SourceFlowValueType::mvm(MvmTypeKind::Bool), std::nullopt};
      break;
    case SourceSyntaxKind::UnitLiteral:
      result.normal = std::move(incoming);
      result.value = Value{SourceFlowValueType::unit(), std::nullopt};
      break;
    case SourceSyntaxKind::Identifier:
    case SourceSyntaxKind::MathematicalVariable:
      result = analyzeIdentifier(node, std::move(incoming));
      break;
    case SourceSyntaxKind::Call:
      result = analyzeCall(node, std::move(incoming));
      break;
    case SourceSyntaxKind::Binary:
      result = analyzeBinary(node, std::move(incoming));
      break;
    case SourceSyntaxKind::MathematicalElementReference:
    case SourceSyntaxKind::MathematicalIterationReference:
    case SourceSyntaxKind::StructDeclaration:
    case SourceSyntaxKind::Error:
      diagnose(SourceControlFlowDiagnosticKind::AnalysisIncomplete, node.span,
               "expression has no complete source flow authority");
      result = unavailable(std::move(incoming));
      break;
    }
    if (!demanded && node.kind != SourceSyntaxKind::Sequence &&
        node.kind != SourceSyntaxKind::If)
      result.value.reset();
    point(node, before, result.normal);
    return result;
  }

  [[nodiscard]] Effect analyzeSequence(const SourceSyntaxNode &node,
                                       SourceNormalFlow incoming,
                                       bool demanded) {
    Effect result;
    result.normal = std::move(incoming);
    for (std::size_t index = 0; index < node.children.size(); ++index) {
      const bool final = index + 1 == node.children.size();
      auto item = analyze(*node.children[index], std::move(result.normal),
                          demanded && final);
      result.normal = std::move(item.normal);
      if (final)
        result.value = std::move(item.value);
      appendAbrupt(result.abrupt, std::move(item.abrupt));
      result.completeness =
          mergeCompleteness(result.completeness, item.completeness);
    }
    if (node.children.empty() && demanded)
      result.value = Value{SourceFlowValueType::unit(), std::nullopt};
    return result;
  }

  [[nodiscard]] Effect analyzeIdentifier(const SourceSyntaxNode &node,
                                         SourceNormalFlow incoming) {
    Effect result;
    result.normal = std::move(incoming);
    const auto *use = resolution(node, SourceLexicalUseKind::Identifier);
    if (use == nullptr || !use->binding.has_value()) {
      result.completeness = SourceFlowCompleteness::Incomplete;
      return result;
    }
    const auto *fact = find(*result.normal.environment, *use->binding);
    if (fact == nullptr) {
      diagnose(SourceControlFlowDiagnosticKind::MissingVisibleBinding,
               node.span, "resolved BindingId has no flow fact", *use->binding);
      result.completeness = SourceFlowCompleteness::Incomplete;
      return result;
    }
    if (fact->core.init != InitState::Initialized) {
      const bool moved =
          fact->absentCauses.contains(SourceAbsentCause::MovedFrom);
      SourceControlFlowDiagnosticKind kind;
      if (fact->core.init == InitState::MaybeInitialized)
        kind = moved && !loopStack_.empty()
                   ? SourceControlFlowDiagnosticKind::LoopCarriedMovedValue
               : moved
                   ? SourceControlFlowDiagnosticKind::PossiblyMovedUse
                   : SourceControlFlowDiagnosticKind::PossiblyUninitializedUse;
      else
        kind = moved
                   ? SourceControlFlowDiagnosticKind::UseAfterMove
                   : SourceControlFlowDiagnosticKind::UseOfUninitializedBinding;
      diagnose(kind, node.span,
               moved ? "binding may not have a current value after Move"
                     : "binding is not definitely initialized",
               fact->core.binding);
      result.completeness = SourceFlowCompleteness::Invalid;
      return result;
    }
    if (fact->capabilityValidity != CallCapabilityValidity::Valid) {
      diagnose(SourceControlFlowDiagnosticKind::UseAfterConsume, node.span,
               "binding capability is rooted in a consumed value",
               fact->core.binding);
      result.completeness = SourceFlowCompleteness::Invalid;
      return result;
    }
    const auto ownership =
        fact->ownership == SourceOwnershipFlowState::Borrowed
            ? CallArgumentOwnership::Borrowed
            : fact->ownership == SourceOwnershipFlowState::MaybeOwned
                  ? CallArgumentOwnership::Unknown
                  : CallArgumentOwnership::Owned;
    result.value = Value{SourceFlowValueType::mvm(fact->core.type),
                         fact->core.binding, fact->core.identity,
                         fact->lifetimeRoot, ownership,
                         fact->ownership == SourceOwnershipFlowState::Owned,
                         false, fact->capabilityValidity};
    return result;
  }

  [[nodiscard]] Effect analyzeBinary(const SourceSyntaxNode &node,
                                     SourceNormalFlow incoming) {
    auto lhs = analyze(*node.children[0], std::move(incoming), true);
    auto rhs = analyze(*node.children[1], std::move(lhs.normal), true);
    Effect result;
    result.normal = std::move(rhs.normal);
    appendAbrupt(result.abrupt, std::move(lhs.abrupt));
    appendAbrupt(result.abrupt, std::move(rhs.abrupt));
    result.completeness = mergeCompleteness(lhs.completeness, rhs.completeness);
    if (!result.normal.reachable() || !lhs.value.has_value() ||
        !rhs.value.has_value())
      return result;
    const bool comparison = node.text == "<" || node.text == "<=" ||
                            node.text == "==" || node.text == "!=";
    const bool arithmetic = node.text == "+" || node.text == "-" ||
                            node.text == "*" || node.text == "/";
    if (lhs.value->type != rhs.value->type ||
        lhs.value->type.kind != SourceFlowValueTypeKind::Mvm ||
        (!comparison && !arithmetic)) {
      diagnose(SourceControlFlowDiagnosticKind::InvalidOperandType, node.span,
               "binary expression lacks an authorized flow/type transfer");
      result.completeness = SourceFlowCompleteness::Invalid;
      return result;
    }
    const auto type = *lhs.value->type.mvmType;
    if (comparison)
      result.value =
          Value{SourceFlowValueType::mvm(MvmTypeKind::Bool), std::nullopt};
    else if (type == MvmTypeKind::Int64 || type == MvmTypeKind::Float64)
      result.value = Value{lhs.value->type, std::nullopt};
    else {
      diagnose(SourceControlFlowDiagnosticKind::InvalidOperandType, node.span,
               "arithmetic operands have no authorized scalar operation");
      result.completeness = SourceFlowCompleteness::Invalid;
    }
    return result;
  }

  [[nodiscard]] Effect analyzeCall(const SourceSyntaxNode &node,
                                   SourceNormalFlow incoming) {
    Effect result;
    result.normal = std::move(incoming);
    std::vector<Value> arguments;
    std::vector<FunctionResultValueType> types;
    for (const auto &child : node.children) {
      auto argument = analyze(*child, std::move(result.normal), true);
      result.normal = std::move(argument.normal);
      appendAbrupt(result.abrupt, std::move(argument.abrupt));
      result.completeness =
          mergeCompleteness(result.completeness, argument.completeness);
      if (!result.normal.reachable())
        return result;
      if (!argument.value.has_value()) {
        result.completeness = SourceFlowCompleteness::Incomplete;
        return result;
      }
      arguments.push_back(*argument.value);
      types.push_back(argument.value->type.kind == SourceFlowValueTypeKind::Unit
                          ? FunctionResultValueType::unit()
                          : FunctionResultValueType::mvm(
                                *argument.value->type.mvmType));
    }
    const auto *callee = resolution(node, SourceLexicalUseKind::CallCallee);
    CallableResolution resolutionResult{
        CallableResolutionStatus::UnknownCallable, std::nullopt, {}};
    if (callee != nullptr && callee->kind ==
                                 SourceLexicalResolutionKind::LexicalSymbol &&
        callee->symbol.has_value())
      resolutionResult =
          authority_.resolveInternal(*callee->symbol, types, node.span);
    else
      resolutionResult = authority_.resolveExternal(node.text, types, node.span);

    if (resolutionResult.status != CallableResolutionStatus::Resolved ||
        !resolutionResult.callable.has_value()) {
      const bool unavailable =
          resolutionResult.status == CallableResolutionStatus::EffectUnavailable ||
          resolutionResult.status ==
              CallableResolutionStatus::BorrowedLocalResultInvalid ||
          resolutionResult.status ==
              CallableResolutionStatus::BorrowedResultRootUnavailable;
      diagnose(unavailable
                   ? SourceControlFlowDiagnosticKind::ExpressionEffectUnavailable
                   : SourceControlFlowDiagnosticKind::UnknownCallable,
               node.span,
               resolutionResult.message.empty()
                   ? "call has no complete canonical callable authority"
                   : resolutionResult.message);
      result.completeness = unavailable ? SourceFlowCompleteness::Unavailable
                                        : SourceFlowCompleteness::Invalid;
      return result;
    }

    std::vector<CallCallerBindingState> callerState;
    callerState.reserve(result.normal.environment->bindings.size());
    for (const auto &fact : result.normal.environment->bindings) {
      const auto ownership =
          fact.ownership == SourceOwnershipFlowState::Borrowed
              ? CallArgumentOwnership::Borrowed
              : fact.ownership == SourceOwnershipFlowState::MaybeOwned
                    ? CallArgumentOwnership::Unknown
                    : CallArgumentOwnership::Owned;
      callerState.push_back(CallCallerBindingState{
          fact.core.binding, fact.core.type, fact.core.init, fact.core.identity,
          fact.lifetimeRoot, ownership,
          fact.ownership == SourceOwnershipFlowState::Owned,
          fact.capabilityValidity});
    }
    std::vector<EvaluatedCallArgument> observations;
    observations.reserve(arguments.size());
    for (std::size_t i = 0; i < arguments.size(); ++i)
      observations.push_back(EvaluatedCallArgument{
          types[i], arguments[i].value, arguments[i].lifetimeRoot,
          arguments[i].sourceBinding, arguments[i].ownership,
          arguments[i].ownsCleanupResponsibility, arguments[i].temporary,
          arguments[i].capabilityValidity, node.children[i]->span});

    const auto applied = applyCanonicalCallSite(
        *resolutionResult.callable, observations, callerState, node.span);
    if (!applied.application.has_value()) {
      const auto &diagnostic = *applied.diagnostic;
      SourceControlFlowDiagnosticKind kind =
          SourceControlFlowDiagnosticKind::ExpressionEffectUnavailable;
      switch (diagnostic.kind) {
      case CallSiteDiagnosticKind::InvalidCall:
        kind = SourceControlFlowDiagnosticKind::CallArgumentMismatch;
        break;
      case CallSiteDiagnosticKind::EffectUnavailable:
        break;
      case CallSiteDiagnosticKind::OwnershipTransferUnavailable:
        kind = SourceControlFlowDiagnosticKind::OwnershipTransferUnavailable;
        break;
      case CallSiteDiagnosticKind::LifetimeViolation:
        kind = SourceControlFlowDiagnosticKind::LifetimeViolation;
        break;
      case CallSiteDiagnosticKind::AliasConsumeConflict:
        kind = SourceControlFlowDiagnosticKind::AliasConsumeConflict;
        break;
      case CallSiteDiagnosticKind::UseAfterConsume:
        kind = SourceControlFlowDiagnosticKind::UseAfterConsume;
        break;
      case CallSiteDiagnosticKind::ResultRelationUnavailable:
        kind = SourceControlFlowDiagnosticKind::ResultRelationUnavailable;
        break;
      }
      diagnose(kind, diagnostic.span, diagnostic.message);
      result.completeness =
          diagnostic.kind == CallSiteDiagnosticKind::EffectUnavailable
              ? SourceFlowCompleteness::Unavailable
              : SourceFlowCompleteness::Invalid;
      return result;
    }

    const auto &application = *applied.application;
    for (std::size_t i = 0; i < application.postCallerState.size(); ++i) {
      auto &fact = result.normal.environment->bindings[i];
      const auto &post = application.postCallerState[i];
      const bool moved = fact.core.init == InitState::Initialized &&
                         post.init == InitState::Uninitialized;
      fact.core.init = post.init;
      fact.core.identity = post.value;
      fact.lifetimeRoot = post.lifetimeRoot;
      fact.capabilityValidity = post.capabilityValidity;
      if (moved) {
        fact.absentCauses =
            cause(SourceAbsentCause::MovedFrom, node.span);
        fact.ownership =
            cleanupOwnershipForType(fact.core.type,
                                    SourceOwnershipFlowState::Borrowed);
      }
    }
    for (const auto &transfer : application.ownershipTransfers)
      if (transfer.sourceBinding.has_value())
        cleanup(SourceCleanupFlowActionKind::TransferCurrent,
                SourceCleanupFlowEdgeKind::Normal, *transfer.sourceBinding,
                node.span);

    if (application.completion == CallableCompletion::AlwaysDiverges) {
      result.abrupt.push_back(
          SourceAbruptFlow{SourceAbruptFlowKind::Divergence, std::nullopt,
                           *result.normal.environment, node.span});
      result.normal = SourceNormalFlow::noNormalFlow();
      return result;
    }
    if (application.completion == CallableCompletion::MayDiverge)
      result.abrupt.push_back(
          SourceAbruptFlow{SourceAbruptFlowKind::Divergence, std::nullopt,
                           *result.normal.environment, node.span});
    if (application.result.has_value()) {
      const auto &produced = *application.result;
      const auto flow = produced.type.kind == FunctionResultValueTypeKind::Unit
                            ? SourceFlowValueType::unit()
                            : SourceFlowValueType::mvm(*produced.type.mvmType);
      const auto identity = produced.actualRoot.value_or(IdentityState::unknown());
      result.value = Value{flow, std::nullopt, identity, identity,
                           produced.contract.ownership == ResultOwnership::Owned
                               ? CallArgumentOwnership::Owned
                               : CallArgumentOwnership::Borrowed,
                           produced.contract.ownership == ResultOwnership::Owned &&
                               produced.type.kind == FunctionResultValueTypeKind::Mvm &&
                               knownToRequireCleanup(*produced.type.mvmType),
                           true, CallCapabilityValidity::Valid};
    }
    return result;
  }

  [[nodiscard]] Effect analyzeAssignment(const SourceSyntaxNode &node,
                                         SourceNormalFlow incoming) {
    auto rhs = analyze(*node.children.front(), std::move(incoming), true);
    if (!rhs.normal.reachable() || !rhs.value.has_value())
      return rhs;
    const auto *target =
        resolution(node, SourceLexicalUseKind::AssignmentTarget);
    if (target == nullptr || !target->binding.has_value() ||
        rhs.value->type.kind != SourceFlowValueTypeKind::Mvm) {
      diagnose(SourceControlFlowDiagnosticKind::AssignmentTransferUnavailable,
               node.span, "assignment lacks a resolved MVM transfer");
      rhs.completeness = SourceFlowCompleteness::Unavailable;
      return rhs;
    }
    auto &environment = *rhs.normal.environment;
    auto *destination = find(environment, *target->binding);
    if (destination == nullptr) {
      const auto *declaration =
          lexical_.findDeclarationForBinding(*target->binding);
      environment.bindings.push_back(SourceBindingFlowFact{
          DataflowBindingFact{*target->binding, *rhs.value->type.mvmType,
                              InitState::Uninitialized, IdentityState::none()},
          cause(SourceAbsentCause::NeverInitialized,
                node.nameSpan.value_or(node.span)),
          declaration == nullptr ? node.nameSpan.value_or(node.span)
                                 : declaration->span,
          cleanupOwnershipForType(*rhs.value->type.mvmType,
                                  SourceOwnershipFlowState::Owned)});
      sortEnvironment(environment);
      destination = find(environment, *target->binding);
    }
    if (destination->core.type != *rhs.value->type.mvmType) {
      diagnose(SourceControlFlowDiagnosticKind::AssignmentTypeMismatch,
               node.span, "assignment changes the fixed BindingId type",
               destination->core.binding);
      rhs.completeness = SourceFlowCompleteness::Invalid;
      return rhs;
    }
    const bool selfAssignment =
        rhs.value->sourceBinding == destination->core.binding;
    if (rhs.value->sourceBinding.has_value() && !selfAssignment &&
        hasAssignmentMode(destination->core.type, AssignmentMode::Move)) {
      const auto *source = find(environment, *rhs.value->sourceBinding);
      if (source == nullptr ||
          source->ownership != SourceOwnershipFlowState::Owned) {
        diagnose(SourceControlFlowDiagnosticKind::AssignmentTransferUnavailable,
                 node.span,
                 "Move requires uniform owned current-value authority",
                 rhs.value->sourceBinding);
        rhs.completeness = SourceFlowCompleteness::Unavailable;
        return rhs;
      }
    }
    if (!selfAssignment)
      cleanupOwnedCurrent(SourceCleanupFlowActionKind::RetireCurrent,
                          SourceCleanupFlowEdgeKind::Normal, *destination,
                          node.span);
    if (rhs.value->sourceBinding.has_value()) {
      const auto sourceBinding = *rhs.value->sourceBinding;
      const auto before = coreEnvironment(environment);
      const auto transferred = transferDataflowAssignment(
          before, sourceBinding, destination->core.binding);
      if (!transferred.has_value()) {
        diagnose(SourceControlFlowDiagnosticKind::AssignmentTransferUnavailable,
                 node.span,
                 "canonical abstract Copy/Move transfer rejected state",
                 sourceBinding);
        rhs.completeness = SourceFlowCompleteness::Invalid;
        return rhs;
      }
      for (const auto &updated : transferred->bindings) {
        auto *flow = find(environment, updated.binding);
        flow->core = updated;
        if (updated.init == InitState::Initialized)
          flow->absentCauses = {};
      }
      if (hasAssignmentMode(destination->core.type,
                            AssignmentMode::Move) &&
          sourceBinding != destination->core.binding) {
        auto *source = find(environment, sourceBinding);
        destination->ownership = source->ownership;
        source->absentCauses =
            cause(SourceAbsentCause::MovedFrom, node.children.front()->span);
        cleanup(SourceCleanupFlowActionKind::TransferCurrent,
                SourceCleanupFlowEdgeKind::Normal, sourceBinding, node.span,
                destination->core.binding);
      }
    } else {
      destination->core.init = InitState::Initialized;
      destination->core.identity = IdentityState::unknown();
      destination->absentCauses = {};
      if (conservativelyRequiresCleanup(destination->core.type))
        destination->ownership = SourceOwnershipFlowState::Owned;
    }
    rhs.value = Value{SourceFlowValueType::unit(), std::nullopt};
    return rhs;
  }

  [[nodiscard]] Effect analyzeDeclaration(const SourceSyntaxNode &node,
                                          SourceNormalFlow incoming) {
    Effect result;
    result.normal = std::move(incoming);
    const auto *declaration =
        declarationAt(node.nameSpan.value_or(node.span),
                      SourceLexicalDeclarationKind::ExplicitVariable);
    if (declaration == nullptr || !declaration->binding.has_value() ||
        !node.resultType.has_value()) {
      result.completeness = SourceFlowCompleteness::Incomplete;
      return result;
    }
    const auto type = resolveType(*node.resultType);
    if (!type.has_value()) {
      result.completeness = SourceFlowCompleteness::Unavailable;
      return result;
    }
    std::optional<Value> initializer;
    if (!node.children.empty()) {
      auto init =
          analyze(*node.children.front(), std::move(result.normal), true);
      result.normal = std::move(init.normal);
      initializer = init.value;
      appendAbrupt(result.abrupt, std::move(init.abrupt));
      result.completeness =
          mergeCompleteness(result.completeness, init.completeness);
      if (!result.normal.reachable())
        return result;
    }
    SourceBindingFlowFact fact{
        DataflowBindingFact{*declaration->binding, *type,
                            InitState::Uninitialized, IdentityState::none()},
        cause(SourceAbsentCause::NeverInitialized, declaration->span),
        declaration->span,
        cleanupOwnershipForType(*type, SourceOwnershipFlowState::Owned)};
    result.normal.environment->bindings.push_back(fact);
    sortEnvironment(*result.normal.environment);
    if (initializer.has_value()) {
      if (initializer->type != SourceFlowValueType::mvm(*type)) {
        diagnose(SourceControlFlowDiagnosticKind::AssignmentTypeMismatch,
                 node.span, "initializer has the wrong exact type",
                 *declaration->binding);
        result.completeness = SourceFlowCompleteness::Invalid;
      } else if (initializer->sourceBinding.has_value()) {
        const auto before = coreEnvironment(*result.normal.environment);
        const auto transferred = transferDataflowAssignment(
            before, *initializer->sourceBinding, *declaration->binding);
        if (!transferred.has_value()) {
          diagnose(
              SourceControlFlowDiagnosticKind::AssignmentTransferUnavailable,
              node.span, "canonical initializer transfer rejected state");
          result.completeness = SourceFlowCompleteness::Invalid;
        } else {
          for (const auto &updated : transferred->bindings) {
            auto *item = find(*result.normal.environment, updated.binding);
            item->core = updated;
            if (updated.init == InitState::Initialized)
              item->absentCauses = {};
          }
          if (hasAssignmentMode(*type, AssignmentMode::Move)) {
            auto *source =
                find(*result.normal.environment, *initializer->sourceBinding);
            if (source->ownership != SourceOwnershipFlowState::Owned) {
              diagnose(SourceControlFlowDiagnosticKind::
                           AssignmentTransferUnavailable,
                       node.span,
                       "Move initializer requires uniform owned authority",
                       source->core.binding);
              result.completeness = SourceFlowCompleteness::Unavailable;
              return result;
            }
            auto *destination =
                find(*result.normal.environment, *declaration->binding);
            destination->ownership = source->ownership;
            source->absentCauses = cause(SourceAbsentCause::MovedFrom,
                                         node.children.front()->span);
            cleanup(SourceCleanupFlowActionKind::TransferCurrent,
                    SourceCleanupFlowEdgeKind::Normal,
                    *initializer->sourceBinding, node.span,
                    *declaration->binding);
          }
        }
      } else {
        auto *installed =
            find(*result.normal.environment, *declaration->binding);
        installed->core.init = InitState::Initialized;
        installed->core.identity = IdentityState::unknown();
        installed->absentCauses = {};
        if (conservativelyRequiresCleanup(installed->core.type))
          installed->ownership = SourceOwnershipFlowState::Owned;
      }
    }
    result.value = Value{SourceFlowValueType::unit(), std::nullopt};
    return result;
  }

  [[nodiscard]] Effect analyzeIf(const SourceSyntaxNode &node,
                                 SourceNormalFlow incoming, bool demanded) {
    auto condition = analyze(*node.children[0], std::move(incoming), true);
    Effect result;
    appendAbrupt(result.abrupt, std::move(condition.abrupt));
    result.completeness = condition.completeness;
    if (!condition.normal.reachable() || !condition.value.has_value() ||
        condition.value->type != SourceFlowValueType::mvm(MvmTypeKind::Bool)) {
      diagnose(SourceControlFlowDiagnosticKind::InvalidOperandType,
               node.children[0]->span,
               "if condition must normally produce Bool");
      result.completeness = mergeCompleteness(result.completeness,
                                              SourceFlowCompleteness::Invalid);
      return result;
    }
    const auto branchEntry = *condition.normal.environment;
    auto thenEffect = analyze(
        *node.children[1], SourceNormalFlow::reachable(branchEntry), demanded);
    if (thenEffect.normal.reachable())
      thenEffect.normal.environment =
          project(*thenEffect.normal.environment, branchEntry, node.span);
    SourceNormalFlow elseNormal = SourceNormalFlow::reachable(branchEntry);
    std::optional<Value> elseValue;
    std::vector<SourceAbruptFlow> elseAbrupt;
    SourceFlowCompleteness elseCompleteness = SourceFlowCompleteness::Complete;
    if (node.children.size() == 3) {
      auto elseEffect =
          analyze(*node.children[2], SourceNormalFlow::reachable(branchEntry),
                  demanded);
      if (elseEffect.normal.reachable())
        elseEffect.normal.environment =
            project(*elseEffect.normal.environment, branchEntry, node.span);
      elseNormal = std::move(elseEffect.normal);
      elseValue = std::move(elseEffect.value);
      elseAbrupt = std::move(elseEffect.abrupt);
      elseCompleteness = elseEffect.completeness;
    } else if (demanded) {
      elseValue = Value{SourceFlowValueType::unit(), std::nullopt};
    }
    result.normal = joinSourceNormalFlows(thenEffect.normal, elseNormal);
    appendAbrupt(result.abrupt, std::move(thenEffect.abrupt));
    appendAbrupt(result.abrupt, std::move(elseAbrupt));
    result.completeness = mergeCompleteness(
        result.completeness,
        mergeCompleteness(thenEffect.completeness, elseCompleteness));
    if (demanded) {
      if (thenEffect.value.has_value() && elseValue.has_value() &&
          thenEffect.value->type == elseValue->type)
        result.value = Value{thenEffect.value->type, std::nullopt};
      else if (result.normal.reachable())
        result.completeness = SourceFlowCompleteness::Invalid;
    }
    return result;
  }

  [[nodiscard]] Effect analyzeReturn(const SourceSyntaxNode &node,
                                     SourceNormalFlow incoming) {
    Effect operand;
    if (node.children.empty()) {
      operand.normal = std::move(incoming);
      operand.value = Value{SourceFlowValueType::unit(), std::nullopt};
    } else {
      operand = analyze(*node.children.front(), std::move(incoming), true);
    }
    if (operand.normal.reachable() && operand.value.has_value()) {
      if (operand.value->sourceBinding.has_value() &&
          operand.value->type.kind == SourceFlowValueTypeKind::Mvm &&
          hasAssignmentMode(*operand.value->type.mvmType,
                            AssignmentMode::Move)) {
        auto *source =
            find(*operand.normal.environment, *operand.value->sourceBinding);
        if (source->ownership == SourceOwnershipFlowState::Owned) {
          cleanup(SourceCleanupFlowActionKind::StageCurrentResult,
                  SourceCleanupFlowEdgeKind::Return,
                  *operand.value->sourceBinding, node.span);
          source->core.init = InitState::Uninitialized;
          source->core.identity = IdentityState::none();
          source->absentCauses = cause(SourceAbsentCause::MovedFrom, node.span);
        } else if (source->ownership == SourceOwnershipFlowState::MaybeOwned) {
          diagnose(
              SourceControlFlowDiagnosticKind::AssignmentTransferUnavailable,
              node.span,
              "path-dependent borrowed/owned return transfer is unavailable",
              source->core.binding);
          operand.completeness = SourceFlowCompleteness::Unavailable;
        }
      }
      for (const auto &binding : operand.normal.environment->bindings) {
        cleanupOwnedCurrent(SourceCleanupFlowActionKind::DischargeCurrent,
                            SourceCleanupFlowEdgeKind::Return, binding,
                            node.span);
      }
      operand.abrupt.push_back(
          SourceAbruptFlow{SourceAbruptFlowKind::Return, std::nullopt,
                           *operand.normal.environment, node.span});
    }
    operand.normal = SourceNormalFlow::noNormalFlow();
    operand.value.reset();
    return operand;
  }

  [[nodiscard]] Effect analyzeDiscard(const SourceSyntaxNode &node,
                                      SourceNormalFlow incoming,
                                      bool demanded) {
    const auto domain = *incoming.environment;
    auto operand = analyze(*node.children.front(), std::move(incoming), true);
    if (node.blockForm && operand.normal.reachable())
      operand.normal.environment =
          project(*operand.normal.environment, domain, node.span);
    operand.value = demanded && operand.normal.reachable()
                        ? std::optional<Value>{Value{
                              SourceFlowValueType::unit(), std::nullopt}}
                        : std::nullopt;
    return operand;
  }

  [[nodiscard]] Effect analyzeLoopTransfer(const SourceSyntaxNode &node,
                                           SourceNormalFlow incoming) {
    Effect result;
    if (loopStack_.empty()) {
      diagnose(node.kind == SourceSyntaxKind::Break
                   ? SourceControlFlowDiagnosticKind::BreakOutsideLoop
                   : SourceControlFlowDiagnosticKind::ContinueOutsideLoop,
               node.span, "loop transfer has no enclosing target");
      result.completeness = SourceFlowCompleteness::Invalid;
      return result;
    }
    result.abrupt.push_back(SourceAbruptFlow{
        node.kind == SourceSyntaxKind::Break ? SourceAbruptFlowKind::Break
                                             : SourceAbruptFlowKind::Continue,
        loopStack_.back(), *incoming.environment, node.span});
    result.normal = SourceNormalFlow::noNormalFlow();
    return result;
  }

  [[nodiscard]] std::optional<SourceFlowEnvironment>
  backedge(const Effect &body, SourceLoopTargetId target,
           const SourceFlowEnvironment &domain, SourceSpan span) {
    SourceNormalFlow back = body.normal;
    if (back.reachable())
      back.environment = project(*back.environment, domain, span,
                                 SourceCleanupFlowEdgeKind::LoopBackedge);
    for (const auto &abrupt : body.abrupt) {
      if (abrupt.kind != SourceAbruptFlowKind::Continue ||
          abrupt.loopTarget != target)
        continue;
      back = joinSourceNormalFlows(
          back, SourceNormalFlow::reachable(
                    project(abrupt.environment, domain, abrupt.span,
                            SourceCleanupFlowEdgeKind::LoopBackedge)));
    }
    return back.environment;
  }

  [[nodiscard]] Effect analyzeLoopBody(const SourceSyntaxNode &node,
                                       const SourceFlowEnvironment &head,
                                       SourceLoopTargetId target,
                                       std::optional<SemanticType> binderType) {
    SourceFlowEnvironment bodyEntry = head;
    if (node.kind == SourceSyntaxKind::For) {
      const auto *binder =
          declarationAt(node.nameSpan.value_or(node.span),
                        SourceLexicalDeclarationKind::LoopBinder);
      if (binder == nullptr || !binder->binding.has_value() ||
          !binderType.has_value())
        return unavailable(SourceNormalFlow::reachable(bodyEntry));
      bodyEntry.bindings.push_back(SourceBindingFlowFact{
          DataflowBindingFact{*binder->binding, *binderType,
                              InitState::Initialized, IdentityState::unknown()},
          {},
          binder->span,
          cleanupOwnershipForType(*binderType,
                                  SourceOwnershipFlowState::Owned)});
      sortEnvironment(bodyEntry);
    }
    loopStack_.push_back(target);
    auto body =
        analyze(*node.children[1],
                SourceNormalFlow::reachable(std::move(bodyEntry)), false);
    loopStack_.pop_back();
    return body;
  }

  [[nodiscard]] Effect analyzeLoop(const SourceSyntaxNode &node,
                                   SourceNormalFlow incoming) {
    const auto target = loopTarget(node.span);
    Effect result;
    std::optional<SemanticType> binderType;
    SourceFlowEnvironment entry;
    if (node.kind == SourceSyntaxKind::For) {
      auto iterable = analyze(*node.children[0], std::move(incoming), true);
      appendAbrupt(result.abrupt, std::move(iterable.abrupt));
      result.completeness = iterable.completeness;
      if (!iterable.normal.reachable() || !iterable.value.has_value())
        return result;
      const auto iteration = authority_.resolveIteration(
          iterable.value->type, node.children[0]->span);
      if (iteration.kind !=
              SourceFlowIterationResolutionKind::KnownFreshOwnedElement ||
          !iteration.elementType.has_value()) {
        diagnose(SourceControlFlowDiagnosticKind::IterableEffectUnavailable,
                 node.children[0]->span,
                 "iterable execution/effects are not completely authorized");
        result.completeness =
            iteration.kind == SourceFlowIterationResolutionKind::Invalid
                ? SourceFlowCompleteness::Invalid
                : SourceFlowCompleteness::Unavailable;
        result.normal = std::move(iterable.normal);
        return result;
      }
      binderType = iteration.elementType;
      entry = *iterable.normal.environment;
    } else {
      entry = *incoming.environment;
    }

    SourceFlowEnvironment head = entry;
    const std::size_t budget = head.bindings.size() * 5 + 1;
    std::size_t iterations = 0;
    bool converged = false;
    for (std::size_t iteration = 1; iteration <= budget; ++iteration) {
      const bool previousRecord = record_;
      record_ = false;
      Effect condition;
      if (node.kind == SourceSyntaxKind::While)
        condition =
            analyze(*node.children[0], SourceNormalFlow::reachable(head), true);
      else
        condition.normal = SourceNormalFlow::reachable(head);
      Effect body;
      if (condition.normal.reachable() &&
          (node.kind == SourceSyntaxKind::For ||
           (condition.value.has_value() &&
            condition.value->type ==
                SourceFlowValueType::mvm(MvmTypeKind::Bool))))
        body = analyzeLoopBody(node, *condition.normal.environment, target,
                               binderType);
      const auto back = backedge(body, target, entry, node.span);
      record_ = previousRecord;
      SourceFlowEnvironment next = entry;
      if (back.has_value()) {
        const auto joined = joinSourceFlowEnvironments(entry, *back);
        if (!joined.has_value())
          break;
        next = *joined;
      }
      ++iterations;
      if (sameSourceEnvironment(head, next)) {
        head = std::move(next);
        converged = true;
        break;
      }
      const auto change = classifyDataflowEnvironmentChange(
          coreEnvironment(head), coreEnvironment(next));
      if (!change.has_value() || !sourceEnvironmentSubsumes(next, head))
        break;
      head = std::move(next);
    }
    if (!converged) {
      diagnose(SourceControlFlowDiagnosticKind::FixedPointInvariantFailure,
               node.span,
               "finite source loop state did not converge monotonically");
      result.completeness = SourceFlowCompleteness::Incomplete;
      return result;
    }
    if (record_)
      result_.loops.push_back(SourceLoopFixedPointRecord{
          target, node.span, head, iterations, budget});

    Effect condition;
    if (node.kind == SourceSyntaxKind::While) {
      condition =
          analyze(*node.children[0], SourceNormalFlow::reachable(head), true);
      appendAbrupt(result.abrupt, std::move(condition.abrupt));
      result.completeness =
          mergeCompleteness(result.completeness, condition.completeness);
      if (!condition.normal.reachable() || !condition.value.has_value() ||
          condition.value->type !=
              SourceFlowValueType::mvm(MvmTypeKind::Bool)) {
        diagnose(SourceControlFlowDiagnosticKind::InvalidOperandType,
                 node.children[0]->span,
                 "while condition must normally produce Bool");
        result.completeness = SourceFlowCompleteness::Invalid;
        return result;
      }
    } else {
      condition.normal = SourceNormalFlow::reachable(head);
    }
    auto body = analyzeLoopBody(node, *condition.normal.environment, target,
                                binderType);
    result.completeness =
        mergeCompleteness(result.completeness, body.completeness);
    // Materialize the stable pass's backedge cleanup routes. Fixed-point
    // probes suppress externally visible actions, so they cannot substitute
    // for this path-correct edge summary.
    (void)backedge(body, target, entry, node.span);
    // While terminates from the false successor after condition transfer;
    // for terminates from iterator exhaustion at the stable head.
    result.normal = node.kind == SourceSyntaxKind::While
                        ? condition.normal
                        : SourceNormalFlow::reachable(head);
    for (auto &abrupt : body.abrupt) {
      if (abrupt.loopTarget == target &&
          abrupt.kind == SourceAbruptFlowKind::Break) {
        result.normal = joinSourceNormalFlows(
            result.normal, SourceNormalFlow::reachable(
                               project(abrupt.environment, entry, abrupt.span,
                                       SourceCleanupFlowEdgeKind::Break)));
        continue;
      }
      if (abrupt.loopTarget == target &&
          abrupt.kind == SourceAbruptFlowKind::Continue)
        continue;
      result.abrupt.push_back(std::move(abrupt));
    }
    return result;
  }

  const SourceLexicalResolutionResult &lexical_;
  const SourceControlFlowAuthority &authority_;
  const SourceSyntaxNode &function_;
  const SourceLexicalCallableRecord &callable_;
  const semantics::CanonicalCallableContract *declared_ = nullptr;
  SourceControlFlowFunctionResult result_;
  std::vector<std::pair<SourceSpan, SourceLoopTargetId>> loopTargets_;
  std::vector<SourceLoopTargetId> loopStack_;
  bool record_ = true;
};

} // namespace

const SourceFlowPoint *
SourceControlFlowFunctionResult::findFlowPoint(SourceSpan span,
                                               SourceSyntaxKind kind) const {
  for (auto position = flowPoints.rbegin(); position != flowPoints.rend();
       ++position)
    if (position->span == span && position->syntaxKind == kind)
      return &*position;
  return nullptr;
}

const SourceControlFlowFunctionResult *
SourceControlFlowAnalysisResult::findFunction(
    LexicalCallableId callable) const {
  for (const auto &function : functions)
    if (function.callable == callable)
      return &function;
  return nullptr;
}

bool isSourceFlowEnvironmentWellFormed(
    const SourceFlowEnvironment &environment) {
  if (!isDataflowEnvironmentWellFormed(coreEnvironment(environment)))
    return false;
  for (std::size_t index = 1; index < environment.bindings.size(); ++index)
    if (!(environment.bindings[index - 1].core.binding <
          environment.bindings[index].core.binding))
      return false;
  for (const auto &binding : environment.bindings) {
    if (binding.core.init == InitState::Initialized &&
        binding.absentCauses.bits != 0)
      return false;
    if (binding.core.init != InitState::Initialized &&
        binding.absentCauses.bits == 0)
      return false;
    const auto bindingSemantics =
        intrinsicTypeSemantics(binding.core.type);
    if (!bindingSemantics.has_value())
      return false;
    if (bindingSemantics->requiresCleanup) {
      if (binding.ownership == SourceOwnershipFlowState::NotApplicable)
        return false;
    } else if (binding.ownership != SourceOwnershipFlowState::NotApplicable) {
      return false;
    }
    if (binding.capabilityValidity ==
            CallCapabilityValidity::ExpiredConsumedRoot &&
        binding.lifetimeRoot.kind() != IdentityState::Kind::Exact)
      return false;
  }
  return true;
}

std::optional<SourceFlowEnvironment>
joinSourceFlowEnvironments(const SourceFlowEnvironment &lhs,
                           const SourceFlowEnvironment &rhs) {
  if (!isSourceFlowEnvironmentWellFormed(lhs) ||
      !isSourceFlowEnvironmentWellFormed(rhs))
    return std::nullopt;
  const auto joinedCore =
      joinDataflowEnvironments(coreEnvironment(lhs), coreEnvironment(rhs));
  if (!joinedCore.has_value())
    return std::nullopt;
  SourceFlowEnvironment result;
  result.bindings.reserve(joinedCore->bindings.size());
  for (const auto &core : joinedCore->bindings) {
    const auto *left = find(lhs, core.binding);
    const auto *right = find(rhs, core.binding);
    auto causes = joinCauses(left->absentCauses, right->absentCauses);
    if (core.init == InitState::Initialized)
      causes = {};
    result.bindings.push_back(SourceBindingFlowFact{
        core, causes, left->declarationSpan,
        joinOwnership(left->ownership, right->ownership),
        joinIdentityStates(left->lifetimeRoot, right->lifetimeRoot),
        joinCapabilityValidity(left->capabilityValidity,
                               right->capabilityValidity)});
  }
  return result;
}

SourceNormalFlow joinSourceNormalFlows(const SourceNormalFlow &lhs,
                                       const SourceNormalFlow &rhs) {
  if (!lhs.reachable())
    return rhs;
  if (!rhs.reachable())
    return lhs;
  const auto joined =
      joinSourceFlowEnvironments(*lhs.environment, *rhs.environment);
  return joined.has_value() ? SourceNormalFlow::reachable(*joined)
                            : SourceNormalFlow::noNormalFlow();
}

SourceControlFlowAnalysisResult
analyzeSourceControlFlow(const SourceParseResult &syntax,
                         const SourceLexicalResolutionResult &lexical,
                         const SourceControlFlowAuthority &authority) {
  return analyzeSourceControlFlow(syntax, lexical, authority, {});
}

SourceControlFlowAnalysisResult
analyzeSourceControlFlow(
    const SourceParseResult &syntax,
    const SourceLexicalResolutionResult &lexical,
    const SourceControlFlowAuthority &authority,
    std::span<const std::pair<CallableSymbolId,
                              semantics::CanonicalCallableContract>>
        declaredContracts) {
  SourceControlFlowAnalysisResult result;
  for (const auto &root : syntax.roots) {
    if (root->kind != SourceSyntaxKind::Function)
      continue;
    const auto *callable = lexical.findCallable(root->span);
    if (callable == nullptr)
      continue;
    const semantics::CanonicalCallableContract *declared = nullptr;
    if (callable->declaration.has_value())
      if (const auto *declaration =
              lexical.findDeclaration(*callable->declaration))
        if (declaration->symbol.has_value())
          for (const auto &[symbol, contract] : declaredContracts)
            if (symbol == *declaration->symbol) {
              declared = &contract;
              break;
            }
    result.functions.push_back(
        FunctionAnalyzer{lexical, authority, *root, *callable, declared}
            .run());
  }
  return result;
}

std::optional<SourceControlFlowFunctionResult>
analyzeSourceFunctionControlFlow(
    const SourceSyntaxNode &function,
    const SourceLexicalResolutionResult &lexical,
    const SourceControlFlowAuthority &authority,
    const semantics::CanonicalCallableContract *declared) {
  if (function.kind != SourceSyntaxKind::Function)
    return std::nullopt;
  const auto *callable = lexical.findCallable(function.span);
  if (callable == nullptr)
    return std::nullopt;
  return FunctionAnalyzer{lexical, authority, function, *callable, declared}
      .run();
}

} // namespace dualj::source
