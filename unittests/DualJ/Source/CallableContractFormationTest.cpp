#include <array>
#include <algorithm>
#include <fstream>
#include <iostream>
#include <optional>
#include <source_location>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "DualJ/Semantics/PublicContractSerialization.h"
#include "DualJ/Source/SourceCallableContractFormation.h"

using namespace dualj::semantics;
using namespace dualj::source;

#ifndef DUALJ_SOURCE_FIXTURE_DIR
#error "DUALJ_SOURCE_FIXTURE_DIR must name the source fixture directory"
#endif

namespace {

std::size_t assertionCount = 0;
std::size_t stateTransitionCases = 0;
std::size_t privateInferenceCases = 0;
std::size_t transitiveAccessCases = 0;
std::size_t transitiveResultCases = 0;
std::size_t conformanceCases = 0;
std::size_t ownershipCases = 0;
std::size_t recursiveCases = 0;
std::size_t realSourceFixtures = 0;

[[nodiscard]] bool
expect(bool condition,
       std::source_location location = std::source_location::current()) {
  ++assertionCount;
  if (!condition)
    std::cerr << "failed contract-formation assertion at " << location.line()
              << "\n";
  return condition;
}

class TestDiscardability final : public SourceDiscardabilityAuthority {
public:
  [[nodiscard]] SourceDiscardabilityDecision
  query(const SourceDiscardQuery &) const override {
    return SourceDiscardabilityDecision::Allowed;
  }
};

class TestIteration final : public SourceIterationAuthority {
public:
  [[nodiscard]] SourceIterationResolution
  resolve(const SourceIterationQuery &) const override {
    return SourceIterationResolution::unknown();
  }
};

TestDiscardability discardability;
TestIteration iteration;

[[nodiscard]] std::string fixture(std::string_view name) {
  std::ifstream input(std::string{DUALJ_SOURCE_FIXTURE_DIR} + "/" +
                      std::string{name});
  std::ostringstream buffer;
  buffer << input.rdbuf();
  return buffer.str();
}

[[nodiscard]] FunctionResultValueType vec() {
  return FunctionResultValueType::mvm(MvmTypeKind::VectorFloat64);
}
[[nodiscard]] FunctionResultValueType f64() {
  return FunctionResultValueType::mvm(MvmTypeKind::Float64);
}
[[nodiscard]] FunctionResultValueType i64() {
  return FunctionResultValueType::mvm(MvmTypeKind::Int64);
}

[[nodiscard]] ParameterContract readParameter(std::uint32_t position) {
  return ParameterContract{ContractParameterIndex{position},
                           BoundaryOwnership::CallerRetains,
                           AccessPermission::Read, ShapePermission::ShapeStable,
                           StoragePermission::StorageStable};
}

[[nodiscard]] ParameterContract mutateParameter(std::uint32_t position) {
  return ParameterContract{ContractParameterIndex{position},
                           BoundaryOwnership::CallerRetains,
                           AccessPermission::Mutate,
                           ShapePermission::ShapeStable,
                           StoragePermission::StorageStable};
}

[[nodiscard]] ParameterContract consumeParameter(std::uint32_t position) {
  return ParameterContract{ContractParameterIndex{position},
                           BoundaryOwnership::OwnershipTransferred,
                           std::nullopt, ShapePermission::ShapeStable,
                           StoragePermission::StorageStable};
}

[[nodiscard]] ObservableSemantics strictObservable() {
  return ObservableSemantics{IoPermission::NoIO, PanicPermission::NoPanic,
                             NumericContract::Strict};
}

// External canonical declarations are the host boundary: they model library
// callables whose contracts arrive as validated declarations (Step 236
// external path), never as source body inference.
[[nodiscard]] std::vector<SourceCanonicalCallableDeclaration>
standardExternals() {
  std::vector<SourceCanonicalCallableDeclaration> externals;
  externals.push_back(SourceCanonicalCallableDeclaration{
      ExternalCallableId{1}, "touch",
      CanonicalCallableContract{
          {vec()}, FunctionResultValueType::unit(), {mutateParameter(0)},
          ResultContract{ResultOwnership::Owned,
                         ResultRelation::semanticallyIndependent()},
          {}, {}, {}, strictObservable(), CallableCompletion::NormalOnly,
          std::nullopt}});
  externals.push_back(SourceCanonicalCallableDeclaration{
      ExternalCallableId{2}, "read_out",
      CanonicalCallableContract{
          {vec()}, f64(), {readParameter(0)},
          ResultContract{ResultOwnership::Owned,
                         ResultRelation::semanticallyIndependent()},
          {}, {}, {}, strictObservable(), CallableCompletion::NormalOnly,
          FunctionResultTransferMode::Copy}});
  externals.push_back(SourceCanonicalCallableDeclaration{
      ExternalCallableId{3}, "take",
      CanonicalCallableContract{
          {vec()}, FunctionResultValueType::unit(), {consumeParameter(0)},
          ResultContract{ResultOwnership::Owned,
                         ResultRelation::semanticallyIndependent()},
          {}, {}, {}, strictObservable(), CallableCompletion::NormalOnly,
          std::nullopt}});
  externals.push_back(SourceCanonicalCallableDeclaration{
      ExternalCallableId{4}, "panic",
      CanonicalCallableContract{
          {}, std::nullopt, {},
          ResultContract{ResultOwnership::Owned,
                         ResultRelation::semanticallyIndependent()},
          {}, {}, {},
          ObservableSemantics{IoPermission::NoIO, PanicPermission::MayPanic,
                              NumericContract::Strict},
          CallableCompletion::AlwaysDiverges, std::nullopt}});
  externals.push_back(SourceCanonicalCallableDeclaration{
      ExternalCallableId{5}, "make_vector",
      CanonicalCallableContract{
          {}, vec(), {},
          ResultContract{ResultOwnership::Owned,
                         ResultRelation::semanticallyIndependent()},
          {}, {}, {}, strictObservable(), CallableCompletion::NormalOnly,
          FunctionResultTransferMode::Move}});
  const auto p0 = ContractParameterIndex{0};
  externals.push_back(SourceCanonicalCallableDeclaration{
      ExternalCallableId{6}, "head",
      CanonicalCallableContract{
          {vec()}, f64(), {readParameter(0)},
          ResultContract{ResultOwnership::Borrowed,
                         ResultRelation::viewOf(p0)},
          {LifetimeDependency{ContractEntityRef::result(),
                              ContractEntityRef::parameter(p0)}},
          {}, {}, strictObservable(), CallableCompletion::NormalOnly,
          std::nullopt}});
  externals.push_back(SourceCanonicalCallableDeclaration{
      ExternalCallableId{7}, "identity_of",
      CanonicalCallableContract{
          {vec()}, vec(), {readParameter(0)},
          ResultContract{ResultOwnership::Borrowed,
                         ResultRelation::sameValueInstanceAs(p0)},
          {LifetimeDependency{ContractEntityRef::result(),
                              ContractEntityRef::parameter(p0)}},
          {}, {}, strictObservable(), CallableCompletion::NormalOnly,
          std::nullopt}});
  return externals;
}

[[nodiscard]] SourceSemanticAuthorities
authoritiesWith(std::span<const SourceCanonicalCallableDeclaration> externals) {
  static const std::vector<SourceKnownCallable> legacy;
  return SourceSemanticAuthorities{legacy, discardability, iteration,
                                   externals};
}

[[nodiscard]] std::optional<CallableSymbolId>
findFunctionSymbol(const SourceLexicalResolutionResult &lexical,
                   std::string_view name) {
  for (const auto &declaration : lexical.declarations)
    if (declaration.kind == SourceLexicalDeclarationKind::FunctionSymbol &&
        declaration.name == name && declaration.symbol.has_value())
      return declaration.symbol;
  return std::nullopt;
}

[[nodiscard]] const SourceCallableContractFormationRecord *
findRecord(const SourceCallableContractFormationResult &formation,
           std::string_view name) {
  for (const auto &record : formation.records)
    if (record.name == name)
      return &record;
  return nullptr;
}

[[nodiscard]] bool hasDiagnostic(
    const SourceCallableContractFormationRecord &record,
    SourceContractFormationDiagnosticKind kind) {
  for (const auto &diagnostic : record.diagnostics)
    if (diagnostic.kind == kind)
      return true;
  return false;
}

[[nodiscard]] bool
isComplete(const SourceCallableContractFormationResult &formation,
           std::string_view name) {
  const auto *record = findRecord(formation, name);
  return record != nullptr &&
         record->state == SourceContractFormationState::Complete &&
         record->contract.has_value();
}

[[nodiscard]] const CanonicalCallableContract &
contractOf(const SourceCallableContractFormationResult &formation,
           std::string_view name) {
  return *findRecord(formation, name)->contract;
}

// ---------------------------------------------------------------------------
// Real source fixtures: private body inference without any host injection.
// ---------------------------------------------------------------------------

[[nodiscard]] bool fixtureTestsHold() {
  bool ok = true;
  const auto externals = standardExternals();
  const auto authorities = authoritiesWith(externals);

  {
    const auto result =
        analyzeDualJSourceProgram(fixture("private_read.duj"), authorities);
    ++realSourceFixtures;
    ok &= expect(isComplete(result.formation, "square"));
    ok &= expect(isComplete(result.formation, "kinetic_energy"));
    if (isComplete(result.formation, "square")) {
      const auto view = contractOf(result.formation, "square").publicView();
      ok &= expect(view.parameters[0].boundaryOwnership ==
                   BoundaryOwnership::CallerRetains);
      ok &= expect(view.parameters[0].retainedAccess.has_value() &&
                   *view.parameters[0].retainedAccess ==
                       AccessPermission::Read);
      ok &= expect(view.completion == CallableCompletion::NormalOnly);
      ok &= expect(view.result.ownership == ResultOwnership::Owned);
      ok &= expect(view.result.relation.kind() ==
                   ResultRelation::Kind::SemanticallyIndependent);
      ok &= expect(contractOf(result.formation, "square").resultTransfer() ==
                   FunctionResultTransferMode::Copy);
    }
    ok &= expect(result.program.successful());
    ++privateInferenceCases;
  }

  {
    const auto result =
        analyzeDualJSourceProgram(fixture("private_mutate.duj"), authorities);
    ++realSourceFixtures;
    ok &= expect(isComplete(result.formation, "normalize"));
    if (isComplete(result.formation, "normalize")) {
      const auto view = contractOf(result.formation, "normalize").publicView();
      // Mutate capability comes from the callee canonical contract through
      // the caller-retained borrow channel, never from the function name.
      ok &= expect(view.parameters[0].retainedAccess.has_value() &&
                   *view.parameters[0].retainedAccess ==
                       AccessPermission::Mutate);
      ok &= expect(view.parameters[0].boundaryOwnership ==
                   BoundaryOwnership::CallerRetains);
    }
    ok &= expect(isComplete(result.formation, "normalize_twice"));
    ok &= expect(result.program.successful());
    ++privateInferenceCases;
    ++transitiveAccessCases;
  }

  {
    const auto result = analyzeDualJSourceProgram(fixture("private_nested_call.duj"), authorities);
    ++realSourceFixtures;
    ok &= expect(isComplete(result.formation, "g"));
    ok &= expect(isComplete(result.formation, "f"));
    ok &= expect(result.program.successful());
    ++privateInferenceCases;
  }

  {
    const auto result = analyzeDualJSourceProgram(fixture("private_result_passthrough.duj"), authorities);
    ++realSourceFixtures;
    ok &= expect(isComplete(result.formation, "first"));
    ok &= expect(isComplete(result.formation, "project"));
    if (isComplete(result.formation, "project")) {
      const auto view = contractOf(result.formation, "project").publicView();
      // head returns ViewOf(head.P0); first composes it to ViewOf(first.P0);
      // project composes first's result to ViewOf(project.P0): positional
      // provenance composition across two source-function boundaries.
      ok &= expect(view.result.ownership == ResultOwnership::Borrowed);
      ok &= expect(view.result.relation.kind() ==
                   ResultRelation::Kind::ViewOfParameter);
      ok &= expect(view.result.relation.parameterIndex().has_value() &&
                   view.result.relation.parameterIndex()->value() == 0);
      ok &= expect(view.lifetimeDependencies.size() == 1);
    }
    ok &= expect(result.program.successful());
    ++transitiveResultCases;
  }

  {
    const auto result = analyzeDualJSourceProgram(fixture("private_may_diverge.duj"), authorities);
    ++realSourceFixtures;
    ok &= expect(isComplete(result.formation, "require_positive"));
    if (isComplete(result.formation, "require_positive")) {
      const auto view =
          contractOf(result.formation, "require_positive").publicView();
      ok &= expect(view.completion == CallableCompletion::MayDiverge);
      ok &= expect(view.result.ownership == ResultOwnership::Owned);
    }
    ok &= expect(result.program.successful());
    ++privateInferenceCases;
  }

  {
    const auto result =
        analyzeDualJSourceProgram(fixture("private_rebind.duj"), authorities);
    ++realSourceFixtures;
    ok &= expect(isComplete(result.formation, "refresh"));
    ok &= expect(isComplete(result.formation, "touch_then_refresh"));
    ok &= expect(isComplete(result.formation, "rebind_then_touch"));
    if (isComplete(result.formation, "refresh")) {
      const auto view = contractOf(result.formation, "refresh").publicView();
      // Rebinding replaces the value instance: the result is independent of
      // the original parameter and the parameter was never mutated.
      ok &= expect(*view.parameters[0].retainedAccess ==
                   AccessPermission::Read);
      ok &= expect(view.result.relation.kind() ==
                   ResultRelation::Kind::SemanticallyIndependent);
      ok &= expect(view.result.ownership == ResultOwnership::Owned);
    }
    if (isComplete(result.formation, "touch_then_refresh")) {
      const auto view =
          contractOf(result.formation, "touch_then_refresh").publicView();
      // The original parameter value was mutated; the result is a fresh
      // value independent of it.
      ok &= expect(*view.parameters[0].retainedAccess ==
                   AccessPermission::Mutate);
      ok &= expect(view.result.relation.kind() ==
                   ResultRelation::Kind::SemanticallyIndependent);
    }
    if (isComplete(result.formation, "rebind_then_touch")) {
      const auto view =
          contractOf(result.formation, "rebind_then_touch").publicView();
      // The mutation lands on the locally-owned replacement, never on the
      // original caller-retained parameter value, and the tail returns the
      // original parameter: Borrowed SameValueInstanceAs(P0).
      ok &= expect(*view.parameters[0].retainedAccess ==
                   AccessPermission::Read);
      ok &= expect(view.result.ownership == ResultOwnership::Borrowed);
      ok &= expect(view.result.relation.kind() ==
                   ResultRelation::Kind::SameValueInstanceAsParameter);
      ok &= expect(view.result.relation.parameterIndex().has_value() &&
                   view.result.relation.parameterIndex()->value() == 0);
    }
    ok &= expect(result.program.successful());
    privateInferenceCases += 3;
  }

  {
    const auto result = analyzeDualJSourceProgram(fixture("private_quantity_parameter.duj"), authorities);
    ++realSourceFixtures;
    ok &= expect(isComplete(result.formation, "amplitude"));
    ok &= expect(isComplete(result.formation, "amplitude_plain"));
    if (isComplete(result.formation, "amplitude") &&
        isComplete(result.formation, "amplitude_plain")) {
      // A quantity identifier parameter is an ordinary positional
      // parameter: the two contracts are canonically byte-identical.
      const auto quantityBytes = canonicalContractCoreV0Bytes(
          contractOf(result.formation, "amplitude").publicView());
      const auto plainBytes = canonicalContractCoreV0Bytes(
          contractOf(result.formation, "amplitude_plain").publicView());
      ok &= expect(quantityBytes.has_value() && plainBytes.has_value() &&
                   *quantityBytes == *plainBytes);
    }
    ok &= expect(result.program.successful());
  }

  return ok;
}

// ---------------------------------------------------------------------------
// Ownership and Consume boundary rules.
// ---------------------------------------------------------------------------

[[nodiscard]] bool ownershipTestsHold() {
  bool ok = true;
  const auto externals = standardExternals();
  const auto authorities = authoritiesWith(externals);

  {
    // A caller-retained parameter handed to a Consume callee is an
    // ownership violation: formation is Invalid, never an inferred Consume.
    const std::string_view source =
        "function f(VectorFloat64 v) -> Unit\n"
        "    discard take(v)\n"
        "end\n";
    const auto result = analyzeDualJSourceProgram(source, authorities);
    const auto *record = findRecord(result.formation, "f");
    ok &= expect(record != nullptr &&
                 record->state == SourceContractFormationState::Invalid);
    ok &= expect(record != nullptr &&
                 hasDiagnostic(*record,
                               SourceContractFormationDiagnosticKind::
                                   OwnershipRequirementViolation));
    ok &= expect(result.formation.completeContracts.empty());
    ++ownershipCases;
  }

  {
    // Conditional nested Consume on a caller-retained parameter: no
    // MaybeConsume category exists; the body is invalid.
    const std::string_view source =
        "function f(VectorFloat64 v, Bool flag) -> Unit\n"
        "    if flag\n"
        "        discard take(v)\n"
        "    end\n"
        "    ()\n"
        "end\n";
    const auto result = analyzeDualJSourceProgram(source, authorities);
    const auto *record = findRecord(result.formation, "f");
    ok &= expect(record != nullptr &&
                 record->state == SourceContractFormationState::Invalid);
    ++ownershipCases;
  }

  {
    // A reading helper over a Move-semantic vector stays CallerRetains +
    // Read: nothing infers Consume or Move from the argument type.
    const std::string_view source =
        "function length_of(VectorFloat64 v) -> Float64\n"
        "    read_out(v)\n"
        "end\n";
    const auto result = analyzeDualJSourceProgram(source, authorities);
    ok &= expect(isComplete(result.formation, "length_of"));
    if (isComplete(result.formation, "length_of")) {
      const auto view = contractOf(result.formation, "length_of").publicView();
      ok &= expect(view.parameters[0].boundaryOwnership ==
                   BoundaryOwnership::CallerRetains);
      ok &= expect(*view.parameters[0].retainedAccess ==
                   AccessPermission::Read);
    }
    ++ownershipCases;
  }

  {
    // Declared Consume chain (typed declaration evidence): f.P0 is Consume,
    // the body forwards ownership to take, and the final contract is
    // exactly the declared one. The frozen surface law requires the
    // explicit call-site acknowledgement for the named owner v.
    const std::string_view source =
        "function f(VectorFloat64 v) -> Unit\n"
        "    discard take(consuming v)\n"
        "end\n";
    auto parsed = parseDualJSource(source);
    auto lexical = resolveSourceSyntaxLexically(parsed);
    const auto symbol = findFunctionSymbol(lexical, "f");
    ok &= expect(symbol.has_value());
    std::vector<std::pair<CallableSymbolId, CanonicalCallableContract>>
        declared;
    declared.emplace_back(
        *symbol, CanonicalCallableContract{
                     {vec()}, FunctionResultValueType::unit(),
                     {consumeParameter(0)},
                     ResultContract{ResultOwnership::Owned,
                                    ResultRelation::semanticallyIndependent()},
                     {}, {}, {}, strictObservable(),
                     CallableCompletion::NormalOnly, std::nullopt});
    const auto formation =
        formSourceCallableContractsIntrinsicOnly(parsed, lexical, authorities, declared);
    ok &= expect(isComplete(formation, "f"));
    if (isComplete(formation, "f")) {
      const auto view = contractOf(formation, "f").publicView();
      ok &= expect(view.parameters[0].boundaryOwnership ==
                   BoundaryOwnership::OwnershipTransferred);
      ok &= expect(!view.parameters[0].retainedAccess.has_value());
    }
    ++ownershipCases;
  }

  {
    // Declared Consume without any body move: ownership crossed at entry;
    // the body owes cleanup, not a "move proof".
    const std::string_view source =
        "function f(VectorFloat64 v) -> Int64\n"
        "    1\n"
        "end\n";
    auto parsed = parseDualJSource(source);
    auto lexical = resolveSourceSyntaxLexically(parsed);
    const auto symbol = findFunctionSymbol(lexical, "f");
    std::vector<std::pair<CallableSymbolId, CanonicalCallableContract>>
        declared;
    declared.emplace_back(
        *symbol, CanonicalCallableContract{
                     {vec()}, i64(), {consumeParameter(0)},
                     ResultContract{ResultOwnership::Owned,
                                    ResultRelation::semanticallyIndependent()},
                     {}, {}, {}, strictObservable(),
                     CallableCompletion::NormalOnly,
                     FunctionResultTransferMode::Copy});
    const auto formation =
        formSourceCallableContractsIntrinsicOnly(parsed, lexical, authorities, declared);
    ok &= expect(isComplete(formation, "f"));
    ++ownershipCases;
  }

  {
    // Undeclared body evidence can never create OwnershipTransferred: a
    // helper whose body merely reads stays CallerRetains even when a
    // Consume callee exists in the same program.
    const std::string_view source =
        "function reader(VectorFloat64 v) -> Float64\n"
        "    read_out(v)\n"
        "end\n"
        "function sink(VectorFloat64 v) -> Unit\n"
        "    discard take(v)\n"
        "end\n";
    const auto result = analyzeDualJSourceProgram(source, authorities);
    ok &= expect(isComplete(result.formation, "reader"));
    const auto *sink = findRecord(result.formation, "sink");
    ok &= expect(sink != nullptr &&
                 sink->state == SourceContractFormationState::Invalid);
    ++ownershipCases;
  }

  return ok;
}

// ---------------------------------------------------------------------------
// Declared/public contract conformance (typed declaration evidence API).
// ---------------------------------------------------------------------------

[[nodiscard]] bool conformanceTestsHold() {
  bool ok = true;
  const auto externals = standardExternals();
  const auto authorities = authoritiesWith(externals);

  auto runDeclared = [&](std::string_view source,
                         CanonicalCallableContract declaredContract) {
    auto parsed = parseDualJSource(source);
    auto lexical = resolveSourceSyntaxLexically(parsed);
    const auto symbol = findFunctionSymbol(lexical, "f");
    std::vector<std::pair<CallableSymbolId, CanonicalCallableContract>>
        declared;
    declared.emplace_back(*symbol, std::move(declaredContract));
    return formSourceCallableContractsIntrinsicOnly(parsed, lexical, authorities,
                                       declared);
  };

  const std::string_view mutatingBody =
      "function f(VectorFloat64 v) -> Unit\n"
      "    discard touch(v)\n"
      "end\n";
  const std::string_view readingBody =
      "function f(VectorFloat64 v) -> Float64\n"
      "    read_out(v)\n"
      "end\n";

  {
    // Declared Read, body Mutate: ContractViolation, nothing published.
    const auto formation = runDeclared(
        mutatingBody,
        CanonicalCallableContract{
            {vec()}, FunctionResultValueType::unit(), {readParameter(0)},
            ResultContract{ResultOwnership::Owned,
                           ResultRelation::semanticallyIndependent()},
            {}, {}, {}, strictObservable(), CallableCompletion::NormalOnly,
            std::nullopt});
    const auto *record = findRecord(formation, "f");
    ok &= expect(record != nullptr &&
                 record->state == SourceContractFormationState::Invalid);
    ok &= expect(record != nullptr &&
                 hasDiagnostic(
                     *record,
                     SourceContractFormationDiagnosticKind::ContractViolation));
    ok &= expect(formation.completeContracts.empty());
    ++conformanceCases;
  }
  {
    // Declared Mutate ceiling, body only reads: valid; the final contract
    // keeps the declared Mutate ceiling (no silent narrowing).
    const auto formation = runDeclared(
        readingBody,
        CanonicalCallableContract{
            {vec()}, f64(), {mutateParameter(0)},
            ResultContract{ResultOwnership::Owned,
                           ResultRelation::semanticallyIndependent()},
            {}, {}, {}, strictObservable(), CallableCompletion::NormalOnly,
            FunctionResultTransferMode::Copy});
    ok &= expect(isComplete(formation, "f"));
    if (isComplete(formation, "f")) {
      const auto view = contractOf(formation, "f").publicView();
      ok &= expect(*view.parameters[0].retainedAccess ==
                   AccessPermission::Mutate);
    }
    ++conformanceCases;
  }
  {
    // Declared NormalOnly, body MayDiverge: invalid.
    const std::string_view divergingBody =
        "function f(VectorFloat64 v) -> Float64\n"
        "    if read_out(v) < 0.0\n"
        "        panic()\n"
        "    else\n"
        "        read_out(v)\n"
        "    end\n"
        "end\n";
    const auto formation = runDeclared(
        divergingBody,
        CanonicalCallableContract{
            {vec()}, f64(), {readParameter(0)},
            ResultContract{ResultOwnership::Owned,
                           ResultRelation::semanticallyIndependent()},
            {}, {}, {}, strictObservable(), CallableCompletion::NormalOnly,
            FunctionResultTransferMode::Copy});
    const auto *record = findRecord(formation, "f");
    ok &= expect(record != nullptr &&
                 record->state == SourceContractFormationState::Invalid);
    ++conformanceCases;
  }
  {
    // Declared MayDiverge envelope, body NormalOnly: valid, envelope kept.
    const auto formation = runDeclared(
        readingBody,
        CanonicalCallableContract{
            {vec()}, f64(), {readParameter(0)},
            ResultContract{ResultOwnership::Owned,
                           ResultRelation::semanticallyIndependent()},
            {}, {}, {}, strictObservable(), CallableCompletion::MayDiverge,
            FunctionResultTransferMode::Copy});
    ok &= expect(isComplete(formation, "f"));
    if (isComplete(formation, "f"))
      ok &= expect(contractOf(formation, "f").publicView().completion ==
                   CallableCompletion::MayDiverge);
    ++conformanceCases;
  }
  {
    // Declared independent owned result, body proves a borrowed
    // parameter-rooted result: exact result facts mismatch, invalid.
    const std::string_view borrowingBody =
        "function f(VectorFloat64 v) -> Float64\n"
        "    head(v)\n"
        "end\n";
    const auto formation = runDeclared(
        borrowingBody,
        CanonicalCallableContract{
            {vec()}, f64(), {readParameter(0)},
            ResultContract{ResultOwnership::Owned,
                           ResultRelation::semanticallyIndependent()},
            {}, {}, {}, strictObservable(), CallableCompletion::NormalOnly,
            FunctionResultTransferMode::Copy});
    const auto *record = findRecord(formation, "f");
    ok &= expect(record != nullptr &&
                 record->state == SourceContractFormationState::Invalid);
    ++conformanceCases;
  }
  {
    // Declared borrowed view, body proves exactly that: valid; final
    // contract is the declared one.
    const std::string_view borrowingBody =
        "function f(VectorFloat64 v) -> Float64\n"
        "    head(v)\n"
        "end\n";
    const auto p0 = ContractParameterIndex{0};
    CanonicalCallableContract declaredContract{
        {vec()}, f64(), {readParameter(0)},
        ResultContract{ResultOwnership::Borrowed, ResultRelation::viewOf(p0)},
        {LifetimeDependency{ContractEntityRef::result(),
                            ContractEntityRef::parameter(p0)}},
        {}, {}, strictObservable(), CallableCompletion::NormalOnly,
        std::nullopt};
    const auto declaredBytes =
        canonicalContractCoreV0Bytes(declaredContract.publicView());
    const auto formation = runDeclared(borrowingBody, std::move(declaredContract));
    ok &= expect(isComplete(formation, "f"));
    if (isComplete(formation, "f")) {
      const auto finalBytes = canonicalContractCoreV0Bytes(
          contractOf(formation, "f").publicView());
      ok &= expect(declaredBytes.has_value() && finalBytes.has_value() &&
                   *declaredBytes == *finalBytes);
    }
    ++conformanceCases;
  }

  return ok;
}

// ---------------------------------------------------------------------------
// Direct recursion: provisional contract boundary.
// ---------------------------------------------------------------------------

[[nodiscard]] bool recursionTestsHold() {
  bool ok = true;
  const auto externals = standardExternals();
  const auto authorities = authoritiesWith(externals);

  const std::string_view recursiveSource =
      "function f(Int64 n) -> Int64\n"
      "    if n == 0\n"
      "        0\n"
      "    else\n"
      "        f(n - 1)\n"
      "    end\n"
      "end\n";

  auto provisional = [] {
    return CanonicalCallableContract{
        {i64()}, i64(), {readParameter(0)},
        ResultContract{ResultOwnership::Owned,
                       ResultRelation::semanticallyIndependent()},
        {}, {}, {}, strictObservable(), CallableCompletion::NormalOnly,
        FunctionResultTransferMode::Copy};
  };

  {
    // Without a provisional contract the self-call cannot be satisfied:
    // typed Unavailable, never a guessed contract.
    const auto result = analyzeDualJSourceProgram(recursiveSource, authorities);
    const auto *record = findRecord(result.formation, "f");
    ok &= expect(record != nullptr &&
                 record->state == SourceContractFormationState::Unavailable);
    ok &= expect(record != nullptr &&
                 hasDiagnostic(*record,
                               SourceContractFormationDiagnosticKind::
                                   RecursiveContractRequired));
    ok &= expect(result.formation.completeContracts.empty());
    ++recursiveCases;
  }
  {
    // With a complete provisional contract installed before body analysis,
    // the self-call consumes it and the final contract equals it exactly.
    auto parsed = parseDualJSource(recursiveSource);
    auto lexical = resolveSourceSyntaxLexically(parsed);
    const auto symbol = findFunctionSymbol(lexical, "f");
    ok &= expect(symbol.has_value());
    auto contract = provisional();
    const auto declaredBytes =
        canonicalContractCoreV0Bytes(contract.publicView());
    std::vector<std::pair<CallableSymbolId, CanonicalCallableContract>>
        declared;
    declared.emplace_back(*symbol, std::move(contract));
    const auto formation =
        formSourceCallableContractsIntrinsicOnly(parsed, lexical, authorities, declared);
    ok &= expect(isComplete(formation, "f"));
    ok &= expect(findRecord(formation, "f") != nullptr &&
                 findRecord(formation, "f")->selfCallObserved);
    if (isComplete(formation, "f")) {
      const auto finalBytes = canonicalContractCoreV0Bytes(
          contractOf(formation, "f").publicView());
      ok &= expect(declaredBytes.has_value() && finalBytes.has_value() &&
                   *declaredBytes == *finalBytes);
    }
    ++recursiveCases;
  }
  {
    // Provisional/body mismatch: the contract is never upgraded after
    // recursive call sites consumed it.
    auto parsed = parseDualJSource(recursiveSource);
    auto lexical = resolveSourceSyntaxLexically(parsed);
    const auto symbol = findFunctionSymbol(lexical, "f");
    std::vector<std::pair<CallableSymbolId, CanonicalCallableContract>>
        declared;
    declared.emplace_back(
        *symbol, CanonicalCallableContract{
                     {i64()}, FunctionResultValueType::unit(),
                     {readParameter(0)},
                     ResultContract{ResultOwnership::Owned,
                                    ResultRelation::semanticallyIndependent()},
                     {}, {}, {}, strictObservable(),
                     CallableCompletion::NormalOnly, std::nullopt});
    const auto formation =
        formSourceCallableContractsIntrinsicOnly(parsed, lexical, authorities, declared);
    const auto *record = findRecord(formation, "f");
    ok &= expect(record != nullptr &&
                 record->state == SourceContractFormationState::Invalid);
    ok &= expect(record != nullptr &&
                 hasDiagnostic(*record,
                               SourceContractFormationDiagnosticKind::
                                   RecursiveContractMismatch));
    ok &= expect(formation.completeContracts.empty());
    ++recursiveCases;
  }
  {
    // A recursive helper whose body diverges on the self-call path needs a
    // MayDiverge provisional; a NormalOnly provisional mismatches.
    const std::string_view source =
        "function f(Int64 n) -> Int64\n"
        "    if n == 0\n"
        "        panic()\n"
        "    else\n"
        "        f(n - 1)\n"
        "    end\n"
        "end\n";
    auto parsed = parseDualJSource(source);
    auto lexical = resolveSourceSyntaxLexically(parsed);
    const auto symbol = findFunctionSymbol(lexical, "f");
    std::vector<std::pair<CallableSymbolId, CanonicalCallableContract>>
        declared;
    declared.emplace_back(*symbol, provisional());
    const auto formation =
        formSourceCallableContractsIntrinsicOnly(parsed, lexical, authorities, declared);
    const auto *record = findRecord(formation, "f");
    ok &= expect(record != nullptr &&
                 record->state == SourceContractFormationState::Invalid);
    ++recursiveCases;
  }
  {
    // Mutual recursion stays unavailable: no SCC inference, no hang. The
    // enclosing function g is visible inside f's body, so f's body call to
    // g forms g on demand; g's body call back to f hits the active
    // analysis stack.
    const std::string_view source =
        "function f(Int64 n) -> Int64\n"
        "    function g(Int64 m) -> Int64\n"
        "        f(m)\n"
        "    end\n"
        "    g(n)\n"
        "end\n";
    const auto result = analyzeDualJSourceProgram(source, authorities);
    const auto *fRecord = findRecord(result.formation, "f");
    ok &= expect(fRecord != nullptr &&
                 (fRecord->state == SourceContractFormationState::Unavailable ||
                  fRecord->state ==
                      SourceContractFormationState::Incomplete));
    ++recursiveCases;
  }
  {
    // Forward reference: a call to a later-declared function stays
    // lexically unresolved; the contract table never hoists.
    const std::string_view source =
        "function f(Int64 n) -> Int64\n"
        "    g(n)\n"
        "end\n"
        "function g(Int64 n) -> Int64\n"
        "    n\n"
        "end\n";
    const auto result = analyzeDualJSourceProgram(source, authorities);
    const auto *fRecord = findRecord(result.formation, "f");
    ok &= expect(fRecord != nullptr &&
                 fRecord->state == SourceContractFormationState::Incomplete);
    ok &= expect(isComplete(result.formation, "g"));
    ++recursiveCases;
  }

  return ok;
}

// ---------------------------------------------------------------------------
// Unknown/incomplete callees are never laundered into permissions.
// ---------------------------------------------------------------------------

[[nodiscard]] bool unknownCalleeTestsHold() {
  bool ok = true;
  const auto externals = standardExternals();
  const auto authorities = authoritiesWith(externals);

  {
    // Unknown external callee: the caller's contract is Incomplete, never
    // Read/NoEscape/NormalOnly by default.
    const std::string_view source =
        "function f(VectorFloat64 v) -> Float64\n"
        "    mysterious(v)\n"
        "end\n";
    const auto result = analyzeDualJSourceProgram(source, authorities);
    const auto *record = findRecord(result.formation, "f");
    ok &= expect(record != nullptr &&
                 record->state == SourceContractFormationState::Incomplete);
    // TD-04 closure: the formation record is Incomplete but SILENT — the
    // function stream already owns the UnknownCallable primary below, so no
    // causally downstream IncompleteBodyEvidence cascade may be emitted.
    ok &= expect(record != nullptr && record->diagnostics.empty());
    bool unknownCallableDiagnosed = false;
    for (const auto &function : result.program.functions)
      if (function.name == "f")
        for (const auto &diagnostic : function.diagnostics)
          unknownCallableDiagnosed =
              unknownCallableDiagnosed ||
              diagnostic.kind == SourceDiagnosticKind::UnknownCallable;
    ok &= expect(unknownCallableDiagnosed);
    ok &= expect(result.formation.completeContracts.empty());
    ++privateInferenceCases;
  }
  {
    // Incomplete external declaration (legacy adapter without a result
    // transfer fact): unavailable evidence stays unavailable.
    const std::vector<SourceKnownCallable> legacy{
        SourceKnownCallable{"shaky",
                            {vec()},
                            SourceExternalResultSemantic::normal(
                                f64(), FunctionResultOwnership::Owned)}};
    SourceSemanticAuthorities legacyAuthorities{legacy, discardability,
                                                iteration, {}};
    const std::string_view source =
        "function f(VectorFloat64 v) -> Float64\n"
        "    shaky(v)\n"
        "end\n";
    const auto result = analyzeDualJSourceProgram(source, legacyAuthorities);
    const auto *record = findRecord(result.formation, "f");
    ok &= expect(record != nullptr &&
                 record->state == SourceContractFormationState::Incomplete);
    ++privateInferenceCases;
  }
  {
    // All-diverging callable: canonical AlwaysDiverges with no result type,
    // no fake Unit, no fake NormalOnly.
    const std::string_view source =
        "function fail_always(VectorFloat64 v) -> Unit\n"
        "    panic()\n"
        "end\n";
    const auto result = analyzeDualJSourceProgram(source, authorities);
    ok &= expect(isComplete(result.formation, "fail_always"));
    if (isComplete(result.formation, "fail_always")) {
      const auto &contract = contractOf(result.formation, "fail_always");
      ok &= expect(contract.publicView().completion ==
                   CallableCompletion::AlwaysDiverges);
      ok &= expect(!contract.resultType().has_value());
      ok &= expect(!contract.resultTransfer().has_value());
    }
    ++privateInferenceCases;
  }
  {
    // Normal Unit return is not divergence: Unit result type with a
    // normal-capable completion.
    const std::string_view source =
        "function noop(VectorFloat64 v) -> Unit\n"
        "    ()\n"
        "end\n";
    const auto result = analyzeDualJSourceProgram(source, authorities);
    ok &= expect(isComplete(result.formation, "noop"));
    if (isComplete(result.formation, "noop")) {
      const auto &contract = contractOf(result.formation, "noop");
      ok &= expect(contract.publicView().completion ==
                   CallableCompletion::NormalOnly);
      ok &= expect(contract.resultType().has_value() &&
                   contract.resultType()->kind ==
                       FunctionResultValueTypeKind::Unit);
    }
    ++privateInferenceCases;
  }
  return ok;
}

// ---------------------------------------------------------------------------
// Table identity, nested callables, and rename invariance.
// ---------------------------------------------------------------------------

[[nodiscard]] bool tableIdentityTestsHold() {
  bool ok = true;
  const auto externals = standardExternals();
  const auto authorities = authoritiesWith(externals);

  {
    // Two nested callables with the same spelling in different scopes are
    // independent records keyed by distinct CallableSymbolIds.
    const std::string_view source =
        "function outer_one(Float64 x) -> Float64\n"
        "    function helper(Float64 y) -> Float64\n"
        "        y + y\n"
        "    end\n"
        "    helper(x)\n"
        "end\n"
        "function outer_two(Float64 x) -> Float64\n"
        "    function helper(Float64 y) -> Float64\n"
        "        y * y\n"
        "    end\n"
        "    helper(x)\n"
        "end\n";
    const auto result = analyzeDualJSourceProgram(source, authorities);
    std::vector<const SourceCallableContractFormationRecord *> helpers;
    for (const auto &record : result.formation.records)
      if (record.name == "helper")
        helpers.push_back(&record);
    ok &= expect(helpers.size() == 2);
    if (helpers.size() == 2) {
      ok &= expect(helpers[0]->symbol != helpers[1]->symbol);
      ok &= expect(helpers[0]->state ==
                       SourceContractFormationState::Complete &&
                   helpers[1]->state ==
                       SourceContractFormationState::Complete);
    }
    ok &= expect(isComplete(result.formation, "outer_one"));
    ok &= expect(isComplete(result.formation, "outer_two"));
    ok &= expect(result.program.successful());
    ++privateInferenceCases;
  }
  {
    // Parameter spelling is not contract identity: renaming the parameter
    // leaves the canonical bytes unchanged.
    const std::string_view sourceA =
        "function f(Float64 x) -> Float64\n"
        "    x + x\n"
        "end\n";
    const std::string_view sourceB =
        "function f(Float64 state) -> Float64\n"
        "    state + state\n"
        "end\n";
    const auto resultA = analyzeDualJSourceProgram(sourceA, authorities);
    const auto resultB = analyzeDualJSourceProgram(sourceB, authorities);
    ok &= expect(isComplete(resultA.formation, "f") &&
                 isComplete(resultB.formation, "f"));
    if (isComplete(resultA.formation, "f") &&
        isComplete(resultB.formation, "f")) {
      const auto bytesA = canonicalContractCoreV0Bytes(
          contractOf(resultA.formation, "f").publicView());
      const auto bytesB = canonicalContractCoreV0Bytes(
          contractOf(resultB.formation, "f").publicView());
      ok &= expect(bytesA.has_value() && bytesB.has_value() &&
                   *bytesA == *bytesB);
    }
  }
  return ok;
}

// ---------------------------------------------------------------------------
// Generated positional relation-composition and transitive-access matrices.
// ---------------------------------------------------------------------------

struct PermutationCase {
  std::array<std::size_t, 4> order;
};

[[nodiscard]] std::vector<std::array<std::size_t, 4>> allPermutations4() {
  std::array<std::size_t, 4> order{0, 1, 2, 3};
  std::vector<std::array<std::size_t, 4>> all;
  do {
    all.push_back(order);
  } while (std::next_permutation(order.begin(), order.end()));
  return all;
}

[[nodiscard]] bool generatedCompositionTestsHold() {
  bool ok = true;
  const auto names = std::array<std::string_view, 4>{"a", "b", "c", "d"};
  const auto permutations = allPermutations4();

  for (std::size_t slot = 0; slot < 4; ++slot) {
    for (const bool viewRelation : {false, true}) {
      // External callee with four vector parameters whose result is
      // Borrowed SameValue/ViewOf its own parameter at `slot`.
      const auto slotIndex =
          ContractParameterIndex{static_cast<std::uint32_t>(slot)};
      std::vector<ParameterContract> calleeParameters;
      for (std::size_t i = 0; i < 4; ++i)
        calleeParameters.push_back(
            readParameter(static_cast<std::uint32_t>(i)));
      std::vector<SourceCanonicalCallableDeclaration> externals;
      externals.push_back(SourceCanonicalCallableDeclaration{
          ExternalCallableId{1}, "pick",
          CanonicalCallableContract{
              {vec(), vec(), vec(), vec()}, vec(),
              std::move(calleeParameters),
              ResultContract{
                  ResultOwnership::Borrowed,
                  viewRelation
                      ? ResultRelation::viewOf(slotIndex)
                      : ResultRelation::sameValueInstanceAs(slotIndex)},
              {LifetimeDependency{
                  ContractEntityRef::result(),
                  ContractEntityRef::parameter(slotIndex)}},
              {}, {}, strictObservable(), CallableCompletion::NormalOnly,
              std::nullopt}});
      const auto localAuthorities = authoritiesWith(externals);
      for (const auto &order : permutations) {
        // The caller passes its own parameters in a permuted order; the
        // composed relation must land on the caller position whose
        // argument occupies the callee's related slot.
        std::string source = "function f(VectorFloat64 a, VectorFloat64 b, VectorFloat64 c, VectorFloat64 d) -> VectorFloat64\n    pick(";
        for (std::size_t i = 0; i < 4; ++i) {
          if (i != 0)
            source += ", ";
          source += names[order[i]];
        }
        source += ")\nend\n";
        const auto result =
            analyzeDualJSourceProgram(source, localAuthorities);
        ++transitiveResultCases;
        if (!expect(isComplete(result.formation, "f"))) {
          ok = false;
          continue;
        }
        const auto view = contractOf(result.formation, "f").publicView();
        ok &= expect(view.result.ownership == ResultOwnership::Borrowed);
        ok &= expect(view.result.relation.kind() ==
                     (viewRelation
                          ? ResultRelation::Kind::ViewOfParameter
                          : ResultRelation::Kind::SameValueInstanceAsParameter));
        ok &= expect(view.result.relation.parameterIndex().has_value() &&
                     view.result.relation.parameterIndex()->value() ==
                         order[slot]);
        ok &= expect(view.lifetimeDependencies.size() == 1);
        if (view.lifetimeDependencies.size() == 1)
          ok &= expect(view.lifetimeDependencies[0].source.kind() ==
                           ContractEntityKind::Parameter &&
                       view.lifetimeDependencies[0]
                               .source.parameterIndex()
                               .has_value() &&
                       view.lifetimeDependencies[0]
                               .source.parameterIndex()
                               ->value() == order[slot]);
      }
    }
  }

  {
    // A borrowed callee result rooted in a caller local temporary cannot
    // escape: formation is Invalid, never Independent.
    const auto externals = standardExternals();
    const auto localAuthorities = authoritiesWith(externals);
    const std::string_view source =
        "function f(VectorFloat64 v) -> Float64\n"
        "    head(make_vector())\n"
        "end\n";
    const auto result = analyzeDualJSourceProgram(source, localAuthorities);
    const auto *record = findRecord(result.formation, "f");
    ok &= expect(record != nullptr &&
                 record->state == SourceContractFormationState::Invalid);
    ++transitiveResultCases;
  }
  {
    // An owned independent callee result passes through as owned
    // independent, with no invented parameter relation.
    const auto externals = standardExternals();
    const auto localAuthorities = authoritiesWith(externals);
    const std::string_view source =
        "function f(VectorFloat64 v) -> VectorFloat64\n"
        "    make_vector()\n"
        "end\n";
    const auto result = analyzeDualJSourceProgram(source, localAuthorities);
    ok &= expect(isComplete(result.formation, "f"));
    if (isComplete(result.formation, "f")) {
      const auto view = contractOf(result.formation, "f").publicView();
      ok &= expect(view.result.ownership == ResultOwnership::Owned);
      ok &= expect(view.result.relation.kind() ==
                   ResultRelation::Kind::SemanticallyIndependent);
      ok &= expect(*view.parameters[0].retainedAccess ==
                   AccessPermission::Read);
    }
    ++transitiveResultCases;
  }

  // Transitive access: a Mutate callee slot lands on exactly the caller
  // parameter whose argument occupies that slot; owned locals absorb
  // mutation without touching any parameter.
  for (std::size_t slot = 0; slot < 4; ++slot) {
    std::vector<ParameterContract> calleeParameters;
    for (std::size_t i = 0; i < 4; ++i)
      calleeParameters.push_back(i == slot
                                     ? mutateParameter(static_cast<std::uint32_t>(i))
                                     : readParameter(static_cast<std::uint32_t>(i)));
    std::vector<SourceCanonicalCallableDeclaration> externals;
    externals.push_back(SourceCanonicalCallableDeclaration{
        ExternalCallableId{1}, "poke",
        CanonicalCallableContract{
            {vec(), vec(), vec(), vec()}, FunctionResultValueType::unit(),
            std::move(calleeParameters),
            ResultContract{ResultOwnership::Owned,
                           ResultRelation::semanticallyIndependent()},
            {}, {}, {}, strictObservable(), CallableCompletion::NormalOnly,
            std::nullopt}});
    externals.push_back(SourceCanonicalCallableDeclaration{
        ExternalCallableId{2}, "make_vector",
        CanonicalCallableContract{
            {}, vec(), {},
            ResultContract{ResultOwnership::Owned,
                           ResultRelation::semanticallyIndependent()},
            {}, {}, {}, strictObservable(), CallableCompletion::NormalOnly,
            FunctionResultTransferMode::Move}});
    const auto localAuthorities = authoritiesWith(externals);
    for (const auto &order : permutations) {
      std::string source = "function f(VectorFloat64 a, VectorFloat64 b, VectorFloat64 c, VectorFloat64 d) -> Unit\n    discard poke(";
      for (std::size_t i = 0; i < 4; ++i) {
        if (i != 0)
          source += ", ";
        source += names[order[i]];
      }
      source += ")\nend\n";
      const auto result = analyzeDualJSourceProgram(source, localAuthorities);
      ++transitiveAccessCases;
      if (!expect(isComplete(result.formation, "f"))) {
        ok = false;
        continue;
      }
      const auto view = contractOf(result.formation, "f").publicView();
      for (std::size_t callerPosition = 0; callerPosition < 4;
           ++callerPosition) {
        const auto expected =
            order[slot] == callerPosition ? AccessPermission::Mutate
                                          : AccessPermission::Read;
        ok &= expect(view.parameters[callerPosition].retainedAccess
                         .has_value() &&
                     *view.parameters[callerPosition].retainedAccess ==
                         expected);
      }
    }
    // Mutating an owned local does not mark any parameter.
    std::string source = "function f(VectorFloat64 a, VectorFloat64 b, VectorFloat64 c, VectorFloat64 d) -> Unit\n    u = make_vector()\n    discard poke(a, b, u, d)\nend\n";
    // slot 2 receives the local; slots 0,1,3 receive params a,b,d (Read).
    // Rebuild callee for this slot with Mutate only at `slot`.
    // (Only slot==2 places the local in the mutating position here.)
    if (slot == 2) {
      const auto result = analyzeDualJSourceProgram(source, localAuthorities);
      ++transitiveAccessCases;
      ok &= expect(isComplete(result.formation, "f"));
      if (isComplete(result.formation, "f")) {
        const auto view = contractOf(result.formation, "f").publicView();
        for (std::size_t callerPosition = 0; callerPosition < 4;
             ++callerPosition)
          ok &= expect(*view.parameters[callerPosition].retainedAccess ==
                       AccessPermission::Read);
      }
    }
  }

  return ok;
}

// ---------------------------------------------------------------------------
// Generated declared-x-body conformance matrix.
// ---------------------------------------------------------------------------

[[nodiscard]] bool generatedConformanceTestsHold() {
  bool ok = true;
  const auto externals = standardExternals();
  const auto authorities = authoritiesWith(externals);

  const std::array<std::string_view, 2> bodies{
      "function f(VectorFloat64 v) -> Float64\n"
      "    read_out(v)\n"
      "end\n",
      "function f(VectorFloat64 v) -> Unit\n"
      "    discard touch(v)\n"
      "end\n",
  };
  // body 0: Read-only, Float64 result; body 1: Mutate, Unit result.
  const std::array<AccessPermission, 2> declaredAccess{
      AccessPermission::Read, AccessPermission::Mutate};
  const std::array<CallableCompletion, 2> declaredCompletion{
      CallableCompletion::NormalOnly, CallableCompletion::MayDiverge};

  for (std::size_t body = 0; body < 2; ++body)
    for (std::size_t access = 0; access < 2; ++access)
      for (std::size_t completion = 0; completion < 2; ++completion) {
        ++conformanceCases;
        const bool mutatingBody = body == 1;
        const bool declaredRead = access == 0;
        const bool expectValid = !(declaredRead && mutatingBody);
        std::vector<ParameterContract> parameters;
        parameters.push_back(declaredRead ? readParameter(0)
                                          : mutateParameter(0));
        auto parsed = parseDualJSource(bodies[body]);
        auto lexical = resolveSourceSyntaxLexically(parsed);
        const auto symbol = findFunctionSymbol(lexical, "f");
        std::vector<std::pair<CallableSymbolId, CanonicalCallableContract>>
            declared;
        declared.emplace_back(
            *symbol,
            CanonicalCallableContract{
                {vec()},
                mutatingBody ? FunctionResultValueType::unit() : f64(),
                std::move(parameters),
                ResultContract{ResultOwnership::Owned,
                               ResultRelation::semanticallyIndependent()},
                {}, {}, {}, strictObservable(), declaredCompletion[completion],
                mutatingBody
                    ? std::optional<FunctionResultTransferMode>{}
                    : std::optional<FunctionResultTransferMode>{
                          FunctionResultTransferMode::Copy}});
        const auto formation = formSourceCallableContractsIntrinsicOnly(parsed, lexical,
                                                           authorities,
                                                           declared);
        const auto *record = findRecord(formation, "f");
        ok &= expect(record != nullptr);
        if (record == nullptr)
          continue;
        if (expectValid) {
          ok &= expect(record->state == SourceContractFormationState::Complete);
          // The declared ceiling/envelope is preserved exactly.
          if (record->state == SourceContractFormationState::Complete) {
            const auto view = record->contract->publicView();
            ok &= expect(*view.parameters[0].retainedAccess ==
                         declaredAccess[access]);
            ok &= expect(view.completion == declaredCompletion[completion]);
          }
        } else {
          ok &= expect(record->state == SourceContractFormationState::Invalid);
          ok &= expect(hasDiagnostic(
              *record, SourceContractFormationDiagnosticKind::ContractViolation));
        }
      }

  return ok;
}

// ---------------------------------------------------------------------------
// Stress: long deterministic chains, branches, rebinds, mutation, recursion.
// ---------------------------------------------------------------------------

[[nodiscard]] bool stressTestsHold() {
  bool ok = true;
  const auto externals = standardExternals();
  const auto authorities = authoritiesWith(externals);

  constexpr std::size_t chainLength = 300;
  std::string source =
      "function f0(Float64 x) -> Float64\n"
      "    x + 1.0\n"
      "end\n";
  for (std::size_t i = 1; i < chainLength; ++i) {
    source += "function f" + std::to_string(i) +
              "(Float64 x) -> Float64\n"
              "    f" +
              std::to_string(i - 1) + "(x) + 1.0\n"
                                      "end\n";
  }
  // A branch body, a rebind, and a mutation mixed in.
  source +=
      "function branchy(VectorFloat64 v, Bool flag) -> Unit\n"
      "    if flag\n"
      "        discard touch(v)\n"
      "    end\n"
      "    ()\n"
      "end\n"
      "function scalar_rebind(Int64 x) -> Int64\n"
      "    x = 3\n"
      "    x\n"
      "end\n";

  const auto first = analyzeDualJSourceProgram(source, authorities);
  const auto second = analyzeDualJSourceProgram(source, authorities);

  std::size_t completeCount = 0;
  for (const auto &record : first.formation.records)
    if (record.state == SourceContractFormationState::Complete)
      ++completeCount;
  ok &= expect(completeCount == chainLength + 2);
  ok &= expect(first.program.successful());

  // Determinism: two runs produce byte-identical canonical contracts.
  ok &= expect(first.formation.completeContracts.size() ==
               second.formation.completeContracts.size());
  for (std::size_t i = 0;
       i < first.formation.completeContracts.size() &&
       i < second.formation.completeContracts.size();
       ++i) {
    const auto &a = first.formation.completeContracts[i];
    const auto &b = second.formation.completeContracts[i];
    ok &= expect(a.first == b.first);
    const auto bytesA = canonicalContractCoreV0Bytes(a.second.publicView());
    const auto bytesB = canonicalContractCoreV0Bytes(b.second.publicView());
    ok &= expect(bytesA.has_value() && bytesB.has_value() &&
                 *bytesA == *bytesB);
    if (!ok)
      break;
  }
  // The branch-mutation helper inferred Mutate through the branch join.
  if (isComplete(first.formation, "branchy"))
    ok &= expect(*contractOf(first.formation, "branchy")
                      .publicView()
                      .parameters[0]
                      .retainedAccess ==
                 AccessPermission::Mutate);
  else
    ok &= expect(false);

  return ok;
}

// ---------------------------------------------------------------------------
// Formation state machine: terminal states are distinct, and no Invalid or
// Incomplete record ever reaches the resolvable complete-contract view.
// ---------------------------------------------------------------------------

[[nodiscard]] bool stateMachineTestsHold() {
  bool ok = true;
  const auto externals = standardExternals();
  const auto authorities = authoritiesWith(externals);

  // Declared -> Analyzing -> Complete.
  {
    const auto result = analyzeDualJSourceProgram("function f(Float64 x) -> Float64\n    x\nend\n", authorities);
    const auto *record = findRecord(result.formation, "f");
    ok &= expect(record != nullptr &&
                 record->state == SourceContractFormationState::Complete);
    ++stateTransitionCases;
  }
  // Declared -> Analyzing -> Incomplete (unknown callee gap).
  {
    const auto result = analyzeDualJSourceProgram("function f(Float64 x) -> Float64\n    nowhere(x)\nend\n",
        authorities);
    const auto *record = findRecord(result.formation, "f");
    ok &= expect(record != nullptr &&
                 record->state == SourceContractFormationState::Incomplete);
    ok &= expect(result.formation.completeContracts.empty());
    ++stateTransitionCases;
  }
  // Declared -> Analyzing -> Invalid (ownership violation).
  {
    const auto result = analyzeDualJSourceProgram("function f(VectorFloat64 v) -> Unit\n    discard take(v)\nend\n",
        authorities);
    const auto *record = findRecord(result.formation, "f");
    ok &= expect(record != nullptr &&
                 record->state == SourceContractFormationState::Invalid);
    ok &= expect(result.formation.completeContracts.empty());
    ++stateTransitionCases;
  }
  // Declared -> Analyzing -> Unavailable (recursion without provisional).
  {
    const auto result = analyzeDualJSourceProgram("function f(Int64 n) -> Int64\n    f(n)\nend\n", authorities);
    const auto *record = findRecord(result.formation, "f");
    ok &= expect(record != nullptr &&
                 record->state == SourceContractFormationState::Unavailable);
    ++stateTransitionCases;
  }
  // Declared -> AnalyzingWithProvisional -> Complete.
  {
    const std::string_view source =
        "function f(Int64 n) -> Int64\n    f(n)\nend\n";
    auto parsed = parseDualJSource(source);
    auto lexical = resolveSourceSyntaxLexically(parsed);
    const auto symbol = findFunctionSymbol(lexical, "f");
    std::vector<std::pair<CallableSymbolId, CanonicalCallableContract>>
        declared;
    declared.emplace_back(
        *symbol, CanonicalCallableContract{
                     {i64()}, i64(), {readParameter(0)},
                     ResultContract{ResultOwnership::Owned,
                                    ResultRelation::semanticallyIndependent()},
                     {}, {}, {}, strictObservable(),
                     CallableCompletion::NormalOnly,
                     FunctionResultTransferMode::Copy});
    const auto formation =
        formSourceCallableContractsIntrinsicOnly(parsed, lexical, authorities, declared);
    const auto *record = findRecord(formation, "f");
    ok &= expect(record != nullptr &&
                 record->state == SourceContractFormationState::Complete &&
                 record->selfCallObserved);
    ok &= expect(formation.completeContracts.size() == 1);
    ++stateTransitionCases;
  }
  // Declared -> AnalyzingWithProvisional -> Invalid leaves nothing
  // resolvable: an Invalid record is never published.
  {
    const std::string_view source =
        "function f(Int64 n) -> Int64\n    f(n)\nend\n";
    auto parsed = parseDualJSource(source);
    auto lexical = resolveSourceSyntaxLexically(parsed);
    const auto symbol = findFunctionSymbol(lexical, "f");
    std::vector<std::pair<CallableSymbolId, CanonicalCallableContract>>
        declared;
    declared.emplace_back(
        *symbol, CanonicalCallableContract{
                     {i64()}, FunctionResultValueType::unit(),
                     {readParameter(0)},
                     ResultContract{ResultOwnership::Owned,
                                    ResultRelation::semanticallyIndependent()},
                     {}, {}, {}, strictObservable(),
                     CallableCompletion::NormalOnly, std::nullopt});
    const auto formation =
        formSourceCallableContractsIntrinsicOnly(parsed, lexical, authorities, declared);
    const auto *record = findRecord(formation, "f");
    ok &= expect(record != nullptr &&
                 record->state == SourceContractFormationState::Invalid);
    ok &= expect(formation.completeContracts.empty());
    ++stateTransitionCases;
  }
  return ok;
}

} // namespace

int main() {
  if (!fixtureTestsHold() || !ownershipTestsHold() ||
      !conformanceTestsHold() || !recursionTestsHold() ||
      !unknownCalleeTestsHold() || !tableIdentityTestsHold() ||
      !generatedCompositionTestsHold() || !generatedConformanceTestsHold() ||
      !stressTestsHold() || !stateMachineTestsHold())
    return 1;
  std::cout << "CALLABLE_CONTRACT_FORMATION_TESTS_PASS assertions="
            << assertionCount << " fixtures=" << realSourceFixtures
            << " state_transition_cases=" << stateTransitionCases
            << " private_inference_cases=" << privateInferenceCases
            << " transitive_access_cases=" << transitiveAccessCases
            << " transitive_result_cases=" << transitiveResultCases
            << " conformance_cases=" << conformanceCases
            << " ownership_cases=" << ownershipCases
            << " recursive_cases=" << recursiveCases << "\n";
  return 0;
}
