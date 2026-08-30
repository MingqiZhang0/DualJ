#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <source_location>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#include "DualJ/Source/SourceControlFlowAnalysis.h"
#include "DualJ/Tool/PerfDetail.h"
#include "DualJ/Source/SourceProgramTypeContext.h"

using namespace dualj::semantics;
using namespace dualj::source;

namespace {

std::size_t assertions = 0;
std::size_t generatedBranchCases = 0;
std::size_t generatedLoopCases = 0;
std::size_t fixedPointCertificates = 0;
std::size_t joinLawCertificates = 0;
std::size_t quantityCases = 0;
std::size_t cleanupCases = 0;
std::size_t cleanupGuardCertificates = 0;
std::size_t postJoinCases = 0;
constexpr std::size_t fixtureCases = 5;

enum class ExpectedFlowValidationMode {
  DefaultValidated,
  Reference,
  Validated,
  Verify,
  ForceUnknown,
  Unspecified,
};

enum class ExpectedProjectMode {
  DefaultReference,
  DefaultFast,
  Reference,
  Fast,
  Verify,
  Unspecified,
};

[[nodiscard]] ExpectedProjectMode expectedProjectMode() {
  const char *raw = std::getenv("DUALJ_PROJECT_MODE_EXPECT");
  if (raw == nullptr)
    return ExpectedProjectMode::Unspecified;
  const std::string_view value{raw};
  if (value == "default-reference")
    return ExpectedProjectMode::DefaultReference;
  if (value == "default-fast")
    return ExpectedProjectMode::DefaultFast;
  if (value == "reference")
    return ExpectedProjectMode::Reference;
  if (value == "fast")
    return ExpectedProjectMode::Fast;
  if (value == "verify")
    return ExpectedProjectMode::Verify;
  return ExpectedProjectMode::Unspecified;
}

[[nodiscard]] ExpectedFlowValidationMode expectedFlowValidationMode() {
  const char *raw = std::getenv("DUALJ_FLOW_VALIDATION_EXPECT");
  if (raw == nullptr)
    return ExpectedFlowValidationMode::Unspecified;
  const std::string_view value{raw};
  if (value == "default-validated")
    return ExpectedFlowValidationMode::DefaultValidated;
  if (value == "reference")
    return ExpectedFlowValidationMode::Reference;
  if (value == "validated")
    return ExpectedFlowValidationMode::Validated;
  if (value == "verify")
    return ExpectedFlowValidationMode::Verify;
  if (value == "force-unknown")
    return ExpectedFlowValidationMode::ForceUnknown;
  return ExpectedFlowValidationMode::Unspecified;
}

[[nodiscard]] bool
expect(bool condition,
       std::source_location location = std::source_location::current()) {
  ++assertions;
  if (!condition)
    std::cerr << "failed assertion at " << location.line() << "\n";
  return condition;
}

class Authority final : public SourceControlFlowAuthority {
public:
  [[nodiscard]] CallableResolution resolveInternal(
      CallableSymbolId, std::span<const FunctionResultValueType>,
      SourceSpan) const override {
    return {CallableResolutionStatus::EffectUnavailable, std::nullopt,
            "local contract unavailable"};
  }

  [[nodiscard]] CallableResolution resolveExternal(
      std::string_view name,
      std::span<const FunctionResultValueType> arguments,
      SourceSpan) const override {
    if (name == "unknown_effect")
      return {CallableResolutionStatus::EffectUnavailable, std::nullopt,
              "effect unavailable"};
    std::optional<FunctionResultValueType> result;
    CallableCompletion completion = CallableCompletion::NormalOnly;
    bool consume = false;
    if (name == "make_vector" && arguments.empty())
      result = FunctionResultValueType::mvm(MvmTypeKind::VectorFloat64);
    else if (name == "panic" && arguments.empty())
      completion = CallableCompletion::AlwaysDiverges;
    else if (name == "touch" && arguments.size() == 1)
      result = arguments.front();
    else if (name == "read_vector" && arguments.size() == 1)
      result = FunctionResultValueType::mvm(MvmTypeKind::Bool);
    else if ((name == "consume" || name == "consume_condition" ||
              name == "consume_iterable") && arguments.size() == 1) {
      consume = true;
      result = name == "consume"
                   ? FunctionResultValueType::unit()
                   : FunctionResultValueType::mvm(
                         name == "consume_condition" ? MvmTypeKind::Bool
                                                     : MvmTypeKind::Int64);
    } else
      return {CallableResolutionStatus::UnknownCallable, std::nullopt,
              "unknown callable"};

    std::vector<ParameterContract> parameters;
    for (std::size_t i = 0; i < arguments.size(); ++i)
      parameters.push_back(ParameterContract{
          ContractParameterIndex{static_cast<std::uint32_t>(i)},
          consume ? BoundaryOwnership::OwnershipTransferred
                  : BoundaryOwnership::CallerRetains,
          consume ? std::optional<AccessPermission>{}
                  : std::optional<AccessPermission>{AccessPermission::Read},
          ShapePermission::ShapeStable, StoragePermission::StorageStable});
    const auto transfer =
        result.has_value() && result->kind == FunctionResultValueTypeKind::Mvm
            ? std::optional<FunctionResultTransferMode>{
                  result->mvmType == MvmTypeKind::VectorFloat64
                      ? FunctionResultTransferMode::Move
                      : FunctionResultTransferMode::Copy}
            : std::nullopt;
    CanonicalCallableContract contract{
        std::vector<FunctionResultValueType>{arguments.begin(), arguments.end()},
        completion == CallableCompletion::AlwaysDiverges ? std::nullopt
                                                         : result,
        std::move(parameters),
        ResultContract{ResultOwnership::Owned,
                       ResultRelation::semanticallyIndependent()},
        {}, {}, {},
        ObservableSemantics{IoPermission::NoIO, PanicPermission::NoPanic,
                            NumericContract::Strict},
        completion, transfer};
    return {CallableResolutionStatus::Resolved,
            ResolvedCallable{ResolvedCallableIdentity::external(
                                 ExternalCallableId{1}),
                             std::move(contract)},
            {}};
  }

  [[nodiscard]] SourceFlowIterationResolution
  resolveIteration(SourceFlowValueType iterable, SourceSpan) const override {
    if (iterable == SourceFlowValueType::mvm(MvmTypeKind::Int64))
      return {SourceFlowIterationResolutionKind::KnownFreshOwnedElement,
              MvmTypeKind::Float64};
    return {SourceFlowIterationResolutionKind::Unknown, std::nullopt};
  }
};

const Authority authority;

[[nodiscard]] std::string fixture(std::string_view name) {
  std::ifstream input(std::string{DUALJ_SOURCE_FIXTURE_DIR} + "/" +
                      std::string{name});
  std::ostringstream contents;
  contents << input.rdbuf();
  return contents.str();
}

struct Analysis {
  SourceParseResult syntax;
  SourceLexicalResolutionResult lexical;
  SourceControlFlowAnalysisResult flow;
};

[[nodiscard]] Analysis analyze(std::string_view source) {
  Analysis result;
  result.syntax = parseDualJSource(source);
  result.lexical = resolveSourceSyntaxLexically(result.syntax);
  result.flow =
      analyzeSourceControlFlowIntrinsicOnly(result.syntax, result.lexical, authority);
  return result;
}

[[nodiscard]] const SourceControlFlowFunctionResult *
function(const Analysis &analysis, std::string_view name) {
  for (const auto &callable : analysis.lexical.callables)
    if (callable.name == name)
      return analysis.flow.findFunction(callable.id);
  return nullptr;
}

[[nodiscard]] const SourceSyntaxNode *syntaxFunction(const Analysis &analysis,
                                                     std::string_view name) {
  for (const auto &root : analysis.syntax.roots)
    if (root->kind == SourceSyntaxKind::Function && root->text == name)
      return root.get();
  return nullptr;
}

void collectSyntaxNodes(const SourceSyntaxNode &node, SourceSyntaxKind kind,
                        std::vector<const SourceSyntaxNode *> &result) {
  if (node.kind == kind)
    result.push_back(&node);
  for (const auto &child : node.children)
    collectSyntaxNodes(*child, kind, result);
  for (const auto &declarator : node.declarators)
    if (declarator.initializer)
      collectSyntaxNodes(*declarator.initializer, kind, result);
}

[[nodiscard]] std::optional<BindingId>
bindingId(const SourceLexicalResolutionResult &lexical,
          std::string_view name) {
  for (const auto &declaration : lexical.declarations)
    if (declaration.name == name && declaration.binding.has_value())
      return declaration.binding;
  return std::nullopt;
}

[[nodiscard]] std::optional<SourceBindingFlowFact>
binding(const SourceFlowEnvironment &environment,
        const SourceLexicalResolutionResult &lexical, std::string_view name) {
  for (const auto &declaration : lexical.declarations) {
    if (declaration.name != name || !declaration.binding.has_value())
      continue;
    if (const auto fact = environment.find(*declaration.binding))
      return fact;
  }
  return std::nullopt;
}

[[nodiscard]] bool hasDiagnostic(const SourceControlFlowFunctionResult &result,
                                 SourceControlFlowDiagnosticKind kind) {
  for (const auto &diagnostic : result.diagnostics)
    if (diagnostic.kind == kind)
      return true;
  return false;
}

[[nodiscard]] bool cleanupGuardLawsHold() {
  constexpr SourceCleanupRuntimeFacts paths[] = {
      {false, false}, {false, true}, {true, false}, {true, true}};
  constexpr SourceCleanupGuardKind guards[] = {
      SourceCleanupGuardKind::Always,
      SourceCleanupGuardKind::CurrentValuePresent,
      SourceCleanupGuardKind::OwnedCleanupResponsibilityPresent,
      SourceCleanupGuardKind::CurrentValueAndOwnedCleanupResponsibilityPresent};
  for (const auto guard : guards) {
    for (const auto path : paths) {
      const bool expected =
          guard == SourceCleanupGuardKind::Always ||
          (guard == SourceCleanupGuardKind::CurrentValuePresent &&
           path.currentValuePresent) ||
          (guard == SourceCleanupGuardKind::OwnedCleanupResponsibilityPresent &&
           path.ownedCleanupResponsibilityPresent) ||
          (guard == SourceCleanupGuardKind::
                        CurrentValueAndOwnedCleanupResponsibilityPresent &&
           path.currentValuePresent && path.ownedCleanupResponsibilityPresent);
      ++cleanupGuardCertificates;
      if (!expect(sourceCleanupGuardSatisfied(guard, path) == expected))
        return false;
    }
  }
  const SourceSpan span{{0, 1, 1}, {1, 1, 2}};
  const auto fact = [&](InitState init, SourceOwnershipFlowState ownership) {
    return SourceBindingFlowFact{
        DataflowBindingFact{BindingId{1}, MvmTypeKind::VectorFloat64, init,
                            init == InitState::Uninitialized
                                ? IdentityState::none()
                                : IdentityState::unknown()},
        init == InitState::Initialized
            ? SourceAbsentCauseSummary{}
            : SourceAbsentCauseSummary{static_cast<std::uint8_t>(
                                           SourceAbsentCause::NeverInitialized),
                                       span, std::nullopt},
        span, ownership};
  };
  const struct {
    SourceBindingFlowFact binding;
    std::optional<SourceCleanupGuardKind> expected;
  } classifications[] = {
      {fact(InitState::Initialized, SourceOwnershipFlowState::Owned),
       SourceCleanupGuardKind::Always},
      {fact(InitState::MaybeInitialized, SourceOwnershipFlowState::Owned),
       SourceCleanupGuardKind::CurrentValuePresent},
      {fact(InitState::Initialized, SourceOwnershipFlowState::MaybeOwned),
       SourceCleanupGuardKind::OwnedCleanupResponsibilityPresent},
      {fact(InitState::MaybeInitialized, SourceOwnershipFlowState::MaybeOwned),
       SourceCleanupGuardKind::
           CurrentValueAndOwnedCleanupResponsibilityPresent},
      {fact(InitState::Initialized, SourceOwnershipFlowState::Borrowed),
       std::nullopt},
      {fact(InitState::Uninitialized, SourceOwnershipFlowState::Owned),
       std::nullopt}};
  for (const auto &classification : classifications) {
    ++cleanupGuardCertificates;
    if (!expect(classifySourceOwnedCurrentCleanupGuard(
                    classification.binding) == classification.expected))
      return false;
  }
  return true;
}

[[nodiscard]] bool branchCasesHold() {
  constexpr std::string_view source = R"duj(
function both(Bool flag) -> Int64
  Int64 x
  if flag
    x = 1
  else
    x = 2
  end
  touch(x)
end
function one(Bool flag) -> Int64
  Int64 x
  if flag
    x = 1
  end
  touch(x)
end
function returned(Bool flag) -> Int64
  Int64 x
  if flag
    return 1
  else
    x = 2
  end
  touch(x)
end
function all_return(Bool flag) -> Int64
  if flag
    return 1
  else
    return 2
  end
end
function local(Bool flag) -> Unit
  if flag
    x = 1
  else
    x = 2
  end
end
)duj";
  const auto analysis = analyze(source);
  const auto *both = function(analysis, "both");
  const auto *one = function(analysis, "one");
  const auto *returned = function(analysis, "returned");
  const auto *allReturn = function(analysis, "all_return");
  const auto *local = function(analysis, "local");
  if (!expect(analysis.syntax.complete()) ||
      !expect(both != nullptr && one != nullptr && returned != nullptr &&
              allReturn != nullptr && local != nullptr) ||
      !expect(!hasDiagnostic(
          *both, SourceControlFlowDiagnosticKind::PossiblyUninitializedUse)) ||
      !expect(hasDiagnostic(
          *one, SourceControlFlowDiagnosticKind::PossiblyUninitializedUse)) ||
      !expect(!hasDiagnostic(
          *returned,
          SourceControlFlowDiagnosticKind::PossiblyUninitializedUse)) ||
      !expect(!allReturn->normal.reachable()) ||
      !expect(allReturn->abrupt.size() == 2) ||
      !expect(local->normal.reachable()))
    return false;
  // Sibling locals are absent from the enclosing post-if domain.
  return expect(!binding(*local->normal.environment, analysis.lexical, "x")
                     .has_value());
}

[[nodiscard]] bool sourceEnvironmentLawsHold() {
  const SourceSpan first{{0, 1, 1}, {1, 1, 2}};
  const SourceSpan second{{2, 1, 3}, {3, 1, 4}};
  const auto causes = [&](std::uint8_t bits) {
    return SourceAbsentCauseSummary{
        bits,
        (bits & static_cast<std::uint8_t>(SourceAbsentCause::NeverInitialized))
            ? std::optional<SourceSpan>{first}
            : std::nullopt,
        (bits & static_cast<std::uint8_t>(SourceAbsentCause::MovedFrom))
            ? std::optional<SourceSpan>{second}
            : std::nullopt};
  };
  const auto env = [&](InitState init, IdentityState identity,
                       std::uint8_t bits) {
    return SourceFlowEnvironment{{SourceBindingFlowFact{
        DataflowBindingFact{BindingId{1}, MvmTypeKind::VectorFloat64, init,
                            identity},
        causes(bits), first, SourceOwnershipFlowState::Owned}}};
  };
  const std::uint8_t never =
      static_cast<std::uint8_t>(SourceAbsentCause::NeverInitialized);
  const std::uint8_t moved =
      static_cast<std::uint8_t>(SourceAbsentCause::MovedFrom);
  const std::vector<SourceFlowEnvironment> states{
      env(InitState::Uninitialized, IdentityState::none(), never),
      env(InitState::Uninitialized, IdentityState::none(), moved),
      env(InitState::Initialized, IdentityState::exact(ValueInstanceId{1}), 0),
      env(InitState::Initialized, IdentityState::exact(ValueInstanceId{2}), 0),
      env(InitState::Initialized, IdentityState::choice(), 0),
      env(InitState::Initialized, IdentityState::unknown(), 0),
      env(InitState::MaybeInitialized, IdentityState::exact(ValueInstanceId{1}),
          never),
      env(InitState::MaybeInitialized, IdentityState::choice(), never | moved),
      env(InitState::MaybeInitialized, IdentityState::unknown(), moved)};
  for (const auto &lhs : states) {
    if (!expect(isSourceFlowEnvironmentWellFormedIntrinsicOnly(lhs)))
      return false;
    const auto idempotent = joinSourceFlowEnvironmentsIntrinsicOnly(lhs, lhs);
    if (!expect(idempotent.has_value() && *idempotent == lhs))
      return false;
    for (const auto &rhs : states) {
      const auto forward = joinSourceFlowEnvironmentsIntrinsicOnly(lhs, rhs);
      const auto reverse = joinSourceFlowEnvironmentsIntrinsicOnly(rhs, lhs);
      if (!expect(forward.has_value() && reverse.has_value() &&
                  *forward == *reverse))
        return false;
      for (const auto &third : states) {
        const auto left = joinSourceFlowEnvironmentsIntrinsicOnly(*forward, third);
        const auto rightPair = joinSourceFlowEnvironmentsIntrinsicOnly(rhs, third);
        const auto right = joinSourceFlowEnvironmentsIntrinsicOnly(lhs, *rightPair);
        ++joinLawCertificates;
        if (!expect(left.has_value() && right.has_value() && *left == *right))
          return false;
      }
    }
  }
  const auto reachable = SourceNormalFlow::reachable(states.front());
  const auto bottom = SourceNormalFlow::noNormalFlow();
  if (!expect(joinSourceNormalFlowsIntrinsicOnly(bottom, reachable).environment ==
              reachable.environment) ||
      !expect(joinSourceNormalFlowsIntrinsicOnly(reachable, bottom).environment ==
              reachable.environment))
    return false;
  auto noOp = states[2];
  const auto beforeNoOp = noOp.stateId();
  const auto beforeNoOpCertificate =
      inspectSourceFlowValidationCertificate(noOp);
  if (!expect(isSourceFlowProjectionIdentityNoop(noOp, noOp)))
    return false;
  noOp.set(*noOp.find(BindingId{1}));
  if (!expect(noOp.stateId() == beforeNoOp) ||
      !expect(inspectSourceFlowValidationCertificate(noOp).stateId ==
              beforeNoOpCertificate.stateId) ||
      !expect(inspectSourceFlowValidationCertificate(noOp).validation ==
              beforeNoOpCertificate.validation))
    return false;
  auto changed = noOp;
  auto changedFact = *changed.find(BindingId{1});
  changedFact.core.identity = IdentityState::exact(ValueInstanceId{99});
  changed.set(changedFact);
  if (!expect(changed.stateId() != noOp.stateId()) ||
      !expect(changed.domainId() == noOp.domainId()) ||
      !expect(!isSourceFlowProjectionIdentityNoop(changed, noOp)) ||
      !expect(noOp.find(BindingId{1})->core.identity ==
              IdentityState::exact(ValueInstanceId{1})))
    return false;
  auto semanticEqualDifferentState = changed;
  semanticEqualDifferentState.set(*noOp.find(BindingId{1}));
  if (!expect(semanticEqualDifferentState.stateId() != noOp.stateId()) ||
      !expect(semanticEqualDifferentState.domainId() == noOp.domainId()) ||
      !expect(semanticEqualDifferentState.bindings() == noOp.bindings()) ||
      !expect(!isSourceFlowProjectionIdentityNoop(
          semanticEqualDifferentState, noOp)))
    return false;

  // A same-arena identity join returns the input state, while a join whose
  // exact result already exists reuses that existing state rather than
  // manufacturing a semantically duplicate root.
  const auto identityJoin =
      joinSourceFlowEnvironmentsIntrinsicOnly(noOp, noOp);
  auto unknown = noOp;
  auto unknownFact = *unknown.find(BindingId{1});
  unknownFact.core.identity = IdentityState::unknown();
  unknown.set(unknownFact);
  const auto existingResultJoin =
      joinSourceFlowEnvironmentsIntrinsicOnly(noOp, unknown);
  if (!expect(identityJoin.has_value() &&
              identityJoin->stateId() == noOp.stateId()) ||
      !expect(existingResultJoin.has_value() &&
              existingResultJoin->stateId() == unknown.stateId()))
    return false;

  // Round-trip every compacted dynamic and cold field explicitly, including
  // exact lifetime identity, both provenance witnesses and a static-field
  // override for the same slot.
  const SourceBindingFlowFact richFact{
      DataflowBindingFact{BindingId{2}, MvmTypeKind::VectorFloat64,
                          InitState::MaybeInitialized,
                          IdentityState::choice()},
      causes(never | moved), second, SourceOwnershipFlowState::MaybeOwned,
      IdentityState::exact(ValueInstanceId{404}),
      CallCapabilityValidity::ExpiredConsumedRoot};
  SourceFlowEnvironment rich{{richFact}};
  if (!expect(rich.find(BindingId{2}) == richFact) ||
      !expect(rich.bindings() == std::vector<SourceBindingFlowFact>{richFact}))
    return false;
  auto overridden = richFact;
  overridden.core.type = MvmTypeKind::Int64;
  overridden.declarationSpan = first;
  overridden.ownership = SourceOwnershipFlowState::NotApplicable;
  rich.set(overridden);
  if (!expect(rich.find(BindingId{2}) == overridden))
    return false;
  rich.set(richFact);
  if (!expect(rich.find(BindingId{2}) == richFact))
    return false;

  // F7-7R1: ExpiredConsumedRoot is a fact coordinate, not a projection-set
  // coordinate. Projection still drops the binding exactly when the target
  // domain omits it. Cleanup classification deliberately ignores capability
  // validity and continues to use the frozen type, init and ownership facts.
  auto expiredProjection = rich;
  expiredProjection.project(std::span<const BindingId>{});
  if (!expect(expiredProjection.bindings().empty()) ||
      !expect(expiredProjection.stateId() != rich.stateId()) ||
      !expect(classifySourceOwnedCurrentCleanupGuard(richFact) ==
              SourceCleanupGuardKind::
                  CurrentValueAndOwnedCleanupResponsibilityPresent))
    return false;

  auto inactive = noOp;
  inactive.project(std::span<const BindingId>{});
  if (!expect(inactive.domainId() != noOp.domainId()) ||
      !expect(!inactive.find(BindingId{1}).has_value()) ||
      !expect(!isSourceFlowProjectionIdentityNoop(inactive, noOp)) ||
      !expect(inactive != noOp))
    return false;
  // Missing-visible and type-repair geometries are necessarily different
  // states. They freeze the rule that both diagnostic paths remain on the
  // authoritative fallback and can never be swallowed by identity reuse.
  auto sameArenaTypeMismatch = noOp;
  auto mismatchedFact = *sameArenaTypeMismatch.find(BindingId{1});
  mismatchedFact.core.type = MvmTypeKind::Int64;
  mismatchedFact.ownership = SourceOwnershipFlowState::NotApplicable;
  sameArenaTypeMismatch.set(mismatchedFact);
  if (!expect(sameArenaTypeMismatch.sharesArenaWith(noOp)) ||
      !expect(sameArenaTypeMismatch.domainId() == noOp.domainId()) ||
      !expect(sameArenaTypeMismatch.stateId() != noOp.stateId()) ||
      !expect(sameArenaTypeMismatch.find(BindingId{1})->core.type !=
              noOp.find(BindingId{1})->core.type) ||
      !expect(!isSourceFlowProjectionIdentityNoop(sameArenaTypeMismatch,
                                                  noOp)))
    return false;
  auto missing = states.front();
  missing = SourceFlowEnvironment{std::vector<SourceBindingFlowFact>{}};
  auto wrongType = states.front();
  auto wrongBindings = wrongType.bindings();
  wrongBindings.front().core.type = MvmTypeKind::Int64;
  wrongType = SourceFlowEnvironment{std::move(wrongBindings)};
  if (!expect(!joinSourceFlowEnvironmentsIntrinsicOnly(states.front(), missing)
                   .has_value()) ||
      !expect(!joinSourceFlowEnvironmentsIntrinsicOnly(states.front(), wrongType)
                   .has_value()))
    return false;

  // F7-6R1 research certificates: raw FlowStateId is arena-local, and the
  // supported standalone constructor can publish malformed facts. The latter
  // is queried twice so opt-in QV-006 shadow mode proves cached false remains
  // equal to fresh authoritative false without corrupting arena internals.
  SourceFlowEnvironment arenaA{{SourceBindingFlowFact{
      DataflowBindingFact{BindingId{7001}, MvmTypeKind::Int64,
                          InitState::Initialized, IdentityState::unknown()},
      {}, first, SourceOwnershipFlowState::NotApplicable}}};
  SourceFlowEnvironment arenaB{{SourceBindingFlowFact{
      DataflowBindingFact{BindingId{7002}, MvmTypeKind::Float64,
                          InitState::Initialized, IdentityState::unknown()},
      {}, second, SourceOwnershipFlowState::NotApplicable}}};
  if (!expect(!arenaA.sharesArenaWith(arenaB)) ||
      !expect(arenaA.stateId() == arenaB.stateId()) ||
      !expect(!isSourceFlowProjectionIdentityNoop(arenaA, arenaB)) ||
      !expect(arenaA.bindings() != arenaB.bindings()))
    return false;

  SourceFlowEnvironment malformed{{SourceBindingFlowFact{
      DataflowBindingFact{BindingId{7003}, MvmTypeKind::Int64,
                          InitState::Initialized, IdentityState::none()},
      {}, first, SourceOwnershipFlowState::NotApplicable}}};
  if (!expect(!isSourceFlowEnvironmentWellFormedIntrinsicOnly(malformed)) ||
      !expect(!isSourceFlowEnvironmentWellFormedIntrinsicOnly(malformed)))
    return false;
  if (dualj::tool::PerfDetail::qv006ResearchEnabled())
    return expect(dualj::tool::PerfDetail::qv006FalseCount >= 2) &&
           expect(dualj::tool::PerfDetail::qv006ShadowMismatches == 0) &&
           expect(dualj::tool::PerfDetail::qv006CacheableRepeats >= 1);
  return true;
}

[[nodiscard]] bool resultArenaLifetimeLawsHold() {
  auto makeEscaped = [] {
    auto analysis = analyze(
        "function retained(Float64 p) -> Float64\n  x = p\n  x\nend\n");
    const auto *result = function(analysis, "retained");
    std::optional<BindingId> binding;
    for (const auto &declaration : analysis.lexical.declarations)
      if (declaration.name == "x" && declaration.binding.has_value())
        binding = declaration.binding;
    return std::pair{*result, *binding};
  };
  auto [escaped, binding] = makeEscaped();
  if (!expect(escaped.normal.reachable()) ||
      !expect(escaped.normal.environment->find(binding).has_value()) ||
      !expect(!escaped.flowPoints.empty()))
    return false;
  std::optional<std::size_t> retainedPoint;
  for (std::size_t index = 0; index < escaped.flowPoints.size(); ++index)
    if (escaped.findAfter(escaped.flowPoints[index], binding).has_value()) {
      retainedPoint = index;
      break;
    }
  if (!expect(retainedPoint.has_value()))
    return false;
  auto copied = escaped;
  escaped = SourceControlFlowFunctionResult{};
  if (!expect(copied.normal.environment->find(binding).has_value()) ||
      !expect(copied.findAfter(copied.flowPoints[*retainedPoint], binding)
                  .has_value()))
    return false;
  auto moved = std::move(copied);
  return expect(moved.normal.environment->find(binding).has_value()) &&
         expect(moved.findAfter(moved.flowPoints[*retainedPoint], binding)
                    .has_value());
}

[[nodiscard]] bool validationCertificateLawsHold() {
  constexpr std::string_view source = R"duj(
function certificate(Bool cond) -> Int64
  x = 0
  if cond
    x = 1
  else
    x = 2
  end
  while cond
    x = x + 1
    break
  end
  x
end
)duj";
  const auto syntax = parseDualJSource(source);
  SourceProgramTypeContext context;
  context.formNominalTypes(syntax);
  const auto lexical = resolveSourceSyntaxLexically(syntax);
  const auto flow = analyzeSourceControlFlow(syntax, lexical, authority,
                                             nullptr, context);
  const auto *result = [&]() -> const SourceControlFlowFunctionResult * {
    for (const auto &callable : lexical.callables)
      if (callable.name == "certificate")
        return flow.findFunction(callable.id);
    return nullptr;
  }();
  if (!expect(result != nullptr && result->normal.reachable()))
    return false;
  auto base = *result->normal.environment;
  const auto x = bindingId(lexical, "x");
  const auto cond = bindingId(lexical, "cond");
  const auto queryFullBefore =
      dualj::tool::PerfDetail::qv006FullRecomputes;
  const auto queryVerifyBefore =
      dualj::tool::PerfDetail::qv006VerifyRecomputes;
  const auto queryValidBefore =
      dualj::tool::PerfDetail::qv006CertificateValidHits;
  const auto queryUnknownBefore =
      dualj::tool::PerfDetail::qv006UnknownFallbacks;
  if (!expect(x.has_value() && cond.has_value()) ||
      !expect(isSourceFlowEnvironmentWellFormed(base, context)))
    return false;

  if (dualj::tool::PerfDetail::enabled()) {
    switch (expectedFlowValidationMode()) {
    case ExpectedFlowValidationMode::DefaultValidated:
    case ExpectedFlowValidationMode::Validated:
      if (!expect(dualj::tool::PerfDetail::qv006CertificateValidHits ==
                  queryValidBefore + 1) ||
          !expect(dualj::tool::PerfDetail::qv006FullRecomputes ==
                  queryFullBefore) ||
          !expect(dualj::tool::PerfDetail::qv006VerifyRecomputes ==
                  queryVerifyBefore))
        return false;
      break;
    case ExpectedFlowValidationMode::Reference:
      if (!expect(dualj::tool::PerfDetail::qv006CertificateValidHits ==
                  queryValidBefore) ||
          !expect(dualj::tool::PerfDetail::qv006FullRecomputes ==
                  queryFullBefore + 1) ||
          !expect(dualj::tool::PerfDetail::qv006VerifyRecomputes ==
                  queryVerifyBefore))
        return false;
      break;
    case ExpectedFlowValidationMode::Verify:
      if (!expect(dualj::tool::PerfDetail::qv006CertificateValidHits ==
                  queryValidBefore + 1) ||
          !expect(dualj::tool::PerfDetail::qv006FullRecomputes ==
                  queryFullBefore) ||
          !expect(dualj::tool::PerfDetail::qv006VerifyRecomputes ==
                  queryVerifyBefore + 1))
        return false;
      break;
    case ExpectedFlowValidationMode::ForceUnknown:
      if (!expect(dualj::tool::PerfDetail::qv006CertificateValidHits ==
                  queryValidBefore) ||
          !expect(dualj::tool::PerfDetail::qv006UnknownFallbacks ==
                  queryUnknownBefore + 1) ||
          !expect(dualj::tool::PerfDetail::qv006FullRecomputes ==
                  queryFullBefore + 1))
        return false;
      break;
    case ExpectedFlowValidationMode::Unspecified:
      break;
    }
  }

  const bool forcedUnknown = [] {
    const char *raw = std::getenv("DUALJ_FLOW_VALIDATION_FORCE_UNKNOWN");
    return raw != nullptr && raw[0] != '\0' && raw[0] != '0';
  }();
  const auto baseInfo = inspectSourceFlowValidationCertificate(base);
  if (!expect(baseInfo.hasFrozenAuthority) ||
      !expect(baseInfo.embeddedStateBytes == 8) ||
      !expect(baseInfo.certificateBytesPerState == 2) ||
      !expect(baseInfo.validation ==
              (forcedUnknown ? FlowStateValidation::Unknown
                             : FlowStateValidation::Valid)))
    return false;

  // Copy/snapshot is the exact same immutable StateID and certificate.
  auto copied = base;
  if (!expect(copied.stateId() == base.stateId()) ||
      !expect(inspectSourceFlowValidationCertificate(copied).validation ==
              baseInfo.validation))
    return false;

  // Project is an order-preserving active-slot subset. Re-inserting x uses
  // its one canonical schema slot; both paths retain/derive Valid.
  auto projected = base;
  const std::array<BindingId, 1> retained{*cond};
  projected.project(retained);
  const auto projectedInfo = inspectSourceFlowValidationCertificate(projected);
  if (!expect(projectedInfo.validation ==
              (forcedUnknown ? FlowStateValidation::Unknown
                             : FlowStateValidation::Valid)) ||
      !expect(projectedInfo.origin == FlowStateValidationOrigin::Project))
    return false;
  auto xFact = *base.find(*x);
  projected.set(xFact);
  const auto insertedInfo = inspectSourceFlowValidationCertificate(projected);
  if (!expect(insertedInfo.validation ==
              (forcedUnknown ? FlowStateValidation::Unknown
                             : FlowStateValidation::Valid)) ||
      !expect(insertedInfo.origin == FlowStateValidationOrigin::Insert))
    return false;

  // Two exact identities join to a derived Choice fact. Every changed fact is
  // locally validated before the intermediate state is published.
  auto left = base;
  auto right = base;
  auto leftFact = *left.find(*x);
  auto rightFact = leftFact;
  leftFact.core.identity = IdentityState::exact(ValueInstanceId{8801});
  rightFact.core.identity = IdentityState::exact(ValueInstanceId{8802});
  left.set(leftFact);
  right.set(rightFact);
  const auto joined = joinSourceFlowEnvironments(left, right, context);
  if (!expect(joined.has_value()) ||
      !expect(isSourceFlowEnvironmentWellFormed(*joined, context)))
    return false;
  const auto joinedInfo = inspectSourceFlowValidationCertificate(*joined);
  if (!expect(joinedInfo.validation ==
              (forcedUnknown ? FlowStateValidation::Unknown
                             : FlowStateValidation::Valid)) ||
      !expect(forcedUnknown ||
              joinedInfo.origin == FlowStateValidationOrigin::JoinDerived))
    return false;

  // A supported mutation of a bound state can prove Invalid exactly. The
  // certificate must agree with the canonical predicate in every mode.
  auto malformedBound = base;
  auto malformedFact = *malformedBound.find(*x);
  malformedFact.core.init = InitState::Initialized;
  malformedFact.core.identity = IdentityState::none();
  malformedBound.set(malformedFact);
  const auto malformedBoundInfo =
      inspectSourceFlowValidationCertificate(malformedBound);
  if (!expect(malformedBoundInfo.validation ==
              (forcedUnknown ? FlowStateValidation::Unknown
                             : FlowStateValidation::Invalid)) ||
      !expect(!isSourceFlowEnvironmentWellFormed(malformedBound, context)))
    return false;

  // Standalone and cross-arena publication fail closed to Unknown. A second
  // frozen context is incompatible even for builtin-only facts, so its query
  // must recompute rather than consume the first arena's certificate.
  SourceFlowEnvironment standalone{base.bindings()};
  if (!expect(inspectSourceFlowValidationCertificate(standalone).validation ==
              FlowStateValidation::Unknown))
    return false;
  auto crossBindings = base.bindings();
  for (auto &fact : crossBindings)
    if (fact.core.binding == *x)
      fact.core.identity = IdentityState::exact(ValueInstanceId{9901});
  SourceFlowEnvironment crossOther{std::move(crossBindings)};
  const auto cross = joinSourceFlowEnvironments(left, crossOther, context);
  if (!expect(cross.has_value()) ||
      !expect(inspectSourceFlowValidationCertificate(*cross).validation ==
              FlowStateValidation::Unknown))
    return false;
  SourceProgramTypeContext incompatible;
  incompatible.formNominalTypes(syntax);
  return expect(isSourceFlowEnvironmentWellFormed(base, incompatible));
}

[[nodiscard]] bool nominalAuthorityLifetimeLawsHold() {
  constexpr std::string_view source = R"duj(
struct Holder
  String label
end

function retain(Holder holder, Bool cond) -> Unit
  if cond
    ()
  else
    ()
  end
  ()
end
)duj";

  struct EscapedResult {
    SourceControlFlowFunctionResult function;
    std::vector<SourceBindingFlowFact> bindings;
    SemanticType holderType;
  };

  const auto makeEscaped = [&]() -> std::optional<EscapedResult> {
    const auto syntax = parseDualJSource(source);
    SourceProgramTypeContext context;
    context.formNominalTypes(syntax);
    if (!syntax.complete() || !context.nominalFormationSucceeded())
      return std::nullopt;
    const auto *holder = context.findNominalType("Holder");
    if (holder == nullptr)
      return std::nullopt;
    const auto holderType = SemanticType::nominal(holder->instance);
    const auto semantics = context.typeSemantics(holderType);
    if (!semantics.has_value() ||
        semantics->assignmentMode != AssignmentMode::Move ||
        !semantics->requiresCleanup)
      return std::nullopt;
    const auto lexical = resolveSourceSyntaxLexically(syntax);
    const auto flow = analyzeSourceControlFlow(syntax, lexical, authority,
                                               nullptr, context);
    const SourceControlFlowFunctionResult *retained = nullptr;
    for (const auto &callable : lexical.callables)
      if (callable.name == "retain")
        retained = flow.findFunction(callable.id);
    if (retained == nullptr || !retained->normal.reachable())
      return std::nullopt;
    return EscapedResult{*retained, retained->normal.environment->bindings(),
                         holderType};
  };

  auto escaped = makeEscaped();
  if (!expect(escaped.has_value()) ||
      !expect(escaped->function.normal.reachable()))
    return false;
  const auto &environment = *escaped->function.normal.environment;
  const auto info = inspectSourceFlowValidationCertificate(environment);
  const bool forcedUnknown =
      expectedFlowValidationMode() == ExpectedFlowValidationMode::ForceUnknown;
  if (!expect(info.hasFrozenAuthority) ||
      !expect(info.validation ==
              (forcedUnknown ? FlowStateValidation::Unknown
                             : FlowStateValidation::Valid)) ||
      !expect(environment.bindings() == escaped->bindings))
    return false;

  // The original mutable/useful context is gone, but the result-owned arena
  // still safely owns its immutable authority snapshot. A newly formed
  // context has a distinct universe and must not consume that certificate;
  // authoritative recomputation rejects the foreign nominal identity.
  const auto syntax = parseDualJSource(source);
  SourceProgramTypeContext incompatible;
  incompatible.formNominalTypes(syntax);
  const auto *newHolder = incompatible.findNominalType("Holder");
  if (!expect(newHolder != nullptr) ||
      !expect(SemanticType::nominal(newHolder->instance) !=
              escaped->holderType))
    return false;
  const auto fallbackBefore =
      dualj::tool::PerfDetail::qv006UnknownFallbacks;
  const auto fullBefore = dualj::tool::PerfDetail::qv006FullRecomputes;
  if (!expect(!isSourceFlowEnvironmentWellFormed(environment, incompatible)))
    return false;
  if (dualj::tool::PerfDetail::enabled() &&
      expectedFlowValidationMode() != ExpectedFlowValidationMode::Reference &&
      expectedFlowValidationMode() != ExpectedFlowValidationMode::Unspecified)
    return expect(dualj::tool::PerfDetail::qv006UnknownFallbacks ==
                  fallbackBefore + 1) &&
           expect(dualj::tool::PerfDetail::qv006FullRecomputes ==
                  fullBefore + 1);
  return true;
}

[[nodiscard]] bool executionModeCountersHold() {
  if (!dualj::tool::PerfDetail::enabled() ||
      expectedFlowValidationMode() == ExpectedFlowValidationMode::Unspecified)
    return true;
  using Perf = dualj::tool::PerfDetail;
  if (!expect(Perf::qv006Queries > 0) ||
      !expect(Perf::qv006VerifyMismatches == 0))
    return false;
  switch (expectedFlowValidationMode()) {
  case ExpectedFlowValidationMode::DefaultValidated:
  case ExpectedFlowValidationMode::Validated:
    return expect(Perf::qv006CertificateValidHits > 0) &&
           expect(Perf::qv006CertificateInvalidHits > 0) &&
           expect(Perf::qv006UnknownFallbacks > 0) &&
           expect(Perf::qv006VerifyRecomputes == 0);
  case ExpectedFlowValidationMode::Reference:
    return expect(Perf::qv006CertificateValidHits == 0) &&
           expect(Perf::qv006CertificateInvalidHits == 0) &&
           expect(Perf::qv006UnknownFallbacks == 0) &&
           expect(Perf::qv006FullRecomputes == Perf::qv006Queries) &&
           expect(Perf::qv006VerifyRecomputes == 0);
  case ExpectedFlowValidationMode::Verify:
    return expect(Perf::qv006CertificateValidHits > 0) &&
           expect(Perf::qv006CertificateInvalidHits > 0) &&
           expect(Perf::qv006UnknownFallbacks > 0) &&
           expect(Perf::qv006VerifyRecomputes > 0);
  case ExpectedFlowValidationMode::ForceUnknown:
    return expect(Perf::qv006CertificateValidHits == 0) &&
           expect(Perf::qv006CertificateInvalidHits == 0) &&
           expect(Perf::qv006UnknownFallbacks > 0) &&
           expect(Perf::qv006FullRecomputes == Perf::qv006Queries) &&
           expect(Perf::qv006VerifyRecomputes == 0);
  case ExpectedFlowValidationMode::Unspecified:
    return true;
  }
  return false;
}

[[nodiscard]] bool projectionModeLawsHold() {
  if (!dualj::tool::PerfDetail::enabled() ||
      expectedProjectMode() == ExpectedProjectMode::Unspecified)
    return true;
  using Perf = dualj::tool::PerfDetail;
  const auto queriesBefore = Perf::projectQueries;
  const auto hitsBefore = Perf::projectFastHits;
  const auto fallbacksBefore = Perf::projectFastFallbacks;
  const auto referencesBefore = Perf::projectReferenceExecutions;
  const auto verifiesBefore = Perf::projectVerifyExecutions;
  const auto mismatchesBefore = Perf::projectVerifyMismatches;
  constexpr std::string_view source = R"duj(
function identical_projection(Bool flag) -> Unit
  if flag
    ()
  else
    ()
  end
  ()
end

function dropping_projection(Bool flag) -> Unit
  if flag
    String local = "cleanup"
  end
  ()
end
)duj";
  const auto analysis = analyze(source);
  const auto *identical = function(analysis, "identical_projection");
  const auto *dropping = function(analysis, "dropping_projection");
  const auto local = bindingId(analysis.lexical, "local");
  if (!expect(analysis.syntax.complete()) || !expect(identical != nullptr) ||
      !expect(dropping != nullptr) || !expect(local.has_value()) ||
      !expect(identical->diagnostics.empty()) ||
      !expect(identical->cleanup.empty()) ||
      !expect(dropping->diagnostics.empty()) ||
      !expect(dropping->cleanup.size() == 1) ||
      !expect(dropping->cleanup.front().action ==
              SourceCleanupFlowActionKind::DischargeCurrent) ||
      !expect(dropping->cleanup.front().edge ==
              SourceCleanupFlowEdgeKind::ScopeExit) ||
      !expect(dropping->cleanup.front().binding == *local) ||
      !expect(dropping->normal.reachable()) ||
      !expect(!dropping->normal.environment->find(*local).has_value()))
    return false;

  const auto queries = Perf::projectQueries - queriesBefore;
  const auto hits = Perf::projectFastHits - hitsBefore;
  const auto fallbacks = Perf::projectFastFallbacks - fallbacksBefore;
  const auto references =
      Perf::projectReferenceExecutions - referencesBefore;
  const auto verifies = Perf::projectVerifyExecutions - verifiesBefore;
  if (!expect(queries == 3) ||
      !expect(Perf::projectVerifyMismatches == mismatchesBefore))
    return false;
  switch (expectedProjectMode()) {
  case ExpectedProjectMode::DefaultReference:
  case ExpectedProjectMode::Reference:
    return expect(hits == 0) && expect(fallbacks == 0) &&
           expect(references == 3) && expect(verifies == 0);
  case ExpectedProjectMode::DefaultFast:
  case ExpectedProjectMode::Fast:
    return expect(hits == 2) && expect(fallbacks == 1) &&
           expect(references == 1) && expect(verifies == 0);
  case ExpectedProjectMode::Verify:
    return expect(hits == 2) && expect(fallbacks == 1) &&
           expect(references == 3) && expect(verifies == 3);
  case ExpectedProjectMode::Unspecified:
    return true;
  }
  return false;
}

[[nodiscard]] bool flowPointLookupLawsHold() {
  const SourceSpan span{{10, 2, 3}, {14, 2, 7}};
  const SourceSpan other{{20, 3, 1}, {21, 3, 2}};
  SourceBindingFlowFact first{
      DataflowBindingFact{BindingId{1}, MvmTypeKind::Int64,
                          InitState::Initialized,
                          IdentityState::exact(ValueInstanceId{1})},
      {}, span, SourceOwnershipFlowState::NotApplicable};
  auto firstEnvironment = SourceFlowEnvironment{{first}};
  auto secondEnvironment = firstEnvironment;
  auto second = first;
  second.core.identity = IdentityState::exact(ValueInstanceId{2});
  secondEnvironment.set(second);

  SourceControlFlowFunctionResult result;
  result.appendFlowPoint(SourceSyntaxKind::Assignment, span,
                         SourceNormalFlow::reachable(firstEnvironment),
                         SourceNormalFlow::reachable(firstEnvironment));
  result.appendFlowPoint(SourceSyntaxKind::Assignment, other,
                         SourceNormalFlow::reachable(firstEnvironment),
                         SourceNormalFlow::reachable(firstEnvironment));
  result.appendFlowPoint(SourceSyntaxKind::Assignment, span,
                         SourceNormalFlow::reachable(secondEnvironment),
                         SourceNormalFlow::reachable(secondEnvironment));
  result.finalizeFlowPointLookup();

  const auto *latest =
      result.findFlowPoint(span, SourceSyntaxKind::Assignment);
  if (!expect(latest == &result.flowPoints.back()) ||
      !expect(result.findAfter(*latest, BindingId{1}) == second) ||
      !expect(result.findFlowPoint(span, SourceSyntaxKind::Identifier) ==
              nullptr))
    return false;

  auto copied = result;
  const auto *copiedLatest =
      copied.findFlowPoint(span, SourceSyntaxKind::Assignment);
  if (!expect(copiedLatest == &copied.flowPoints.back()) ||
      !expect(copied.findAfter(*copiedLatest, BindingId{1}) == second))
    return false;
  auto moved = std::move(copied);
  const auto *movedLatest =
      moved.findFlowPoint(span, SourceSyntaxKind::Assignment);
  if (!expect(movedLatest == &moved.flowPoints.back()) ||
      !expect(moved.findAfter(*movedLatest, BindingId{1}) == second))
    return false;

  // Appending invalidates only the side index. The documented reverse-search
  // fallback remains exact until a producer finalizes again.
  moved.appendFlowPoint(SourceSyntaxKind::Assignment, span,
                        SourceNormalFlow::reachable(firstEnvironment),
                        SourceNormalFlow::reachable(firstEnvironment));
  const auto *appended =
      moved.findFlowPoint(span, SourceSyntaxKind::Assignment);
  return expect(appended == &moved.flowPoints.back()) &&
         expect(moved.findAfter(*appended, BindingId{1}) == first);
}

[[nodiscard]] bool fixtureCasesHold() {
  constexpr std::string_view names[] = {
      "control_flow_branch.duj", "control_flow_loop.duj",
      "control_flow_move.duj", "control_flow_abrupt.duj",
      "control_flow_quantity.duj"};
  for (const auto name : names) {
    const auto source = fixture(name);
    const auto analysis = analyze(source);
    if (!expect(!source.empty()) || !expect(analysis.syntax.complete()) ||
        !expect(analysis.flow.functions.size() == 1) ||
        !expect(analysis.flow.functions.front().valueInstanceAllocations == 0))
      return false;
  }
  for (const auto &entry : quantitySymbolCatalog()) {
    const std::string name =
        std::string{"\\\\"} + std::string{entry.sourceCommand};
    const auto source =
        std::string{"function catalog_q(Bool flag, Bool cond) -> Int64\n  Int64 "} + name +
        "\n  if flag\n    " + name + " = 1\n  else\n    " + name +
        " = 2\n  end\n  while cond\n    " + name +
        " = 3\n    break\n  end\n  touch(" + name + ")\nend\n";
    const auto analysis = analyze(source);
    const auto *result = function(analysis, "catalog_q");
    ++quantityCases;
    if (!expect(analysis.syntax.complete() && result != nullptr) ||
        !expect(result->diagnostics.empty() && result->loops.size() == 1))
      return false;
  }
  return true;
}

[[nodiscard]] bool postJoinAndCleanupCasesHold() {
  constexpr std::string_view source = R"duj(
function move_after(Bool flag) -> VectorFloat64
  VectorFloat64 x
  if flag
    x = make_vector()
  else
    x = make_vector()
  end
  y = x
  y
end
function maybe_overwrite(Bool flag) -> VectorFloat64
  VectorFloat64 x
  if flag
    x = make_vector()
  end
  x = make_vector()
  x
end
function branch_return(Bool flag) -> VectorFloat64
  VectorFloat64 x
  if flag
    x = make_vector()
  else
    x = make_vector()
  end
  return x
end
function one_arm_owned(Bool flag) -> Unit
  VectorFloat64 x
  if flag
    x = make_vector()
  end
  ()
end
function one_arm_move(Bool flag) -> Unit
  v = make_vector()
  if flag
    y = v
  end
  ()
end
function branch_local_owned(Bool flag) -> Unit
  if flag
    local = make_vector()
  else
    ()
  end
  ()
end
function loop_owned(Bool cond) -> Unit
  VectorFloat64 x
  while cond
    x = make_vector()
  end
  ()
end
function both_arm_owned(Bool flag) -> Unit
  VectorFloat64 x
  if flag
    x = make_vector()
  else
    x = make_vector()
  end
  ()
end
function loop_reinitialize(Bool cond) -> Unit
  v = make_vector()
  while cond
    consume(consuming v)
    v = make_vector()
  end
  ()
end
function scalar_copy(Bool flag) -> Int64
  Int64 x
  if flag
    x = 1
  else
    x = 2
  end
  y = x
  touch(y)
end
function parameter_rebind(VectorFloat64 x, Bool flag) -> Bool
  if flag
    x = make_vector()
  end
  read_vector(x)
end
function parameter_return(VectorFloat64 x, Bool flag) -> VectorFloat64
  if flag
    x = make_vector()
  end
  return x
end
function parameter_tail(VectorFloat64 x, Bool flag) -> VectorFloat64
  if flag
    x = make_vector()
  end
  x
end
function parameter_overwrite(VectorFloat64 x, Bool flag) -> Unit
  if flag
    x = make_vector()
  end
  x = make_vector()
  ()
end
function parameter_branch_exit(VectorFloat64 x, Bool outer, Bool flag) -> Unit
  if outer
    if flag
      x = make_vector()
    end
    read_vector(x)
  else
    ()
  end
  ()
end
function parameter_loop_exit(VectorFloat64 x, Bool cond) -> Unit
  while cond
    x = make_vector()
    break
  end
  read_vector(x)
  ()
end
function borrowed_parameter_cleanup(VectorFloat64 x) -> Unit
  read_vector(x)
  ()
end
)duj";
  const auto analysis = analyze(source);
  const auto *moved = function(analysis, "move_after");
  const auto *overwrite = function(analysis, "maybe_overwrite");
  const auto *returned = function(analysis, "branch_return");
  const auto *oneArmOwned = function(analysis, "one_arm_owned");
  const auto *oneArmMove = function(analysis, "one_arm_move");
  const auto *branchLocal = function(analysis, "branch_local_owned");
  const auto *loopOwned = function(analysis, "loop_owned");
  const auto *bothArmOwned = function(analysis, "both_arm_owned");
  const auto *loopReinitialize = function(analysis, "loop_reinitialize");
  const auto *scalarCopy = function(analysis, "scalar_copy");
  const auto *parameterRebind = function(analysis, "parameter_rebind");
  const auto *parameterReturn = function(analysis, "parameter_return");
  const auto *parameterTail = function(analysis, "parameter_tail");
  const auto *parameterOverwrite = function(analysis, "parameter_overwrite");
  const auto *parameterBranchExit = function(analysis, "parameter_branch_exit");
  const auto *parameterLoopExit = function(analysis, "parameter_loop_exit");
  const auto *borrowedParameterCleanup =
      function(analysis, "borrowed_parameter_cleanup");
  if (!expect(moved != nullptr && overwrite != nullptr &&
              returned != nullptr) ||
      !expect(oneArmOwned != nullptr && oneArmMove != nullptr &&
              branchLocal != nullptr && loopOwned != nullptr &&
              bothArmOwned != nullptr && loopReinitialize != nullptr &&
              scalarCopy != nullptr && parameterRebind != nullptr &&
              parameterReturn != nullptr && parameterTail != nullptr &&
              parameterOverwrite != nullptr && parameterBranchExit != nullptr &&
              parameterLoopExit != nullptr &&
              borrowedParameterCleanup != nullptr) ||
      !expect(moved->valueInstanceAllocations == 0 &&
              overwrite->valueInstanceAllocations == 0 &&
              returned->valueInstanceAllocations == 0))
    return false;
  const auto x = binding(*moved->normal.environment, analysis.lexical, "x");
  const auto y = binding(*moved->normal.environment, analysis.lexical, "y");
  if (!expect(x.has_value() && y.has_value()) ||
      !expect(x->core.init == InitState::Uninitialized &&
              x->absentCauses.contains(SourceAbsentCause::MovedFrom)) ||
      !expect(y->core.init == InitState::Initialized))
    return false;
  const auto hasAction = [](const SourceControlFlowFunctionResult &function,
                            SourceCleanupFlowActionKind kind,
                            SourceCleanupGuardKind guard) {
    for (const auto &action : function.cleanup)
      if (action.action == kind && action.guard == guard)
        return true;
    return false;
  };
  const auto enabledActions =
      [](const SourceControlFlowFunctionResult &function,
         SourceCleanupRuntimeFacts path) {
        std::size_t count = 0;
        for (const auto &action : function.cleanup)
          if (sourceCleanupGuardSatisfied(action.guard, path))
            ++count;
        return count;
      };
  const SourceCleanupRuntimeFacts borrowedPath{true, false};
  const SourceCleanupRuntimeFacts ownedPath{true, true};
  cleanupCases += 18;
  postJoinCases += 6;
  return expect(hasAction(*overwrite,
                          SourceCleanupFlowActionKind::RetireCurrent,
                          SourceCleanupGuardKind::CurrentValuePresent)) &&
         expect(hasAction(*returned,
                          SourceCleanupFlowActionKind::StageCurrentResult,
                          SourceCleanupGuardKind::Always) &&
                returned->cleanup.size() == 1) &&
         expect(returned->abrupt.size() == 1 &&
                returned->abrupt.front().kind ==
                    SourceAbruptFlowKind::Return) &&
         expect(hasAction(*oneArmOwned,
                          SourceCleanupFlowActionKind::DischargeCurrent,
                          SourceCleanupGuardKind::CurrentValuePresent)) &&
         expect(hasAction(*oneArmMove,
                          SourceCleanupFlowActionKind::DischargeCurrent,
                          SourceCleanupGuardKind::CurrentValuePresent)) &&
         expect(hasAction(*branchLocal,
                          SourceCleanupFlowActionKind::DischargeCurrent,
                          SourceCleanupGuardKind::Always)) &&
         expect(hasAction(*loopOwned,
                          SourceCleanupFlowActionKind::DischargeCurrent,
                          SourceCleanupGuardKind::CurrentValuePresent)) &&
         expect(hasAction(*bothArmOwned,
                          SourceCleanupFlowActionKind::DischargeCurrent,
                          SourceCleanupGuardKind::Always)) &&
         expect(hasAction(*loopReinitialize,
                          SourceCleanupFlowActionKind::DischargeCurrent,
                          SourceCleanupGuardKind::Always)) &&
         expect(!hasDiagnostic(
             *scalarCopy,
             SourceControlFlowDiagnosticKind::PossiblyUninitializedUse)) &&
         expect(
             !hasDiagnostic(
                 *parameterRebind,
                 SourceControlFlowDiagnosticKind::PossiblyUninitializedUse) &&
             binding(*parameterRebind->normal.environment, analysis.lexical,
                     "x")
                     ->ownership == SourceOwnershipFlowState::MaybeOwned) &&
         expect(hasDiagnostic(
             *parameterReturn,
             SourceControlFlowDiagnosticKind::AssignmentTransferUnavailable)) &&
         expect(hasDiagnostic(*parameterTail,
                              SourceControlFlowDiagnosticKind::
                                  AssignmentTransferUnavailable) &&
                !hasAction(*parameterTail,
                           SourceCleanupFlowActionKind::StageCurrentResult,
                           SourceCleanupGuardKind::Always)) &&
         expect(
             hasAction(
                 *parameterRebind,
                 SourceCleanupFlowActionKind::DischargeCurrent,
                 SourceCleanupGuardKind::OwnedCleanupResponsibilityPresent) &&
             enabledActions(*parameterRebind, borrowedPath) == 0 &&
             enabledActions(*parameterRebind, ownedPath) == 1) &&
         expect(
             hasAction(
                 *parameterReturn,
                 SourceCleanupFlowActionKind::DischargeCurrent,
                 SourceCleanupGuardKind::OwnedCleanupResponsibilityPresent) &&
             enabledActions(*parameterReturn, borrowedPath) == 0 &&
             enabledActions(*parameterReturn, ownedPath) == 1) &&
         expect(
             hasAction(
                 *parameterTail, SourceCleanupFlowActionKind::DischargeCurrent,
                 SourceCleanupGuardKind::OwnedCleanupResponsibilityPresent) &&
             enabledActions(*parameterTail, borrowedPath) == 0 &&
             enabledActions(*parameterTail, ownedPath) == 1) &&
         expect(
             hasAction(
                 *parameterOverwrite,
                 SourceCleanupFlowActionKind::RetireCurrent,
                 SourceCleanupGuardKind::OwnedCleanupResponsibilityPresent) &&
             hasAction(*parameterOverwrite,
                       SourceCleanupFlowActionKind::DischargeCurrent,
                       SourceCleanupGuardKind::Always) &&
             enabledActions(*parameterOverwrite, borrowedPath) == 1 &&
             enabledActions(*parameterOverwrite, ownedPath) == 2) &&
         expect(
             hasAction(
                 *parameterBranchExit,
                 SourceCleanupFlowActionKind::DischargeCurrent,
                 SourceCleanupGuardKind::OwnedCleanupResponsibilityPresent) &&
             enabledActions(*parameterBranchExit, borrowedPath) == 0 &&
             enabledActions(*parameterBranchExit, ownedPath) == 1) &&
         expect(
             hasAction(
                 *parameterLoopExit,
                 SourceCleanupFlowActionKind::DischargeCurrent,
                 SourceCleanupGuardKind::OwnedCleanupResponsibilityPresent) &&
             enabledActions(*parameterLoopExit, borrowedPath) == 0 &&
             enabledActions(*parameterLoopExit, ownedPath) == 1) &&
         expect(borrowedParameterCleanup->cleanup.empty());
}

[[nodiscard]] bool loopCasesHold() {
  constexpr std::string_view source = R"duj(
function zero(Bool cond) -> Int64
  Int64 x
  while cond
    x = 1
  end
  touch(x)
end
function carried(Bool cond) -> Unit
  v = make_vector()
  while cond
    consume(consuming v)
  end
end
function repaired(Bool cond) -> VectorFloat64
  v = make_vector()
  while cond
    consume(consuming v)
    v = make_vector()
  end
  touch(v)
end
function targets(Bool outer, Bool inner) -> Int64
  x = 0
  while outer
    while inner
      x = 1
      break
    end
    continue
  end
  x
end
function loop_local_cleanup(Bool cond) -> Unit
  while cond
    local = make_vector()
  end
  ()
end
)duj";
  const auto analysis = analyze(source);
  const auto *zero = function(analysis, "zero");
  const auto *carried = function(analysis, "carried");
  const auto *repaired = function(analysis, "repaired");
  const auto *targets = function(analysis, "targets");
  const auto *loopLocalCleanup = function(analysis, "loop_local_cleanup");
  if (!expect(zero != nullptr && carried != nullptr && repaired != nullptr &&
              targets != nullptr && loopLocalCleanup != nullptr) ||
      !expect(hasDiagnostic(
          *zero, SourceControlFlowDiagnosticKind::PossiblyUninitializedUse)) ||
      !expect(hasDiagnostic(
          *carried, SourceControlFlowDiagnosticKind::LoopCarriedMovedValue)) ||
      !expect(!hasDiagnostic(
          *repaired, SourceControlFlowDiagnosticKind::LoopCarriedMovedValue)) ||
      !expect(targets->loops.size() == 2))
    return false;
  for (const auto *item : {zero, carried, repaired, targets}) {
    for (const auto &loop : item->loops) {
      ++fixedPointCertificates;
      if (!expect(loop.iterations > 0 &&
                  loop.iterations <= loop.iterationBudget))
        return false;
    }
  }
  bool hasBackedgeDischarge = false;
  for (const auto &action : loopLocalCleanup->cleanup)
    hasBackedgeDischarge =
        hasBackedgeDischarge ||
        (action.edge == SourceCleanupFlowEdgeKind::LoopBackedge &&
         action.action == SourceCleanupFlowActionKind::DischargeCurrent &&
         action.guard == SourceCleanupGuardKind::Always);
  ++cleanupCases;
  return expect(targets->loops[0].target != targets->loops[1].target) &&
         expect(hasBackedgeDischarge);
}

// Repair-D: the loop fixed-point join must use the same program type
// authority that formed nominal parameter facts.  The binding is unused and
// unchanged, so the fixed point is idempotent and converges in one iteration.
// The public join remains fail-closed when that required authority is absent.
[[nodiscard]] bool nominalLoopContextCasesHold() {
  constexpr std::string_view source = R"duj(
struct Config
  Int64 requestedShots
end

function unused(Config config) -> Unit
  while false
    ()
  end
end
)duj";
  const auto syntax = parseDualJSource(source);
  SourceProgramTypeContext context;
  context.formNominalTypes(syntax);
  const auto lexical = resolveSourceSyntaxLexically(syntax);
  const auto flow = analyzeSourceControlFlow(syntax, lexical, authority,
                                             nullptr, context);
  const auto *unused = [&]() -> const SourceControlFlowFunctionResult * {
    for (const auto &callable : lexical.callables)
      if (callable.name == "unused")
        return flow.findFunction(callable.id);
    return nullptr;
  }();
  if (!expect(syntax.complete()) ||
      !expect(context.nominalFormationSucceeded()) ||
      !expect(unused != nullptr && unused->diagnostics.empty()) ||
      !expect(unused->loops.size() == 1 &&
              unused->loops.front().iterations == 1))
    return false;

  const auto &head = unused->loops.front().head;
  const auto config = binding(head, lexical, "config");
  if (!expect(config.has_value()) ||
      !expect(config->core.init == InitState::Initialized) ||
      !expect(config->core.identity == IdentityState::unknown()) ||
      !expect(config->lifetimeRoot == IdentityState::unknown()) ||
      !expect(config->ownership ==
              SourceOwnershipFlowState::NotApplicable) ||
      !expect(config->capabilityValidity == CallCapabilityValidity::Valid))
    return false;

  const auto withContext =
      joinSourceFlowEnvironments(head, head, context);
  const auto withoutContext = joinSourceFlowEnvironmentsIntrinsicOnly(head, head);
  return expect(withContext.has_value() && *withContext == head) &&
         expect(!withoutContext.has_value());
}

// TD-03 closure: cleanup-bearing nominal binding × loop fixed point. A
// nominal with a String field derives Move + requiresCleanup TypeSemantics
// through the program type context. The certificates below pin the
// combination the Repair-D fixture does not reach (its Config is Int64-only):
//  - the cleanup-bearing loop-invariant parameter fact survives the
//    fixed-point join unconsumed and undisplaced (Borrowed: the caller owns
//    cleanup, so NotApplicable would mean the authority was lost);
//  - the fixed point still converges (idempotent for the unused binding);
//  - no cleanup action targets the loop-invariant binding on any edge — in
//    particular no LoopBackedge discharge pseudo-consumes it;
//  - the with-context self-join is an identity certificate while the
//    intrinsic-only join keeps failing closed.
[[nodiscard]] bool cleanupBearingNominalLoopCasesHold() {
  constexpr std::string_view source = R"duj(
struct Holder
  String label
  Int64 requestedShots
end

function unused(Holder holder) -> Unit
  while false
    ()
  end
end

function condition(Holder holder) -> Int64
  Int64 shots
  shots = 0
  while shots < holder.requestedShots
    shots = shots + 1
  end
  shots
end
)duj";
  const auto syntax = parseDualJSource(source);
  SourceProgramTypeContext context;
  context.formNominalTypes(syntax);
  const auto lexical = resolveSourceSyntaxLexically(syntax);
  const auto flow = analyzeSourceControlFlow(syntax, lexical, authority,
                                             nullptr, context);
  const auto findFn = [&](std::string_view name)
      -> const SourceControlFlowFunctionResult * {
    for (const auto &callable : lexical.callables)
      if (callable.name == name)
        return flow.findFunction(callable.id);
    return nullptr;
  };
  const auto *unused = findFn("unused");
  const auto *condition = findFn("condition");
  if (!expect(syntax.complete()) ||
      !expect(context.nominalFormationSucceeded()) ||
      !expect(unused != nullptr && condition != nullptr) ||
      !expect(unused->diagnostics.empty() && condition->diagnostics.empty()) ||
      !expect(unused->loops.size() == 1 &&
              unused->loops.front().iterations == 1) ||
      !expect(condition->loops.size() == 1 &&
              condition->loops.front().iterations >= 1 &&
              condition->loops.front().iterations <=
                  condition->loops.front().iterationBudget))
    return false;
  fixedPointCertificates += 2;

  // The cleanup-bearing loop-invariant fact: Borrowed ownership (never
  // NotApplicable — the context-derived requiresCleanup authority must be
  // applied), initialized, capability-valid.
  for (const auto *fn : {unused, condition}) {
    const auto &head = fn->loops.front().head;
    const auto holder = binding(head, lexical, "holder");
    if (!expect(holder.has_value()) ||
        !expect(holder->core.init == InitState::Initialized) ||
        !expect(holder->ownership == SourceOwnershipFlowState::Borrowed) ||
        !expect(holder->capabilityValidity == CallCapabilityValidity::Valid))
      return false;
    ++cleanupGuardCertificates;

    // No cleanup action targets the loop-invariant binding on ANY edge: a
    // Borrowed parameter's cleanup belongs to the caller, and a backedge
    // discharge here would be pseudo-consumption of the invariant.
    const auto *holderFn = fn;
    bool targeted = false;
    for (const auto &action : holderFn->cleanup)
      targeted = targeted || action.binding == holder->core.binding;
    if (!expect(!targeted))
      return false;
    ++cleanupCases;
  }

  // Idempotent with-context self-join; intrinsic-only join fails closed.
  const auto &head = condition->loops.front().head;
  const auto withContext = joinSourceFlowEnvironments(head, head, context);
  const auto withoutContext =
      joinSourceFlowEnvironmentsIntrinsicOnly(head, head);
  return expect(withContext.has_value() && *withContext == head) &&
         expect(!withoutContext.has_value());
}

// M2: a direct declaration initializer must use the same contextual
// TypeSemantics authority as ordinary assignment. The placement matrix proves
// the defect is not loop-specific; the Move rows pin ownership boundaries.
[[nodiscard]] bool nominalDeclarationInitializerAuthorityCasesHold() {
  const auto analyzeContextual = [](std::string_view source) {
    Analysis result;
    result.syntax = parseDualJSource(source);
    SourceProgramTypeContext context;
    context.formNominalTypes(result.syntax);
    const bool nominalReady = context.nominalFormationSucceeded();
    result.lexical = resolveSourceSyntaxLexically(result.syntax);
    result.flow = analyzeSourceControlFlow(result.syntax, result.lexical,
                                           authority, nullptr, context);
    return std::pair{std::move(result), nominalReady};
  };

  constexpr std::string_view boxHeader = R"duj(
struct Box
  Int64 value
end
)duj";

  struct CopyCase {
    std::string_view name;
    std::string_view body;
    std::size_t loops;
  };

  const std::vector<CopyCase> copyCases{
      {"root_copy", R"duj(
function root_copy(Box seed) -> Unit
  Box box = seed
end
)duj", 0},

      {"branch_copy", R"duj(
function branch_copy(Box seed, Bool cond) -> Unit
  if cond
    Box box = seed
  end
end
)duj", 0},

      {"loop_copy", R"duj(
function loop_copy(Box seed, Bool cond) -> Unit
  while cond
    Box box = seed
    break
  end
end
)duj", 1},

      {"nested_loop_copy", R"duj(
function nested_loop_copy(Box seed, Bool outer, Bool inner) -> Unit
  while outer
    while inner
      Box box = seed
      break
    end
    break
  end
end
)duj", 2},
  };

  for (const auto &test : copyCases) {
    auto [analysis, nominalReady] = analyzeContextual(
        std::string(boxHeader) + "\n" + std::string(test.body));

    const auto *result = function(analysis, test.name);

    if (!expect(analysis.syntax.complete() && nominalReady) ||
        !expect(result != nullptr && result->diagnostics.empty()) ||
        !expect(result->loops.size() == test.loops))
      return false;

    for (const auto &loop : result->loops) {
      ++fixedPointCertificates;
      if (!expect(loop.iterations > 0 &&
                  loop.iterations <= loop.iterationBudget))
        return false;
    }

    if (test.name == "root_copy") {
      const auto seed =
          binding(*result->normal.environment, analysis.lexical, "seed");
      const auto box =
          binding(*result->normal.environment, analysis.lexical, "box");

      if (!expect(seed.has_value() && box.has_value()) ||
          !expect(seed->core.init == InitState::Initialized) ||
          !expect(box->core.init == InitState::Initialized))
        return false;
    }
  }

  constexpr std::string_view holderHeader = R"duj(
struct Holder
  String label
end
)duj";

  const auto withHolder = [&](std::string_view body) {
    return std::string(holderHeader) + "\n" + std::string(body);
  };

  auto [ownedMove, ownedReady] = analyzeContextual(withHolder(R"duj(
function owned_move(consuming Holder seed) -> Unit
  Holder moved = seed
end
)duj"));

  auto [borrowedMove, borrowedReady] = analyzeContextual(withHolder(R"duj(
function borrowed_move(Holder seed) -> Unit
  Holder moved = seed
end
)duj"));

  auto [useAfterMove, useAfterReady] = analyzeContextual(withHolder(R"duj(
function use_after_move(consuming Holder seed) -> Unit
  Holder moved = seed
  Holder again = seed
end
)duj"));

  const auto *owned = function(ownedMove, "owned_move");
  const auto *borrowed = function(borrowedMove, "borrowed_move");
  const auto *afterMove = function(useAfterMove, "use_after_move");

  const auto borrowedSeed =
      borrowed != nullptr && borrowed->normal.reachable()
          ? binding(*borrowed->normal.environment, borrowedMove.lexical, "seed")
          : std::optional<SourceBindingFlowFact>{};
  const auto borrowedDestination =
      borrowed != nullptr && borrowed->normal.reachable()
          ? binding(*borrowed->normal.environment, borrowedMove.lexical, "moved")
          : std::optional<SourceBindingFlowFact>{};

  bool borrowedFailureScheduledCleanup = false;
  if (borrowed != nullptr && borrowedDestination.has_value())
    for (const auto &action : borrowed->cleanup)
      borrowedFailureScheduledCleanup =
          borrowedFailureScheduledCleanup ||
          action.binding == borrowedDestination->core.binding;

  return expect(ownedReady && borrowedReady && useAfterReady) &&
         expect(owned != nullptr && owned->diagnostics.empty()) &&
         expect(borrowed != nullptr && borrowed->diagnostics.size() == 1 &&
                borrowed->diagnostics.front().kind ==
                    SourceControlFlowDiagnosticKind::
                        AssignmentTransferUnavailable &&
                borrowed->diagnostics.front().message ==
                    "Move initializer requires uniform owned authority") &&
         expect(borrowedSeed.has_value() &&
                borrowedDestination.has_value()) &&
         expect(borrowedSeed->core.init == InitState::Initialized &&
                borrowedSeed->ownership == SourceOwnershipFlowState::Borrowed &&
                !borrowedSeed->absentCauses.contains(
                    SourceAbsentCause::MovedFrom)) &&
         expect(borrowedDestination->core.init == InitState::Uninitialized &&
                borrowedDestination->absentCauses.contains(
                    SourceAbsentCause::NeverInitialized)) &&
         expect(!borrowedFailureScheduledCleanup) &&
         expect(afterMove != nullptr &&
                hasDiagnostic(*afterMove,
                              SourceControlFlowDiagnosticKind::UseAfterMove));
}

[[nodiscard]] bool conditionAndIterableCasesHold() {
  constexpr std::string_view source = R"duj(
function diverging_condition() -> Int64
  if panic()
    1
  else
    2
  end
end
function unavailable_condition(Bool x) -> Int64
  if unknown_effect(x)
    1
  else
    2
  end
end
function iterable_before_binder(Int64 xs) -> Unit
  for x in xs
    touch(x)
  end
end
function unavailable_iterable(VectorFloat64 xs) -> Unit
  for x in xs
    touch(x)
  end
end
function condition_transfer() -> Unit
  v = make_vector()
  while consume_condition(consuming v)
    v = make_vector()
  end
end
function iterable_transfer() -> Unit
  v = make_vector()
  for x in consume_iterable(consuming v)
    touch(x)
  end
end
)duj";
  const auto analysis = analyze(source);
  const auto *divergence = function(analysis, "diverging_condition");
  const auto *unavailable = function(analysis, "unavailable_condition");
  const auto *iterable = function(analysis, "iterable_before_binder");
  const auto *unavailableIterable = function(analysis, "unavailable_iterable");
  const auto *conditionTransfer = function(analysis, "condition_transfer");
  const auto *iterableTransfer = function(analysis, "iterable_transfer");
  const auto conditionV =
      conditionTransfer == nullptr || !conditionTransfer->normal.reachable()
          ? std::optional<SourceBindingFlowFact>{}
          : binding(*conditionTransfer->normal.environment, analysis.lexical,
                    "v");
  const auto iterableV =
      iterableTransfer == nullptr || !iterableTransfer->normal.reachable()
          ? std::optional<SourceBindingFlowFact>{}
          : binding(*iterableTransfer->normal.environment, analysis.lexical,
                    "v");
  return expect(divergence != nullptr && unavailable != nullptr &&
                iterable != nullptr && unavailableIterable != nullptr &&
                conditionTransfer != nullptr && iterableTransfer != nullptr) &&
         expect(!divergence->normal.reachable() &&
                !divergence->abrupt.empty() &&
                divergence->abrupt.front().kind ==
                    SourceAbruptFlowKind::Divergence) &&
         expect(hasDiagnostic(
             *unavailable,
             SourceControlFlowDiagnosticKind::ExpressionEffectUnavailable)) &&
         expect(iterable->loops.size() == 1) &&
         expect(hasDiagnostic(
             *unavailableIterable,
             SourceControlFlowDiagnosticKind::IterableEffectUnavailable)) &&
         expect(
             conditionV.has_value() &&
             conditionV->core.init == InitState::Uninitialized &&
             conditionV->absentCauses.contains(SourceAbsentCause::MovedFrom)) &&
         expect(iterableV.has_value() &&
                iterableV->core.init == InitState::Uninitialized &&
                iterableV->absentCauses.contains(SourceAbsentCause::MovedFrom));
}

[[nodiscard]] bool quantityCasesHold() {
  constexpr std::string_view names[] = {"x", R"(\\psi)", R"(\\Sigma)",
                                        R"(\\pi)", R"(\\hbar)"};
  for (const auto name : names) {
    const auto source = std::string{"function q(Bool flag) -> Int64\n  Int64 "} +
                        std::string{name} + "\n  if flag\n    " +
                        std::string{name} + " = 1\n  else\n    " +
                        std::string{name} + " = 2\n  end\n  touch(" +
                        std::string{name} + ")\nend\n";
    const auto analysis = analyze(source);
    const auto *result = function(analysis, "q");
    ++quantityCases;
    if (!expect(analysis.syntax.complete() && result != nullptr) ||
        !expect(result->diagnostics.empty()))
      return false;
  }
  return true;
}

[[nodiscard]] bool generatedCasesHold() {
  for (std::size_t mask = 0; mask < 256; ++mask) {
    const bool thenAssign = (mask & 1) != 0;
    const bool elseAssign = (mask & 2) != 0;
    const bool missingElse = (mask & 4) != 0;
    const bool vector = (mask & 8) != 0;
    std::string source = "function generated(Bool flag) -> Unit\n  ";
    source += vector ? "VectorFloat64 x\n" : "Int64 x\n";
    source += "  if flag\n";
    if (thenAssign)
      source += vector ? "    x = make_vector()\n" : "    x = 1\n";
    else
      source += "    ()\n";
    if (!missingElse) {
      source += "  else\n";
      if (elseAssign)
        source += vector ? "    x = make_vector()\n" : "    x = 2\n";
      else
        source += "    ()\n";
    }
    source += "  end\n  discard " + std::to_string(mask) + "\nend\n";
    const auto analysis = analyze(source);
    const auto *result = function(analysis, "generated");
    ++generatedBranchCases;
    if (!expect(analysis.syntax.complete() && result != nullptr) ||
        !expect(result->valueInstanceAllocations == 0))
      return false;
  }
  for (std::size_t mask = 0; mask < 160; ++mask) {
    const bool initialize = (mask & 1) != 0;
    const bool useContinue = (mask & 2) != 0;
    const bool useBreak = (mask & 4) != 0;
    std::string source =
        "function generated_loop(Bool cond) -> Unit\n  Int64 x\n  while cond\n";
    if (initialize)
      source += "    x = 1\n";
    if (useContinue)
      source += "    continue\n";
    if (useBreak)
      source += "    break\n";
    source += "  end\n  discard " + std::to_string(mask) + "\nend\n";
    const auto analysis = analyze(source);
    const auto *result = function(analysis, "generated_loop");
    ++generatedLoopCases;
    ++fixedPointCertificates;
    if (!expect(analysis.syntax.complete() && result != nullptr) ||
        !expect(result->loops.size() == 1 &&
                result->loops.front().iterations <=
                    result->loops.front().iterationBudget))
      return false;
  }
  return true;
}

[[nodiscard]] bool gateGClassificationPossibilityCasesHold() {
  const SourceSpan compactSpan{{9000, 90, 1}, {9010, 90, 11}};
  SourceBindingFlowFact compactFact{
      DataflowBindingFact{BindingId{9000}, MvmTypeKind::Rational,
                          InitState::MaybeInitialized,
                          IdentityState::unknown(),
                          DeclaredExactClassDomain{},
                          ExactClassPossibilities::Both},
      SourceAbsentCauseSummary{
          static_cast<std::uint8_t>(SourceAbsentCause::NeverInitialized),
          compactSpan, std::nullopt},
      compactSpan, SourceOwnershipFlowState::Owned,
      IdentityState::unknown(), CallCapabilityValidity::Valid};
  SourceFlowEnvironment compactEnvironment({compactFact});
  const auto materialized = compactEnvironment.bindings();
  if (!expect(materialized.size() == 1) ||
      !expect(materialized.front() == compactFact))
    return false;
  compactFact.core.init = InitState::Initialized;
  compactFact.core.exactClassPossibilities =
      ExactClassPossibilities::Rational;
  compactFact.absentCauses = {};
  compactEnvironment.set(compactFact);
  const auto rematerialized = compactEnvironment.find(BindingId{9000});
  if (!expect(rematerialized.has_value()) ||
      !expect(*rematerialized == compactFact) ||
      !expect(rematerialized->core.declaredDomain.has_value()))
    return false;

  constexpr std::string_view source = R"duj(
function bare_state() -> Unit
  Rational ? Irrational x_u
  ()
end
function rational_state() -> Unit
  Rational ? Irrational x_q = sqrt(4)
  ()
end
function irrational_state() -> Unit
  Rational ? Irrational x_i
  x_i = sqrt(2)
  ()
end
function fork_state() -> Unit
  Rational ? Irrational x_fork
  x_fork = sqrt(2) * sqrt(2)
  ()
end
function joined_state(Bool flag) -> Unit
  Rational ? Irrational x_join
  if flag
    x_join = sqrt(4)
  else
    x_join = sqrt(2)
  end
  ()
end
function maybe_state(Bool flag) -> Unit
  Rational ? Irrational x_maybe
  if flag
    x_maybe = sqrt(4)
  end
  ()
end
function copy_state() -> Unit
  Rational ? Irrational x_source
  Rational ? Irrational x_copy
  x_source = sqrt(2)
  x_copy = x_source
  ()
end
)duj";
  const auto analysis = analyze(source);
  if (!expect(analysis.syntax.complete()))
    return false;
  const struct {
    std::string_view functionName;
    std::string_view bindingName;
    InitState init;
    ExactClassPossibilities possibilities;
  } cases[] = {
      {"bare_state", "x_u", InitState::Uninitialized,
       ExactClassPossibilities::None},
      {"rational_state", "x_q", InitState::Initialized,
       ExactClassPossibilities::Rational},
      {"irrational_state", "x_i", InitState::Initialized,
       ExactClassPossibilities::Irrational},
      {"fork_state", "x_fork", InitState::Initialized,
       ExactClassPossibilities::Both},
      {"joined_state", "x_join", InitState::Initialized,
       ExactClassPossibilities::Both},
      {"maybe_state", "x_maybe", InitState::MaybeInitialized,
       ExactClassPossibilities::Rational},
      {"copy_state", "x_source", InitState::Initialized,
       ExactClassPossibilities::Irrational},
      {"copy_state", "x_copy", InitState::Initialized,
       ExactClassPossibilities::Irrational},
  };
  for (const auto &test : cases) {
    const auto *result = function(analysis, test.functionName);
    if (!expect(result != nullptr) ||
        !expect(result->completeness == SourceFlowCompleteness::Complete) ||
        !expect(result->normal.reachable()))
      return false;
    const auto fact = binding(*result->normal.environment, analysis.lexical,
                              test.bindingName);
    if (!expect(fact.has_value()) ||
        !expect(fact->core.declaredDomain.has_value()) ||
        !expect(fact->core.init == test.init) ||
        !expect(fact->core.exactClassPossibilities == test.possibilities) ||
        !expect(isDataflowBindingFactWellFormed(fact->core)))
      return false;
  }
  return true;
}

[[nodiscard]] bool gateGDirectIfNarrowingCasesHold() {
  constexpr std::string_view source = R"duj(
function narrow_qi() -> Unit
  Rational ? Irrational g3_qi
  g3_qi = sqrt(2) * sqrt(2)
  if g3_qi.istype(Rational)
    g3_qi.type()
  else
    g3_qi.type()
  end
  ()
end
function narrow_uqi(Bool first, Bool second) -> Unit
  Rational ? Irrational g3_uqi
  if first
    g3_uqi = sqrt(4)
  end
  if second
    g3_uqi = sqrt(2)
  end
  if g3_uqi.istype(Rational)
    g3_uqi.type()
  else
    g3_uqi.type()
  end
  ()
end
function narrow_unclarified(Bool first, Bool second) -> Unit
  Rational ? Irrational g3_u
  if first
    g3_u = sqrt(4)
  end
  if second
    g3_u = sqrt(2)
  end
  if g3_u.istype(Unclarified)
    g3_u.type()
  else
    g3_u.type()
  end
  ()
end
function narrow_open(Bool flag) -> Unit
  Rational ? Irrational g3_open
  if flag
    g3_open = sqrt(4)
  end
  if g3_open.istype(Unclarified<>)
    g3_open.type()
  else
    g3_open.type()
  end
  ()
end
function narrow_exact_reverse(Bool flag) -> Unit
  Rational ? Irrational g3_exact
  if flag
    g3_exact = sqrt(2)
  end
  if g3_exact.istype(Unclarified<Irrational, Rational>)
    g3_exact.type()
  else
    g3_exact.type()
  end
  ()
end
function impossible_edge() -> Unit
  Rational ? Irrational g3_impossible = sqrt(4)
  if g3_impossible.istype(Irrational)
    g3_impossible.type()
  else
    g3_impossible.type()
  end
  ()
end
function no_bool_provenance() -> Unit
  Rational ? Irrational g3_bool
  g3_bool = sqrt(2) * sqrt(2)
  Bool remembered = g3_bool.istype(Rational)
  if remembered
    g3_bool.type()
  else
    g3_bool.type()
  end
  ()
end
)duj";
  const auto analysis = analyze(source);
  if (!expect(analysis.syntax.complete()))
    return false;

  const auto verify = [&](std::string_view functionName,
                          std::string_view bindingName,
                          std::span<const ClassificationTypestate> expected,
                          std::size_t missingPrefix = 0) {
    const auto *syntax = syntaxFunction(analysis, functionName);
    const auto *flow = function(analysis, functionName);
    const auto id = bindingId(analysis.lexical, bindingName);
    if (!expect(syntax != nullptr) || !expect(flow != nullptr) ||
        !expect(id.has_value()) || !expect(flow->diagnostics.empty()))
      return false;
    std::vector<const SourceSyntaxNode *> observations;
    collectSyntaxNodes(*syntax, SourceSyntaxKind::TypeObservation,
                       observations);
    if (!expect(observations.size() == expected.size() + missingPrefix))
      return false;
    for (std::size_t index = 0; index < observations.size(); ++index) {
      const auto *point = flow->findFlowPoint(
          observations[index]->span, SourceSyntaxKind::TypeObservation);
      if (index < missingPrefix) {
        if (!expect(point == nullptr))
          return false;
        continue;
      }
      if (!expect(point != nullptr))
        return false;
      const auto fact = flow->findBefore(*point, *id);
      const auto wanted = expected[index - missingPrefix];
      if (!expect(fact.has_value()) ||
          !expect(fact->core.init == wanted.init) ||
          !expect(fact->core.exactClassPossibilities == wanted.active) ||
          !expect(fact->core.declaredDomain.has_value()))
        return false;
    }
    return true;
  };

  constexpr ClassificationTypestate qi[] = {
      {InitState::Initialized, ExactClassPossibilities::Rational},
      {InitState::Initialized, ExactClassPossibilities::Irrational}};
  constexpr ClassificationTypestate q_ui[] = {
      {InitState::Initialized, ExactClassPossibilities::Rational},
      {InitState::MaybeInitialized, ExactClassPossibilities::Irrational}};
  constexpr ClassificationTypestate u_qi[] = {
      {InitState::Uninitialized, ExactClassPossibilities::None},
      {InitState::Initialized, ExactClassPossibilities::Both}};
  constexpr ClassificationTypestate u_q[] = {
      {InitState::Uninitialized, ExactClassPossibilities::None},
      {InitState::Initialized, ExactClassPossibilities::Rational}};
  constexpr ClassificationTypestate u_i[] = {
      {InitState::Uninitialized, ExactClassPossibilities::None},
      {InitState::Initialized, ExactClassPossibilities::Irrational}};
  constexpr ClassificationTypestate both[] = {
      {InitState::Initialized, ExactClassPossibilities::Both},
      {InitState::Initialized, ExactClassPossibilities::Both}};
  constexpr ClassificationTypestate onlyQ[] = {
      {InitState::Initialized, ExactClassPossibilities::Rational}};

  return verify("narrow_qi", "g3_qi", qi) &&
         verify("narrow_uqi", "g3_uqi", q_ui) &&
         verify("narrow_unclarified", "g3_u", u_qi) &&
         verify("narrow_open", "g3_open", u_q) &&
         verify("narrow_exact_reverse", "g3_exact", u_i) &&
         verify("impossible_edge", "g3_impossible", onlyQ, 1) &&
         verify("no_bool_provenance", "g3_bool", both);
}

[[nodiscard]] bool gateGResidualBranchNarrowingCasesHold() {
  constexpr std::string_view source = R"duj(
function elseif_uqi(Bool first, Bool second) -> Unit
  Rational ? Irrational g4_uqi
  if first
    g4_uqi = sqrt(4)
  end
  if second
    g4_uqi = sqrt(2)
  end
  if g4_uqi.istype(Rational)
    g4_uqi.type()
  elseif g4_uqi.istype(Irrational)
    g4_uqi.type()
  else
    g4_uqi.type()
  end
  ()
end
function elseif_qi() -> Unit
  Rational ? Irrational g4_qi
  g4_qi = sqrt(2) * sqrt(2)
  if g4_qi.istype(Rational)
    g4_qi.type()
  elseif g4_qi.istype(Irrational)
    g4_qi.type()
  else
    g4_qi.type()
  end
  ()
end
function nested_residual(Bool first, Bool second) -> Unit
  Rational ? Irrational g4_nested
  if first
    g4_nested = sqrt(4)
  end
  if second
    g4_nested = sqrt(2)
  end
  if g4_nested.istype(Rational)
    if g4_nested.istype(Irrational)
      g4_nested.type()
    else
      g4_nested.type()
    end
  else
    g4_nested.type()
  end
  ()
end
function return_pruned(Bool first, Bool second) -> Unit
  Rational ? Irrational g4_return
  if first
    g4_return = sqrt(4)
  end
  if second
    g4_return = sqrt(2)
  end
  if g4_return.istype(Unclarified)
    return
  end
  g4_return.type()
  ()
end
)duj";
  const auto analysis = analyze(source);
  if (!expect(analysis.syntax.complete()))
    return false;

  using Expected = std::optional<ClassificationTypestate>;
  const auto verify = [&](std::string_view functionName,
                          std::string_view bindingName,
                          std::span<const Expected> expected) {
    const auto *syntax = syntaxFunction(analysis, functionName);
    const auto *flow = function(analysis, functionName);
    const auto id = bindingId(analysis.lexical, bindingName);
    if (!expect(syntax != nullptr) || !expect(flow != nullptr) ||
        !expect(id.has_value()) || !expect(flow->diagnostics.empty()))
      return false;
    std::vector<const SourceSyntaxNode *> observations;
    collectSyntaxNodes(*syntax, SourceSyntaxKind::TypeObservation,
                       observations);
    if (!expect(observations.size() == expected.size()))
      return false;
    for (std::size_t index = 0; index < observations.size(); ++index) {
      const auto *point = flow->findFlowPoint(
          observations[index]->span, SourceSyntaxKind::TypeObservation);
      if (!expected[index].has_value()) {
        if (!expect(point == nullptr))
          return false;
        continue;
      }
      if (!expect(point != nullptr))
        return false;
      const auto fact = flow->findBefore(*point, *id);
      if (!expect(fact.has_value()) ||
          !expect(fact->core.init == expected[index]->init) ||
          !expect(fact->core.exactClassPossibilities ==
                  expected[index]->active))
        return false;
    }
    return true;
  };

  constexpr Expected uqi[] = {
      ClassificationTypestate{InitState::Initialized,
                              ExactClassPossibilities::Rational},
      ClassificationTypestate{InitState::Initialized,
                              ExactClassPossibilities::Irrational},
      ClassificationTypestate{InitState::Uninitialized,
                              ExactClassPossibilities::None}};
  constexpr Expected qi[] = {
      ClassificationTypestate{InitState::Initialized,
                              ExactClassPossibilities::Rational},
      ClassificationTypestate{InitState::Initialized,
                              ExactClassPossibilities::Irrational},
      std::nullopt};
  constexpr Expected nested[] = {
      std::nullopt,
      ClassificationTypestate{InitState::Initialized,
                              ExactClassPossibilities::Rational},
      ClassificationTypestate{InitState::MaybeInitialized,
                              ExactClassPossibilities::Irrational}};
  constexpr Expected afterReturn[] = {
      ClassificationTypestate{InitState::Initialized,
                              ExactClassPossibilities::Both}};
  return verify("elseif_uqi", "g4_uqi", uqi) &&
         verify("elseif_qi", "g4_qi", qi) &&
         verify("nested_residual", "g4_nested", nested) &&
         verify("return_pruned", "g4_return", afterReturn);
}

[[nodiscard]] bool gateGNarrowedReadAndAssignmentCasesHold() {
  constexpr std::string_view source = R"duj(
function assignment_matrix() -> Unit
  Rational ? Irrational g5_qq = sqrt(4)
  g5_qq = sqrt(9)
  Rational ? Irrational g5_qi = sqrt(4)
  g5_qi = sqrt(2)
  Rational ? Irrational g5_ii = sqrt(2)
  g5_ii = sqrt(3)
  Rational ? Irrational g5_iq = sqrt(2)
  g5_iq = sqrt(4)
  ()
end
function copy_independence() -> Unit
  Rational ? Irrational g5_source = sqrt(4)
  Rational ? Irrational g5_copy
  g5_copy = g5_source
  g5_source = sqrt(2)
  ()
end
function stale_guard_killed() -> Unit
  Rational ? Irrational g5_stale
  g5_stale = sqrt(2) * sqrt(2)
  if g5_stale.istype(Rational)
    g5_stale = sqrt(2)
  end
  g5_stale.type()
  ()
end
function failed_rhs_preserves() -> Unit
  Rational ? Irrational g5_failed = sqrt(4)
  g5_failed = unavailable_rhs()
  g5_failed.type()
  ()
end
function narrowed_consumers() -> Unit
  Rational ? Irrational g5_read
  g5_read = sqrt(2) * sqrt(2)
  if g5_read.istype(Rational)
    Rational g5_r = g5_read
  else
    Irrational g5_i = g5_read
  end
  ()
end
)duj";
  const auto analysis = analyze(source);
  if (!expect(analysis.syntax.complete()))
    return false;
  const struct {
    std::string_view functionName;
    std::string_view bindingName;
    ExactClassPossibilities expected;
  } finals[] = {
      {"assignment_matrix", "g5_qq", ExactClassPossibilities::Rational},
      {"assignment_matrix", "g5_qi", ExactClassPossibilities::Irrational},
      {"assignment_matrix", "g5_ii", ExactClassPossibilities::Irrational},
      {"assignment_matrix", "g5_iq", ExactClassPossibilities::Rational},
      {"copy_independence", "g5_source",
       ExactClassPossibilities::Irrational},
      {"copy_independence", "g5_copy",
       ExactClassPossibilities::Rational},
      {"stale_guard_killed", "g5_stale",
       ExactClassPossibilities::Irrational},
      {"failed_rhs_preserves", "g5_failed",
       ExactClassPossibilities::Rational},
  };
  for (const auto &test : finals) {
    const auto *result = function(analysis, test.functionName);
    if (!expect(result != nullptr) || !expect(result->normal.reachable()))
      return false;
    const auto fact = binding(*result->normal.environment, analysis.lexical,
                              test.bindingName);
    if (!expect(fact.has_value()) ||
        !expect(fact->core.init == InitState::Initialized) ||
        !expect(fact->core.exactClassPossibilities == test.expected) ||
        !expect(fact->core.declaredDomain.has_value()))
      return false;
  }
  const auto *consumers = function(analysis, "narrowed_consumers");
  if (!expect(consumers != nullptr) ||
      !expect(consumers->completeness == SourceFlowCompleteness::Complete) ||
      !expect(consumers->diagnostics.empty()))
    return false;
  const auto *failed = function(analysis, "failed_rhs_preserves");
  const auto *failedSyntax = syntaxFunction(analysis, "failed_rhs_preserves");
  const auto failedId = bindingId(analysis.lexical, "g5_failed");
  if (!expect(failed != nullptr) || !expect(failedSyntax != nullptr) ||
      !expect(failedId.has_value()) ||
      !expect(failed->completeness == SourceFlowCompleteness::Invalid) ||
      !expect(!failed->diagnostics.empty()))
    return false;
  std::vector<const SourceSyntaxNode *> assignments;
  collectSyntaxNodes(*failedSyntax, SourceSyntaxKind::Assignment, assignments);
  if (!expect(assignments.size() == 1))
    return false;
  const auto *point = failed->findFlowPoint(assignments.front()->span,
                                            SourceSyntaxKind::Assignment);
  if (!expect(point != nullptr))
    return false;
  const auto before = failed->findBefore(*point, *failedId);
  const auto after = failed->findAfter(*point, *failedId);
  return expect(before.has_value()) && expect(after.has_value()) &&
         expect(*before == *after) &&
         expect(before->core.exactClassPossibilities ==
                ExactClassPossibilities::Rational);
}

[[nodiscard]] bool gateGLoopNarrowingCasesHold() {
  constexpr std::string_view source = R"duj(
function loop_assignment() -> Unit
  Rational ? Irrational g6_assign = sqrt(4)
  g6_assign.type()
  while g6_assign.istype(Rational)
    g6_assign.type()
    g6_assign = sqrt(2)
    g6_assign.type()
  end
  g6_assign.type()
  Irrational g6_assign_read = g6_assign
end
function loop_continue() -> Unit
  Rational ? Irrational g6_continue = sqrt(4)
  while g6_continue.istype(Rational)
    g6_continue.type()
    g6_continue = sqrt(2)
    continue
  end
  g6_continue.type()
  Irrational g6_continue_read = g6_continue
end
function loop_break() -> Unit
  Rational ? Irrational g6_break = sqrt(4)
  while g6_break.istype(Rational)
    g6_break.type()
    break
  end
  g6_break.type()
  Rational g6_break_read = g6_break
end
function loop_break_join(Bool stop) -> Unit
  Rational ? Irrational g6_join
  g6_join = sqrt(2) * sqrt(2)
  while g6_join.istype(Rational)
    g6_join.type()
    if stop
      break
    end
    g6_join = sqrt(2)
  end
  g6_join.type()
end
function loop_nested() -> Unit
  Rational ? Irrational g6_outer = sqrt(4)
  while g6_outer.istype(Rational)
    Rational ? Irrational g6_inner = sqrt(4)
    while g6_inner.istype(Rational)
      g6_inner.type()
      g6_inner = sqrt(2)
    end
    g6_inner.type()
    g6_outer = sqrt(2)
  end
  g6_outer.type()
  Irrational g6_outer_read = g6_outer
end
function loop_return() -> Unit
  Rational ? Irrational g6_return
  g6_return = sqrt(2) * sqrt(2)
  while g6_return.istype(Rational)
    g6_return.type()
    return
  end
  g6_return.type()
  Irrational g6_return_read = g6_return
end
function loop_reentry() -> Unit
  Int64 g6_iteration = 0
  while g6_iteration < 2
    Rational ? Irrational g6_local
    g6_local.type()
    g6_local = sqrt(4)
    g6_local.type()
    g6_iteration++
  end
end
)duj";
  const auto analysis = analyze(source);
  if (!expect(analysis.syntax.complete()))
    return false;

  using Expected = ClassificationTypestate;
  const auto verify = [&](std::string_view functionName,
                          std::string_view bindingName,
                          std::span<const Expected> expected,
                          std::optional<Expected> expectedHead) {
    const auto *syntax = syntaxFunction(analysis, functionName);
    const auto *flow = function(analysis, functionName);
    const auto id = bindingId(analysis.lexical, bindingName);
    if (!expect(syntax != nullptr) || !expect(flow != nullptr) ||
        !expect(id.has_value()) || !expect(flow->diagnostics.empty()) ||
        !expect(!flow->loops.empty()))
      return false;
    std::vector<const SourceSyntaxNode *> observations;
    collectSyntaxNodes(*syntax, SourceSyntaxKind::TypeObservation,
                       observations);
    std::size_t matched = 0;
    for (const auto *observation : observations) {
      const auto *point = flow->findFlowPoint(
          observation->span, SourceSyntaxKind::TypeObservation);
      if (!expect(point != nullptr))
        return false;
      const auto fact = flow->findBefore(*point, *id);
      if (!fact.has_value())
        continue;
      if (!expect(matched < expected.size()) ||
          !expect(fact->core.init == expected[matched].init) ||
          !expect(fact->core.exactClassPossibilities ==
                  expected[matched].active))
        return false;
      ++matched;
    }
    if (!expect(matched == expected.size()))
      return false;
    if (expectedHead.has_value()) {
      const auto head = binding(flow->loops.front().head, analysis.lexical,
                                bindingName);
      if (!expect(head.has_value()) ||
          !expect(head->core.init == expectedHead->init) ||
          !expect(head->core.exactClassPossibilities ==
                  expectedHead->active))
        return false;
    }
    for (const auto &loop : flow->loops) {
      ++fixedPointCertificates;
      if (!expect(loop.iterations > 0 &&
                  loop.iterations <= loop.iterationBudget))
        return false;
    }
    return true;
  };

  constexpr Expected assignment[] = {
      {InitState::Initialized, ExactClassPossibilities::Rational},
      {InitState::Initialized, ExactClassPossibilities::Rational},
      {InitState::Initialized, ExactClassPossibilities::Irrational},
      {InitState::Initialized, ExactClassPossibilities::Irrational}};
  constexpr Expected continued[] = {
      {InitState::Initialized, ExactClassPossibilities::Rational},
      {InitState::Initialized, ExactClassPossibilities::Irrational}};
  constexpr Expected broken[] = {
      {InitState::Initialized, ExactClassPossibilities::Rational},
      {InitState::Initialized, ExactClassPossibilities::Rational}};
  constexpr Expected breakJoin[] = {
      {InitState::Initialized, ExactClassPossibilities::Rational},
      {InitState::Initialized, ExactClassPossibilities::Both}};
  constexpr Expected inner[] = {
      {InitState::Initialized, ExactClassPossibilities::Rational},
      {InitState::Initialized, ExactClassPossibilities::Irrational}};
  constexpr Expected outer[] = {
      {InitState::Initialized, ExactClassPossibilities::Rational},
      {InitState::Initialized, ExactClassPossibilities::Rational},
      {InitState::Initialized, ExactClassPossibilities::Irrational}};
  constexpr Expected returned[] = {
      {InitState::Initialized, ExactClassPossibilities::Rational},
      {InitState::Initialized, ExactClassPossibilities::Irrational}};
  constexpr Expected reentry[] = {
      {InitState::Uninitialized, ExactClassPossibilities::None},
      {InitState::Initialized, ExactClassPossibilities::Rational}};
  return verify("loop_assignment", "g6_assign", assignment,
                Expected{InitState::Initialized,
                         ExactClassPossibilities::Both}) &&
         verify("loop_continue", "g6_continue", continued,
                Expected{InitState::Initialized,
                         ExactClassPossibilities::Both}) &&
         verify("loop_break", "g6_break", broken,
                Expected{InitState::Initialized,
                         ExactClassPossibilities::Rational}) &&
         verify("loop_break_join", "g6_join", breakJoin,
                Expected{InitState::Initialized,
                         ExactClassPossibilities::Both}) &&
         verify("loop_nested", "g6_inner", inner, std::nullopt) &&
         verify("loop_nested", "g6_outer", outer,
                Expected{InitState::Initialized,
                         ExactClassPossibilities::Both}) &&
         verify("loop_return", "g6_return", returned,
                Expected{InitState::Initialized,
                         ExactClassPossibilities::Both}) &&
         verify("loop_reentry", "g6_local", reentry, std::nullopt);
}

[[nodiscard]] bool largeStressHolds(double &elapsedMs, std::size_t &sourceBytes,
                                    std::size_t &maximumLoopIterations) {
  std::string source = "function stress(Bool flag, Bool cond) -> Int64\n  x = 0\n";
  constexpr std::size_t constructs = 400;
  for (std::size_t index = 0; index < constructs; ++index) {
    source += "  if flag\n    x = 1\n  else\n    x = 2\n  end\n";
    if (index % 20 == 0)
      source += "  while cond\n    x = 3\n    break\n  end\n";
  }
  source += "  x\nend\n";
  sourceBytes = source.size();
  const auto start = std::chrono::steady_clock::now();
  const auto first = analyze(source);
  const auto second = analyze(source);
  elapsedMs = std::chrono::duration<double, std::milli>(
                  std::chrono::steady_clock::now() - start)
                  .count();
  const auto *lhs = function(first, "stress");
  const auto *rhs = function(second, "stress");
  if (lhs != nullptr)
    for (const auto &loop : lhs->loops)
      maximumLoopIterations = std::max(maximumLoopIterations, loop.iterations);
  return expect(lhs != nullptr && rhs != nullptr) &&
         expect(lhs->normal.environment == rhs->normal.environment) &&
         expect(lhs->diagnostics.size() == rhs->diagnostics.size()) &&
         expect(lhs->valueInstanceAllocations == 0 &&
                rhs->valueInstanceAllocations == 0);
}

} // namespace

int main() {
  double largeMs = 0.0;
  std::size_t largeSourceBytes = 0;
  std::size_t largeMaximumLoopIterations = 0;
  if (!sourceEnvironmentLawsHold() || !resultArenaLifetimeLawsHold() ||
      !validationCertificateLawsHold() ||
      !nominalAuthorityLifetimeLawsHold() ||
      !flowPointLookupLawsHold() ||
      !cleanupGuardLawsHold() ||
      !fixtureCasesHold() || !branchCasesHold() ||
      !postJoinAndCleanupCasesHold() || !loopCasesHold() ||
      !nominalLoopContextCasesHold() ||
      !cleanupBearingNominalLoopCasesHold() ||
      !nominalDeclarationInitializerAuthorityCasesHold() ||
      !conditionAndIterableCasesHold() || !quantityCasesHold() ||
      !gateGClassificationPossibilityCasesHold() ||
      !gateGDirectIfNarrowingCasesHold() ||
      !gateGResidualBranchNarrowingCasesHold() ||
      !gateGNarrowedReadAndAssignmentCasesHold() ||
      !gateGLoopNarrowingCasesHold() ||
      !generatedCasesHold() ||
      !largeStressHolds(largeMs, largeSourceBytes, largeMaximumLoopIterations) ||
      !projectionModeLawsHold() || !executionModeCountersHold())
    return 1;
  std::cout << "SOURCE_CONTROL_FLOW_ANALYSIS_TESTS_PASS assertions="
            << assertions << " fixtures=" << fixtureCases
            << " generated_branch_cases=" << generatedBranchCases
            << " generated_loop_cases=" << generatedLoopCases
            << " fixed_point_certificates=" << fixedPointCertificates
            << " join_law_certificates=" << joinLawCertificates
            << " quantity_cases=" << quantityCases
            << " cleanup_cases=" << cleanupCases
            << " cleanup_guard_certificates=" << cleanupGuardCertificates
            << " post_join_operation_cases=" << postJoinCases
            << " large_constructs=400 large_source_bytes=" << largeSourceBytes
            << " large_max_fixed_point_iterations="
            << largeMaximumLoopIterations << " large_two_pass_ms=" << largeMs
            << "\n";
  return 0;
}
