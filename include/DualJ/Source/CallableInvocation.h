#ifndef DUALJ_SOURCE_CALLABLEINVOCATION_H
#define DUALJ_SOURCE_CALLABLEINVOCATION_H

#include "DualJ/Semantics/CanonicalCallableContract.h"
#include "DualJ/Semantics/DataflowState.h"
#include "DualJ/Source/SourceLexicalResolution.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace dualj::source {

struct ExternalCallableIdTag;
using ExternalCallableId = semantics::StrongId<ExternalCallableIdTag>;

enum class ResolvedCallableKind : std::uint8_t { Internal, External };

class ResolvedCallableIdentity {
public:
  [[nodiscard]] static constexpr ResolvedCallableIdentity
  internal(CallableSymbolId id) {
    return {ResolvedCallableKind::Internal, id.value()};
  }
  [[nodiscard]] static constexpr ResolvedCallableIdentity
  external(ExternalCallableId id) {
    return {ResolvedCallableKind::External, id.value()};
  }
  [[nodiscard]] constexpr ResolvedCallableKind kind() const { return kind_; }
  [[nodiscard]] constexpr std::uint64_t value() const { return value_; }
  friend constexpr bool operator==(ResolvedCallableIdentity,
                                   ResolvedCallableIdentity) = default;

private:
  constexpr ResolvedCallableIdentity(ResolvedCallableKind kind,
                                     std::uint64_t value)
      : kind_(kind), value_(value) {}
  ResolvedCallableKind kind_;
  std::uint64_t value_;
};

struct ResolvedCallable {
  ResolvedCallableIdentity identity;
  semantics::CanonicalCallableContract contract;
};

enum class CallableResolutionStatus : std::uint8_t {
  Resolved,
  UnknownCallable,
  InvalidCall,
  EffectUnavailable,
  BorrowedLocalResultInvalid,
  BorrowedResultRootUnavailable,
};

struct CallableResolution {
  CallableResolutionStatus status;
  std::optional<ResolvedCallable> callable;
  std::string message;
};

class CanonicalCallableAuthority {
public:
  virtual ~CanonicalCallableAuthority() = default;
  [[nodiscard]] virtual CallableResolution resolveInternal(
      CallableSymbolId symbol,
      std::span<const semantics::FunctionResultValueType> arguments,
      SourceSpan span) const = 0;
  // Spelling participates only in declaration resolution. The returned
  // identity is the sole semantic key used by call application.
  [[nodiscard]] virtual CallableResolution resolveExternal(
      std::string_view spelling,
      std::span<const semantics::FunctionResultValueType> arguments,
      SourceSpan span) const = 0;
};

enum class CallCapabilityValidity : std::uint8_t {
  Valid,
  ExpiredConsumedRoot,
  MaybeExpiredConsumedRoot,
};
enum class CallArgumentOwnership : std::uint8_t { Owned, Borrowed, Unknown };

struct CallCallerBindingState {
  semantics::BindingId binding;
  semantics::SemanticType type;
  semantics::InitState init;
  semantics::IdentityState value;
  // A derived view's lifetime root may differ from its observed value.
  semantics::IdentityState lifetimeRoot;
  CallArgumentOwnership ownership;
  bool ownsCleanupResponsibility;
  CallCapabilityValidity capabilityValidity = CallCapabilityValidity::Valid;
  friend constexpr bool operator==(const CallCallerBindingState &,
                                   const CallCallerBindingState &) = default;
};

// DualJ STEP236-AFRESH: the semantic argument-authority witness — a
// PROOF ARTIFACT derived atomically by the same semantic operation
// that produces the observation. It is never public contract data,
// never serialized/ABI/policy/backend data, never a provenance graph,
// and never AST-derived authority. Freshness concerns AUTHORITY
// continuity — never freshness of ValueInstance identity: an owned
// pass-through result keeps the SAME V under a NEW current ownership
// authority and is therefore evaluation-owned.
struct ArgumentAuthorityWitness {
  enum class Kind : std::uint8_t {
    // Evaluation produced an owned result whose CURRENT ownership
    // authority belongs to the evaluation result itself (fresh or
    // pre-existing ValueInstance). Its owner stays valid until
    // transferred/staged/retired; no caller state can invalidate it
    // between evaluation and the outer boundary.
    EvaluationOwned,
    // The result still denotes authority supplied by a caller source/
    // current binding. Continuity requires the binding to remain
    // current, capability-valid, and (concrete world) to still denote
    // the evaluation-time identity.
    DirectSource,
    // The result is non-owning; validity depends on the authority of
    // its lifetime/capability root (recursively witnessed).
    BorrowedCapability,
    // Fail-closed fallback: a borrowed observation whose root
    // authority was never recorded cannot be validated.
    UnwitnessedBorrow,
  };

  Kind kind = Kind::EvaluationOwned;

  // DirectSource: the caller binding whose authority the observation
  // denotes.
  std::optional<semantics::BindingId> sourceBinding = std::nullopt;

  // DirectSource (concrete world): the exact identity the source
  // denoted at evaluation time. Absent in the abstract world —
  // identity continuity is then unprovable and not required.
  std::optional<semantics::ValueInstanceId> expectedIdentity =
      std::nullopt;

  // BorrowedCapability: the authority of the lifetime/capability root.
  // Folded transitively at result-production time from the producer
  // application's own relation facts (borrowed call results) or the
  // field-read base source (field borrows). Never fabricated.
  std::shared_ptr<ArgumentAuthorityWitness> rootAuthority = nullptr;

  // BorrowedCapability (concrete world): the borrowed root —
  // informational only; never promoted to an exact result identity
  // (S1-R1 ViewOf firewall).
  std::optional<semantics::ValueInstanceId> borrowedRoot = std::nullopt;

  [[nodiscard]] static ArgumentAuthorityWitness evaluationOwned() {
    return ArgumentAuthorityWitness{Kind::EvaluationOwned, std::nullopt,
                                    std::nullopt, nullptr, std::nullopt};
  }
  [[nodiscard]] static ArgumentAuthorityWitness directSource(
      semantics::BindingId binding,
      std::optional<semantics::ValueInstanceId> identity = std::nullopt) {
    return ArgumentAuthorityWitness{Kind::DirectSource, binding, identity,
                                    nullptr, std::nullopt};
  }
  [[nodiscard]] static ArgumentAuthorityWitness borrowed(
      std::shared_ptr<ArgumentAuthorityWitness> rootAuthority,
      std::optional<semantics::ValueInstanceId> root = std::nullopt) {
    return ArgumentAuthorityWitness{Kind::BorrowedCapability, std::nullopt,
                                    std::nullopt, std::move(rootAuthority),
                                    root};
  }
  [[nodiscard]] static ArgumentAuthorityWitness unwitnessedBorrow() {
    return ArgumentAuthorityWitness{Kind::UnwitnessedBorrow, std::nullopt,
                                    std::nullopt, nullptr, std::nullopt};
  }
};

struct EvaluatedCallArgument {
  semantics::FunctionResultValueType type;
  semantics::IdentityState value;
  semantics::IdentityState lifetimeRoot;
  std::optional<semantics::BindingId> sourceBinding;
  CallArgumentOwnership ownership;
  bool ownsCleanupResponsibility;
  bool temporary;
  CallCapabilityValidity capabilityValidity = CallCapabilityValidity::Valid;
  SourceSpan span;
  // Struct v0 Closure S4: authoritative TypeSemantics resolved by the
  // caller layer from the shared program type context (the frozen S2-R1
  // pattern — semantics in, transition kernel generic). Absent, the
  // kernel falls back to intrinsic builtin semantics, so nominal types
  // still fail closed without an authority.
  std::optional<semantics::TypeSemantics> authoritativeSemantics =
      std::nullopt;
  // DualJ STEP236-AFRESH: the argument's semantic authority witness,
  // produced at result-production time from the SAME semantic facts
  // that produced the observation. Absent, the kernel derives a
  // conservative fallback from the observation's OWN facts (owned +
  // source binding = direct source; owned without = evaluation-owned;
  // borrowed + source binding = borrowed root; borrowed without any
  // recorded authority fails closed).
  std::shared_ptr<ArgumentAuthorityWitness> authorityWitness = nullptr;
  // DualJ PARAM-BOUNDARY-SURFACE: the call site explicitly acknowledged
  // boundary ownership transfer for this argument slot (`f(consuming x)`).
  // Acknowledgement metadata only — never capability creation, never a
  // contract override, never dispatch. The canonical contract and the
  // existing Step-236/AFRESH gates remain the sole authorities.
  bool consumeAcknowledged = false;
};

enum class CallSiteDiagnosticKind : std::uint8_t {
  InvalidCall,
  EffectUnavailable,
  OwnershipTransferUnavailable,
  LifetimeViolation,
  AliasConsumeConflict,
  UseAfterConsume,
  ResultRelationUnavailable,
  // DualJ STEP236-AFRESH: the evaluated argument's semantic authority
  // was consumed/retired/replaced by a later argument expression
  // before the outer boundary was established.
  ArgumentAuthorityExpired,
};

// DualJ PARAM-BOUNDARY-SURFACE: the caller-intent surface law is ONE
// additive predicate shared by the concrete evaluator and the abstract
// flow. applyCanonicalCallSite (Phase A + AFRESH + Phase B) is
// unchanged and remains the sole ownership authority. Ordering
// contract (frozen §11/§14/§15):
//   - the unexpected-acknowledgement check is a pure contract-vs-intent
//     predicate and runs BEFORE the kernel;
//   - the missing-acknowledgement check runs ONLY AFTER the kernel
//     succeeded: an argument with any independent transfer-authority
//     blocker (borrowed/view/MoveOut/staleness) is never repaired by
//     adding `consuming`, so the kernel's diagnostic always wins.
enum class CallBoundaryIntentViolationKind : std::uint8_t {
  UnexpectedTransferAcknowledgement,
  MissingTransferAcknowledgement,
};

struct CallBoundaryIntentViolation {
  CallBoundaryIntentViolationKind kind;
  SourceSpan span;
  std::size_t parameter;
  std::string message;
};

// Pure contract-vs-intent: `f(consuming x)` against a CallerRetains
// slot. Consulted before applyCanonicalCallSite; no authority facts, no
// state change, never a request to select another callable.
[[nodiscard]] std::optional<CallBoundaryIntentViolation>
checkUnexpectedTransferAcknowledgement(
    const semantics::CanonicalCallableContract &contract,
    std::span<const EvaluatedCallArgument> arguments);

// Named-owner acknowledgement law: a Consume slot whose witness is
// DirectSource (a caller-visible named source — proven to hold legal
// transfer authority by the kernel's successful Phase A) requires the
// explicit `consuming` acknowledgement. Consulted ONLY after
// applyCanonicalCallSite succeeded.
[[nodiscard]] std::optional<CallBoundaryIntentViolation>
checkMissingTransferAcknowledgement(
    const semantics::CanonicalCallableContract &contract,
    std::span<const EvaluatedCallArgument> arguments);
struct CallSiteDiagnostic {
  CallSiteDiagnosticKind kind;
  SourceSpan span;
  std::string message;
  std::optional<std::size_t> parameter;
};

struct CallParameterRelation {
  semantics::ContractParameterIndex parameter;
  semantics::BoundaryOwnership ownership;
  std::optional<semantics::AccessPermission> access;
  semantics::IdentityState actualValue;
  semantics::IdentityState actualRoot;
};
struct CallOwnershipTransfer {
  semantics::ContractParameterIndex parameter;
  semantics::IdentityState value;
  std::optional<semantics::BindingId> sourceBinding;
  bool sourceWasTemporary;
  bool cleanupResponsibilityTransferred;
};
struct CallAliasExpiration {
  semantics::BindingId binding;
  semantics::IdentityState consumedRoot;
};
struct AppliedCallResult {
  semantics::FunctionResultValueType type;
  semantics::ResultContract contract;
  std::optional<semantics::IdentityState> actualRoot;
  std::optional<semantics::FunctionResultTransferMode> transfer;
};

struct CallSiteApplication {
  ResolvedCallableIdentity callable;
  std::vector<CallCallerBindingState> postCallerState;
  std::vector<CallParameterRelation> parameterRelations;
  std::vector<CallOwnershipTransfer> ownershipTransfers;
  std::vector<CallAliasExpiration> aliasExpirations;
  std::optional<AppliedCallResult> result;
  semantics::CallableCompletion completion;
};
struct CallSiteApplicationOutcome {
  std::optional<CallSiteApplication> application;
  std::optional<CallSiteDiagnostic> diagnostic;
};

// This is Phase A: snapshots are read-only. A successful postCallerState is
// the complete Phase-B commit value and can be swapped into a caller at once.
[[nodiscard]] CallSiteApplicationOutcome applyCanonicalCallSite(
    const ResolvedCallable &callable,
    std::span<const EvaluatedCallArgument> arguments,
    std::span<const CallCallerBindingState> callerState,
    SourceSpan callSpan);

} // namespace dualj::source
#endif // DUALJ_SOURCE_CALLABLEINVOCATION_H
