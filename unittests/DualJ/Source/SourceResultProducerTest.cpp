#include "DualJ/Source/SourceResultProducer.h"

#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

using namespace dualj::semantics;
using namespace dualj::source;

#ifndef DUALJ_SOURCE_FIXTURE_DIR
#error "DUALJ_SOURCE_FIXTURE_DIR must name the source fixture directory"
#endif

namespace {

std::size_t assertionCount = 0;
constexpr std::size_t branchJoinCertificateCount = 25;

[[nodiscard]] bool expect(bool condition) {
  ++assertionCount;
  return condition;
}

class TestDiscardability final : public SourceDiscardabilityAuthority {
public:
  [[nodiscard]] SourceDiscardabilityDecision
  query(const SourceDiscardQuery& query) const override {
    if (query.type.kind == FunctionResultValueTypeKind::Unit)
      return SourceDiscardabilityDecision::Allowed;
    switch (*query.type.mvmType) {
    case MvmTypeKind::Int64: return SourceDiscardabilityDecision::Allowed;
    case MvmTypeKind::Float64: return SourceDiscardabilityDecision::Allowed;
    case MvmTypeKind::Bool: return SourceDiscardabilityDecision::Forbidden;
    case MvmTypeKind::VectorFloat64: return SourceDiscardabilityDecision::Unknown;
    }
    return SourceDiscardabilityDecision::Unknown;
  }
};

const auto intType = FunctionResultValueType::mvm(MvmTypeKind::Int64);
const auto floatType = FunctionResultValueType::mvm(MvmTypeKind::Float64);
const auto boolType = FunctionResultValueType::mvm(MvmTypeKind::Bool);
const auto vectorType = FunctionResultValueType::mvm(MvmTypeKind::VectorFloat64);

const TestDiscardability discardability;
const std::vector<SourceKnownCallable> callables{
    {"touch", {intType},
     SourceExternalResultSemantic::normal(
         intType, FunctionResultOwnership::Owned,
         SourceExternalRelationKind::SemanticallyIndependent, std::nullopt,
         SourceExternalOwnedTransferKind::Copy)},
    {"make_vector", {},
     SourceExternalResultSemantic::normal(
         vectorType, FunctionResultOwnership::Owned,
         SourceExternalRelationKind::SemanticallyIndependent, std::nullopt,
         SourceExternalOwnedTransferKind::Move)},
    {"local_view", {},
     SourceExternalResultSemantic::normal(
         vectorType, FunctionResultOwnership::Borrowed,
         SourceExternalRelationKind::BorrowedLocal)},
    {"unknown_view", {},
     SourceExternalResultSemantic::normal(
         vectorType, FunctionResultOwnership::Borrowed,
         SourceExternalRelationKind::BorrowedUnknown)},
    {"view", {vectorType},
     SourceExternalResultSemantic::normal(
         vectorType, FunctionResultOwnership::Borrowed,
         SourceExternalRelationKind::ViewOfArgument, 0)},
    {"panic", {}, SourceExternalResultSemantic::diverges()},
};
const SourceSemanticAuthorities authorities{callables, discardability};

[[nodiscard]] std::string fixture(std::string_view name) {
  std::ifstream input(std::string{DUALJ_SOURCE_FIXTURE_DIR} + "/" +
                      std::string{name});
  std::ostringstream contents;
  contents << input.rdbuf();
  return contents.str();
}

[[nodiscard]] const SourceFunctionResultAnalysis*
findFunction(const SourceProgramResultAnalysis& analysis, std::string_view name) {
  for (const auto& function : analysis.functions)
    if (function.name == name) return &function;
  return nullptr;
}

[[nodiscard]] bool hasDiagnostic(const SourceFunctionResultAnalysis& function,
                                 SourceDiagnosticKind kind) {
  for (const auto& diagnostic : function.diagnostics)
    if (diagnostic.kind == kind) return true;
  return false;
}

[[nodiscard]] const SourceDiagnostic*
findDiagnostic(const SourceFunctionResultAnalysis& function,
               SourceDiagnosticKind kind) {
  for (const auto& diagnostic : function.diagnostics)
    if (diagnostic.kind == kind) return &diagnostic;
  return nullptr;
}

[[nodiscard]] bool hasProgramDiagnostic(const SourceProgramResultAnalysis& program,
                                        SourceDiagnosticKind kind) {
  for (const auto& diagnostic : program.programDiagnostics)
    if (diagnostic.kind == kind) return true;
  return false;
}

[[nodiscard]] bool uniformType(const SourceFunctionResultAnalysis& function,
                               FunctionResultValueType type) {
  return function.evidence.has_value() &&
         function.evidence->completion.resultType.evidence ==
             FunctionResultTypeEvidenceKind::Uniform &&
         function.evidence->completion.resultType.witness == type;
}

[[nodiscard]] bool fixtureTestsHold() {
  const auto tail = analyzeDualJSourceResults(fixture("tail_scalar.duj"), authorities);
  const auto explicitResult =
      analyzeDualJSourceResults(fixture("explicit_scalar.duj"), authorities);
  const auto discarded =
      analyzeDualJSourceResults(fixture("discard_tail.duj"), authorities);
  const auto branch = analyzeDualJSourceResults(fixture("branch.duj"), authorities);
  const auto missing =
      analyzeDualJSourceResults(fixture("bad_missing_else.duj"), authorities);
  const auto mixed = analyzeDualJSourceResults(fixture("bad_mixed.duj"), authorities);
  const auto loop = analyzeDualJSourceResults(fixture("loop_unit.duj"), authorities);
  const auto nested = analyzeDualJSourceResults(fixture("nested_frames.duj"), authorities);
  const auto ownership = analyzeDualJSourceResults(fixture("ownership.duj"), authorities);
  const auto mismatch =
      analyzeDualJSourceResults(fixture("exact_mismatch.duj"), authorities);

  const auto* tailFunction = findFunction(tail, "tail_scalar");
  const auto* explicitFunction = findFunction(explicitResult, "explicit_scalar");
  const auto* discardFunction = findFunction(discarded, "discard_tail");
  const auto* branchFunction = findFunction(branch, "branch");
  const auto* missingFunction = findFunction(missing, "bad_missing_else");
  const auto* mixedFunction = findFunction(mixed, "bad_mixed");
  const auto* loopFunction = findFunction(loop, "loop_unit");
  const auto* outerFunction = findFunction(nested, "outer");
  const auto* innerFunction = findFunction(nested, "inner");
  const auto* borrowedFunction = findFunction(ownership, "borrowed_parameter");
  const auto* localViewFunction = findFunction(ownership, "bad_local_view");
  const auto* mismatchFunction = findFunction(mismatch, "exact_mismatch");

  return expect(tailFunction && explicitFunction && discardFunction &&
                branchFunction && missingFunction && mixedFunction && loopFunction &&
                outerFunction && innerFunction && borrowedFunction &&
                localViewFunction && mismatchFunction) &&
         expect(uniformType(*tailFunction, intType)) &&
         expect(tailFunction->observations[0].origin == SourceResultOrigin::NormalTail) &&
         expect(uniformType(*explicitFunction, intType)) &&
         expect(explicitFunction->observations[0].origin ==
                SourceResultOrigin::ExplicitReturn) &&
         expect(tailFunction->evidence->completion.resultType ==
                explicitFunction->evidence->completion.resultType) &&
         expect(uniformType(*discardFunction, FunctionResultValueType::unit())) &&
         expect(discardFunction->discipline.usesExplicitDiscard) &&
         expect(uniformType(*branchFunction, intType)) &&
         expect(branchFunction->observations.size() == 2) &&
         expect(hasDiagnostic(*missingFunction,
                              SourceDiagnosticKind::MissingValueInDemandedIfBranch)) &&
         expect(hasDiagnostic(*mixedFunction,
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
         expect(hasDiagnostic(*localViewFunction,
                              SourceDiagnosticKind::InvalidBorrowedResultEscape)) &&
         expect(hasDiagnostic(*mismatchFunction,
                              SourceDiagnosticKind::ExplicitResultTypeMismatch)) &&
         expect(findDiagnostic(*mismatchFunction,
                               SourceDiagnosticKind::ExplicitResultTypeMismatch)
                    ->span.begin.line == 2) &&
         expect(findDiagnostic(*mismatchFunction,
                               SourceDiagnosticKind::ExplicitResultTypeMismatch)
                    ->resultOrigin == SourceResultOrigin::NormalTail);
}

[[nodiscard]] bool tailAndReturnTestsHold() {
  constexpr std::string_view source = R"duj(function tail_float()
  1.5
end
function tail_bool()
  true
end
function tail_unit()
end
function assignment_unit()
  x = 1
end
function mutation_unit()
  x = 1
  x = 2
end
function assigned_result()
  x = 1
  x
end
function bare_return()
  return
end
function return_from_branch(flag: Bool)
  if flag
    return 1
  else
    return 1
  end
end
function local_move()
  A = make_vector()
  A
end
)duj";
  const auto analysis = analyzeDualJSourceResults(source, authorities);
  const auto* tailFloat = findFunction(analysis, "tail_float");
  const auto* tailBool = findFunction(analysis, "tail_bool");
  const auto* tailUnit = findFunction(analysis, "tail_unit");
  const auto* assignment = findFunction(analysis, "assignment_unit");
  const auto* mutation = findFunction(analysis, "mutation_unit");
  const auto* assigned = findFunction(analysis, "assigned_result");
  const auto* bare = findFunction(analysis, "bare_return");
  const auto* branch = findFunction(analysis, "return_from_branch");
  const auto* localMove = findFunction(analysis, "local_move");
  return expect(analysis.syntaxDiagnostics.empty()) &&
         expect(uniformType(*tailFloat, floatType)) &&
         expect(uniformType(*tailBool, boolType)) &&
         expect(uniformType(*tailUnit, FunctionResultValueType::unit())) &&
         expect(uniformType(*assignment, FunctionResultValueType::unit())) &&
         expect(uniformType(*mutation, FunctionResultValueType::unit())) &&
         expect(uniformType(*assigned, intType)) &&
         expect(uniformType(*bare, FunctionResultValueType::unit())) &&
         expect(bare->observations[0].origin == SourceResultOrigin::ExplicitReturn) &&
         expect(uniformType(*branch, intType)) &&
         expect(branch->observations.size() == 2) &&
         expect(uniformType(*localMove, vectorType)) &&
         expect(localMove->evidence->ownership.witness == FunctionResultOwnership::Owned) &&
         expect(localMove->observations[0].step230.relation->kind ==
                FunctionResultRelationKind::SameValueInstanceAs);
}

[[nodiscard]] bool discardTestsHold() {
  constexpr std::string_view source = R"duj(function block_discard()
  discard
    1
    2
  end
end
function non_tail_discard()
  discard touch(1)
  2
end
function forbidden_discard()
  discard true
end
function unknown_discard()
  discard make_vector()
end
function divergent_discard()
  discard panic()
end
)duj";
  const auto analysis = analyzeDualJSourceResults(source, authorities);
  const auto* block = findFunction(analysis, "block_discard");
  const auto* nonTail = findFunction(analysis, "non_tail_discard");
  const auto* forbidden = findFunction(analysis, "forbidden_discard");
  const auto* unknown = findFunction(analysis, "unknown_discard");
  const auto* divergent = findFunction(analysis, "divergent_discard");
  const ConservativeSourceDiscardabilityAuthority conservative;
  const SourceSemanticAuthorities conservativeAuthorities{callables, conservative};
  const auto conservativeAnalysis = analyzeDualJSourceResults(
      "function conservative_discard()\n  discard 1\nend\n",
      conservativeAuthorities);
  const auto* conservativeFunction =
      findFunction(conservativeAnalysis, "conservative_discard");
  return expect(uniformType(*block, FunctionResultValueType::unit())) &&
         expect(uniformType(*nonTail, intType)) &&
         expect(hasDiagnostic(*forbidden, SourceDiagnosticKind::DiscardForbidden)) &&
         expect(forbidden->coverage == FunctionExitCoverage::Incomplete) &&
         expect(hasDiagnostic(*unknown, SourceDiagnosticKind::DiscardabilityUnknown)) &&
         expect(unknown->coverage == FunctionExitCoverage::Incomplete) &&
         expect(divergent->evidence.has_value() &&
                isFunctionCompletionAllDiverging(divergent->evidence->completion)) &&
         expect(divergent->observations.size() == 1 &&
                divergent->observations[0].origin ==
                    SourceResultOrigin::ProvenDivergence) &&
         expect(!uniformType(*divergent, FunctionResultValueType::unit())) &&
         expect(hasDiagnostic(*conservativeFunction,
                              SourceDiagnosticKind::DiscardabilityUnknown));
}

[[nodiscard]] bool disciplineAndIfTestsHold() {
  constexpr std::string_view source = R"duj(function neutral()
  1
end
function return_only()
  return 1
end
function discard_only()
  discard 1
  1
end
function outer_return()
  return 1
  function inner_discard()
    discard 1
  end
end
function return_in_discard()
  discard
    return 1
  end
end
function divergence_then_discard()
  panic()
  discard 1
end
function declaration_tail()
  function declared_value()
    9
  end
end
function missing_unit(flag: Bool)
  if flag
    ()
  end
end
function missing_abrupt(flag: Bool)
  if flag
    return 1
  end
end
function non_tail_missing(flag: Bool)
  if flag
    1
  end
  2
end
function value_return(flag: Bool)
  if flag
    1
  else
    return 1
  end
end
function value_diverge(flag: Bool)
  if flag
    1
  else
    panic()
  end
end
function branch_conflict(flag: Bool)
  if flag
    1
  else
    2.0
  end
end
)duj";
  const auto analysis = analyzeDualJSourceResults(source, authorities);
  const auto* neutral = findFunction(analysis, "neutral");
  const auto* returnOnly = findFunction(analysis, "return_only");
  const auto* discardOnly = findFunction(analysis, "discard_only");
  const auto* outerReturn = findFunction(analysis, "outer_return");
  const auto* innerDiscard = findFunction(analysis, "inner_discard");
  const auto* returnInDiscard = findFunction(analysis, "return_in_discard");
  const auto* divergenceThenDiscard =
      findFunction(analysis, "divergence_then_discard");
  const auto* declarationTail = findFunction(analysis, "declaration_tail");
  const auto* missingUnit = findFunction(analysis, "missing_unit");
  const auto* missingAbrupt = findFunction(analysis, "missing_abrupt");
  const auto* nonTailMissing = findFunction(analysis, "non_tail_missing");
  const auto* valueReturn = findFunction(analysis, "value_return");
  const auto* valueDiverge = findFunction(analysis, "value_diverge");
  const auto* conflict = findFunction(analysis, "branch_conflict");
  return expect(!neutral->discipline.usesExplicitReturn &&
                !neutral->discipline.usesExplicitDiscard) &&
         expect(returnOnly->discipline.usesExplicitReturn) &&
         expect(discardOnly->discipline.usesExplicitDiscard) &&
         expect(outerReturn->discipline.usesExplicitReturn &&
                !outerReturn->discipline.usesExplicitDiscard) &&
         expect(innerDiscard->discipline.usesExplicitDiscard &&
                !innerDiscard->discipline.usesExplicitReturn) &&
         expect(hasDiagnostic(*returnInDiscard,
                              SourceDiagnosticKind::MixedExplicitReturnDiscard)) &&
         expect(returnInDiscard->observations.size() == 1 &&
                returnInDiscard->observations[0].origin ==
                    SourceResultOrigin::ExplicitReturn) &&
         expect(divergenceThenDiscard->discipline.usesExplicitDiscard &&
                !divergenceThenDiscard->discipline.usesExplicitReturn) &&
         expect(divergenceThenDiscard->observations.size() == 1 &&
                divergenceThenDiscard->observations[0].origin ==
                    SourceResultOrigin::ProvenDivergence) &&
         expect(uniformType(*declarationTail, FunctionResultValueType::unit())) &&
         expect(uniformType(*missingUnit, FunctionResultValueType::unit())) &&
         expect(!hasDiagnostic(*missingUnit,
                               SourceDiagnosticKind::MissingValueInDemandedIfBranch)) &&
         expect(!hasDiagnostic(*missingAbrupt,
                               SourceDiagnosticKind::MissingValueInDemandedIfBranch)) &&
         expect(hasDiagnostic(*missingAbrupt, SourceDiagnosticKind::ResultTypeConflict)) &&
         expect(uniformType(*nonTailMissing, intType)) &&
         expect(!hasDiagnostic(*nonTailMissing,
                               SourceDiagnosticKind::MissingValueInDemandedIfBranch)) &&
         expect(uniformType(*valueReturn, intType)) &&
         expect(valueReturn->observations.size() == 2) &&
         expect(uniformType(*valueDiverge, intType)) &&
         expect(valueDiverge->evidence->completion.observedDivergence) &&
         expect(hasDiagnostic(*conflict, SourceDiagnosticKind::ResultTypeConflict));
}

[[nodiscard]] bool loopAndControlTestsHold() {
  constexpr std::string_view source = R"duj(function body_value_ignored()
  for i in 1
    99
  end
end
function return_from_loop()
  for i in 1
    return 1
  end
end
function break_loop()
  while true
    break
  end
end
function continue_loop()
  while true
    continue
  end
end
function loop_then_result()
  for i in 1
    i
  end
  7
end
function bad_break()
  break
end
function bad_continue()
  continue
end
)duj";
  const auto analysis = analyzeDualJSourceResults(source, authorities);
  const auto* body = findFunction(analysis, "body_value_ignored");
  const auto* returned = findFunction(analysis, "return_from_loop");
  const auto* broken = findFunction(analysis, "break_loop");
  const auto* continued = findFunction(analysis, "continue_loop");
  const auto* followed = findFunction(analysis, "loop_then_result");
  const auto* badBreak = findFunction(analysis, "bad_break");
  const auto* badContinue = findFunction(analysis, "bad_continue");
  return expect(uniformType(*body, FunctionResultValueType::unit())) &&
         expect(hasDiagnostic(*returned, SourceDiagnosticKind::ResultTypeConflict)) &&
         expect(returned->observations.size() == 2) &&
         expect(uniformType(*broken, FunctionResultValueType::unit())) &&
         expect(uniformType(*continued, FunctionResultValueType::unit())) &&
         expect(uniformType(*followed, intType)) &&
         expect(hasDiagnostic(*badBreak, SourceDiagnosticKind::BreakOutsideLoop)) &&
         expect(hasDiagnostic(*badContinue, SourceDiagnosticKind::ContinueOutsideLoop));
}

[[nodiscard]] bool ownershipAndCoverageTestsHold() {
  constexpr std::string_view source = R"duj(function borrowed_view(A: VectorFloat64)
  view(A)
end
function unknown_borrow()
  unknown_view()
end
function scalar_parameter(x: Int64)
  x
end
function order_a(flag: Bool)
  if flag
    1
  else
    2
  end
end
function order_b(flag: Bool)
  if flag
    2
  else
    1
  end
end
function sequence_a()
  1; 2; 3
end
function sequence_b()
  1
  2
  3
end
)duj";
  const auto analysis = analyzeDualJSourceResults(source, authorities);
  const auto* view = findFunction(analysis, "borrowed_view");
  const auto* unknown = findFunction(analysis, "unknown_borrow");
  const auto* scalar = findFunction(analysis, "scalar_parameter");
  const auto* orderA = findFunction(analysis, "order_a");
  const auto* orderB = findFunction(analysis, "order_b");
  const auto* sequenceA = findFunction(analysis, "sequence_a");
  const auto* sequenceB = findFunction(analysis, "sequence_b");
  return expect(view->evidence->ownership.witness == FunctionResultOwnership::Borrowed) &&
         expect(view->observations[0].step230.relation->kind ==
                FunctionResultRelationKind::ViewOf) &&
         expect(hasDiagnostic(*unknown,
                              SourceDiagnosticKind::BorrowedResultLifetimeUnknown)) &&
         expect(unknown->coverage == FunctionExitCoverage::Incomplete) &&
         expect(scalar->evidence->ownership.witness == FunctionResultOwnership::Owned) &&
         expect(scalar->observations[0].step230.relation->kind ==
                FunctionResultRelationKind::SemanticallyIndependent) &&
         expect(orderA->evidence == orderB->evidence) &&
         expect(sequenceA->evidence == sequenceB->evidence) &&
         expect(uniformType(*sequenceA, intType));
}

[[nodiscard]] bool malformedAndTopLevelTestsHold() {
  constexpr std::string_view top = "return 1\nbreak\ncontinue\n";
  const auto topAnalysis = analyzeDualJSourceResults(top, authorities);
  if (!expect(hasProgramDiagnostic(topAnalysis,
                                   SourceDiagnosticKind::ReturnOutsideCallable)) ||
      !expect(hasProgramDiagnostic(topAnalysis,
                                   SourceDiagnosticKind::BreakOutsideLoop)) ||
      !expect(hasProgramDiagnostic(topAnalysis,
                                   SourceDiagnosticKind::ContinueOutsideLoop)))
    return false;

  constexpr std::string_view unresolvedTypes = R"duj(function unresolved(x: Mystery) -> UnknownResult
  ()
end
)duj";
  const auto unresolvedAnalysis =
      analyzeDualJSourceResults(unresolvedTypes, authorities);
  const auto* unresolved = findFunction(unresolvedAnalysis, "unresolved");
  if (!expect(unresolvedAnalysis.syntaxDiagnostics.empty()) ||
      !expect(unresolved != nullptr) ||
      !expect(hasDiagnostic(*unresolved,
                            SourceDiagnosticKind::UnresolvedSourceType)) ||
      !expect(unresolved->coverage == FunctionExitCoverage::Incomplete))
    return false;

  constexpr std::string_view malformed = R"duj(function malformed_return()
  return +
end
function malformed_discard()
  discard
    1
)duj";
  const auto analysis = analyzeDualJSourceResults(malformed, authorities);
  const auto* malformedReturn = findFunction(analysis, "malformed_return");
  const auto* malformedDiscard = findFunction(analysis, "malformed_discard");
  return expect(!analysis.syntaxDiagnostics.empty()) &&
         expect(malformedReturn != nullptr && malformedDiscard != nullptr) &&
         expect(malformedReturn->observations.empty()) &&
         expect(malformedReturn->coverage == FunctionExitCoverage::Incomplete) &&
         expect(malformedDiscard->coverage == FunctionExitCoverage::Incomplete);
}

[[nodiscard]] bool exhaustiveBranchJoinCertificatesHold() {
  constexpr std::string_view arms[] = {
      "1", "2.0", "()", "return 1", "panic()",
  };
  for (const auto lhs : arms) {
    for (const auto rhs : arms) {
      const auto makeSource = [](std::string_view first, std::string_view second) {
        return std::string{"function certificate(flag: Bool)\n  if flag\n    "} +
               std::string{first} + "\n  else\n    " + std::string{second} +
               "\n  end\nend\n";
      };
      const auto forward = analyzeDualJSourceResults(makeSource(lhs, rhs), authorities);
      const auto reverse = analyzeDualJSourceResults(makeSource(rhs, lhs), authorities);
      const auto* forwardFunction = findFunction(forward, "certificate");
      const auto* reverseFunction = findFunction(reverse, "certificate");
      if (!expect(forwardFunction != nullptr && reverseFunction != nullptr) ||
          !expect(forwardFunction->coverage == FunctionExitCoverage::Complete &&
                  reverseFunction->coverage == FunctionExitCoverage::Complete) ||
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

} // namespace

int main() {
  if (!fixtureTestsHold() || !tailAndReturnTestsHold() || !discardTestsHold() ||
      !disciplineAndIfTestsHold() || !loopAndControlTestsHold() ||
      !ownershipAndCoverageTestsHold() || !malformedAndTopLevelTestsHold() ||
      !exhaustiveBranchJoinCertificatesHold())
    return 1;
  std::cout << "SOURCE_RESULT_PRODUCER_TESTS_PASS assertions=" << assertionCount
            << " fixtures=10 branch_join_certificates="
            << branchJoinCertificateCount << "\n";
  return 0;
}
