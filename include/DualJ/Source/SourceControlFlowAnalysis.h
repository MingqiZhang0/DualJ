#ifndef DUALJ_SOURCE_SOURCECONTROLFLOWANALYSIS_H
#define DUALJ_SOURCE_SOURCECONTROLFLOWANALYSIS_H

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "DualJ/Semantics/DataflowState.h"
#include "DualJ/Source/CallableInvocation.h"
#include "DualJ/Source/SourceLexicalResolution.h"
#include "DualJ/Source/SourceSyntax.h"

namespace dualj::source {

struct SourceLoopTargetIdTag;
using SourceLoopTargetId = semantics::StrongId<SourceLoopTargetIdTag>;

enum class SourceFlowValueTypeKind : std::uint8_t { Unit, Mvm };

struct SourceFlowValueType {
  SourceFlowValueTypeKind kind;
  std::optional<semantics::SemanticType> mvmType;

  [[nodiscard]] static constexpr SourceFlowValueType unit() {
    return {SourceFlowValueTypeKind::Unit, std::nullopt};
  }
  [[nodiscard]] static constexpr SourceFlowValueType
  mvm(semantics::SemanticType type) {
    return {SourceFlowValueTypeKind::Mvm, type};
  }

  friend constexpr bool operator==(SourceFlowValueType,
                                   SourceFlowValueType) = default;
};

enum class SourceFlowIterationResolutionKind : std::uint8_t {
  KnownFreshOwnedElement,
  Unknown,
  Unsupported,
  Invalid,
};

struct SourceFlowIterationResolution {
  SourceFlowIterationResolutionKind kind =
      SourceFlowIterationResolutionKind::Unknown;
  std::optional<semantics::SemanticType> elementType;
};

// This interface is deliberately effect-oriented. A call/iterator not proved
// by the embedding authority is unavailable; the analysis never assumes it is
// flow-neutral.
class SourceControlFlowAuthority : public CanonicalCallableAuthority {
public:
  virtual ~SourceControlFlowAuthority() = default;

  [[nodiscard]] virtual SourceFlowIterationResolution
  resolveIteration(SourceFlowValueType iterable, SourceSpan span) const = 0;
};

enum class SourceAbsentCause : std::uint8_t {
  NeverInitialized = 1,
  MovedFrom = 2,
};

struct SourceAbsentCauseSummary {
  std::uint8_t bits = 0;
  std::optional<SourceSpan> neverInitializedWitness;
  std::optional<SourceSpan> movedFromWitness;

  [[nodiscard]] constexpr bool contains(SourceAbsentCause cause) const {
    return (bits & static_cast<std::uint8_t>(cause)) != 0;
  }

  friend constexpr bool operator==(const SourceAbsentCauseSummary &,
                                   const SourceAbsentCauseSummary &) = default;
};

// Ownership is an authority attachment, not a second permission lattice.
// It is needed only to keep cleanup/Move conservative when a parameter is
// conditionally rebound from caller-borrowed to locally owned.
enum class SourceOwnershipFlowState : std::uint8_t {
  NotApplicable,
  Borrowed,
  Owned,
  MaybeOwned,
};

struct SourceBindingFlowFact {
  semantics::DataflowBindingFact core;
  SourceAbsentCauseSummary absentCauses;
  SourceSpan declarationSpan;
  SourceOwnershipFlowState ownership = SourceOwnershipFlowState::NotApplicable;
  semantics::IdentityState lifetimeRoot = semantics::IdentityState::unknown();
  CallCapabilityValidity capabilityValidity = CallCapabilityValidity::Valid;

  friend constexpr bool operator==(const SourceBindingFlowFact &,
                                   const SourceBindingFlowFact &) = default;
};

struct SourceFlowEnvironment {
  // Canonical lexical declaration order. The core join remains
  // semantics::joinDataflowEnvironments; this wrapper owns bounded witnesses.
  std::vector<SourceBindingFlowFact> bindings;

  friend constexpr bool operator==(const SourceFlowEnvironment &,
                                   const SourceFlowEnvironment &) = default;
};

struct SourceNormalFlow {
  std::optional<SourceFlowEnvironment> environment;

  [[nodiscard]] static SourceNormalFlow noNormalFlow() { return {}; }
  [[nodiscard]] static SourceNormalFlow reachable(SourceFlowEnvironment env) {
    return {std::move(env)};
  }
  [[nodiscard]] bool reachable() const { return environment.has_value(); }
};

enum class SourceAbruptFlowKind : std::uint8_t {
  Return,
  Break,
  Continue,
  Divergence,
  StructuredPropagation,
};

struct SourceAbruptFlow {
  SourceAbruptFlowKind kind;
  std::optional<SourceLoopTargetId> loopTarget;
  SourceFlowEnvironment environment;
  SourceSpan span;
};

enum class SourceFlowCompleteness : std::uint8_t {
  Complete,
  Unavailable,
  Invalid,
  Incomplete,
};

enum class SourceControlFlowDiagnosticKind : std::uint8_t {
  UseOfUninitializedBinding,
  PossiblyUninitializedUse,
  UseAfterMove,
  PossiblyMovedUse,
  LoopCarriedMovedValue,
  AssignmentTypeMismatch,
  AssignmentTransferUnavailable,
  ExpressionEffectUnavailable,
  IterableEffectUnavailable,
  InvalidOperandType,
  UnknownCallable,
  CallArgumentMismatch,
  BreakOutsideLoop,
  ContinueOutsideLoop,
  EnvironmentDomainMismatch,
  EnvironmentTypeMismatch,
  MissingVisibleBinding,
  FixedPointInvariantFailure,
  OwnershipTransferUnavailable,
  LifetimeViolation,
  AliasConsumeConflict,
  UseAfterConsume,
  ResultRelationUnavailable,
  AnalysisIncomplete,
};

struct SourceControlFlowDiagnostic {
  SourceControlFlowDiagnosticKind kind;
  SourceSpan span;
  std::string message;
  std::optional<semantics::BindingId> binding;
};

enum class SourceCleanupFlowActionKind : std::uint8_t {
  RetireCurrent,
  TransferCurrent,
  DischargeCurrent,
  StageCurrentResult,
};

enum class SourceCleanupGuardKind : std::uint8_t {
  Always,
  CurrentValuePresent,
  OwnedCleanupResponsibilityPresent,
  CurrentValueAndOwnedCleanupResponsibilityPresent,
};

struct SourceCleanupRuntimeFacts {
  bool currentValuePresent;
  bool ownedCleanupResponsibilityPresent;
};

[[nodiscard]] constexpr bool
sourceCleanupGuardSatisfied(SourceCleanupGuardKind guard,
                            SourceCleanupRuntimeFacts facts) {
  switch (guard) {
  case SourceCleanupGuardKind::Always:
    return true;
  case SourceCleanupGuardKind::CurrentValuePresent:
    return facts.currentValuePresent;
  case SourceCleanupGuardKind::OwnedCleanupResponsibilityPresent:
    return facts.ownedCleanupResponsibilityPresent;
  case SourceCleanupGuardKind::CurrentValueAndOwnedCleanupResponsibilityPresent:
    return facts.currentValuePresent && facts.ownedCleanupResponsibilityPresent;
  }
  return false;
}

[[nodiscard]] std::optional<SourceCleanupGuardKind>
classifySourceOwnedCurrentCleanupGuard(const SourceBindingFlowFact &binding);

enum class SourceCleanupFlowEdgeKind : std::uint8_t {
  Normal,
  Return,
  Break,
  Continue,
  LoopBackedge,
  ScopeExit,
};

// A cleanup action names the runtime carrier by BindingId. It never names
// Choice/Unknown and never allocates a ValueInstanceId. Value presence and
// owned cleanup responsibility are independent runtime facts: an initialized
// borrowed parameter has a current value but no callee cleanup responsibility.
struct SourceCleanupFlowAction {
  SourceCleanupFlowActionKind action;
  SourceCleanupGuardKind guard;
  SourceCleanupFlowEdgeKind edge;
  semantics::BindingId binding;
  std::optional<semantics::BindingId> destination;
  std::optional<SourceLoopTargetId> loopTarget;
  SourceSpan span;
};

struct SourceFlowPoint {
  SourceSyntaxKind syntaxKind;
  SourceSpan span;
  SourceNormalFlow before;
  SourceNormalFlow after;
};

struct SourceLoopFixedPointRecord {
  SourceLoopTargetId target;
  SourceSpan span;
  SourceFlowEnvironment head;
  std::size_t iterations;
  std::size_t iterationBudget;
};

struct SourceControlFlowFunctionResult {
  LexicalCallableId callable{0};
  SourceSpan span;
  SourceNormalFlow normal;
  std::vector<SourceAbruptFlow> abrupt;
  std::vector<SourceFlowPoint> flowPoints;
  std::vector<SourceCleanupFlowAction> cleanup;
  std::vector<SourceLoopFixedPointRecord> loops;
  std::vector<SourceControlFlowDiagnostic> diagnostics;
  SourceFlowCompleteness completeness = SourceFlowCompleteness::Complete;
  std::size_t valueInstanceAllocations = 0;

  [[nodiscard]] const SourceFlowPoint *
  findFlowPoint(SourceSpan span, SourceSyntaxKind kind) const;
};

struct SourceControlFlowAnalysisResult {
  std::vector<SourceControlFlowFunctionResult> functions;

  [[nodiscard]] const SourceControlFlowFunctionResult *
  findFunction(LexicalCallableId callable) const;
};

[[nodiscard]] bool
isSourceFlowEnvironmentWellFormed(const SourceFlowEnvironment &environment);

[[nodiscard]] std::optional<SourceFlowEnvironment>
joinSourceFlowEnvironments(const SourceFlowEnvironment &lhs,
                           const SourceFlowEnvironment &rhs);

[[nodiscard]] SourceNormalFlow
joinSourceNormalFlows(const SourceNormalFlow &lhs, const SourceNormalFlow &rhs);

[[nodiscard]] SourceControlFlowAnalysisResult
analyzeSourceControlFlow(const SourceParseResult &syntax,
                         const SourceLexicalResolutionResult &lexical,
                         const SourceControlFlowAuthority &authority);

// Declared-contract-aware whole-program analysis: a declared/formed
// canonical contract supplies the entry ownership semantics (Borrow versus
// Consume) for each function's parameters. Ordinary unmarked parameters keep
// the frozen Borrow declaration semantics.
[[nodiscard]] SourceControlFlowAnalysisResult
analyzeSourceControlFlow(
    const SourceParseResult &syntax,
    const SourceLexicalResolutionResult &lexical,
    const SourceControlFlowAuthority &authority,
    std::span<const std::pair<CallableSymbolId,
                              semantics::CanonicalCallableContract>>
        declaredContracts);

// Analyzes one function body as an independent callable. The whole-program
// driver above analyzes only top-level roots; contract formation uses this
// entry for demand-driven per-function analysis (including nested callables,
// which the result producer already treats as independent entries). Returns
// nullopt when the node is not a function or has no lexical callable record.
// A non-null declared contract supplies the parameter entry ownership
// semantics for the body (the provisional/public declaration path).
[[nodiscard]] std::optional<SourceControlFlowFunctionResult>
analyzeSourceFunctionControlFlow(
    const SourceSyntaxNode &function,
    const SourceLexicalResolutionResult &lexical,
    const SourceControlFlowAuthority &authority,
    const semantics::CanonicalCallableContract *declared = nullptr);

} // namespace dualj::source

#endif // DUALJ_SOURCE_SOURCECONTROLFLOWANALYSIS_H
