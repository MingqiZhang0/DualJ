#include "DualJ/Source/CallableInvocation.h"

#include "DualJ/Semantics/SemanticState.h"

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
} // namespace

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
      // cleanup responsibility. Nominal types carry no intrinsic
      // semantics; without a TypeUniverse their cleanup requirement is
      // unavailable and the transfer cannot be authorized.
      const auto argumentSemantics =
          semantics::intrinsicTypeSemantics(*argument.type.mvmType);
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

  const auto relation = contract.result().relation;
  std::optional<IdentityState> resultRoot;
  if (relation.kind() == ResultRelation::Kind::SameValueInstanceAsParameter ||
      relation.kind() == ResultRelation::Kind::ViewOfParameter) {
    const auto parameter = relation.parameterIndex();
    if (!parameter.has_value() || parameter->value() >= arguments.size())
      return fail(CallSiteDiagnosticKind::ResultRelationUnavailable, callSpan,
                  "result relation has no positional actual argument");
    const auto index = static_cast<std::size_t>(parameter->value());
    resultRoot = arguments[index].lifetimeRoot;
    if (resultRoot->kind() == IdentityState::Kind::None)
      return fail(CallSiteDiagnosticKind::ResultRelationUnavailable,
                  arguments[index].span,
                  "result root is unavailable", index);
    if (contract.result().ownership == ResultOwnership::Borrowed) {
      if (arguments[index].temporary)
        return fail(CallSiteDiagnosticKind::LifetimeViolation,
                    arguments[index].span,
                    "borrowed result cannot outlive an argument temporary",
                    index);
      for (const auto consumed : consumedRoots)
        if (mayAlias(*resultRoot, consumed))
          return fail(CallSiteDiagnosticKind::LifetimeViolation,
                      arguments[index].span,
                      "borrowed result is rooted in a consumed ValueInstance",
                      index);
    }
  } else if (relation.kind() == ResultRelation::Kind::Unspecified &&
             callableCompletionAllowsNormal(contract.completion())) {
    return fail(CallSiteDiagnosticKind::ResultRelationUnavailable, callSpan,
                "unspecified result relation is insufficient at a call site");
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

  if (callableCompletionAllowsNormal(contract.completion()))
    application.result = AppliedCallResult{
        *contract.resultType(), contract.result(), resultRoot,
        contract.resultTransfer()};
  return {std::move(application), std::nullopt};
}

} // namespace dualj::source
