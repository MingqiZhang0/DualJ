#include "DualJ/Source/SourceResultProducer.h"
#include "DualJ/Source/QuantitySymbol.h"
#include "DualJ/Semantics/PublicContractSerialization.h"

#include <algorithm>
#include <array>
#include <iostream>
#include <source_location>
#include <string>
#include <vector>

using namespace dualj::semantics;
using namespace dualj::source;

namespace {

std::size_t assertions = 0;
std::size_t aliasPairCertificates = 0;
std::size_t generatedThreeParameterCases = 0;
std::size_t consumeAtomicityCases = 0;
std::size_t aliasExpiryCases = 0;
std::size_t noCurrentExpiryCases = 0;
std::size_t resultRelationCases = 0;
std::size_t temporaryCases = 0;
std::size_t completionCases = 0;
std::size_t equivalenceCases = 0;
std::size_t compatibilityCases = 0;
std::size_t quantityCases = 0;
std::size_t realSourceFixtures = 0;
std::size_t controlFlowCallCases = 0;
std::size_t loopFixedPointCertificates = 0;
std::size_t largeStressCalls = 0;

bool expect(bool condition,
            std::source_location where = std::source_location::current()) {
  ++assertions;
  if (!condition)
    std::cerr << "failed callable assertion at " << where.line() << "\n";
  return condition;
}

enum class Mode { Read, Mutate, Consume };

SourceSpan span(std::size_t offset = 1) {
  const SourcePosition point{
      offset, 1, static_cast<std::uint32_t>(offset + 1)};
  return SourceSpan{point, point};
}

CanonicalCallableContract contract(
    std::span<const Mode> modes,
    CallableCompletion completion = CallableCompletion::NormalOnly,
    ResultContract result = ResultContract{
        ResultOwnership::Owned, ResultRelation::semanticallyIndependent()},
    std::optional<FunctionResultValueType> resultType =
        FunctionResultValueType::unit(),
    std::optional<FunctionResultTransferMode> transfer = std::nullopt,
    std::vector<LifetimeDependency> dependencies = {},
    std::vector<CapabilityRetention> retentions = {}) {
  std::vector<FunctionResultValueType> types(
      modes.size(),
      FunctionResultValueType::mvm(MvmTypeKind::VectorFloat64));
  std::vector<ParameterContract> parameters;
  for (std::size_t i = 0; i < modes.size(); ++i) {
    const bool consume = modes[i] == Mode::Consume;
    parameters.push_back(ParameterContract{
        ContractParameterIndex{static_cast<std::uint32_t>(i)},
        consume ? BoundaryOwnership::OwnershipTransferred
                : BoundaryOwnership::CallerRetains,
        consume ? std::optional<AccessPermission>{}
                : std::optional<AccessPermission>{
                      modes[i] == Mode::Mutate ? AccessPermission::Mutate
                                               : AccessPermission::Read},
        ShapePermission::ShapeStable, StoragePermission::StorageStable});
  }
  if (completion == CallableCompletion::AlwaysDiverges)
    resultType.reset();
  return CanonicalCallableContract{
      std::move(types), resultType, std::move(parameters), result,
      std::move(dependencies), std::move(retentions), {},
      ObservableSemantics{IoPermission::NoIO, PanicPermission::NoPanic,
                          NumericContract::Strict},
      completion, transfer};
}

ResolvedCallable resolved(CanonicalCallableContract value,
                          bool internal = false) {
  return {internal ? ResolvedCallableIdentity::internal(CallableSymbolId{7})
                   : ResolvedCallableIdentity::external(ExternalCallableId{7}),
          std::move(value)};
}

CallCallerBindingState state(std::uint64_t binding, std::uint64_t value,
                             bool owner = true,
                             std::optional<std::uint64_t> root = std::nullopt) {
  return {BindingId{binding}, MvmTypeKind::VectorFloat64,
          InitState::Initialized, IdentityState::exact(ValueInstanceId{value}),
          IdentityState::exact(ValueInstanceId{root.value_or(value)}),
          owner ? CallArgumentOwnership::Owned
                : CallArgumentOwnership::Borrowed,
          owner, CallCapabilityValidity::Valid};
}

EvaluatedCallArgument argument(const CallCallerBindingState &binding,
                               bool temporary = false) {
  return {FunctionResultValueType::mvm(binding.type), binding.value,
          binding.lifetimeRoot,
          temporary ? std::optional<BindingId>{} : binding.binding,
          binding.ownership, binding.ownsCleanupResponsibility, temporary,
          binding.capabilityValidity, span(binding.binding.value())};
}

bool atomicAndAliasMatrix() {
  constexpr std::array modes{Mode::Read, Mode::Mutate, Mode::Consume};
  for (const bool same : {false, true})
    for (const auto first : modes)
      for (const auto second : modes) {
        const std::array pair{first, second};
        auto callable = resolved(contract(pair));
        std::vector caller{state(1, 11), state(2, same ? 11 : 22)};
        std::vector actual{argument(caller[0]), argument(caller[1])};
        if (first != Mode::Consume) {
          actual[0].ownership = CallArgumentOwnership::Borrowed;
          actual[0].ownsCleanupResponsibility = false;
        }
        if (second != Mode::Consume) {
          actual[1].ownership = CallArgumentOwnership::Borrowed;
          actual[1].ownsCleanupResponsibility = false;
        }
        const auto before = caller;
        const auto applied =
            applyCanonicalCallSite(callable, actual, caller, span(50));
        const bool conflict = same && first == Mode::Consume &&
                              second == Mode::Consume;
        if (!expect(conflict ? !applied.application.has_value()
                             : applied.application.has_value()))
          return false;
        if (conflict) {
          ++consumeAtomicityCases;
          if (!expect(applied.diagnostic->kind ==
                          CallSiteDiagnosticKind::AliasConsumeConflict &&
                      caller == before && caller[0].init ==
                                              InitState::Initialized &&
                      caller[0].ownsCleanupResponsibility))
            return false;
        }
        ++aliasPairCertificates;
  }
  const std::array doubleConsume{Mode::Consume, Mode::Consume};
  auto only = state(9, 19);
  const std::array sameBindingArgs{argument(only), argument(only)};
  const std::array sameBindingCaller{only};
  const auto sameBinding = applyCanonicalCallSite(
      resolved(contract(doubleConsume)), sameBindingArgs, sameBindingCaller,
      span(55));
  ++consumeAtomicityCases;
  if (!expect(!sameBinding.application.has_value() &&
              sameBinding.diagnostic->kind ==
                  CallSiteDiagnosticKind::AliasConsumeConflict &&
              sameBindingCaller[0].init == InitState::Initialized))
    return false;

  auto unknownA = state(10, 20);
  auto unknownB = state(11, 21);
  unknownA.value = unknownA.lifetimeRoot = IdentityState::unknown();
  unknownB.value = unknownB.lifetimeRoot = IdentityState::unknown();
  const std::array unknownArgs{argument(unknownA), argument(unknownB)};
  const std::array unknownCaller{unknownA, unknownB};
  const auto unknown = applyCanonicalCallSite(
      resolved(contract(doubleConsume)), unknownArgs, unknownCaller, span(56));
  ++consumeAtomicityCases;
  return expect(aliasPairCertificates == 18 &&
                !unknown.application.has_value() &&
                unknown.diagnostic->kind ==
                    CallSiteDiagnosticKind::AliasConsumeConflict &&
                unknownCaller[0].init == InitState::Initialized);
}

bool aliasExpiryAndResultRoots() {
  const std::array consumeMode{Mode::Consume};
  auto owner = state(1, 41);
  auto alias = state(2, 99, false, 41);
  auto call = resolved(contract(consumeMode));
  const std::array actual{argument(owner)};
  const std::array caller{owner, alias};
  const auto applied = applyCanonicalCallSite(call, actual, caller, span(60));
  ++aliasExpiryCases;
  if (!expect(applied.application.has_value() &&
              applied.application->postCallerState[0].init ==
                  InitState::Uninitialized &&
              applied.application->postCallerState[1].capabilityValidity ==
                  CallCapabilityValidity::ExpiredConsumedRoot &&
              applied.application->aliasExpirations.size() == 1))
    return false;

  auto alias2 = state(3, 100, false, 41);
  const std::array callerWithTwoAliases{owner, alias, alias2};
  const auto twoExpired = applyCanonicalCallSite(
      call, actual, callerWithTwoAliases, span(60));
  ++aliasExpiryCases;
  if (!expect(twoExpired.application.has_value() &&
              twoExpired.application->aliasExpirations.size() == 2))
    return false;

  auto crossTypedView = state(5, 101, false, 41);
  crossTypedView.type = MvmTypeKind::Bool;
  const std::array callerWithCrossTypedView{owner, crossTypedView};
  const auto crossTypedExpired = applyCanonicalCallSite(
      call, actual, callerWithCrossTypedView, span(60));
  ++aliasExpiryCases;
  if (!expect(crossTypedExpired.application.has_value() &&
              crossTypedExpired.application->postCallerState[1]
                      .capabilityValidity ==
                  CallCapabilityValidity::ExpiredConsumedRoot))
    return false;

  auto passThrough = contract(
      consumeMode, CallableCompletion::NormalOnly,
      ResultContract{ResultOwnership::Owned,
                     ResultRelation::sameValueInstanceAs(
                         ContractParameterIndex{0})},
      FunctionResultValueType::mvm(MvmTypeKind::VectorFloat64),
      FunctionResultTransferMode::Move);
  const auto returned = applyCanonicalCallSite(
      resolved(passThrough), actual, callerWithTwoAliases, span(60));
  ++aliasExpiryCases;
  if (!expect(returned.application.has_value() &&
              returned.application->result->actualRoot ==
                  owner.lifetimeRoot &&
              returned.application->postCallerState[1].capabilityValidity ==
                  CallCapabilityValidity::ExpiredConsumedRoot))
    return false;
  auto newAlias = state(4, 200, false, 41);
  const std::array readMode{Mode::Read};
  const std::array newArgs{argument(newAlias)};
  const std::array newCaller{newAlias};
  const auto newlyDerived = applyCanonicalCallSite(
      resolved(contract(readMode)), newArgs, newCaller, span(60));
  ++aliasExpiryCases;
  if (!expect(newlyDerived.application.has_value() &&
              newCaller[0].capabilityValidity ==
                  CallCapabilityValidity::Valid))
    return false;

  const std::array mixed{Mode::Consume, Mode::Read};
  const auto p1 = ContractParameterIndex{1};
  auto borrowed = ResultContract{ResultOwnership::Borrowed,
                                 ResultRelation::viewOf(p1)};
  auto badContract = contract(
      mixed, CallableCompletion::NormalOnly, borrowed,
      FunctionResultValueType::mvm(MvmTypeKind::VectorFloat64), std::nullopt,
      {LifetimeDependency{ContractEntityRef::result(),
                          ContractEntityRef::parameter(p1)}});
  auto distinct0 = state(1, 51);
  auto sameAlias = state(2, 52, false, 51);
  std::array sameActual{argument(distinct0), argument(sameAlias)};
  std::array sameCaller{distinct0, sameAlias};
  const auto rejected = applyCanonicalCallSite(
      resolved(badContract), sameActual, sameCaller, span(61));
  ++resultRelationCases;
  if (!expect(!rejected.application.has_value() &&
              rejected.diagnostic->kind ==
                  CallSiteDiagnosticKind::LifetimeViolation &&
              sameCaller[0].init == InitState::Initialized))
    return false;

  auto distinct1 = state(2, 62, false);
  std::array distinctActual{argument(distinct0), argument(distinct1)};
  std::array distinctCaller{distinct0, distinct1};
  const auto accepted = applyCanonicalCallSite(
      resolved(contract(
          mixed, CallableCompletion::NormalOnly, borrowed,
          FunctionResultValueType::mvm(MvmTypeKind::VectorFloat64),
          std::nullopt,
          {LifetimeDependency{ContractEntityRef::result(),
                              ContractEntityRef::parameter(p1)}})),
      distinctActual, distinctCaller, span(62));
  ++resultRelationCases;
  if (!expect(accepted.application.has_value() &&
              accepted.application->result->actualRoot ==
                  distinctActual[1].lifetimeRoot))
    return false;

  const std::vector retention{
      CapabilityRetention{
          ContractEntityRef::parameter(p1), AccessPermission::Read,
          RetirementAnchor::entityLifetime(ContractEntityRef::result())}};
  const auto retained = applyCanonicalCallSite(
      resolved(contract(
          mixed, CallableCompletion::NormalOnly,
          ResultContract{ResultOwnership::Owned,
                         ResultRelation::semanticallyIndependent()},
          FunctionResultValueType::unit(), std::nullopt,
          {LifetimeDependency{ContractEntityRef::result(),
                              ContractEntityRef::parameter(p1)}},
          retention)),
      sameActual, sameCaller, span(63));
  ++resultRelationCases;
  if (!expect(!retained.application.has_value() &&
              retained.diagnostic->kind ==
                  CallSiteDiagnosticKind::LifetimeViolation))
    return false;

  // Hundreds of actual-root substitutions cross aliasing, temporary roots,
  // and completion without adding a second result-relation algorithm.
  for (int i = 0; i < 256; ++i) {
    auto left = state(1, 200 + i * 2);
    auto right = state(2, 201 + i * 2, false,
                       i % 2 == 0 ? std::optional<std::uint64_t>{200u +
                                                                 static_cast<unsigned>(i) * 2u}
                                  : std::optional<std::uint64_t>{});
    std::array generatedActual{argument(left), argument(right)};
    generatedActual[1].temporary = i % 4 == 3;
    std::array generatedCaller{left, right};
    const auto outcome = applyCanonicalCallSite(
        resolved(contract(
            mixed, CallableCompletion::NormalOnly, borrowed,
            FunctionResultValueType::mvm(MvmTypeKind::VectorFloat64),
            std::nullopt,
            {LifetimeDependency{ContractEntityRef::result(),
                                ContractEntityRef::parameter(p1)}})),
        generatedActual, generatedCaller, span(200 + i));
    const bool valid = i % 2 == 1 && i % 4 != 3;
    if (!expect(outcome.application.has_value() == valid))
      return false;
    ++resultRelationCases;
  }
  return true;
}

// REPAIR-C REG-C2/C3: absence is not an imprecise current root.  A binding
// with no current ValueInstance is outside alias-expiry eligibility, while an
// initialized Unknown-root binding remains conservatively maybe-aliasing and
// a real exact alias remains expired by aliasExpiryAndResultRoots above.
bool noCurrentBindingIsNotAnAliasCandidate() {
  const std::array consumeMode{Mode::Consume};
  auto owner = state(31, 410);
  auto noCurrent = state(32, 420, false);
  noCurrent.init = InitState::Uninitialized;
  noCurrent.value = IdentityState::none();
  noCurrent.lifetimeRoot = IdentityState::none();
  noCurrent.ownership = CallArgumentOwnership::Unknown;
  noCurrent.ownsCleanupResponsibility = false;
  const std::array actual{argument(owner)};
  const std::array caller{owner, noCurrent};
  const auto applied = applyCanonicalCallSite(
      resolved(contract(consumeMode)), actual, caller, span(63));
  ++noCurrentExpiryCases;
  if (!expect(applied.application.has_value() &&
              applied.application->postCallerState[0].init ==
                  InitState::Uninitialized &&
              applied.application->postCallerState[1] == noCurrent &&
              applied.application->aliasExpirations.empty()))
    return false;

  auto unknownCurrent = state(33, 430, false);
  unknownCurrent.value = IdentityState::unknown();
  unknownCurrent.lifetimeRoot = IdentityState::unknown();
  const std::array unknownCaller{owner, unknownCurrent};
  const auto conservative = applyCanonicalCallSite(
      resolved(contract(consumeMode)), actual, unknownCaller, span(64));
  ++noCurrentExpiryCases;
  if (!expect(conservative.application.has_value() &&
              conservative.application->postCallerState[1]
                      .capabilityValidity ==
                  CallCapabilityValidity::MaybeExpiredConsumedRoot &&
              conservative.application->aliasExpirations.size() == 1))
    return false;

  // A current value whose root authority is absent is not the no-value case:
  // it must continue through the same conservative fail-closed alias rule.
  auto rootlessCurrent = state(34, 440, false);
  rootlessCurrent.lifetimeRoot = IdentityState::none();
  const std::array rootlessCaller{owner, rootlessCurrent};
  const auto rootlessConservative = applyCanonicalCallSite(
      resolved(contract(consumeMode)), actual, rootlessCaller, span(65));
  ++noCurrentExpiryCases;
  if (!expect(rootlessConservative.application.has_value() &&
              rootlessConservative.application->postCallerState[1]
                      .capabilityValidity ==
                  CallCapabilityValidity::MaybeExpiredConsumedRoot &&
              rootlessConservative.application->aliasExpirations.size() == 1))
    return false;

  auto realAlias = state(35, 450, false, 410);
  const std::array aliasCaller{owner, realAlias};
  const auto exactAliasExpiry = applyCanonicalCallSite(
      resolved(contract(consumeMode)), actual, aliasCaller, span(66));
  ++noCurrentExpiryCases;
  return expect(exactAliasExpiry.application.has_value() &&
                exactAliasExpiry.application->postCallerState[1]
                        .capabilityValidity ==
                    CallCapabilityValidity::ExpiredConsumedRoot &&
                exactAliasExpiry.application->aliasExpirations.size() == 1);
}

bool temporariesAndCompletion() {
  for (const auto mode : {Mode::Read, Mode::Mutate, Mode::Consume}) {
    const std::array one{mode};
    auto temporary = state(100 + static_cast<int>(mode), 80);
    auto actual = argument(temporary, true);
    if (mode != Mode::Consume) {
      actual.ownership = CallArgumentOwnership::Owned;
      actual.ownsCleanupResponsibility = true;
    }
    const std::array args{actual};
    const std::array<CallCallerBindingState, 0> noNamed{};
    const auto applied = applyCanonicalCallSite(
        resolved(contract(one)), args, noNamed, span(70));
    if (!expect(applied.application.has_value()))
      return false;
    if (mode == Mode::Consume &&
        !expect(applied.application->ownershipTransfers.size() == 1 &&
                applied.application->ownershipTransfers[0].sourceWasTemporary))
      return false;
    ++temporaryCases;
  }

  const std::array read{Mode::Read};
  auto source = state(1, 91, false);
  for (const auto completion : {CallableCompletion::NormalOnly,
                                CallableCompletion::MayDiverge,
                                CallableCompletion::AlwaysDiverges}) {
    const std::array args{argument(source)};
    const std::array caller{source};
    const auto applied = applyCanonicalCallSite(
        resolved(contract(read, completion)), args, caller, span(71));
    if (!expect(applied.application.has_value() &&
                applied.application->completion == completion &&
                applied.application->result.has_value() ==
                    callableCompletionAllowsNormal(completion)))
      return false;
    ++completionCases;
  }
  const auto normalEvidence = FunctionCompletionAnalysis{
      FunctionExitCoverage::Complete,
      FunctionResultTypeAnalysis::uniform(FunctionResultValueType::unit()),
      false};
  const auto mixedEvidence = FunctionCompletionAnalysis{
      FunctionExitCoverage::Complete,
      FunctionResultTypeAnalysis::uniform(FunctionResultValueType::unit()),
      true};
  if (!expect(projectCallableCompletion(normalEvidence) ==
                  CallableCompletion::NormalOnly &&
              projectCallableCompletion(mixedEvidence) ==
                  CallableCompletion::MayDiverge &&
              projectCallableCompletion(
                  FunctionCompletionAnalysis::allDiverging()) ==
                  CallableCompletion::AlwaysDiverges))
    return false;
  completionCases += 3;
  return true;
}

bool generatedCases() {
  constexpr std::array modes{Mode::Read, Mode::Mutate, Mode::Consume};
  constexpr std::array completions{
      CallableCompletion::NormalOnly, CallableCompletion::MayDiverge,
      CallableCompletion::AlwaysDiverges};
  for (const auto a : modes)
    for (const auto b : modes)
      for (const auto c : modes)
        for (int partition = 0; partition < 5; ++partition)
          for (const auto completion : completions) {
            const std::array modeSet{a, b, c};
            std::array caller{state(1, 101), state(2, 102), state(3, 103)};
            if (partition == 1) caller[1] = state(2, 101);
            if (partition == 2) caller[2] = state(3, 101);
            if (partition == 3) caller[2] = state(3, 102);
            if (partition == 4) {
              caller[1] = state(2, 101);
              caller[2] = state(3, 101);
            }
            std::array actual{argument(caller[0]), argument(caller[1]),
                              argument(caller[2])};
            for (std::size_t i = 0; i < 3; ++i)
              if (modeSet[i] != Mode::Consume) {
                actual[i].ownership = CallArgumentOwnership::Borrowed;
                actual[i].ownsCleanupResponsibility = false;
              }
            const auto before = caller;
            const auto applied = applyCanonicalCallSite(
                resolved(contract(modeSet, completion)), actual, caller,
                span(100 + generatedThreeParameterCases));
            bool duplicate = false;
            for (std::size_t i = 0; i < 3; ++i)
              for (std::size_t j = i + 1; j < 3; ++j)
                duplicate = duplicate ||
                            (modeSet[i] == Mode::Consume &&
                             modeSet[j] == Mode::Consume &&
                             caller[i].lifetimeRoot == caller[j].lifetimeRoot);
            if (!expect(applied.application.has_value() == !duplicate ||
                        (applied.diagnostic.has_value() &&
                         applied.diagnostic->kind ==
                             CallSiteDiagnosticKind::AliasConsumeConflict)) ||
                !expect(caller == before))
              return false;
            ++generatedThreeParameterCases;
          }

  for (const auto oldCompletion : completions)
    for (const auto newCompletion : completions) {
      const auto decision = classifyCallableCompletionCompatibility(
          oldCompletion, newCompletion);
      const bool expected =
          (!callableCompletionAllowsNormal(newCompletion) ||
           callableCompletionAllowsNormal(oldCompletion)) &&
          (!callableCompletionAllowsDivergence(newCompletion) ||
           callableCompletionAllowsDivergence(oldCompletion));
      if (!expect((decision == CompatibilityDecision::Compatible) == expected))
        return false;
      ++compatibilityCases;
    }
  // Repeat the finite directional certificate over parameter access and
  // completion products to make Breaking-dominates behavior explicit.
  for (int repeat = 0; repeat < 40; ++repeat)
    for (const auto oldAccess : {AccessPermission::Read,
                                 AccessPermission::Mutate})
      for (const auto newAccess : {AccessPermission::Read,
                                   AccessPermission::Mutate}) {
        const auto access = classifyAccessCompatibility(oldAccess, newAccess);
        if (!expect(access == CompatibilityDecision::Compatible ||
                    access == CompatibilityDecision::Breaking))
          return false;
        ++compatibilityCases;
      }
  return expect(generatedThreeParameterCases == 405 &&
                compatibilityCases == 169);
}

bool equivalenceAndSource() {
  const std::array read{Mode::Read};
  auto canonical = contract(read);
  auto value = state(1, 121, false);
  const std::array args{argument(value)};
  const std::array caller{value};
  const auto internal = applyCanonicalCallSite(
      resolved(canonical, true), args, caller, span(120));
  const auto external = applyCanonicalCallSite(
      resolved(canonical, false), args, caller, span(120));
  ++equivalenceCases;
  if (!expect(internal.application.has_value() &&
              external.application.has_value() &&
              internal.application->postCallerState ==
                  external.application->postCallerState &&
              internal.application->parameterRelations.size() ==
                  external.application->parameterRelations.size() &&
              internal.application->completion ==
                  external.application->completion))
    return false;

  const std::array mutate{Mode::Mutate};
  for (const auto modes : {std::span<const Mode>{mutate}}) {
    auto semantic = contract(modes);
    const auto lhs = applyCanonicalCallSite(
        resolved(semantic, true), args, caller, span(121));
    const auto rhs = applyCanonicalCallSite(
        resolved(semantic, false), args, caller, span(121));
    if (!expect(lhs.application.has_value() && rhs.application.has_value() &&
                lhs.application->postCallerState ==
                    rhs.application->postCallerState))
      return false;
    ++equivalenceCases;
  }
  const std::array consumeOne{Mode::Consume};
  auto pass = contract(
      consumeOne, CallableCompletion::NormalOnly,
      ResultContract{ResultOwnership::Owned,
                     ResultRelation::sameValueInstanceAs(
                         ContractParameterIndex{0})},
      FunctionResultValueType::mvm(MvmTypeKind::VectorFloat64),
      FunctionResultTransferMode::Move);
  auto owned = state(8, 128);
  const std::array ownedArgs{argument(owned)};
  const std::array ownedCaller{owned};
  const auto internalPass = applyCanonicalCallSite(
      resolved(pass, true), ownedArgs, ownedCaller, span(122));
  const auto externalPass = applyCanonicalCallSite(
      resolved(pass, false), ownedArgs, ownedCaller, span(122));
  ++equivalenceCases;
  if (!expect(internalPass.application.has_value() &&
              externalPass.application.has_value() &&
              internalPass.application->ownershipTransfers.size() == 1 &&
              internalPass.application->result->actualRoot ==
                  externalPass.application->result->actualRoot))
    return false;

  const std::array internalEvidence{
      std::pair{CallableSymbolId{10}, canonical},
      std::pair{CallableSymbolId{11}, contract(mutate)},
      std::pair{CallableSymbolId{12}, pass}};
  SourceCanonicalCallableAuthority internalAdapter{{}, internalEvidence};
  for (std::size_t i = 0; i < internalEvidence.size(); ++i) {
    const auto adapted = internalAdapter.resolveInternal(
        internalEvidence[i].first,
        internalEvidence[i].second.parameterTypes(), span(123 + i));
    if (!expect(adapted.status == CallableResolutionStatus::Resolved &&
                adapted.callable->identity.kind() ==
                    ResolvedCallableKind::Internal &&
                adapted.callable->contract == internalEvidence[i].second))
      return false;
  }

  const std::array consume{Mode::Consume};
  std::vector<SourceCanonicalCallableDeclaration> declarations{
      {ExternalCallableId{100}, "inspect", contract(read)},
      {ExternalCallableId{101}, "take", contract(consume)},
      {ExternalCallableId{103}, "mutate_temp", contract(mutate)},
      {ExternalCallableId{104}, "take_return", pass},
      {ExternalCallableId{102}, "condition",
       CanonicalCallableContract{
           {FunctionResultValueType::mvm(MvmTypeKind::VectorFloat64)},
           FunctionResultValueType::mvm(MvmTypeKind::Bool),
           {ParameterContract{ContractParameterIndex{0},
                              BoundaryOwnership::CallerRetains,
                              AccessPermission::Read,
                              ShapePermission::ShapeStable,
                              StoragePermission::StorageStable}},
           ResultContract{ResultOwnership::Owned,
                          ResultRelation::semanticallyIndependent()},
           {}, {}, {},
           ObservableSemantics{IoPermission::NoIO, PanicPermission::NoPanic,
                               NumericContract::Strict},
           CallableCompletion::NormalOnly,
           FunctionResultTransferMode::Copy}},
      {ExternalCallableId{105}, "iterable",
       CanonicalCallableContract{
           {FunctionResultValueType::mvm(MvmTypeKind::VectorFloat64)},
           FunctionResultValueType::mvm(MvmTypeKind::Int64),
           {ParameterContract{ContractParameterIndex{0},
                              BoundaryOwnership::CallerRetains,
                              AccessPermission::Read,
                              ShapePermission::ShapeStable,
                              StoragePermission::StorageStable}},
           ResultContract{ResultOwnership::Owned,
                          ResultRelation::semanticallyIndependent()},
           {}, {}, {},
           ObservableSemantics{IoPermission::NoIO, PanicPermission::NoPanic,
                               NumericContract::Strict},
           CallableCompletion::NormalOnly,
           FunctionResultTransferMode::Copy}}};
  const auto vectorType =
      FunctionResultValueType::mvm(MvmTypeKind::VectorFloat64);
  const std::vector<SourceKnownCallable> legacy{
      {"make_vector", {},
       SourceExternalResultSemantic::normal(
           vectorType, FunctionResultOwnership::Owned,
           SourceExternalRelationKind::SemanticallyIndependent, std::nullopt,
           SourceExternalOwnedTransferKind::Move)}};
  class Discard final : public SourceDiscardabilityAuthority {
    SourceDiscardabilityDecision query(const SourceDiscardQuery &) const override {
      return SourceDiscardabilityDecision::Allowed;
    }
  } discard;
  class Iteration final : public SourceIterationAuthority {
    SourceIterationResolution
    resolve(const SourceIterationQuery &query) const override {
      if (query.iterableType ==
          FunctionResultValueType::mvm(MvmTypeKind::Int64))
        return SourceIterationResolution::knownFreshOwnedElement(
            FunctionResultValueType::mvm(MvmTypeKind::Float64));
      return SourceIterationResolution::unknown();
    }
  } iteration;
  const SourceSemanticAuthorities authorities{legacy, discard, iteration,
                                               declarations};
  constexpr std::string_view source = R"duj(function call_pipeline(VectorFloat64 v) -> Unit
  inspect(v)
  inspect(v)
  x = make_vector()
  take(consuming x)
  ()
end
)duj";
  const auto analysis = analyzeDualJSourceResultsIntrinsicOnly(source, authorities);
  ++realSourceFixtures;
  if (!expect(analysis.syntaxDiagnostics.empty() &&
              analysis.functions.size() == 1 &&
              analysis.functions[0].diagnostics.empty() &&
              analysis.controlFlow.functions.size() == 1 &&
              analysis.controlFlow.functions[0].diagnostics.empty()))
    return false;

  constexpr std::string_view internalSource = R"duj(
function local_read(VectorFloat64 v) -> Unit
  ()
end
function local_caller(VectorFloat64 v) -> Unit
  local_read(v)
  ()
end
)duj";
  const auto internalParsed = parseDualJSource(internalSource);
  const auto internalLexical =
      resolveSourceSyntaxLexically(internalParsed);
  const auto internalDeclaration = std::find_if(
      internalLexical.declarations.begin(), internalLexical.declarations.end(),
      [](const SourceLexicalDeclarationRecord &candidate) {
        return candidate.kind == SourceLexicalDeclarationKind::FunctionSymbol &&
               candidate.name == "local_read" && candidate.symbol.has_value();
      });
  if (!expect(internalDeclaration != internalLexical.declarations.end()))
    return false;
  const std::array internalSourceEvidence{
      std::pair{*internalDeclaration->symbol, contract(read)}};
  const SourceSemanticAuthorities internalAuthorities{
      legacy, discard, iteration, declarations, internalSourceEvidence};
  const auto internalSourceAnalysis =
      analyzeDualJSourceResultsIntrinsicOnly(internalSource, internalAuthorities);
  ++realSourceFixtures;
  if (!expect(internalSourceAnalysis.syntaxDiagnostics.empty() &&
              internalSourceAnalysis.functions.size() == 2 &&
              internalSourceAnalysis.functions[0].diagnostics.empty() &&
              internalSourceAnalysis.functions[1].diagnostics.empty() &&
              internalSourceAnalysis.controlFlow.functions.size() == 2 &&
              internalSourceAnalysis.controlFlow.functions[1]
                  .diagnostics.empty()))
    return false;

  constexpr std::string_view loopSource = R"duj(function call_loop(VectorFloat64 v) -> Unit
  while condition(v)
    inspect(v)
  end
  ()
end
)duj";
  const auto loop = analyzeDualJSourceResultsIntrinsicOnly(loopSource, authorities);
  ++realSourceFixtures;
  ++loopFixedPointCertificates;
  ++controlFlowCallCases;
  if (!expect(loop.functions.size() == 1 &&
              loop.functions[0].diagnostics.empty() &&
              loop.controlFlow.functions[0].valueInstanceAllocations == 0 &&
              !loop.controlFlow.functions[0].loops.empty()))
    return false;

  constexpr std::string_view branchAndIterableSource = R"duj(
function call_if(VectorFloat64 v) -> Unit
  if condition(v)
    inspect(v)
  else
    inspect(v)
  end
  ()
end
function call_iterable(VectorFloat64 v) -> Unit
  for element in iterable(v)
    inspect(v)
  end
  ()
end
)duj";
  const auto branchAndIterable =
      analyzeDualJSourceResultsIntrinsicOnly(branchAndIterableSource, authorities);
  ++realSourceFixtures;
  controlFlowCallCases += 2;
  if (!expect(branchAndIterable.syntaxDiagnostics.empty() &&
              branchAndIterable.functions.size() == 2 &&
              branchAndIterable.functions[0].diagnostics.empty() &&
              branchAndIterable.functions[1].diagnostics.empty() &&
              branchAndIterable.controlFlow.functions.size() == 2 &&
              branchAndIterable.controlFlow.functions[0].diagnostics.empty() &&
              branchAndIterable.controlFlow.functions[1].diagnostics.empty()))
    return false;

  constexpr std::string_view temporarySource = R"duj(function read_temp() -> Unit
  inspect(make_vector())
  ()
end
function mutate_temporary() -> Unit
  mutate_temp(make_vector())
  ()
end
function consume_temp() -> Unit
  take(make_vector())
  ()
end
function temp_then_diverge() -> Unit
  inspect(make_vector(), panic())
end
function borrow_temp() -> VectorFloat64
  view(make_vector())
end
)duj";
  const auto temporaries =
      analyzeDualJSourceResultsIntrinsicOnly(temporarySource, authorities);
  ++realSourceFixtures;
  temporaryCases += 5;
  if (!expect(temporaries.functions.size() == 5 &&
              temporaries.functions[0].activeCleanupCount == 0 &&
              temporaries.functions[1].activeCleanupCount == 0 &&
              temporaries.functions[2].activeCleanupCount == 0 &&
              temporaries.functions[3].activeCleanupCount == 0 &&
              !temporaries.functions[4].diagnostics.empty()))
    return false;

  constexpr std::string_view passThroughSource = R"duj(function pass_through() -> VectorFloat64
  x = make_vector()
  r = take_return(consuming x)
  r
end
)duj";
  const auto passThroughAnalysis =
      analyzeDualJSourceResultsIntrinsicOnly(passThroughSource, authorities);
  ++realSourceFixtures;
  ++resultRelationCases;
  if (!expect(passThroughAnalysis.functions.size() == 1 &&
              passThroughAnalysis.functions[0].diagnostics.empty() &&
              passThroughAnalysis.functions[0].observations.size() == 1 &&
              passThroughAnalysis.functions[0]
                      .observations[0]
                      .exitObservation.relation->kind ==
                  FunctionResultRelationKind::SameValueInstanceAs))
    return false;

  // Step-234 spelling bytes: the source contains two ASCII backslashes.
  constexpr std::string_view quantitySource =
      "function q(VectorFloat64 \\\\psi) -> Unit\n  inspect(\\\\psi)\n  ()\nend\n";
  const auto quantity = analyzeDualJSourceResultsIntrinsicOnly(quantitySource, authorities);
  ++quantityCases;
  ++realSourceFixtures;
  if (!expect(quantitySource.find("\\\\psi") != std::string_view::npos &&
              quantity.syntaxDiagnostics.empty() &&
              quantity.functions.size() == 1 &&
              quantity.functions[0].diagnostics.empty()))
    return false;

  std::string allQuantities;
  std::size_t ordinal = 0;
  for (const auto &entry : quantitySymbolCatalog()) {
    allQuantities += "function q" + std::to_string(ordinal++) + "(VectorFloat64 \\\\" +
                     std::string{entry.sourceCommand} +
                     ") -> Unit\n  inspect(\\\\" +
                     std::string{entry.sourceCommand} + ")\n  ()\nend\n";
    ++quantityCases;
  }
  const auto allQuantityAnalysis =
      analyzeDualJSourceResultsIntrinsicOnly(allQuantities, authorities);
  ++realSourceFixtures;
  if (!expect(quantitySymbolCatalog().size() == 41 &&
              allQuantityAnalysis.syntaxDiagnostics.empty() &&
              allQuantityAnalysis.functions.size() == 41))
    return false;
  for (const auto &function : allQuantityAnalysis.functions)
    if (!expect(function.diagnostics.empty()))
      return false;

  const std::array<std::string, 5> effectNames{
      "x", "\\\\psi", "\\\\Sigma", "\\\\pi", "\\\\hbar"};
  std::string quantityEffects;
  for (std::size_t i = 0; i < effectNames.size(); ++i) {
    quantityEffects += "function qm" + std::to_string(i) + "() -> Unit\n  " +
                       effectNames[i] +
                       " = make_vector()\n  mutate_temp(" + effectNames[i] +
                       ")\n  ()\nend\n";
    quantityEffects += "function qc" + std::to_string(i) + "() -> Unit\n  " +
                       effectNames[i] + " = make_vector()\n  take(consuming " +
                       effectNames[i] + ")\n  ()\nend\n";
    if (i != 0)
      quantityCases += 2;
  }
  const auto quantityEffectAnalysis =
      analyzeDualJSourceResultsIntrinsicOnly(quantityEffects, authorities);
  ++realSourceFixtures;
  if (!expect(quantityEffectAnalysis.syntaxDiagnostics.empty() &&
              quantityEffectAnalysis.functions.size() == 10))
    return false;
  for (const auto &function : quantityEffectAnalysis.functions)
    if (!expect(function.diagnostics.empty()))
      return false;

  std::string stress = "function stress(VectorFloat64 v) -> Unit\n";
  for (int i = 0; i < 300; ++i) {
    stress += "  inspect(v)\n";
    ++largeStressCalls;
  }
  stress += "  ()\nend\n";
  const auto stressed = analyzeDualJSourceResultsIntrinsicOnly(stress, authorities);
  ++realSourceFixtures;
  if (!expect(stressed.functions.size() == 1 &&
              stressed.functions[0].diagnostics.empty()))
    return false;

  const auto normalBytes =
      computeCanonicalContractCoreV0Fingerprint(canonical.publicView());
  auto mixedCompletion = contract(read, CallableCompletion::MayDiverge);
  const auto mixedBytes = computeCanonicalContractCoreV0Fingerprint(
      mixedCompletion.publicView());
  return expect(normalBytes.has_value() && mixedBytes.has_value() &&
                *normalBytes != *mixedBytes);
}

} // namespace

int main() {
  if (!atomicAndAliasMatrix() || !aliasExpiryAndResultRoots() ||
      !noCurrentBindingIsNotAnAliasCandidate() ||
      !temporariesAndCompletion() || !generatedCases() ||
      !equivalenceAndSource())
    return 1;
  std::cout << "CALLABLE_INVOCATION_TESTS_PASS assertions=" << assertions
            << " real_source_fixtures=" << realSourceFixtures
            << " alias_pair_certificates=" << aliasPairCertificates
            << " generated_three_parameter_cases="
            << generatedThreeParameterCases
            << " consume_atomicity_cases=" << consumeAtomicityCases
            << " alias_expiry_cases=" << aliasExpiryCases
            << " no_current_expiry_cases=" << noCurrentExpiryCases
            << " result_relation_cases=" << resultRelationCases
            << " temporary_cases=" << temporaryCases
            << " completion_cases=" << completionCases
            << " internal_external_equivalence_cases=" << equivalenceCases
            << " compatibility_cases=" << compatibilityCases
            << " quantity_cases=" << quantityCases
            << " control_flow_call_cases=" << controlFlowCallCases << "\n";
  std::cout << "CALLABLE_INVOCATION_STRESS loop_fixed_point_certificates="
            << loopFixedPointCertificates
            << " large_stress_calls=" << largeStressCalls << "\n";
  return 0;
}
