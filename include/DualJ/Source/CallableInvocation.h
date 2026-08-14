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
};

enum class CallSiteDiagnosticKind : std::uint8_t {
  InvalidCall,
  EffectUnavailable,
  OwnershipTransferUnavailable,
  LifetimeViolation,
  AliasConsumeConflict,
  UseAfterConsume,
  ResultRelationUnavailable,
};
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
