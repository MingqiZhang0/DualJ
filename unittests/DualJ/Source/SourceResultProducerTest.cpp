#include <fstream>
#include <iostream>
#include <source_location>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "DualJ/Source/SourceResultProducer.h"

using namespace dualj::semantics;
using namespace dualj::source;

#ifndef DUALJ_SOURCE_FIXTURE_DIR
#error "DUALJ_SOURCE_FIXTURE_DIR must name the source fixture directory"
#endif

namespace {

std::size_t assertionCount = 0;
constexpr std::size_t branchJoinCertificateCount = 25;
constexpr std::size_t iterationAuthorityCaseCount = 4;
constexpr std::size_t loopLexicalScopeCaseCount = 11;
constexpr std::size_t assignmentTransferCaseCount = 7;
constexpr std::size_t typeResolutionCaseCount = 6;
constexpr std::size_t lexicalIntegrationCaseCount = 12;

[[nodiscard]] bool
expect(bool condition,
       std::source_location location = std::source_location::current()) {
  ++assertionCount;
  if (!condition)
    std::cerr << "failed source-result assertion at " << location.line()
              << "\n";
  return condition;
}

class TestDiscardability final : public SourceDiscardabilityAuthority {
public:
  [[nodiscard]] SourceDiscardabilityDecision
  query(const SourceDiscardQuery &query) const override {
    if (query.type.kind == FunctionResultValueTypeKind::Unit)
      return SourceDiscardabilityDecision::Allowed;
    // This test authority is deliberately builtin-only: the explicit
    // builtin projection fails for nominal types, which are Unknown here.
    const auto builtin = query.type.mvmType->asBuiltin();
    if (!builtin.has_value())
      return SourceDiscardabilityDecision::Unknown;
    switch (*builtin) {
    case BuiltinTypeKind::Int64:
      return SourceDiscardabilityDecision::Allowed;
    case BuiltinTypeKind::Float64:
      return SourceDiscardabilityDecision::Allowed;
    case BuiltinTypeKind::Bool:
      return SourceDiscardabilityDecision::Forbidden;
    case BuiltinTypeKind::VectorFloat64:
      return SourceDiscardabilityDecision::Unknown;
    }
    return SourceDiscardabilityDecision::Unknown;
  }
};

class TestIterationAuthority final : public SourceIterationAuthority {
public:
  [[nodiscard]] SourceIterationResolution
  resolve(const SourceIterationQuery &query) const override {
    if (query.iterableType == intTypeForIteration())
      return SourceIterationResolution::knownFreshOwnedElement(
          FunctionResultValueType::mvm(MvmTypeKind::Float64));
    return SourceIterationResolution::unknown();
  }

private:
  [[nodiscard]] static FunctionResultValueType intTypeForIteration() {
    return FunctionResultValueType::mvm(MvmTypeKind::Int64);
  }
};

class FixedIterationAuthority final : public SourceIterationAuthority {
public:
  explicit FixedIterationAuthority(SourceIterationResolution resolution)
      : resolution_(std::move(resolution)) {}

  [[nodiscard]] SourceIterationResolution
  resolve(const SourceIterationQuery &) const override {
    return resolution_;
  }

private:
  SourceIterationResolution resolution_;
};

const auto intType = FunctionResultValueType::mvm(MvmTypeKind::Int64);
const auto floatType = FunctionResultValueType::mvm(MvmTypeKind::Float64);
const auto boolType = FunctionResultValueType::mvm(MvmTypeKind::Bool);
const auto vectorType =
    FunctionResultValueType::mvm(MvmTypeKind::VectorFloat64);

const TestDiscardability discardability;
const TestIterationAuthority iteration;
const std::vector<SourceKnownCallable> callables{
    {"touch",
     {intType},
     SourceExternalResultSemantic::normal(
         intType, FunctionResultOwnership::Owned,
         SourceExternalRelationKind::SemanticallyIndependent, std::nullopt,
         SourceExternalOwnedTransferKind::Copy)},
    {"make_vector",
     {},
     SourceExternalResultSemantic::normal(
         vectorType, FunctionResultOwnership::Owned,
         SourceExternalRelationKind::SemanticallyIndependent, std::nullopt,
         SourceExternalOwnedTransferKind::Move)},
    {"read_vector",
     {vectorType},
     SourceExternalResultSemantic::normal(
         boolType, FunctionResultOwnership::Owned,
         SourceExternalRelationKind::SemanticallyIndependent, std::nullopt,
         SourceExternalOwnedTransferKind::Copy)},
    {"local_view",
     {},
     SourceExternalResultSemantic::normal(
         vectorType, FunctionResultOwnership::Borrowed,
         SourceExternalRelationKind::BorrowedLocal)},
    {"unknown_view",
     {},
     SourceExternalResultSemantic::normal(
         vectorType, FunctionResultOwnership::Borrowed,
         SourceExternalRelationKind::BorrowedUnknown)},
    {"view",
     {vectorType},
     SourceExternalResultSemantic::normal(
         vectorType, FunctionResultOwnership::Borrowed,
         SourceExternalRelationKind::ViewOfArgument, 0)},
    {"panic", {}, SourceExternalResultSemantic::diverges()},
};
const SourceSemanticAuthorities authorities{callables, discardability,
                                            iteration};

[[nodiscard]] std::string fixture(std::string_view name) {
  std::ifstream input(std::string{DUALJ_SOURCE_FIXTURE_DIR} + "/" +
                      std::string{name});
  std::ostringstream contents;
  contents << input.rdbuf();
  return contents.str();
}

[[nodiscard]] const SourceFunctionResultAnalysis *
findFunction(const SourceProgramResultAnalysis &analysis,
             std::string_view name) {
  for (const auto &function : analysis.functions)
    if (function.name == name)
      return &function;
  return nullptr;
}

[[nodiscard]] const SourceControlFlowFunctionResult *
findControlFlowFunction(const SourceProgramResultAnalysis &analysis,
                        std::string_view name) {
  for (const auto &callable : analysis.lexical.callables)
    if (callable.name == name)
      return analysis.controlFlow.findFunction(callable.id);
  return nullptr;
}

[[nodiscard]] const SourceBindingStateSnapshot *
findBinding(const SourceFunctionResultAnalysis &function,
            std::string_view name) {
  for (const auto &binding : function.finalBindings)
    if (binding.name == name)
      return &binding;
  return nullptr;
}

[[nodiscard]] const SourceResultObservation *
findObservation(const SourceFunctionResultAnalysis &function,
                SourceResultOrigin origin) {
  for (const auto &observation : function.observations)
    if (observation.origin == origin)
      return &observation;
  return nullptr;
}

[[nodiscard]] bool hasDiagnostic(const SourceFunctionResultAnalysis &function,
                                 SourceDiagnosticKind kind) {
  for (const auto &diagnostic : function.diagnostics)
    if (diagnostic.kind == kind)
      return true;
  return false;
}

[[nodiscard]] const SourceDiagnostic *
findDiagnostic(const SourceFunctionResultAnalysis &function,
               SourceDiagnosticKind kind) {
  for (const auto &diagnostic : function.diagnostics)
    if (diagnostic.kind == kind)
      return &diagnostic;
  return nullptr;
}

[[nodiscard]] bool
hasProgramDiagnostic(const SourceProgramResultAnalysis &program,
                     SourceDiagnosticKind kind) {
  for (const auto &diagnostic : program.programDiagnostics)
    if (diagnostic.kind == kind)
      return true;
  return false;
}

[[nodiscard]] bool uniformType(const SourceFunctionResultAnalysis &function,
                               FunctionResultValueType type) {
  return function.evidence.has_value() &&
         function.evidence->completion.resultType.evidence ==
             FunctionResultTypeEvidenceKind::Uniform &&
         function.evidence->completion.resultType.witness == type;
}

[[nodiscard]] bool fixtureTestsHold() {
  const auto tail =
      analyzeDualJSourceResultsIntrinsicOnly(fixture("tail_scalar.duj"), authorities);
  const auto explicitResult =
      analyzeDualJSourceResultsIntrinsicOnly(fixture("explicit_scalar.duj"), authorities);
  const auto discarded =
      analyzeDualJSourceResultsIntrinsicOnly(fixture("discard_tail.duj"), authorities);
  const auto branch =
      analyzeDualJSourceResultsIntrinsicOnly(fixture("branch.duj"), authorities);
  const auto missing =
      analyzeDualJSourceResultsIntrinsicOnly(fixture("bad_missing_else.duj"), authorities);
  const auto mixed =
      analyzeDualJSourceResultsIntrinsicOnly(fixture("bad_mixed.duj"), authorities);
  const auto loop =
      analyzeDualJSourceResultsIntrinsicOnly(fixture("loop_unit.duj"), authorities);
  const auto nested =
      analyzeDualJSourceResultsIntrinsicOnly(fixture("nested_frames.duj"), authorities);
  const auto ownership =
      analyzeDualJSourceResultsIntrinsicOnly(fixture("ownership.duj"), authorities);
  const auto mismatch =
      analyzeDualJSourceResultsIntrinsicOnly(fixture("exact_mismatch.duj"), authorities);

  const auto *tailFunction = findFunction(tail, "tail_scalar");
  const auto *explicitFunction =
      findFunction(explicitResult, "explicit_scalar");
  const auto *discardFunction = findFunction(discarded, "discard_tail");
  const auto *branchFunction = findFunction(branch, "branch");
  const auto *missingFunction = findFunction(missing, "bad_missing_else");
  const auto *mixedFunction = findFunction(mixed, "bad_mixed");
  const auto *loopFunction = findFunction(loop, "loop_unit");
  const auto *outerFunction = findFunction(nested, "outer");
  const auto *innerFunction = findFunction(nested, "inner");
  const auto *borrowedFunction = findFunction(ownership, "borrowed_parameter");
  const auto *localViewFunction = findFunction(ownership, "bad_local_view");
  const auto *mismatchFunction = findFunction(mismatch, "exact_mismatch");

  return expect(tailFunction && explicitFunction && discardFunction &&
                branchFunction && missingFunction && mixedFunction &&
                loopFunction && outerFunction && innerFunction &&
                borrowedFunction && localViewFunction && mismatchFunction) &&
         expect(uniformType(*tailFunction, intType)) &&
         expect(tailFunction->observations[0].origin ==
                SourceResultOrigin::NormalTail) &&
         expect(uniformType(*explicitFunction, intType)) &&
         expect(explicitFunction->observations[0].origin ==
                SourceResultOrigin::ExplicitReturn) &&
         expect(tailFunction->evidence->completion.resultType ==
                explicitFunction->evidence->completion.resultType) &&
         expect(
             uniformType(*discardFunction, FunctionResultValueType::unit())) &&
         expect(discardFunction->discipline.usesExplicitDiscard) &&
         expect(uniformType(*branchFunction, intType)) &&
         expect(branchFunction->observations.size() == 2) &&
         expect(hasDiagnostic(
             *missingFunction,
             SourceDiagnosticKind::MissingValueInDemandedIfBranch)) &&
         expect(
             hasDiagnostic(*mixedFunction,
                           SourceDiagnosticKind::MixedExplicitReturnDiscard)) &&
         expect(mixedFunction->observations.size() == 1) &&
         expect(uniformType(*loopFunction, FunctionResultValueType::unit())) &&
         expect(outerFunction->discipline.usesExplicitDiscard &&
                !outerFunction->discipline.usesExplicitReturn) &&
         expect(innerFunction->discipline.usesExplicitReturn &&
                !innerFunction->discipline.usesExplicitDiscard) &&
         expect(borrowedFunction->evidence->ownership.witness ==
                FunctionResultOwnership::Borrowed) &&
         expect(borrowedFunction->evidence->lifetime.evidence ==
                FunctionResultLifetimeEvidenceKind::Uniform) &&
         expect(hasDiagnostic(
             *localViewFunction,
             SourceDiagnosticKind::InvalidBorrowedResultEscape)) &&
         expect(
             hasDiagnostic(*mismatchFunction,
                           SourceDiagnosticKind::ExplicitResultTypeMismatch)) &&
         expect(findDiagnostic(*mismatchFunction,
                               SourceDiagnosticKind::ExplicitResultTypeMismatch)
                    ->span.begin.line == 2) &&
         expect(findDiagnostic(*mismatchFunction,
                               SourceDiagnosticKind::ExplicitResultTypeMismatch)
                    ->resultOrigin == SourceResultOrigin::NormalTail);
}

[[nodiscard]] bool semanticTypeResolutionTestsHold() {
  constexpr std::string_view source = R"duj(function resolve_unit() -> Unit
  ()
end
function resolve_int(Int64 x) -> Int64
  x
end
function resolve_float(Float64 x) -> Float64
  x
end
function resolve_bool(Bool x) -> Bool
  x
end
function resolve_vector(VectorFloat64 x) -> VectorFloat64
  x
end
)duj";
  const auto analysis = analyzeDualJSourceResultsIntrinsicOnly(source, authorities);
  const auto *unit = findFunction(analysis, "resolve_unit");
  const auto *integer = findFunction(analysis, "resolve_int");
  const auto *floating = findFunction(analysis, "resolve_float");
  const auto *boolean = findFunction(analysis, "resolve_bool");
  const auto *vector = findFunction(analysis, "resolve_vector");
  return expect(analysis.syntaxDiagnostics.empty()) &&
         expect(uniformType(*unit, FunctionResultValueType::unit())) &&
         expect(uniformType(*integer, intType)) &&
         expect(uniformType(*floating, floatType)) &&
         expect(uniformType(*boolean, boolType)) &&
         expect(uniformType(*vector, vectorType)) &&
         expect(vector->evidence->ownership.witness ==
                FunctionResultOwnership::Borrowed);
}

[[nodiscard]] bool tailAndReturnTestsHold() {
  constexpr std::string_view source = R"duj(function tail_float() -> Float64
  1.5
end
function tail_bool() -> Bool
  true
end
function tail_unit() -> Unit
end
function assignment_unit() -> Unit
  x = 1
end
function mutation_unit() -> Unit
  x = 1
  x = 2
end
function assigned_result() -> Int64
  x = 1
  x
end
function bare_return() -> Unit
  return
end
function return_from_branch(Bool flag) -> Int64
  if flag
    return 1
  else
    return 1
  end
end
function local_move() -> VectorFloat64
  A = make_vector()
  A
end
)duj";
  const auto analysis = analyzeDualJSourceResultsIntrinsicOnly(source, authorities);
  const auto *tailFloat = findFunction(analysis, "tail_float");
  const auto *tailBool = findFunction(analysis, "tail_bool");
  const auto *tailUnit = findFunction(analysis, "tail_unit");
  const auto *assignment = findFunction(analysis, "assignment_unit");
  const auto *mutation = findFunction(analysis, "mutation_unit");
  const auto *assigned = findFunction(analysis, "assigned_result");
  const auto *bare = findFunction(analysis, "bare_return");
  const auto *branch = findFunction(analysis, "return_from_branch");
  const auto *localMove = findFunction(analysis, "local_move");
  return expect(analysis.syntaxDiagnostics.empty()) &&
         expect(uniformType(*tailFloat, floatType)) &&
         expect(uniformType(*tailBool, boolType)) &&
         expect(uniformType(*tailUnit, FunctionResultValueType::unit())) &&
         expect(uniformType(*assignment, FunctionResultValueType::unit())) &&
         expect(uniformType(*mutation, FunctionResultValueType::unit())) &&
         expect(uniformType(*assigned, intType)) &&
         expect(uniformType(*bare, FunctionResultValueType::unit())) &&
         expect(bare->observations[0].origin ==
                SourceResultOrigin::ExplicitReturn) &&
         expect(uniformType(*branch, intType)) &&
         expect(branch->observations.size() == 2) &&
         expect(uniformType(*localMove, vectorType)) &&
         expect(localMove->evidence->ownership.witness ==
                FunctionResultOwnership::Owned) &&
         expect(localMove->observations[0].exitObservation.relation->kind ==
                FunctionResultRelationKind::SameValueInstanceAs);
}

[[nodiscard]] bool discardTestsHold() {
  constexpr std::string_view source = R"duj(function block_discard() -> Unit
  discard
    1
    2
  end
end
function non_tail_discard() -> Int64
  discard touch(1)
  2
end
function forbidden_discard() -> Unit
  discard true
end
function unknown_discard() -> Unit
  discard make_vector()
end
function divergent_discard() -> Int64
  discard panic()
end
)duj";
  const auto analysis = analyzeDualJSourceResultsIntrinsicOnly(source, authorities);
  const auto *block = findFunction(analysis, "block_discard");
  const auto *nonTail = findFunction(analysis, "non_tail_discard");
  const auto *forbidden = findFunction(analysis, "forbidden_discard");
  const auto *unknown = findFunction(analysis, "unknown_discard");
  const auto *divergent = findFunction(analysis, "divergent_discard");
  const ConservativeSourceDiscardabilityAuthority conservative;
  const SourceSemanticAuthorities conservativeAuthorities{
      callables, conservative, iteration};
  const auto conservativeAnalysis = analyzeDualJSourceResultsIntrinsicOnly(
      "function conservative_discard() -> Unit\n  discard 1\nend\n",
      conservativeAuthorities);
  const auto *conservativeFunction =
      findFunction(conservativeAnalysis, "conservative_discard");
  return expect(uniformType(*block, FunctionResultValueType::unit())) &&
         expect(uniformType(*nonTail, intType)) &&
         expect(hasDiagnostic(*forbidden,
                              SourceDiagnosticKind::DiscardForbidden)) &&
         expect(forbidden->coverage == FunctionExitCoverage::Incomplete) &&
         expect(hasDiagnostic(*unknown,
                              SourceDiagnosticKind::DiscardabilityUnknown)) &&
         expect(unknown->coverage == FunctionExitCoverage::Incomplete) &&
         expect(divergent->evidence.has_value() &&
                isFunctionCompletionAllDiverging(
                    divergent->evidence->completion)) &&
         expect(divergent->observations.size() == 1 &&
                divergent->observations[0].origin ==
                    SourceResultOrigin::ProvenDivergence) &&
         expect(!uniformType(*divergent, FunctionResultValueType::unit())) &&
         expect(hasDiagnostic(*conservativeFunction,
                              SourceDiagnosticKind::DiscardabilityUnknown));
}

[[nodiscard]] bool disciplineAndIfTestsHold() {
  constexpr std::string_view source = R"duj(function neutral() -> Int64
  1
end
function return_only() -> Int64
  return 1
end
function discard_only() -> Int64
  discard 1
  1
end
function outer_return() -> Int64
  return 1
  function inner_discard() -> Unit
    discard 1
  end
end
function return_in_discard() -> Int64
  discard
    return 1
  end
end
function divergence_then_discard() -> Unit
  panic()
  discard 1
end
function declaration_tail() -> Unit
  function declared_value() -> Int64
    9
  end
end
function missing_unit(Bool flag) -> Unit
  if flag
    ()
  end
end
function missing_abrupt(Bool flag) -> Int64
  if flag
    return 1
  end
end
function non_tail_missing(Bool flag) -> Int64
  if flag
    1
  end
  2
end
function value_return(Bool flag) -> Int64
  if flag
    1
  else
    return 1
  end
end
function value_diverge(Bool flag) -> Int64
  if flag
    1
  else
    panic()
  end
end
function branch_conflict(Bool flag) -> Int64
  if flag
    1
  else
    2.0
  end
end
)duj";
  const auto analysis = analyzeDualJSourceResultsIntrinsicOnly(source, authorities);
  const auto *neutral = findFunction(analysis, "neutral");
  const auto *returnOnly = findFunction(analysis, "return_only");
  const auto *discardOnly = findFunction(analysis, "discard_only");
  const auto *outerReturn = findFunction(analysis, "outer_return");
  const auto *innerDiscard = findFunction(analysis, "inner_discard");
  const auto *returnInDiscard = findFunction(analysis, "return_in_discard");
  const auto *divergenceThenDiscard =
      findFunction(analysis, "divergence_then_discard");
  const auto *declarationTail = findFunction(analysis, "declaration_tail");
  const auto *missingUnit = findFunction(analysis, "missing_unit");
  const auto *missingAbrupt = findFunction(analysis, "missing_abrupt");
  const auto *nonTailMissing = findFunction(analysis, "non_tail_missing");
  const auto *valueReturn = findFunction(analysis, "value_return");
  const auto *valueDiverge = findFunction(analysis, "value_diverge");
  const auto *conflict = findFunction(analysis, "branch_conflict");
  return expect(!neutral->discipline.usesExplicitReturn &&
                !neutral->discipline.usesExplicitDiscard) &&
         expect(returnOnly->discipline.usesExplicitReturn) &&
         expect(discardOnly->discipline.usesExplicitDiscard) &&
         expect(outerReturn->discipline.usesExplicitReturn &&
                !outerReturn->discipline.usesExplicitDiscard) &&
         expect(innerDiscard->discipline.usesExplicitDiscard &&
                !innerDiscard->discipline.usesExplicitReturn) &&
         expect(
             hasDiagnostic(*returnInDiscard,
                           SourceDiagnosticKind::MixedExplicitReturnDiscard)) &&
         expect(returnInDiscard->observations.size() == 1 &&
                returnInDiscard->observations[0].origin ==
                    SourceResultOrigin::ExplicitReturn) &&
         expect(divergenceThenDiscard->discipline.usesExplicitDiscard &&
                !divergenceThenDiscard->discipline.usesExplicitReturn) &&
         expect(divergenceThenDiscard->observations.size() == 1 &&
                divergenceThenDiscard->observations[0].origin ==
                    SourceResultOrigin::ProvenDivergence) &&
         expect(
             uniformType(*declarationTail, FunctionResultValueType::unit())) &&
         expect(uniformType(*missingUnit, FunctionResultValueType::unit())) &&
         expect(!hasDiagnostic(
             *missingUnit,
             SourceDiagnosticKind::MissingValueInDemandedIfBranch)) &&
         expect(!hasDiagnostic(
             *missingAbrupt,
             SourceDiagnosticKind::MissingValueInDemandedIfBranch)) &&
         expect(hasDiagnostic(
                    *missingAbrupt,
                    SourceDiagnosticKind::ExplicitResultTypeMismatch)) &&
         expect(uniformType(*nonTailMissing, intType)) &&
         expect(!hasDiagnostic(
             *nonTailMissing,
             SourceDiagnosticKind::MissingValueInDemandedIfBranch)) &&
         expect(uniformType(*valueReturn, intType)) &&
         expect(valueReturn->observations.size() == 2) &&
         expect(uniformType(*valueDiverge, intType)) &&
         expect(valueDiverge->evidence->completion.observedDivergence) &&
         expect(hasDiagnostic(
             *conflict, SourceDiagnosticKind::ExplicitResultTypeMismatch));
}

[[nodiscard]] bool loopAndControlTestsHold() {
  constexpr std::string_view source = R"duj(function body_value_ignored() -> Unit
  for i in 1
    99
  end
end
function return_from_loop() -> Int64
  for i in 1
    return 1
  end
end
function break_loop() -> Unit
  while true
    break
  end
end
function continue_loop() -> Unit
  while true
    continue
  end
end
function loop_then_result() -> Int64
  for i in 1
    i
  end
  7
end
function bad_break() -> Unit
  break
end
function bad_continue() -> Unit
  continue
end
)duj";
  const auto analysis = analyzeDualJSourceResultsIntrinsicOnly(source, authorities);
  const auto *body = findFunction(analysis, "body_value_ignored");
  const auto *returned = findFunction(analysis, "return_from_loop");
  const auto *broken = findFunction(analysis, "break_loop");
  const auto *continued = findFunction(analysis, "continue_loop");
  const auto *followed = findFunction(analysis, "loop_then_result");
  const auto *badBreak = findFunction(analysis, "bad_break");
  const auto *badContinue = findFunction(analysis, "bad_continue");
  return expect(uniformType(*body, FunctionResultValueType::unit())) &&
         expect(hasDiagnostic(
                    *returned,
                    SourceDiagnosticKind::ExplicitResultTypeMismatch)) &&
         expect(returned->observations.size() == 2) &&
         expect(uniformType(*broken, FunctionResultValueType::unit())) &&
         expect(uniformType(*continued, FunctionResultValueType::unit())) &&
         expect(uniformType(*followed, intType)) &&
         expect(hasDiagnostic(*badBreak,
                              SourceDiagnosticKind::BreakOutsideLoop)) &&
         expect(hasDiagnostic(*badContinue,
                              SourceDiagnosticKind::ContinueOutsideLoop));
}

[[nodiscard]] bool ownershipAndCoverageTestsHold() {
  constexpr std::string_view source =
      R"duj(function borrowed_view(VectorFloat64 A) -> VectorFloat64
  view(A)
end
function unknown_borrow() -> VectorFloat64
  unknown_view()
end
function scalar_parameter(Int64 x) -> Int64
  x
end
function order_a(Bool flag) -> Int64
  if flag
    1
  else
    2
  end
end
function order_b(Bool flag) -> Int64
  if flag
    2
  else
    1
  end
end
function sequence_a() -> Int64
  1; 2; 3
end
function sequence_b() -> Int64
  1
  2
  3
end
)duj";
  const auto analysis = analyzeDualJSourceResultsIntrinsicOnly(source, authorities);
  const auto *view = findFunction(analysis, "borrowed_view");
  const auto *unknown = findFunction(analysis, "unknown_borrow");
  const auto *scalar = findFunction(analysis, "scalar_parameter");
  const auto *orderA = findFunction(analysis, "order_a");
  const auto *orderB = findFunction(analysis, "order_b");
  const auto *sequenceA = findFunction(analysis, "sequence_a");
  const auto *sequenceB = findFunction(analysis, "sequence_b");
  return expect(view->evidence->ownership.witness ==
                FunctionResultOwnership::Borrowed) &&
         expect(view->observations[0].exitObservation.relation->kind ==
                FunctionResultRelationKind::ViewOf) &&
         expect(hasDiagnostic(
             *unknown, SourceDiagnosticKind::BorrowedResultLifetimeUnknown)) &&
         expect(unknown->coverage == FunctionExitCoverage::Incomplete) &&
         expect(scalar->evidence->ownership.witness ==
                FunctionResultOwnership::Owned) &&
         expect(scalar->observations[0].exitObservation.relation->kind ==
                FunctionResultRelationKind::SemanticallyIndependent) &&
         expect(orderA->evidence == orderB->evidence) &&
         expect(sequenceA->evidence == sequenceB->evidence) &&
         expect(uniformType(*sequenceA, intType));
}

[[nodiscard]] bool iterationAuthorityTestsHold() {
  constexpr std::string_view knownSource =
      R"duj(function iteration_element_type() -> Float64
  for element in 1
    return element
  end
end
)duj";
  const auto known = analyzeDualJSourceResultsIntrinsicOnly(knownSource, authorities);
  const auto *knownFunction = findFunction(known, "iteration_element_type");
  const auto *element = findBinding(*knownFunction, "element");
  const auto *explicitResult =
      findObservation(*knownFunction, SourceResultOrigin::ExplicitReturn);
  if (!expect(known.syntaxDiagnostics.empty()) ||
      !expect(element == nullptr && explicitResult != nullptr) ||
      !expect(explicitResult->exitObservation.completion.valueType == floatType) ||
      !expect(knownFunction->activeCleanupCount == 0) ||
      !expect(hasDiagnostic(
          *knownFunction,
          SourceDiagnosticKind::ExplicitResultTypeMismatch)))
    return false;

  const ConservativeSourceIterationAuthority conservativeIteration;
  const SourceSemanticAuthorities unknownAuthorities{callables, discardability,
                                                     conservativeIteration};
  constexpr std::string_view unknownSource = R"duj(function unknown_iteration() -> Unit
  for element in 1
    return element
    discard 1
  end
end
)duj";
  const auto unknown =
      analyzeDualJSourceResultsIntrinsicOnly(unknownSource, unknownAuthorities);
  const auto *unknownFunction = findFunction(unknown, "unknown_iteration");
  constexpr std::string_view rejectedSource =
      R"duj(function rejected_iteration() -> Unit
  for element in 1
    ()
  end
end
)duj";
  const FixedIterationAuthority unsupportedIteration{
      SourceIterationResolution::unsupported()};
  const FixedIterationAuthority invalidIteration{
      SourceIterationResolution::invalid()};
  const SourceSemanticAuthorities unsupportedAuthorities{
      callables, discardability, unsupportedIteration};
  const SourceSemanticAuthorities invalidAuthorities{callables, discardability,
                                                     invalidIteration};
  const auto unsupported =
      analyzeDualJSourceResultsIntrinsicOnly(rejectedSource, unsupportedAuthorities);
  const auto invalid =
      analyzeDualJSourceResultsIntrinsicOnly(rejectedSource, invalidAuthorities);
  const auto *unsupportedFunction =
      findFunction(unsupported, "rejected_iteration");
  const auto *invalidFunction = findFunction(invalid, "rejected_iteration");
  return expect(hasDiagnostic(
             *unknownFunction,
             SourceDiagnosticKind::IterationSemanticsUnavailable)) &&
         expect(unknownFunction->coverage ==
                FunctionExitCoverage::Incomplete) &&
         expect(findBinding(*unknownFunction, "element") == nullptr) &&
         expect(unknownFunction->discipline.usesExplicitReturn &&
                unknownFunction->discipline.usesExplicitDiscard) &&
         expect(
             hasDiagnostic(*unknownFunction,
                           SourceDiagnosticKind::MixedExplicitReturnDiscard)) &&
         expect(findObservation(*unknownFunction,
                                SourceResultOrigin::ExplicitReturn) ==
                nullptr) &&
         expect(
             uniformType(*unknownFunction, FunctionResultValueType::unit())) &&
         expect(hasDiagnostic(
             *unsupportedFunction,
             SourceDiagnosticKind::IterationSemanticsUnsupported)) &&
         expect(hasDiagnostic(*invalidFunction,
                              SourceDiagnosticKind::InvalidIterationSemantics));
}

[[nodiscard]] bool loopLexicalScopeTestsHold() {
  constexpr std::string_view scalarSource =
      R"duj(function loop_local_not_final() -> Float64
  for x in 1
    return x
  end
  0.0
end
function loop_scope_leak() -> Unit
  for x in 1
    ()
  end
  x
end
function outer_collision() -> Int64
  x = 1
  for x in 1
    ()
  end
  x
end
function outer_collision_control() -> Int64
  x = 1
  x
end
function outer_owned_collision() -> VectorFloat64
  x = make_vector()
  for x in 1
    ()
  end
  x
end
function nested_outer_survives() -> Float64
  for x in 1
    for y in 1
      ()
    end
    return x
  end
  0.0
end
function nested_inner_does_not_leak() -> Unit
  for x in 1
    for y in 1
      ()
    end
    y
  end
  ()
end
function loop_break_scope() -> Unit
  for x in 1
    break
  end
  ()
end
function loop_continue_scope() -> Unit
  for x in 1
    continue
  end
  ()
end
)duj";
  const auto scalar = analyzeDualJSourceResultsIntrinsicOnly(scalarSource, authorities);
  const auto *local = findFunction(scalar, "loop_local_not_final");
  const auto *leak = findFunction(scalar, "loop_scope_leak");
  const auto *collision = findFunction(scalar, "outer_collision");
  const auto *collisionControl =
      findFunction(scalar, "outer_collision_control");
  const auto *ownedCollision = findFunction(scalar, "outer_owned_collision");
  const auto *nestedOuter = findFunction(scalar, "nested_outer_survives");
  const auto *nestedLeak = findFunction(scalar, "nested_inner_does_not_leak");
  const auto *breakScope = findFunction(scalar, "loop_break_scope");
  const auto *continueScope = findFunction(scalar, "loop_continue_scope");
  if (!expect(scalar.syntaxDiagnostics.empty()) ||
      !expect(local && leak && collision && collisionControl &&
              ownedCollision && nestedOuter && nestedLeak && breakScope &&
              continueScope))
    return false;

  const auto *localReturn =
      findObservation(*local, SourceResultOrigin::ExplicitReturn);
  const auto *localTail =
      findObservation(*local, SourceResultOrigin::NormalTail);
  const auto *collisionBinding = findBinding(*collision, "x");
  const auto *controlBinding = findBinding(*collisionControl, "x");
  const auto *ownedCollisionBinding = findBinding(*ownedCollision, "x");
  const auto *ownedCollisionTail =
      findObservation(*ownedCollision, SourceResultOrigin::NormalTail);
  const auto *nestedReturn =
      findObservation(*nestedOuter, SourceResultOrigin::ExplicitReturn);
  if (!expect(localReturn && localTail && collisionBinding && controlBinding &&
              ownedCollisionBinding && ownedCollisionTail && nestedReturn))
    return false;

  const FixedIterationAuthority ownedIteration{
      SourceIterationResolution::knownFreshOwnedElement(vectorType)};
  const SourceSemanticAuthorities ownedAuthorities{callables, discardability,
                                                   ownedIteration};
  constexpr std::string_view ownedSource = R"duj(function loop_owned_element() -> Unit
  for x in 1
    view(x)
  end
  ()
end
function loop_owned_return() -> VectorFloat64
  for x in 1
    return x
  end
  make_vector()
end
)duj";
  const auto owned = analyzeDualJSourceResultsIntrinsicOnly(ownedSource, ownedAuthorities);
  const auto *ownedElement = findFunction(owned, "loop_owned_element");
  const auto *ownedReturn = findFunction(owned, "loop_owned_return");
  if (!expect(owned.syntaxDiagnostics.empty()) ||
      !expect(ownedElement && ownedReturn))
    return false;
  const auto *ownedExplicit =
      findObservation(*ownedReturn, SourceResultOrigin::ExplicitReturn);
  const auto *ownedTail =
      findObservation(*ownedReturn, SourceResultOrigin::NormalTail);

  return expect(local->observations.size() == 2) &&
         expect(localReturn->exitObservation.completion.valueType == floatType &&
                localTail->exitObservation.completion.valueType == floatType) &&
         expect(uniformType(*local, floatType)) &&
         expect(findBinding(*local, "x") == nullptr) &&
         expect(local->activeCleanupCount == 0) &&
         expect(
             hasDiagnostic(*leak, SourceDiagnosticKind::UnknownIdentifier)) &&
         expect(findObservation(*leak, SourceResultOrigin::NormalTail) ==
                nullptr) &&
         expect(findBinding(*leak, "x") == nullptr) &&
         expect(collision->diagnostics.empty()) &&
         expect(collisionBinding->type == MvmTypeKind::Int64 &&
                collisionBinding->init == InitState::Initialized) &&
         expect(collisionBinding->value == controlBinding->value) &&
         expect(uniformType(*collision, intType)) &&
         expect(ownedCollision->diagnostics.empty()) &&
         expect(ownedCollisionBinding->type == MvmTypeKind::VectorFloat64 &&
                ownedCollisionBinding->init == InitState::Initialized &&
                ownedCollisionBinding->ownsActiveCleanup) &&
         expect(ownedCollision->activeCleanupCount == 1 &&
                ownedCollisionTail->exitObservation.relation.has_value() &&
                ownedCollisionTail->exitObservation.relation->source ==
                    ownedCollisionBinding->value) &&
         expect(nestedOuter->observations.size() == 2 &&
                nestedReturn->exitObservation.completion.valueType == floatType) &&
         expect(findBinding(*nestedOuter, "x") == nullptr &&
                findBinding(*nestedOuter, "y") == nullptr) &&
         expect(hasDiagnostic(*nestedLeak,
                              SourceDiagnosticKind::UnknownIdentifier)) &&
         expect(findBinding(*nestedLeak, "x") == nullptr &&
                findBinding(*nestedLeak, "y") == nullptr) &&
         expect(uniformType(*breakScope, FunctionResultValueType::unit()) &&
                findBinding(*breakScope, "x") == nullptr) &&
         expect(uniformType(*continueScope, FunctionResultValueType::unit()) &&
                findBinding(*continueScope, "x") == nullptr) &&
         expect(ownedElement->diagnostics.empty()) &&
         expect(uniformType(*ownedElement, FunctionResultValueType::unit())) &&
         expect(findBinding(*ownedElement, "x") == nullptr) &&
         expect(ownedElement->activeCleanupCount == 0 &&
                ownedElement->retiredCleanupCount == 0) &&
         expect(ownedExplicit && ownedTail) &&
         expect(ownedExplicit->exitObservation.completion.valueType == vectorType &&
                ownedTail->exitObservation.completion.valueType == vectorType) &&
         expect(ownedExplicit->exitObservation.relation.has_value() &&
                ownedTail->exitObservation.relation.has_value()) &&
         expect(ownedExplicit->exitObservation.relation->source.has_value() &&
                ownedTail->exitObservation.relation->source.has_value() &&
                ownedExplicit->exitObservation.relation->source !=
                    ownedTail->exitObservation.relation->source) &&
         expect(uniformType(*ownedReturn, vectorType)) &&
         expect(findBinding(*ownedReturn, "x") == nullptr) &&
         expect(ownedReturn->activeCleanupCount == 1);
}

[[nodiscard]] bool assignmentTransferTestsHold() {
  constexpr std::string_view source = R"duj(function copy_chain() -> Int64
  x = 1
  y = x
  x
end
function move_use_after() -> VectorFloat64
  A = make_vector()
  B = A
  A
end
function move_tail() -> VectorFloat64
  A = make_vector()
  B = A
  B
end
function move_overwrite() -> VectorFloat64
  A = make_vector()
  B = make_vector()
  B = A
  B
end
function move_reinitialize() -> VectorFloat64
  A = make_vector()
  B = A
  A = make_vector()
  A
end
function borrowed_parameter_assignment(VectorFloat64 A) -> Unit
  B = A
  ()
end
function branch_assignment(Bool flag) -> Unit
  if flag
    x = 1
  else
    ()
  end
  ()
end
)duj";
  const auto analysis = analyzeDualJSourceResultsIntrinsicOnly(source, authorities);
  const auto *copy = findFunction(analysis, "copy_chain");
  const auto *useAfter = findFunction(analysis, "move_use_after");
  const auto *moveTail = findFunction(analysis, "move_tail");
  const auto *overwrite = findFunction(analysis, "move_overwrite");
  const auto *reinitialize = findFunction(analysis, "move_reinitialize");
  const auto *borrowedAssignment =
      findFunction(analysis, "borrowed_parameter_assignment");
  const auto *branchAssignment = findFunction(analysis, "branch_assignment");

  const auto *copyX = findBinding(*copy, "x");
  const auto *copyY = findBinding(*copy, "y");
  const auto *invalidA = findBinding(*useAfter, "A");
  const auto *invalidB = findBinding(*useAfter, "B");
  const auto *movedA = findBinding(*moveTail, "A");
  const auto *movedB = findBinding(*moveTail, "B");
  const auto *movedTailObservation =
      findObservation(*moveTail, SourceResultOrigin::NormalTail);
  const auto *overwriteA = findBinding(*overwrite, "A");
  const auto *overwriteB = findBinding(*overwrite, "B");
  const auto *reinitializedA = findBinding(*reinitialize, "A");
  const auto *retainedB = findBinding(*reinitialize, "B");
  const auto *borrowedA = findBinding(*borrowedAssignment, "A");

  return expect(analysis.syntaxDiagnostics.empty()) &&
         expect(copyX && copyY && invalidA && invalidB && movedA && movedB &&
                movedTailObservation && overwriteA && overwriteB &&
                reinitializedA && retainedB) &&
         expect(copyX->init == InitState::Initialized &&
                copyY->init == InitState::Initialized) &&
         expect(copyX->value.has_value() && copyY->value.has_value() &&
                copyX->value != copyY->value) &&
         expect(uniformType(*copy, intType)) &&
         expect(hasDiagnostic(*useAfter, SourceDiagnosticKind::UseAfterMove)) &&
         expect(invalidA->init == InitState::Uninitialized &&
                invalidA->uninitializedCause ==
                    UninitializedCause::MovedFrom) &&
         expect(invalidA->lastMovedValue.has_value() &&
                invalidB->value == invalidA->lastMovedValue) &&
         expect(useAfter->coverage == FunctionExitCoverage::Incomplete) &&
         expect(movedA->init == InitState::Uninitialized &&
                movedB->init == InitState::Initialized) &&
         expect(movedA->lastMovedValue.has_value() &&
                movedB->value == movedA->lastMovedValue) &&
         expect(moveTail->activeCleanupCount == 1 &&
                movedB->ownsActiveCleanup && !movedA->ownsActiveCleanup) &&
         expect(movedTailObservation->exitObservation.relation->source ==
                movedB->value) &&
         expect(overwriteA->init == InitState::Uninitialized &&
                overwriteB->value == overwriteA->lastMovedValue) &&
         expect(overwrite->activeCleanupCount == 1 &&
                overwrite->retiredCleanupCount == 1) &&
         expect(reinitializedA->init == InitState::Initialized &&
                retainedB->init == InitState::Initialized) &&
         expect(reinitializedA->value != retainedB->value) &&
         expect(reinitialize->activeCleanupCount == 2) &&
         expect(uniformType(*reinitialize, vectorType)) &&
         expect(hasDiagnostic(
             *borrowedAssignment,
             SourceDiagnosticKind::AssignmentTransferUnavailable)) &&
         expect(borrowedA != nullptr &&
                borrowedA->init == InitState::Initialized &&
                findBinding(*borrowedAssignment, "B") == nullptr) &&
         expect(!hasDiagnostic(
             *branchAssignment,
             SourceDiagnosticKind::AssignmentControlFlowUnsupported)) &&
         expect(findBinding(*branchAssignment, "x") == nullptr);
}

[[nodiscard]] bool malformedAndTopLevelTestsHold() {
  constexpr std::string_view top = "return 1\nbreak\ncontinue\n";
  const auto topAnalysis = analyzeDualJSourceResultsIntrinsicOnly(top, authorities);
  if (!expect(hasProgramDiagnostic(
          topAnalysis, SourceDiagnosticKind::ReturnOutsideCallable)) ||
      !expect(hasProgramDiagnostic(topAnalysis,
                                   SourceDiagnosticKind::BreakOutsideLoop)) ||
      !expect(hasProgramDiagnostic(topAnalysis,
                                   SourceDiagnosticKind::ContinueOutsideLoop)))
    return false;

  constexpr std::string_view unresolvedTypes =
      R"duj(function unresolved(Mystery x) -> UnknownResult
  ()
end
function unsupported_parameter(Unit x) -> Unit
  ()
end
)duj";
  const auto unresolvedAnalysis =
      analyzeDualJSourceResultsIntrinsicOnly(unresolvedTypes, authorities);
  const auto *unresolved = findFunction(unresolvedAnalysis, "unresolved");
  const auto *unsupported =
      findFunction(unresolvedAnalysis, "unsupported_parameter");
  if (!expect(unresolvedAnalysis.syntaxDiagnostics.empty()) ||
      !expect(unresolved != nullptr) ||
      !expect(hasDiagnostic(*unresolved,
                            SourceDiagnosticKind::UnresolvedSourceType)) ||
      !expect(unresolved->coverage == FunctionExitCoverage::Incomplete) ||
      !expect(unsupported != nullptr) ||
      !expect(hasDiagnostic(*unsupported,
                            SourceDiagnosticKind::UnsupportedSourceType)))
    return false;

  constexpr std::string_view malformed = R"duj(function malformed_return() -> Unit
  return +
end
function malformed_discard() -> Unit
  discard
    1
)duj";
  const auto analysis = analyzeDualJSourceResultsIntrinsicOnly(malformed, authorities);
  const auto *malformedReturn = findFunction(analysis, "malformed_return");
  const auto *malformedDiscard = findFunction(analysis, "malformed_discard");
  return expect(!analysis.syntaxDiagnostics.empty()) &&
         expect(malformedReturn != nullptr && malformedDiscard != nullptr) &&
         expect(malformedReturn->observations.empty()) &&
         expect(malformedReturn->coverage ==
                FunctionExitCoverage::Incomplete) &&
         expect(malformedDiscard->coverage == FunctionExitCoverage::Incomplete);
}

[[nodiscard]] bool lexicalIntegrationTestsHold() {
  constexpr std::string_view source = R"duj(function lexical_uninitialized() -> Int64
  Int64 x
  x
end
function lexical_duplicate() -> Unit
  x = 1
  Int64 x = 2
end
function lexical_branch(Bool flag) -> Int64
  Int64 x
  if flag
    x = 1
  else
    x = 2
  end
  x
end
function lexical_parameter(Int64 x) -> Int64
  x = 2
  x
end
function lexical_parameter_duplicate(Int64 x) -> Unit
  Int64 x = 2
end
function lexical_capture() -> Unit
  x = 1
  function lexical_inner_capture() -> Int64
    x
  end
end
function lexical_capture_assignment() -> Unit
  x = 1
  function lexical_inner_capture_assignment() -> Unit
    x = 2
  end
end
function lexical_unreachable_duplicate() -> Int64
  return 1
  Int64 x = 2
  Int64 x = 3
end
function lexical_discard_scope() -> Unit
  discard
    x = 1
  end
  x
end
function lexical_direct_recursion() -> Unit
  lexical_direct_recursion()
end
function lexical_no_prehoist() -> Unit
  later()
  function later() -> Unit
    ()
  end
end
function lexical_same_frame_discipline(Bool flag) -> Int64
  if flag
    return 1
  else
    ()
  end
  if flag
    discard 1
  else
    ()
  end
end
)duj";
  const auto analysis = analyzeDualJSourceResultsIntrinsicOnly(source, authorities);
  const auto *uninitialized = findFunction(analysis, "lexical_uninitialized");
  const auto *duplicate = findFunction(analysis, "lexical_duplicate");
  const auto *branch = findFunction(analysis, "lexical_branch");
  const auto *parameter = findFunction(analysis, "lexical_parameter");
  const auto *parameterDuplicate =
      findFunction(analysis, "lexical_parameter_duplicate");
  const auto *innerCapture = findFunction(analysis, "lexical_inner_capture");
  const auto *innerCaptureAssignment =
      findFunction(analysis, "lexical_inner_capture_assignment");
  const auto *unreachable =
      findFunction(analysis, "lexical_unreachable_duplicate");
  const auto *discardScope = findFunction(analysis, "lexical_discard_scope");
  const auto *recursion = findFunction(analysis, "lexical_direct_recursion");
  const auto *noPrehoist = findFunction(analysis, "lexical_no_prehoist");
  const auto *sameFrame =
      findFunction(analysis, "lexical_same_frame_discipline");
  if (!expect(analysis.syntaxDiagnostics.empty()) ||
      !expect(uninitialized && duplicate && branch && parameter &&
              parameterDuplicate && innerCapture && innerCaptureAssignment &&
              unreachable && discardScope && recursion && noPrehoist &&
              sameFrame))
    return false;

  const auto *parameterBinding = findBinding(*parameter, "x");
  const auto *unreachableBinding = findBinding(*unreachable, "x");
  if (!expect(hasDiagnostic(*uninitialized,
                            SourceDiagnosticKind::UseOfUninitializedBinding)) ||
      !expect(!hasDiagnostic(*uninitialized,
                             SourceDiagnosticKind::UnknownIdentifier)) ||
      !expect(hasDiagnostic(*duplicate,
                            SourceDiagnosticKind::DuplicateBindingInScope)) ||
      !expect(!hasDiagnostic(
          *branch, SourceDiagnosticKind::AssignmentControlFlowUnsupported)) ||
      !expect(findBinding(*branch, "x") != nullptr &&
              findBinding(*branch, "x")->init == InitState::Initialized) ||
      !expect(parameterBinding != nullptr &&
              parameterBinding->init == InitState::Initialized) ||
      !expect(hasDiagnostic(*parameterDuplicate,
                            SourceDiagnosticKind::DuplicateBindingInScope)) ||
      !expect(
          hasDiagnostic(*innerCapture,
                        SourceDiagnosticKind::CaptureSemanticsUnavailable) &&
          !hasDiagnostic(*innerCapture,
                         SourceDiagnosticKind::UnknownIdentifier)) ||
      !expect(
          hasDiagnostic(*innerCaptureAssignment,
                        SourceDiagnosticKind::CaptureSemanticsUnavailable) &&
          !hasDiagnostic(
              *innerCaptureAssignment,
              SourceDiagnosticKind::AssignmentTargetResolutionError)) ||
      !expect(hasDiagnostic(*unreachable,
                            SourceDiagnosticKind::DuplicateBindingInScope) &&
              unreachableBinding == nullptr &&
              unreachable->activeCleanupCount == 0 &&
              uniformType(*unreachable, intType)) ||
      !expect(hasDiagnostic(*discardScope,
                            SourceDiagnosticKind::UnknownIdentifier) &&
              findBinding(*discardScope, "x") == nullptr) ||
      !expect(
          !hasDiagnostic(*recursion, SourceDiagnosticKind::UnknownCallable)) ||
      !expect(
          hasDiagnostic(*noPrehoist, SourceDiagnosticKind::UnknownCallable)) ||
      !expect(hasDiagnostic(*sameFrame,
                            SourceDiagnosticKind::MixedExplicitReturnDiscard)))
    return false;

  const auto *branchCallable = [&]() {
    for (const auto &candidate : analysis.lexical.callables)
      if (candidate.name == "lexical_branch")
        return &candidate;
    return static_cast<const SourceLexicalCallableRecord *>(nullptr);
  }();
  if (!expect(branchCallable != nullptr))
    return false;
  std::vector<const SourceLexicalResolutionRecord *> branchTargets;
  for (const auto &resolution : analysis.lexical.resolutionRecords()) {
    if (resolution.callableOwner == branchCallable->id &&
        resolution.name == "x" &&
        resolution.useKind == SourceLexicalUseKind::AssignmentTarget)
      branchTargets.push_back(&resolution);
  }
  return expect(branchTargets.size() == 2 &&
                branchTargets[0]->binding == branchTargets[1]->binding);
}

[[nodiscard]] bool exhaustiveBranchJoinCertificatesHold() {
  constexpr std::string_view arms[] = {
      "1", "2.0", "()", "return 1", "panic()",
  };
  for (const auto lhs : arms) {
    for (const auto rhs : arms) {
      const auto makeSource = [](std::string_view first,
                                 std::string_view second) {
        return std::string{
                   "function certificate(Bool flag) -> Int64\n  if flag\n    "} +
               std::string{first} + "\n  else\n    " + std::string{second} +
               "\n  end\nend\n";
      };
      const auto forward =
          analyzeDualJSourceResultsIntrinsicOnly(makeSource(lhs, rhs), authorities);
      const auto reverse =
          analyzeDualJSourceResultsIntrinsicOnly(makeSource(rhs, lhs), authorities);
      const auto *forwardFunction = findFunction(forward, "certificate");
      const auto *reverseFunction = findFunction(reverse, "certificate");
      if (!expect(forwardFunction != nullptr && reverseFunction != nullptr) ||
          !expect(forwardFunction->coverage == FunctionExitCoverage::Complete &&
                  reverseFunction->coverage ==
                      FunctionExitCoverage::Complete) ||
          !expect(forwardFunction->evidence == reverseFunction->evidence) ||
          !expect(forwardFunction->discipline.usesExplicitReturn ==
                      reverseFunction->discipline.usesExplicitReturn &&
                  forwardFunction->discipline.usesExplicitDiscard ==
                      reverseFunction->discipline.usesExplicitDiscard))
        return false;
    }
  }
  return true;
}

[[nodiscard]] bool productionControlFlowIntegrationHolds() {
  constexpr std::string_view source = R"duj(
function both_initialized(Bool flag) -> Unit
  Int64 x
  if flag
    x = 1
  else
    x = 2
  end
  touch(x)
end
function maybe_initialized(Bool flag) -> Unit
  Int64 x
  if flag
    x = 1
  end
  touch(x)
end
function joined_move(Bool flag) -> VectorFloat64
  VectorFloat64 x
  if flag
    x = make_vector()
  else
    x = make_vector()
  end
  y = x
  y
end
function joined_return(Bool flag) -> VectorFloat64
  VectorFloat64 x
  if flag
    x = make_vector()
  else
    x = make_vector()
  end
  return x
end
function conditional_overwrite(Bool flag) -> VectorFloat64
  VectorFloat64 x
  if flag
    x = make_vector()
  end
  x = make_vector()
  x
end
function zero_iteration(Bool cond) -> Unit
  Int64 x
  while cond
    x = 1
  end
  touch(x)
end
function parameter_rebind(VectorFloat64 x, Bool flag) -> Unit
  if flag
    x = make_vector()
  end
  read_vector(x)
  ()
end
function parameter_rebind_return(VectorFloat64 x, Bool flag) -> VectorFloat64
  if flag
    x = make_vector()
  end
  return x
end
)duj";
  const auto analysis = analyzeDualJSourceResultsIntrinsicOnly(source, authorities);
  const auto *both = findFunction(analysis, "both_initialized");
  const auto *maybe = findFunction(analysis, "maybe_initialized");
  const auto *moved = findFunction(analysis, "joined_move");
  const auto *returned = findFunction(analysis, "joined_return");
  const auto *overwrite = findFunction(analysis, "conditional_overwrite");
  const auto *zero = findFunction(analysis, "zero_iteration");
  const auto *parameter = findFunction(analysis, "parameter_rebind");
  const auto *parameterReturn =
      findFunction(analysis, "parameter_rebind_return");
  const auto *movedFlow = findControlFlowFunction(analysis, "joined_move");
  const auto *returnFlow = findControlFlowFunction(analysis, "joined_return");
  const auto *overwriteFlow =
      findControlFlowFunction(analysis, "conditional_overwrite");
  const auto *parameterFlow =
      findControlFlowFunction(analysis, "parameter_rebind");
  if (!expect(both && maybe && moved && returned && overwrite && zero &&
              parameter && parameterReturn && movedFlow && returnFlow &&
              overwriteFlow && parameterFlow))
    return false;
  const auto *movedTail =
      findObservation(*moved, SourceResultOrigin::NormalTail);
  const auto *explicitReturn =
      findObservation(*returned, SourceResultOrigin::ExplicitReturn);
  bool conditionalRetirement = false;
  for (const auto &action : overwriteFlow->cleanup)
    conditionalRetirement =
        conditionalRetirement ||
        (action.action == SourceCleanupFlowActionKind::RetireCurrent &&
         action.guard == SourceCleanupGuardKind::CurrentValuePresent);
  bool parameterMaybeOwned = false;
  if (parameterFlow->normal.reachable())
    for (const auto &fact : parameterFlow->normal.environment->bindings())
      if (analysis.lexical.findDeclarationForBinding(fact.core.binding) !=
              nullptr &&
          analysis.lexical.findDeclarationForBinding(fact.core.binding)->name ==
              "x")
        parameterMaybeOwned =
            fact.ownership == SourceOwnershipFlowState::MaybeOwned;
  return expect(!hasDiagnostic(
                    *both,
                    SourceDiagnosticKind::AssignmentControlFlowUnsupported) &&
                both->coverage == FunctionExitCoverage::Complete) &&
         expect(hasDiagnostic(
             *maybe, SourceDiagnosticKind::PossiblyUninitializedUse)) &&
         expect(movedTail != nullptr &&
                movedTail->carrierKind ==
                    SourceResultObservation::CarrierKind::CurrentBinding &&
                movedTail->carrierTransfer ==
                    SourceResultObservation::CarrierTransfer::Move &&
                movedTail->currentBinding.has_value() &&
                !movedTail->concreteValue.has_value()) &&
         expect(explicitReturn != nullptr &&
                explicitReturn->carrierKind ==
                    SourceResultObservation::CarrierKind::CurrentBinding &&
                explicitReturn->carrierTransfer ==
                    SourceResultObservation::CarrierTransfer::Move &&
                explicitReturn->currentBinding.has_value() &&
                !explicitReturn->concreteValue.has_value()) &&
         expect(movedFlow->valueInstanceAllocations == 0 &&
                returnFlow->valueInstanceAllocations == 0 &&
                returned->semanticValueCount == 3) &&
         expect(conditionalRetirement) &&
         expect(parameter->coverage == FunctionExitCoverage::Complete &&
                parameterMaybeOwned) &&
         expect(
             hasDiagnostic(*parameterReturn,
                           SourceDiagnosticKind::ResultTransferUnavailable)) &&
         expect(hasDiagnostic(*zero,
                              SourceDiagnosticKind::PossiblyUninitializedUse));
}

// REPAIR-A REG-A5: a fixed-point Initialized fact may outlive the exact
// identity of the representative concrete lane. Copying that abstract value
// into a straight-line declaration leaves a concrete Uninitialized(None)
// placeholder, so the final read must use the existing abstract TypedValue
// authority. It must not dereference, invent, or require an exact
// ValueInstanceId.
[[nodiscard]] bool abstractInitializedWithoutExactValueHolds() {
  constexpr std::string_view source = R"duj(
function abstract_copy(Bool first) -> Int64
  Int64 source
  if first
    source = 41
  else
    source = 42
  end
  Int64 destination = source
  destination
end
)duj";
  const auto analysis = analyzeDualJSourceResultsIntrinsicOnly(source, authorities);
  const auto *function = findFunction(analysis, "abstract_copy");
  if (!expect(function != nullptr))
    return false;
  const auto *destination = findBinding(*function, "destination");
  const auto *tail = findObservation(*function, SourceResultOrigin::NormalTail);
  return expect(!hasDiagnostic(*function,
                               SourceDiagnosticKind::AnalysisIncomplete)) &&
         expect(function->coverage == FunctionExitCoverage::Complete) &&
         expect(destination != nullptr &&
                destination->init == InitState::Initialized &&
                !destination->value.has_value()) &&
         expect(tail != nullptr &&
                tail->carrierKind ==
                    SourceResultObservation::CarrierKind::CurrentBinding &&
                tail->currentBinding.has_value() &&
                !tail->concreteValue.has_value());
}

} // namespace

int main() {
  if (!fixtureTestsHold() || !semanticTypeResolutionTestsHold() ||
      !tailAndReturnTestsHold() || !discardTestsHold() ||
      !disciplineAndIfTestsHold() || !loopAndControlTestsHold() ||
      !ownershipAndCoverageTestsHold() || !iterationAuthorityTestsHold() ||
      !loopLexicalScopeTestsHold() || !assignmentTransferTestsHold() ||
      !malformedAndTopLevelTestsHold() || !lexicalIntegrationTestsHold() ||
      !productionControlFlowIntegrationHolds() ||
      !abstractInitializedWithoutExactValueHolds() ||
      !exhaustiveBranchJoinCertificatesHold())
    return 1;
  std::cout << "SOURCE_RESULT_PRODUCER_TESTS_PASS assertions=" << assertionCount
            << " fixtures=10 branch_join_certificates="
            << branchJoinCertificateCount
            << " iteration_authority_cases=" << iterationAuthorityCaseCount
            << " loop_lexical_scope_cases=" << loopLexicalScopeCaseCount
            << " assignment_transfer_cases=" << assignmentTransferCaseCount
            << " type_resolution_cases=" << typeResolutionCaseCount
            << " lexical_integration_cases=" << lexicalIntegrationCaseCount
            << "\n";
  return 0;
}
