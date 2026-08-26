#ifndef DUALJ_SOURCE_SOURCERESULTPRODUCER_H
#define DUALJ_SOURCE_SOURCERESULTPRODUCER_H

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "DualJ/Semantics/AggregateValueSemantics.h"
#include "DualJ/Semantics/FunctionResultEvidence.h"
#include "DualJ/Semantics/FunctionResultLifetimeProvenance.h"
#include "DualJ/Semantics/FunctionResultTypeChecking.h"
#include "DualJ/Semantics/PublicContract.h"
#include "DualJ/Semantics/SemanticState.h"
#include "DualJ/Source/SourceControlFlowAnalysis.h"
#include "DualJ/Source/SourceLexicalResolution.h"
#include "DualJ/Source/SourceNominalConstruction.h"
#include "DualJ/Source/SourceSyntax.h"

namespace dualj::source {

class SourceAuthorityObservationRecorder;
struct SourceArtifactPromotionResearchState;

enum class SourceResultOrigin : std::uint8_t {
  NormalTail,
  ExplicitReturn,
  ProvenDivergence,
};

enum class SourceDiagnosticKind : std::uint8_t {
  ReturnOutsideCallable,
  BreakOutsideLoop,
  ContinueOutsideLoop,
  MissingParameterType,
  UnresolvedSourceType,
  UnsupportedSourceType,
  UnknownIdentifier,
  UnknownCallable,
  CallArgumentMismatch,
  InvalidOperandType,
  UseOfUninitializedBinding,
  UseAfterMove,
  PossiblyUninitializedUse,
  PossiblyMovedUse,
  LoopCarriedMovedValue,
  AssignmentTypeMismatch,
  AssignmentTransferUnavailable,
  AssignmentControlFlowUnsupported,
  ExpressionEffectUnavailable,
  IterableEffectUnavailable,
  DuplicateBindingInScope,
  AssignmentTargetResolutionError,
  CaptureSemanticsUnavailable,
  UnknownQuantityBaseBinding,
  NotCallable,
  ElementReferenceSemanticsUnavailable,
  ElementAssignmentSemanticsUnavailable,
  IterationReferenceSemanticsUnavailable,
  IterationAssignmentSemanticsUnavailable,
  IterationSemanticsUnavailable,
  IterationSemanticsUnsupported,
  InvalidIterationSemantics,
  MixedExplicitReturnDiscard,
  MissingValueInDemandedIfBranch,
  DiscardForbidden,
  DiscardabilityUnknown,
  ResultTypeConflict,
  ExplicitResultTypeMismatch,
  InferenceUnavailableAllDiverging,
  InvalidBorrowedResultEscape,
  ConsumedParameterBorrowedResult,
  BorrowedResultLifetimeUnknown,
  ResultTransferUnavailable,
  OwnershipTransferUnavailable,
  LifetimeViolation,
  AliasConsumeConflict,
  UseAfterConsume,
  // DualJ STEP236-AFRESH: the evaluated argument's semantic authority
  // expired before the outer boundary (consumed/retired/replaced by a
  // later argument expression).
  ArgumentAuthorityExpired,
  ResultRelationUnavailable,
  // Phase 5B.1-A: a Call-shaped S() classified as zero-field nominal
  // construction (or ambiguous) must NOT run ordinary call result
  // semantics — fail closed with these kinds instead.
  ConstructionEvaluationUnavailable,
  AmbiguousCallConstructionHead,
  // Phase 5B.2: the front-end construction resolution rejected the
  // source (unknown/duplicate/missing/out-of-order field, unknown
  // nominal head). The resolution layer owns this diagnostic; the
  // evaluator never duplicates it.
  InvalidConstruction,
  // Struct v0 Closure S2: field projection failures (non-Binding root,
  // non-nominal root, unknown field, invalid nested projection). The
  // flow owns this diagnostic; the evaluator never duplicates it.
  FieldProjectionUnavailable,
  InvalidTypeObservation,
  AnalysisIncomplete,
  // DualJ PARAM-BOUNDARY-SURFACE: the call site consumes a caller-
  // visible named source without the required `consuming`
  // acknowledgement (emitted only after every independent blocker was
  // cleared by the kernel) / the call site acknowledges a transfer for
  // a slot whose canonical contract does not transfer ownership.
  MissingOwnershipTransferAcknowledgement,
  UnexpectedOwnershipTransferAcknowledgement,
  DuplicateResultAlternative,
  ResultAlternativeTypeMismatch,
  UnresolvedResultAlternatives,
  TryRequiresOneNormalAlternative,
  MissingErrorPropagationTarget,
  ResultHandlerMissingCase,
  ResultHandlerExtraCase,
  ResultHandlerDuplicateCase,
  ResultHandlerRoleMismatch,
  ResultHandlerTrivialOrdinaryCall,
  UnitResultBinder,
  DirectResultForwardingMismatch,
};

struct SourceDiagnostic {
  SourceDiagnosticKind kind;
  SourceSpan span;
  std::string message;
  std::optional<SourceResultOrigin> resultOrigin = std::nullopt;
};

enum class SourceDiscardabilityDecision : std::uint8_t {
  Allowed,
  Forbidden,
  Unknown,
};

struct SourceDiscardQuery {
  semantics::FunctionResultValueType type;
  semantics::FunctionResultOwnership ownership;
  semantics::FunctionResultRelationKind relation;
  SourceSpan span;
};

class SourceDiscardabilityAuthority {
public:
  virtual ~SourceDiscardabilityAuthority() = default;

  [[nodiscard]] virtual SourceDiscardabilityDecision
  query(const SourceDiscardQuery &query) const = 0;
};

// The production fallback is deliberately conservative. Embedders must
// provide real obligation authority before discard is accepted.
class ConservativeSourceDiscardabilityAuthority final
    : public SourceDiscardabilityAuthority {
public:
  [[nodiscard]] SourceDiscardabilityDecision
  query(const SourceDiscardQuery &) const override {
    return SourceDiscardabilityDecision::Unknown;
  }
};

struct SourceIterationQuery {
  semantics::FunctionResultValueType iterableType;
  semantics::FunctionResultOwnership iterableOwnership;
  semantics::FunctionResultRelationKind iterableRelation;
  SourceSpan span;
};

enum class SourceIterationResolutionKind : std::uint8_t {
  KnownFreshOwnedElement,
  Unknown,
  Unsupported,
  Invalid,
};

struct SourceIterationResolution {
  SourceIterationResolutionKind kind;
  std::optional<semantics::FunctionResultValueType> elementType;

  [[nodiscard]] static SourceIterationResolution
  knownFreshOwnedElement(semantics::FunctionResultValueType type);
  [[nodiscard]] static SourceIterationResolution unknown();
  [[nodiscard]] static SourceIterationResolution unsupported();
  [[nodiscard]] static SourceIterationResolution invalid();
};

class SourceIterationAuthority {
public:
  virtual ~SourceIterationAuthority() = default;

  [[nodiscard]] virtual SourceIterationResolution
  resolve(const SourceIterationQuery &query) const = 0;
};

class ConservativeSourceIterationAuthority final
    : public SourceIterationAuthority {
public:
  [[nodiscard]] SourceIterationResolution
  resolve(const SourceIterationQuery &) const override {
    return SourceIterationResolution::unknown();
  }
};

enum class SourceExternalCompletionKind : std::uint8_t {
  Normal,
  Diverges,
};

enum class SourceExternalRelationKind : std::uint8_t {
  SemanticallyIndependent,
  SameValueAsArgument,
  ViewOfArgument,
  BorrowedLocal,
  BorrowedUnknown,
};

enum class SourceExternalOwnedTransferKind : std::uint8_t {
  Copy,
  Move,
};

struct SourceExternalResultSemantic {
  SourceExternalCompletionKind completion;
  std::optional<semantics::FunctionResultValueType> type;
  std::optional<semantics::FunctionResultOwnership> ownership;
  SourceExternalRelationKind relation;
  std::optional<std::size_t> argumentIndex;
  std::optional<SourceExternalOwnedTransferKind> ownedTransfer;

  [[nodiscard]] static SourceExternalResultSemantic
  normal(semantics::FunctionResultValueType type,
         semantics::FunctionResultOwnership ownership,
         SourceExternalRelationKind relation =
             SourceExternalRelationKind::SemanticallyIndependent,
         std::optional<std::size_t> argumentIndex = std::nullopt,
         std::optional<SourceExternalOwnedTransferKind> ownedTransfer =
             std::nullopt);

  [[nodiscard]] static SourceExternalResultSemantic diverges();
};

struct SourceKnownCallable {
  std::string name;
  std::vector<semantics::FunctionResultValueType> parameterTypes;
  SourceExternalResultSemantic result;
};

struct SourceCanonicalCallableDeclaration {
  ExternalCallableId identity{0};
  std::string name;
  semantics::CanonicalCallableContract contract;
};

class SourceCanonicalCallableAuthority final
    : public SourceControlFlowAuthority {
public:
  SourceCanonicalCallableAuthority(
      std::span<const SourceCanonicalCallableDeclaration> external,
      std::span<const std::pair<CallableSymbolId,
                               semantics::CanonicalCallableContract>> internal = {})
      : external_(external), internal_(internal) {}

  [[nodiscard]] CallableResolution resolveInternal(
      CallableSymbolId symbol,
      std::span<const semantics::FunctionResultValueType> arguments,
      SourceSpan span) const override;
  [[nodiscard]] CallableResolution resolveExternal(
      std::string_view spelling,
      std::span<const semantics::FunctionResultValueType> arguments,
      SourceSpan span) const override;
  [[nodiscard]] SourceFlowIterationResolution resolveIteration(
      SourceFlowValueType, SourceSpan) const override {
    return {SourceFlowIterationResolutionKind::Unknown, std::nullopt};
  }

private:
  std::span<const SourceCanonicalCallableDeclaration> external_;
  std::span<const std::pair<CallableSymbolId,
                           semantics::CanonicalCallableContract>> internal_;
};

// Optional canonical declarations are the production path for external
// effects that need Mutate/Consume, retention, mixed completion, or precise
// pass-through results. Legacy SourceExternal* entries are validated adapters.
struct SourceSemanticAuthorities {
  std::span<const SourceKnownCallable> callables;
  const SourceDiscardabilityAuthority &discardability;
  const SourceIterationAuthority &iteration;
  std::span<const SourceCanonicalCallableDeclaration> canonicalCallables{};
  std::span<const std::pair<CallableSymbolId,
                           semantics::CanonicalCallableContract>>
      canonicalInternalCallables{};
};

// Raw applied-call boundary evidence recorded while analyzing a function
// body. These records are observations of the Step 236 call application
// output; they are evidence for contract formation, never a second
// call-semantics authority.
struct SourceAppliedCallParameterEffect {
  semantics::ContractParameterIndex parameter;
  semantics::BoundaryOwnership ownership;
  std::optional<semantics::AccessPermission> access;
  semantics::ShapePermission shape;
  semantics::StoragePermission storage;
  CallArgumentOwnership argumentOwnership;
  std::optional<semantics::ValueInstanceId> actualRoot;
};

struct SourceAppliedCallRetentionEffect {
  semantics::AccessPermission access;
  std::optional<semantics::RetirementAnchor> retirement;
  std::optional<semantics::ContractParameterIndex> sourceParameter;
  CallArgumentOwnership sourceArgumentOwnership = CallArgumentOwnership::Unknown;
  std::optional<semantics::ValueInstanceId> sourceActualRoot;
};

struct SourceAppliedCallEffect {
  SourceSpan span;
  std::optional<ResolvedCallableIdentity> callable;
  std::vector<SourceAppliedCallParameterEffect> parameters;
  std::vector<SourceAppliedCallRetentionEffect> retentions;
  semantics::ObservableSemantics observable;
};

struct SourceResultObservation {
  SourceResultOrigin origin;
  SourceSpan span;
  semantics::FunctionResultExitObservation exitObservation;
  // Concrete on straight-line paths; CurrentBinding after an abstract join.
  // The latter is a lowering carrier fact, never a ValueInstanceId alias.
  enum class CarrierKind : std::uint8_t { None, ConcreteValue, CurrentBinding };
  enum class CarrierTransfer : std::uint8_t { None, Copy, Move };
  CarrierKind carrierKind = CarrierKind::None;
  CarrierTransfer carrierTransfer = CarrierTransfer::None;
  std::optional<semantics::ValueInstanceId> concreteValue;
  std::optional<semantics::BindingId> currentBinding;
  semantics::FunctionResultAlternativeRole role =
      semantics::FunctionResultAlternativeRole::Normal;
};

struct SourceCallableDiscipline {
  bool usesExplicitReturn = false;
  bool usesExplicitDiscard = false;
};

struct SourceBindingStateSnapshot {
  std::string name;
  semantics::BindingId binding;
  semantics::SemanticType type;
  semantics::InitState init;
  std::optional<semantics::ValueInstanceId> value;
  std::optional<semantics::ValueInstanceId> lastMovedValue;
  std::optional<semantics::UninitializedCause> uninitializedCause;
  bool ownsActiveCleanup = false;
};

struct SourceFunctionResultAnalysis {
  std::string name;
  SourceSpan span;
  SourceCallableDiscipline discipline;
  semantics::FunctionResultExpectation expectation;
  semantics::FunctionExitCoverage coverage;
  std::vector<SourceResultObservation> observations;
  std::optional<semantics::FunctionResultEvidence> evidence;
  std::optional<semantics::FunctionResultExpectationCheck> expectationCheck;
  std::vector<SourceDiagnostic> diagnostics;
  std::vector<SourceBindingStateSnapshot> finalBindings;
  // Phase 5B.2: the staged executions of every real source
  // construction expression evaluated in this function (source order).
  std::vector<SourceNominalConstructionExecution> constructions;
  // Phase 5B.2-R: the Frame-owned aggregate graph state of the
  // concrete evaluator world (ValueInstanceId-based, authoritative for
  // this function's evaluation, separate from lexical/source
  // identity), plus the final external cleanup registry — audit
  // evidence of the published world, never a second authority.
  std::vector<semantics::AggregateValueRecord> finalAggregateGraph;
  std::vector<semantics::AggregateChildCleanupObligation>
      finalAggregateChildCleanup;
  std::vector<semantics::CleanupObligation> finalCleanupObligations;
  std::size_t activeCleanupCount = 0;
  std::size_t retiredCleanupCount = 0;
  std::size_t semanticValueCount = 0;
  // Step 237 formation evidence: the body's lifetime-provenance registry and
  // the raw applied-call boundary effects observed during analysis.
  std::vector<semantics::ValueLifetimeProvenance> provenance;
  std::vector<SourceAppliedCallEffect> callEffects;
};

struct SourceNominalConstructionResolution;

struct SourceProgramResultAnalysis {
  std::vector<SourceSyntaxDiagnostic> syntaxDiagnostics;
  std::vector<SourceDiagnostic> programDiagnostics;
  SourceLexicalResolutionResult lexical;
  SourceControlFlowAnalysisResult controlFlow;
  // Preorder by callable declaration; nested callables are independent entries.
  std::vector<SourceFunctionResultAnalysis> functions;

  [[nodiscard]] bool successful() const;
};

// The optional construction resolution (Phase 5B.1-A) is the ONE shared
// zero-clause classification consumed by call RESULT semantics: a
// Call-shaped S() classified ZeroFieldConstruction or Ambiguous fails
// closed here and never enters ordinary call resolution/effects.
// Phase 5B.2: construction-aware production paths pass the SAME
// lineage's construction resolution AND the program type context; the
// evaluator's real construction path fails closed without them.
// TD-01 closure: the type context is a required reference on the
// production forms; builtin-only tests use the explicitly named
// ...IntrinsicOnly forms (nominal facts stay fail-closed there).
[[nodiscard]] SourceProgramResultAnalysis
analyzeDualJSourceResults(
    std::string_view source, const SourceSemanticAuthorities &authorities,
    const SourceNominalConstructionResolution *constructions,
    const SourceProgramTypeContext &typeContext);

[[nodiscard]] SourceProgramResultAnalysis
analyzeDualJSourceResultsIntrinsicOnly(
    std::string_view source, const SourceSemanticAuthorities &authorities,
    const SourceNominalConstructionResolution *constructions = nullptr);

// Whole-program result analysis over an already-parsed/resolved program.
// Contract formation uses this to avoid re-parsing shared input.
[[nodiscard]] SourceProgramResultAnalysis
analyzeDualJSourceResults(
    const SourceParseResult &parsed,
    SourceLexicalResolutionResult lexical,
    const SourceSemanticAuthorities &authorities,
    const SourceNominalConstructionResolution *constructions,
    const SourceProgramTypeContext &typeContext);

[[nodiscard]] SourceProgramResultAnalysis
analyzeDualJSourceResultsIntrinsicOnly(
    const SourceParseResult &parsed,
    SourceLexicalResolutionResult lexical,
    const SourceSemanticAuthorities &authorities,
    const SourceNominalConstructionResolution *constructions = nullptr);

// Struct v0 Closure S4: resolves a source type reference through the ONE
// authoritative shared type-spelling route (builtin table OR finalized
// nominal namespace of the supplied program type context). This is the
// only parameter/result/variable type evidence authority; there is no
// inference and no fallback for unknown spellings. A null context keeps
// the legacy builtin-only evidence path (nominal spellings then resolve
// to nothing and the signature fails closed).
[[nodiscard]] std::optional<semantics::FunctionResultValueType>
resolveSourceSemanticType(const SourceTypeReferenceSyntax &type,
                          const SourceProgramTypeContext *typeContext);

// The production flow authority used by result analysis: internal contracts
// come from the internal span, externals from canonical declarations with
// the legacy SourceKnownCallable adapter as fallback.
class SourceResultProducerFlowAuthority final
    : public SourceControlFlowAuthority {
public:
  explicit SourceResultProducerFlowAuthority(
      const SourceSemanticAuthorities &authorities)
      : authorities_(authorities) {}

  [[nodiscard]] CallableResolution resolveInternal(
      CallableSymbolId symbol,
      std::span<const semantics::FunctionResultValueType> arguments,
      SourceSpan span) const override;
  [[nodiscard]] CallableResolution resolveExternal(
      std::string_view spelling,
      std::span<const semantics::FunctionResultValueType> arguments,
      SourceSpan span) const override;
  [[nodiscard]] SourceFlowIterationResolution
  resolveIteration(SourceFlowValueType iterable, SourceSpan span) const override;

private:
  const SourceSemanticAuthorities &authorities_;
};

// Runs result analysis for one function as an independent callable. The
// control-flow container supplies this function's flow facts (and may
// contain exactly one entry); a missing entry degrades structured-control
// paths to incomplete, never to optimistic facts. A non-null declared
// contract supplies parameter entry ownership semantics (the
// provisional/public declaration path).
[[nodiscard]] SourceFunctionResultAnalysis analyzeDualJSourceFunctionResult(
    const SourceSemanticAuthorities &authorities,
    const SourceControlFlowAuthority &callAuthority,
    const SourceLexicalResolutionResult &lexical,
    const SourceControlFlowAnalysisResult &controlFlow,
    const SourceSyntaxNode &function, bool syntaxComplete,
    const semantics::CanonicalCallableContract *declared,
    const SourceNominalConstructionResolution *constructions,
    const SourceProgramTypeContext &typeContext);

[[nodiscard]] SourceFunctionResultAnalysis
analyzeDualJSourceFunctionResultIntrinsicOnly(
    const SourceSemanticAuthorities &authorities,
    const SourceControlFlowAuthority &callAuthority,
    const SourceLexicalResolutionResult &lexical,
    const SourceControlFlowAnalysisResult &controlFlow,
    const SourceSyntaxNode &function, bool syntaxComplete,
    const semantics::CanonicalCallableContract *declared = nullptr,
    const SourceNominalConstructionResolution *constructions = nullptr);

namespace detail {

// Cross-translation-unit implementation entries used by the analysis
// machinery itself (callable-contract formation drives per-function result
// analysis with the mode it already validated at the public boundary).
// A null typeContext selects intrinsic-only mode. New public callers must
// use the reference-taking or ...IntrinsicOnly forms above, never these.
[[nodiscard]] SourceProgramResultAnalysis
analyzeDualJSourceResultsImpl(
    const SourceParseResult &parsed,
    SourceLexicalResolutionResult lexical,
    const SourceSemanticAuthorities &authorities,
    const SourceNominalConstructionResolution *constructions,
    const SourceProgramTypeContext *typeContext);

[[nodiscard]] SourceProgramResultAnalysis
analyzeDualJSourceResultsWithPromotionImpl(
    const SourceParseResult &parsed,
    SourceLexicalResolutionResult lexical,
    const SourceSemanticAuthorities &authorities,
    const SourceNominalConstructionResolution *constructions,
    const SourceProgramTypeContext *typeContext,
    SourceArtifactPromotionResearchState &promotion);

[[nodiscard]] SourceFunctionResultAnalysis
analyzeDualJSourceFunctionResultImpl(
    const SourceSemanticAuthorities &authorities,
    const SourceControlFlowAuthority &callAuthority,
    const SourceLexicalResolutionResult &lexical,
    const SourceControlFlowAnalysisResult &controlFlow,
    const SourceSyntaxNode &function, bool syntaxComplete,
    const semantics::CanonicalCallableContract *declared,
    const SourceNominalConstructionResolution *constructions,
    const SourceProgramTypeContext *typeContext,
    SourceAuthorityObservationRecorder *observationRecorder = nullptr);

} // namespace detail

} // namespace dualj::source

#endif // DUALJ_SOURCE_SOURCERESULTPRODUCER_H
