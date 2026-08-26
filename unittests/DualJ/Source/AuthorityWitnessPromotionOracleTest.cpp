#include "DualJ/Source/SourceArtifactPromotionOracle.h"
#include "DualJ/Source/SourceCallableContractFormation.h"

#include <cstdlib>
#include <iostream>
#include <string_view>
#include <vector>

using namespace dualj::semantics;
using namespace dualj::source;

namespace {

class AllowedDiscard final : public SourceDiscardabilityAuthority {
public:
  SourceDiscardabilityDecision query(const SourceDiscardQuery &) const override {
    return SourceDiscardabilityDecision::Allowed;
  }
};

class UnknownIteration final : public SourceIterationAuthority {
public:
  SourceIterationResolution resolve(const SourceIterationQuery &) const override {
    return SourceIterationResolution::unknown();
  }
};

AllowedDiscard discard;
UnknownIteration iteration;
SourceSemanticAuthorities authorities{{}, discard, iteration};

[[nodiscard]] SourcePromotionOracleReport reportFor(
    const SourceProgramContractAnalysis &analysis) {
  SourceSemanticAuthorities finalAuthorities{
      authorities.callables, authorities.discardability, authorities.iteration,
      authorities.canonicalCallables,
      analysis.formation.completeContractsSpan()};
  return evaluateSourcePromotionCandidates(
      *analysis.formation.promotionResearch, analysis.program, finalAuthorities,
      analysis.typeContext.get());
}

[[nodiscard]] std::optional<CallableSymbolId>
symbolNamed(std::string_view source, std::string_view name) {
  const auto parsed = parseDualJSource(source);
  const auto lexical = resolveSourceSyntaxLexically(parsed);
  for (const auto &declaration : lexical.declarations)
    if (declaration.kind == SourceLexicalDeclarationKind::FunctionSymbol &&
        declaration.name == name && declaration.symbol.has_value())
      return declaration.symbol;
  return std::nullopt;
}

[[nodiscard]] CanonicalCallableContract recursiveContract() {
  return CanonicalCallableContract{
      {FunctionResultValueType::mvm(MvmTypeKind::Int64)},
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
      CallableCompletion::NormalOnly, FunctionResultTransferMode::Copy};
}

} // namespace

int main() {
  if (setenv("DUALJ_F7_R2A", "oracle", 1) != 0)
    return 1;
  // The R2A differential oracle inspects retained shadow artifacts after the
  // production run; it therefore requires the reference execution mode.
  // Since F7-4R2C the unset default is Promotion, which consumes the
  // artifacts during assembly, so pin reference mode explicitly.
  if (setenv("DUALJ_ARTIFACT_PROMOTION", "reference", 1) != 0)
    return 1;

  std::size_t assertions = 0;
  const auto expect = [&](bool condition, const char *message) {
    ++assertions;
    if (!condition)
      std::cerr << "authority-witness assertion failed: " << message << '\n';
    return condition;
  };
  bool ok = true;

  // Deterministic small generated corpus: calls, Copy values, assignments,
  // branches, loops, aggregates/fields and diagnostics are represented by
  // independent programs so a failure names one dependency class.
  const std::vector<std::string_view> stablePrograms{
      "function leaf(Int64 x) -> Int64\n"
      "    x + 1\n"
      "end\n"
      "function main() -> Int64\n"
      "    leaf(4)\n"
      "end\n",
      "function choose(Bool p, Int64 x) -> Int64\n"
      "    if p\n"
      "        x\n"
      "    else\n"
      "        x + 1\n"
      "    end\n"
      "end\n",
      "struct Pair\n"
      "    Int64 x\n"
      "    Int64 y\n"
      "end\n"
      "function make(Int64 x, Int64 y) -> Pair\n"
      "    Pair(x=x, y=y)\n"
      "end\n"};
  for (const auto source : stablePrograms) {
    const auto analysis = analyzeDualJSourceProgram(source, authorities);
    ok &= expect(analysis.formation.promotionResearch != nullptr,
                 "research state retained");
    const auto report = reportFor(analysis);
    ok &= expect(report.witnessMatchArtifactMismatch == 0,
                 "WitnessMatch implies ArtifactEquivalent");
    ok &= expect(report.promotableFunctions == report.functions.size(),
                 "stable generated functions are promotable candidates");
  }

  const std::string_view recursive =
      "function f(Int64 n) -> Int64\n"
      "    if n == 0\n"
      "        0\n"
      "    else\n"
      "        f(n - 1)\n"
      "    end\n"
      "end\n";
  {
    const auto analysis = analyzeDualJSourceProgram(recursive, authorities);
    const auto report = reportFor(analysis);
    ok &= expect(report.promotableFunctions == 0,
                 "recursion without provisional fails closed");
  }
  {
    const auto symbol = symbolNamed(recursive, "f");
    ok &= expect(symbol.has_value(), "recursive symbol resolved");
    std::vector<std::pair<CallableSymbolId, CanonicalCallableContract>> declared;
    declared.emplace_back(*symbol, recursiveContract());
    const auto analysis =
        analyzeDualJSourceProgram(recursive, authorities, declared);
    const auto report = reportFor(analysis);
    ok &= expect(report.promotableFunctions == 0,
                 "provisional observation is distinct from Complete");
    ok &= expect(report.witnessMatches == 0,
                 "provisional/final equality does not erase state provenance");
  }
  {
    // The caller is formed first and demand-forms the later declaration. Even
    // when both eventual artifacts compare equal, authority timing is part of
    // the witness and therefore fails closed.
    const std::string_view demandFormed =
        "function caller(Int64 n) -> Int64\n"
        "    callee(n)\n"
        "end\n"
        "function callee(Int64 n) -> Int64\n"
        "    n + 1\n"
        "end\n";
    const auto analysis = analyzeDualJSourceProgram(demandFormed, authorities);
    const auto report = reportFor(analysis);
    ok &= expect(report.witnessMatches < report.functions.size(),
                 "demand-formed callee provenance fails closed");
    ok &= expect(report.witnessMatchArtifactMismatch == 0,
                 "demand formation preserves the implication invariant");
  }
  {
    // Reversing declaration order makes the same call observe an already
    // Complete contract; this is the positive timing control.
    const std::string_view alreadyComplete =
        "function callee(Int64 n) -> Int64\n"
        "    n + 1\n"
        "end\n"
        "function caller(Int64 n) -> Int64\n"
        "    callee(n)\n"
        "end\n";
    const auto analysis = analyzeDualJSourceProgram(alreadyComplete, authorities);
    const auto report = reportFor(analysis);
    ok &= expect(report.promotableFunctions == report.functions.size(),
                 "caller after callee Complete is promotable");
    ok &= expect(report.witnessMatchArtifactMismatch == 0,
                 "complete-before-query preserves the implication invariant");
  }
  const std::string_view mutual =
      "function f(Int64 n) -> Int64\n"
      "    if n == 0\n"
      "        0\n"
      "    else\n"
      "        g(n - 1)\n"
      "    end\n"
      "end\n"
      "function g(Int64 n) -> Int64\n"
      "    if n == 0\n"
      "        0\n"
      "    else\n"
      "        f(n - 1)\n"
      "    end\n"
      "end\n";
  {
    const auto analysis = analyzeDualJSourceProgram(mutual, authorities);
    const auto report = reportFor(analysis);
    ok &= expect(report.promotableFunctions == 0,
                 "mutual recursion without provisionals fails closed");
    ok &= expect(report.witnessMatchArtifactMismatch == 0,
                 "failed mutual recursion cannot violate the invariant");
  }
  {
    const auto f = symbolNamed(mutual, "f");
    const auto g = symbolNamed(mutual, "g");
    ok &= expect(f.has_value() && g.has_value(),
                 "mutual-recursion symbols resolved");
    std::vector<std::pair<CallableSymbolId, CanonicalCallableContract>> declared;
    declared.emplace_back(*f, recursiveContract());
    declared.emplace_back(*g, recursiveContract());
    const auto analysis =
        analyzeDualJSourceProgram(mutual, authorities, declared);
    const auto report = reportFor(analysis);
    ok &= expect(report.promotableFunctions == 0,
                 "mutual provisional/demand provenance fails closed");
    ok &= expect(report.witnessMatchArtifactMismatch == 0,
                 "mutual provisional artifacts preserve the invariant");
  }
  {
    const std::string_view invalid =
        "function main() -> Int64\n"
        "    missing(1)\n"
        "end\n";
    const auto analysis = analyzeDualJSourceProgram(invalid, authorities);
    const auto report = reportFor(analysis);
    ok &= expect(report.promotableFunctions == 0,
                 "diagnostic formation failure fails closed");
  }

  if (!ok)
    return 1;
  std::cout << "authority witness promotion oracle: PASS assertions="
            << assertions << '\n';
  return 0;
}
