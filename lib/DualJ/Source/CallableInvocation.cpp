#include "DualJ/Source/CallableInvocation.h"

#include "DualJ/Semantics/SemanticState.h"
#include "DualJ/Tool/PerfDetail.h"

namespace dualj::source {
namespace {
using namespace semantics;

CallSiteApplicationOutcome fail(
    CallSiteDiagnosticKind kind, SourceSpan span, std::string message,
    std::optional<std::size_t> parameter = std::nullopt) {
  return {std::nullopt,
          CallSiteDiagnostic{kind, span, std::move(message), parameter}};
}

std::optional<ValueInstanceId> exact(IdentityState identity) {
  return identity.exactValue();
}

bool mayAlias(IdentityState lhs, IdentityState rhs) {
  const auto left = exact(lhs);
  const auto right = exact(rhs);
  return !left.has_value() || !right.has_value() || *left == *right;
}

const CallCallerBindingState *findCallerBinding(
    std::span<const CallCallerBindingState> callerState, BindingId binding) {
  // F7-7R0: retain scan volume and add one outer per-call timer/max.
  const bool detail = tool::PerfDetail::enabled();
  tool::PerfDetail::Timer timer(tool::PerfDetail::ls013Ns);
  std::uint64_t examined = 0;
  if (detail)
    ++tool::PerfDetail::ls013Calls;
  for (const auto &entry : callerState) {
    if (detail) {
      ++tool::PerfDetail::ls013Examined;
      tool::PerfDetail::ls013MaxExamined =
          std::max(tool::PerfDetail::ls013MaxExamined, ++examined);
    }
    if (entry.binding == binding)
      return &entry;
  }
  return nullptr;
}

// DualJ STEP236-AFRESH: the conservative witness fallback, derived from
// the observation's OWN semantic facts (never AST shape): owned with a
// source binding = direct source authority; owned without = evaluation-
// owned; borrowed with a source binding = borrowed capability rooted in
// that source; borrowed without any recorded authority fails closed.
[[nodiscard]] ArgumentAuthorityWitness
deriveFallbackWitness(const EvaluatedCallArgument &argument) {
  if (argument.ownership == CallArgumentOwnership::Owned) {
    if (!argument.sourceBinding.has_value())
      return ArgumentAuthorityWitness::evaluationOwned();
    return ArgumentAuthorityWitness::directSource(
        *argument.sourceBinding, argument.value.exactValue());
  }
  if (argument.sourceBinding.has_value()) {
    auto root = std::make_shared<ArgumentAuthorityWitness>(
        ArgumentAuthorityWitness::directSource(*argument.sourceBinding,
                                               argument.value.exactValue()));
    return ArgumentAuthorityWitness::borrowed(std::move(root),
                                              argument.lifetimeRoot
                                                  .exactValue());
  }
  return ArgumentAuthorityWitness::unwitnessedBorrow();
}

// DualJ STEP236-AFRESH: the ONE canonical authority-continuity check.
// It validates that the evaluated argument's semantic authority is
// still valid in the POST-evaluation caller state — authority
// continuity, never ValueInstance freshness, never payload equality.
[[nodiscard]] std::optional<CallSiteDiagnostic>
validateAuthorityContinuity(
    const ArgumentAuthorityWitness &witness,
    std::span<const CallCallerBindingState> callerState, SourceSpan span,
    std::optional<std::size_t> parameter) {
  const auto stale = [&](const char *reason) {
    return CallSiteDiagnostic{CallSiteDiagnosticKind::ArgumentAuthorityExpired,
                              span, reason, parameter};
  };
  switch (witness.kind) {
  case ArgumentAuthorityWitness::Kind::EvaluationOwned:
    // The produced owner stays valid until transferred/staged/retired;
    // no caller state can invalidate it between evaluation and the
    // boundary (later argument expressions cannot name it).
    return std::nullopt;
  case ArgumentAuthorityWitness::Kind::DirectSource: {
    if (!witness.sourceBinding.has_value())
      return stale("argument authority was not recorded");
    const auto *entry =
        findCallerBinding(callerState, *witness.sourceBinding);
    if (entry == nullptr || entry->init != InitState::Initialized ||
        entry->capabilityValidity != CallCapabilityValidity::Valid)
      return stale(
          "argument authority was consumed or retired by a later "
          "argument expression");
    if (witness.expectedIdentity.has_value() &&
        entry->value.exactValue() != witness.expectedIdentity)
      return stale(
          "argument source authority was replaced by a later argument "
          "expression");
    return std::nullopt;
  }
  case ArgumentAuthorityWitness::Kind::BorrowedCapability:
    if (!witness.rootAuthority)
      return stale("borrowed argument authority was not recorded");
    return validateAuthorityContinuity(*witness.rootAuthority, callerState,
                                       span, parameter);
  case ArgumentAuthorityWitness::Kind::UnwitnessedBorrow:
    return stale("borrowed argument authority was not recorded");
  }
  return stale("argument authority was not recorded");
}
} // namespace

// DualJ PARAM-BOUNDARY-SURFACE — the caller-intent surface law.
// Additive to Step-236/AFRESH: applyCanonicalCallSite keeps every
// existing check and transition; these predicates only compare the
// resolved canonical contract against the per-slot acknowledgement
// facts carried by the source layers. Acknowledgement is never
// capability creation, never a contract override, never dispatch.
std::optional<CallBoundaryIntentViolation>
checkUnexpectedTransferAcknowledgement(
    const semantics::CanonicalCallableContract &contract,
    std::span<const EvaluatedCallArgument> arguments) {
  if (arguments.size() != contract.parameters().size())
    return std::nullopt; // arity: the kernel reports InvalidCall
  for (std::size_t i = 0; i < arguments.size(); ++i) {
    const auto &argument = arguments[i];
    if (!argument.consumeAcknowledged)
      continue;
    if (contract.parameters()[i].boundaryOwnership ==
        BoundaryOwnership::CallerRetains)
      return CallBoundaryIntentViolation{
          CallBoundaryIntentViolationKind::UnexpectedTransferAcknowledgement,
          argument.span, i,
          "this parameter does not transfer ownership at the call "
          "boundary; the consuming acknowledgement is unexpected"};
  }
  return std::nullopt;
}

std::optional<CallBoundaryIntentViolation>
checkMissingTransferAcknowledgement(
    const semantics::CanonicalCallableContract &contract,
    std::span<const EvaluatedCallArgument> arguments) {
  if (arguments.size() != contract.parameters().size())
    return std::nullopt; // arity: the kernel reported InvalidCall
  for (std::size_t i = 0; i < arguments.size(); ++i) {
    const auto &argument = arguments[i];
    if (contract.parameters()[i].boundaryOwnership !=
        BoundaryOwnership::OwnershipTransferred)
      continue;
    if (argument.consumeAcknowledged)
      continue;
    // A named caller-visible source (DirectSource witness) whose legal
    // transfer authority was just proven by the kernel's successful
    // Phase A requires explicit acknowledgement. EvaluationOwned
    // ephemerals, borrowed observations and every independent blocker
    // are outside this law (and blockers fail inside the kernel first,
    // per the frozen diagnostic priority).
    if (!argument.authorityWitness ||
        argument.authorityWitness->kind !=
            ArgumentAuthorityWitness::Kind::DirectSource)
      continue;
    return CallBoundaryIntentViolation{
        CallBoundaryIntentViolationKind::MissingTransferAcknowledgement,
        argument.span, i,
        "this call boundary consumes a caller-visible named source; "
        "acknowledge the ownership transfer with `consuming <name>`"};
  }
  return std::nullopt;
}

CallSiteApplicationOutcome applyCanonicalCallSite(
    const ResolvedCallable &callable,
    std::span<const EvaluatedCallArgument> arguments,
    std::span<const CallCallerBindingState> callerState,
    SourceSpan callSpan) {
  const auto &contract = callable.contract;
  if (!isCanonicalCallableContractWellFormed(contract))
    return fail(CallSiteDiagnosticKind::InvalidCall, callSpan,
                "resolved callable contract is not canonical");
  if (arguments.size() != contract.parameterTypes().size())
    return fail(CallSiteDiagnosticKind::InvalidCall, callSpan,
                "call argument count does not match positional contract");

  CallSiteApplication application{
      callable.identity,
      std::vector<CallCallerBindingState>{callerState.begin(), callerState.end()},
      {}, {}, {}, std::nullopt, contract.completion()};
  application.parameterRelations.reserve(arguments.size());
  std::vector<std::size_t> consumes;

  for (std::size_t i = 0; i < arguments.size(); ++i) {
    const auto &argument = arguments[i];
    const auto &parameter = contract.parameters()[i];
    if (argument.type != contract.parameterTypes()[i])
      return fail(CallSiteDiagnosticKind::InvalidCall, argument.span,
                  "argument type does not match canonical parameter type", i);
    if (argument.capabilityValidity != CallCapabilityValidity::Valid ||
        argument.value.kind() == IdentityState::Kind::None)
      return fail(argument.capabilityValidity ==
                          CallCapabilityValidity::ExpiredConsumedRoot
                      ? CallSiteDiagnosticKind::UseAfterConsume
                      : CallSiteDiagnosticKind::OwnershipTransferUnavailable,
                  argument.span, "argument capability is not definitely valid",
                  i);

    // DualJ STEP236-AFRESH: authority-continuity validation. The
    // observation was captured when this argument evaluated; a later
    // argument expression may have consumed/retired/replaced its
    // authority. The witness is a proof artifact (explicit witness or
    // the observation-derived fallback); the check runs before any
    // caller mutation and is contract-agnostic (§16).
    const auto &witness = argument.authorityWitness
                              ? *argument.authorityWitness
                              : deriveFallbackWitness(argument);
    const auto stale =
        validateAuthorityContinuity(witness, callerState, argument.span, i);
    if (stale.has_value())
      return fail(stale->kind, stale->span, stale->message, i);

    application.parameterRelations.push_back(CallParameterRelation{
        parameter.parameter, parameter.boundaryOwnership,
        parameter.retainedAccess, argument.value, argument.lifetimeRoot});

    if (parameter.boundaryOwnership ==
        BoundaryOwnership::OwnershipTransferred)
      consumes.push_back(i);
  }

  // Complete transfer-set validation. No caller fact has been modified.
  for (std::size_t a = 0; a < consumes.size(); ++a)
    for (std::size_t b = a + 1; b < consumes.size(); ++b) {
      const auto lhs = consumes[a];
      const auto rhs = consumes[b];
      if (mayAlias(arguments[lhs].lifetimeRoot,
                   arguments[rhs].lifetimeRoot))
        return fail(CallSiteDiagnosticKind::AliasConsumeConflict,
                    arguments[rhs].span,
                    "two Consume parameters may name the same ValueInstance",
                    rhs);
    }

  for (const auto index : consumes) {
    const auto &argument = arguments[index];
    if (argument.ownership != CallArgumentOwnership::Owned ||
        argument.value.kind() == IdentityState::Kind::None)
      return fail(CallSiteDiagnosticKind::OwnershipTransferUnavailable,
                  argument.span,
                  "Consume requires a definite owned ValueInstance", index);
    if (argument.type.kind == FunctionResultValueTypeKind::Mvm) {
      // Consume of a value with cleanup semantics requires the unique
      // cleanup responsibility. The authoritative TypeSemantics arrive
      // with the argument from the caller layer (shared program type
      // context); absent supplied semantics the kernel falls back to
      // intrinsic builtin semantics, so nominal types still fail closed
      // without an authority.
      const auto argumentSemantics =
          argument.authoritativeSemantics.has_value()
              ? argument.authoritativeSemantics
              : semantics::intrinsicTypeSemantics(*argument.type.mvmType);
      if (!argumentSemantics.has_value())
        return fail(CallSiteDiagnosticKind::OwnershipTransferUnavailable,
                    argument.span,
                    "Consume requires known type cleanup semantics", index);
      if (argumentSemantics->requiresCleanup &&
          !argument.ownsCleanupResponsibility)
        return fail(CallSiteDiagnosticKind::OwnershipTransferUnavailable,
                    argument.span,
                    "Consume requires the unique cleanup responsibility",
                    index);
    }
  }

  std::vector<IdentityState> consumedRoots;
  consumedRoots.reserve(consumes.size());
  for (const auto index : consumes) {
    const auto root = arguments[index].lifetimeRoot;
    const auto value = arguments[index].value;
    if (root.kind() == IdentityState::Kind::None || root != value)
      return fail(CallSiteDiagnosticKind::OwnershipTransferUnavailable,
                  arguments[index].span,
                  "Consume root/value identity is not definite", index);
    consumedRoots.push_back(root);
  }

  std::optional<IdentityState> resultRoot;
  if (contract.hasTrivialSingleNormalResultContract()) {
    const auto relation = contract.result().relation;
    if (relation.kind() ==
            ResultRelation::Kind::SameValueInstanceAsParameter ||
        relation.kind() == ResultRelation::Kind::ViewOfParameter) {
      const auto parameter = relation.parameterIndex();
      if (!parameter.has_value() || parameter->value() >= arguments.size())
        return fail(CallSiteDiagnosticKind::ResultRelationUnavailable,
                    callSpan,
                    "result relation has no positional actual argument");
      const auto index = static_cast<std::size_t>(parameter->value());
      resultRoot = arguments[index].lifetimeRoot;
      if (resultRoot->kind() == IdentityState::Kind::None)
        return fail(CallSiteDiagnosticKind::ResultRelationUnavailable,
                    arguments[index].span, "result root is unavailable",
                    index);
      if (contract.result().ownership == ResultOwnership::Borrowed) {
        if (arguments[index].temporary)
          return fail(CallSiteDiagnosticKind::LifetimeViolation,
                      arguments[index].span,
                      "borrowed result cannot outlive an argument temporary",
                      index);
        for (const auto consumed : consumedRoots)
          if (mayAlias(*resultRoot, consumed))
            return fail(
                CallSiteDiagnosticKind::LifetimeViolation,
                arguments[index].span,
                "borrowed result is rooted in a consumed ValueInstance",
                index);
      }
    } else if (relation.kind() == ResultRelation::Kind::Unspecified &&
               callableCompletionAllowsNormal(contract.completion())) {
      return fail(CallSiteDiagnosticKind::ResultRelationUnavailable, callSpan,
                  "unspecified result relation is insufficient at a call site");
    }
  }

  // Actual-root substitution also governs retention.
  for (const auto &retention : contract.capabilityRetentions()) {
    const auto parameter = retention.source.parameterIndex();
    if (!parameter.has_value() || parameter->value() >= arguments.size())
      return fail(CallSiteDiagnosticKind::InvalidCall, callSpan,
                  "retention source is outside the callable signature");
    const auto index = static_cast<std::size_t>(parameter->value());
    const auto root = arguments[index].lifetimeRoot;
    if (root.kind() == IdentityState::Kind::None)
      return fail(CallSiteDiagnosticKind::LifetimeViolation,
                  arguments[index].span,
                  "retained capability root is unavailable", index);
    for (const auto consumed : consumedRoots)
      if (mayAlias(root, consumed))
        return fail(CallSiteDiagnosticKind::LifetimeViolation,
                    arguments[index].span,
                    "retained capability is rooted in a consumed ValueInstance",
                    index);
  }

  // Phase B: materialize all transitions only after every validation passes.
  for (std::size_t n = 0; n < consumes.size(); ++n) {
    const auto index = consumes[n];
    const auto &argument = arguments[index];
    const auto consumed = consumedRoots[n];
    application.ownershipTransfers.push_back(CallOwnershipTransfer{
        ContractParameterIndex{static_cast<std::uint32_t>(index)}, consumed,
        argument.sourceBinding, argument.temporary,
        argument.ownsCleanupResponsibility});
    for (auto &binding : application.postCallerState) {
      // REPAIR-C: alias expiry applies to a CURRENT value capability.  An
      // uninitialized binding (or another no-current-value shape) has no
      // ValueInstance that could alias the consumed root.  Keep the existing
      // conservative mayAlias rule for initialized/possibly-current Unknown
      // roots; None means absence here, not an imprecise current root.
      if (binding.init == InitState::Uninitialized ||
          binding.value.kind() == IdentityState::Kind::None)
        continue;
      // Exact provenance always wins, including cross-typed views. When both
      // roots are abstract, different v0 value types are a proof that the
      // bindings do not denote the same logical ValueInstance.
      if ((!exact(binding.lifetimeRoot).has_value() ||
           !exact(consumed).has_value()) &&
          argument.type.kind == FunctionResultValueTypeKind::Mvm &&
          binding.type != *argument.type.mvmType)
        continue;
      if (!mayAlias(binding.lifetimeRoot, consumed))
        continue;
      if (argument.sourceBinding.has_value() &&
          binding.binding == *argument.sourceBinding) {
        binding.init = InitState::Uninitialized;
        binding.value = IdentityState::none();
        binding.ownership = CallArgumentOwnership::Unknown;
        binding.ownsCleanupResponsibility = false;
      } else {
        binding.capabilityValidity =
            exact(binding.lifetimeRoot).has_value() && exact(consumed).has_value()
                ? CallCapabilityValidity::ExpiredConsumedRoot
                : CallCapabilityValidity::MaybeExpiredConsumedRoot;
        application.aliasExpirations.push_back({binding.binding, consumed});
      }
    }
  }

  if (contract.hasTrivialSingleNormalResultContract() &&
      callableCompletionAllowsNormal(contract.completion())) {
    const auto ordinaryType = contract.ordinaryResultType();
    const auto ordinaryTransfer = contract.ordinaryResultTransfer();
    if (!ordinaryType.has_value())
      return fail(CallSiteDiagnosticKind::InvalidCall, callSpan,
                  "trivial callable has no ordinary result projection");
    application.result = AppliedCallResult{
        *ordinaryType, contract.result(), resultRoot, ordinaryTransfer};
  }
  return {std::move(application), std::nullopt};
}

} // namespace dualj::source
