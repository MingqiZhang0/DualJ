#include "DualJ/Runtime/ReferenceExecutor.h"
#include "DualJ/Runtime/ReferenceExecutionContext.h"

#include <cstdint>
#include <iostream>
#include <optional>
#include <source_location>
#include <string_view>

// DualJ 0.0.1 while-initializer execution certificates. Every certificate
// uses REAL source through the production front end:
//
//   parse -> semantic analysis -> prepareReferenceProgram ->
//   analyzeProgramExecutionReadiness -> executeReferenceProgram /
//   invokeValidatedCallable
//
//   CERT-W1 initializer runs exactly ONCE (deterministic finite
//            distinction: a back-edge initializer would return 11, not
//            10; budget-capped so a diverging misimplementation fails
//            instead of hanging)
//   CERT-W2 `continue` reaches the CONDITION, never the initializer
//            (a continue-to-initializer implementation diverges and is
//            caught by the budget; the correct value is 10)
//   CERT-W3 condition false first: initializer executed, body zero
//            times (0)
//   CERT-W4 existing-binding header initializer uses ORDINARY
//            assignment semantics: it reinitializes the outer binding
//            (2), it does not shadow (shadowing would leave 42)
//   CERT-W5 first-binding header initializer: the header binding is
//            visible to condition and body and obeys loop-scope
//            lifetime (3+2+1 = 6)
//   CERT-W6 ordinary single-clause while regression (3)

using namespace dualj::semantics;
using namespace dualj::source;
using namespace dualj::runtime;

namespace {

std::size_t assertionCount = 0;
std::size_t failureCount = 0;

[[nodiscard]] bool expect(
    bool condition,
    std::source_location location = std::source_location::current()) {
  ++assertionCount;
  if (!condition) {
    ++failureCount;
    std::cerr << "failed while-initializer-execution assertion at "
              << location.line() << "\n";
  }
  return condition;
}

class AllowDiscard final : public SourceDiscardabilityAuthority {
public:
  [[nodiscard]] SourceDiscardabilityDecision
  query(const SourceDiscardQuery &) const override {
    return SourceDiscardabilityDecision::Allowed;
  }
};

class UnknownIteration final : public SourceIterationAuthority {
public:
  [[nodiscard]] SourceIterationResolution
  resolve(const SourceIterationQuery &) const override {
    return SourceIterationResolution::unknown();
  }
};

AllowDiscard allowDiscard;
UnknownIteration unknownIteration;

constexpr std::string_view source = R"duj(
function init_once() -> Int64
    t = 0
    while t = t + 1; t < 10
        t = t + 1
    end
    t
end

function continue_progress() -> Int64
    s = 0
    while i = 0; i < 4
        i = i + 1
        s = s + i
        continue
    end
    s
end

function false_first() -> Int64
    s = 0
    while i = 10; i < 10
        s = s + 1
    end
    s
end

function existing_binding() -> Int64
    i = 42
    while i = 0; i < 2
        i = i + 1
    end
    i
end

function first_binding() -> Int64
    s = 0
    while i = 3; i != 0
        s = s + i
        i = i - 1
    end
    s
end

function ordinary_while() -> Int64
    c = 0
    while c < 3
        c = c + 1
    end
    c
end

function main() -> Unit
    while i = 0; i < 5
        i = i + 1
    end
end
)duj";

[[nodiscard]] SourceProgramSemanticAnalysis analyze() {
  const SourceSemanticAuthorities authorities{{}, allowDiscard,
                                              unknownIteration, {}};
  return analyzeDualJSourceProgramSemantics(source, authorities);
}

[[nodiscard]] std::optional<CallableSymbolId>
findSymbol(const SourceProgramSemanticAnalysis &program,
           std::string_view name) {
  for (const auto &declaration : program.analysis().program.lexical.declarations)
    if (declaration.kind == SourceLexicalDeclarationKind::FunctionSymbol &&
        declaration.name == name && declaration.symbol.has_value())
      return declaration.symbol;
  return std::nullopt;
}

[[nodiscard]] std::optional<std::int64_t>
invokeInt64(const ReferenceProgramPreparation &preparation,
            CallableSymbolId symbol, std::uint64_t maxSteps) {
  const ReferenceExecutionControls controls{maxSteps, {}, false};
  auto result = invokeValidatedCallable(preparation, symbol, {}, controls);
  if (!result.isNormal() || !result.value.has_value() ||
      result.value->kind != ReferenceValidatedArgument::Kind::Int64)
    return std::nullopt;
  return result.value->int64Value;
}

} // namespace

int main() {
  bool ok = true;
  const auto analysis = analyze();
  ok &= expect(analysis.unitStatus() == CompilationUnitCheckStatus::Valid);
  const auto preparation = prepareReferenceProgram(analysis);

  const auto initOnce = findSymbol(analysis, "init_once");
  const auto continueProgress = findSymbol(analysis, "continue_progress");
  const auto falseFirst = findSymbol(analysis, "false_first");
  const auto existing = findSymbol(analysis, "existing_binding");
  const auto firstBinding = findSymbol(analysis, "first_binding");
  const auto ordinary = findSymbol(analysis, "ordinary_while");
  const auto mainSymbol = findSymbol(analysis, "main");
  ok &= expect(initOnce && continueProgress && falseFirst && existing &&
               firstBinding && ordinary && mainSymbol);

  if (initOnce) {
    // CERT-W1: exactly-once initializer. A back-edge initializer would
    // reach 11; budget-capped so a diverging misimplementation fails
    // instead of hanging.
    const auto value = invokeInt64(preparation, *initOnce, 100000);
    ok &= expect(value.has_value() && *value == 10);
  }
  if (continueProgress) {
    // CERT-W2: continue -> condition. The sum is 1+2+3+4 = 10; a
    // continue-to-initializer implementation resets i forever and is
    // caught by the budget.
    const auto value = invokeInt64(preparation, *continueProgress, 100000);
    ok &= expect(value.has_value() && *value == 10);
  }
  if (falseFirst) {
    // CERT-W3: condition false on the first evaluation. The initializer
    // ran (otherwise `i` would be an unresolved name and the unit
    // invalid); the body ran zero times.
    const auto value = invokeInt64(preparation, *falseFirst, 100000);
    ok &= expect(value.has_value() && *value == 0);
  }
  if (existing) {
    // CERT-W4: the header initializer uses ORDINARY assignment semantics:
    // the outer binding is reinitialized (2). Shadowing would leave the
    // outer binding at 42; an invented collision rule would fail the
    // unit. Both wrong outcomes are distinct from the frozen law.
    const auto value = invokeInt64(preparation, *existing, 100000);
    ok &= expect(value.has_value() && *value == 2);
  }
  if (firstBinding) {
    // CERT-W5: first-binding header initializer - the header binding is
    // visible to the condition and the body (same authoritative
    // BindingId) and dies at loop exit: s accumulates 3+2+1 = 6.
    const auto value = invokeInt64(preparation, *firstBinding, 100000);
    ok &= expect(value.has_value() && *value == 6);
  }
  if (ordinary) {
    // CERT-W6: the ordinary single-clause while is unchanged.
    const auto value = invokeInt64(preparation, *ordinary, 100000);
    ok &= expect(value.has_value() && *value == 3);
  }

  // Entry execution of the two-clause form through the production path
  // (budget-capped so any back-edge-initializer regression fails fast).
  const ReferenceEngineCapabilityAuthority capability{preparation};
  const auto readiness = analyzeProgramExecutionReadiness(
      analysis, SourceEntrySelectionRequest::defaultRootMain(), capability);
  ok &= expect(readiness.ready());
  if (readiness.ready()) {
    const ReferenceExecutionControls controls{100000, {}, false};
    const auto execution =
        executeReferenceProgram(preparation, *readiness.certificate, controls);
    ok &= expect(execution.isNormal());
  }

  if (failureCount != 0)
    return 1;
  std::cout << "WHILE_INITIALIZER_EXECUTION_PASS assertions="
            << assertionCount << "\n";
  return 0;
}
