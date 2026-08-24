#include "DualJ/Runtime/ReferenceExecutor.h"
#include "DualJ/Source/ProductionSourceDiscardabilityAuthority.h"

#include <iostream>
#include <optional>
#include <source_location>
#include <string_view>

using namespace dualj::runtime;
using namespace dualj::semantics;
using namespace dualj::source;

// Exact-sqrt construction intrinsic (N1.4): source-level static
// behavior, identical under backend ON and OFF builds — backend
// availability never changes source meaning. Covers the construction
// authority's static classification, expected-type non-authority, the
// v0 argument contract, the host-callable shadowing law, and the
// handler's trivial-contract rejection.

namespace {

std::size_t assertions = 0;
std::size_t failures = 0;

bool expect(bool condition,
            std::source_location where = std::source_location::current()) {
  ++assertions;
  if (!condition) {
    ++failures;
    std::cerr << "failed exact-sqrt-source assertion at " << where.line()
              << "\n";
  }
  return condition;
}

SourceProgramSemanticAnalysis analyze(std::string_view source) {
  ProductionSourceDiscardabilityAuthority discardability;
  ConservativeSourceIterationAuthority iteration;
  const SourceSemanticAuthorities authorities{{}, discardability, iteration,
                                              {}};
  return analyzeDualJSourceProgramSemantics(source, authorities);
}

void expectValid(std::string_view source) {
  const auto program = analyze(source);
  expect(program.unitStatus() == CompilationUnitCheckStatus::Valid);
}

bool hasDiagnostic(const SourceProgramSemanticAnalysis &program,
                   SourceDiagnosticKind kind) {
  for (const auto &function : program.analysis().program.functions)
    for (const auto &diagnostic : function.diagnostics)
      if (diagnostic.kind == kind)
        return true;
  return false;
}

void expectInvalid(std::string_view source, SourceDiagnosticKind kind) {
  const auto program = analyze(source);
  expect(program.unitStatus() == CompilationUnitCheckStatus::Invalid);
  expect(hasDiagnostic(program, kind));
}

std::optional<CallableSymbolId>
findSymbol(const SourceProgramSemanticAnalysis &program,
           std::string_view name) {
  for (const auto &declaration : program.analysis().program.lexical.declarations) {
    if (declaration.kind != SourceLexicalDeclarationKind::FunctionSymbol ||
        declaration.name != name || !declaration.symbol.has_value())
      continue;
    const auto *scope =
        program.analysis().program.lexical.findScope(declaration.scope);
    if (scope != nullptr && scope->kind == SourceLexicalScopeKind::ProgramRoot)
      return declaration.symbol;
  }
  return std::nullopt;
}

const CanonicalCallableContract *
contractOf(const SourceProgramSemanticAnalysis &program,
           std::string_view name) {
  const auto symbol = findSymbol(program, name);
  if (!symbol.has_value())
    return nullptr;
  const auto *record = program.findFormationRecord(*symbol);
  if (record == nullptr || !record->contract.has_value())
    return nullptr;
  return &*record->contract;
}

constexpr SemanticType rational =
    SemanticType::builtin(BuiltinTypeKind::Rational);
constexpr SemanticType irrational =
    SemanticType::builtin(BuiltinTypeKind::Irrational);

void expectTrivialResult(std::string_view source, std::string_view function,
                         SemanticType type) {
  const auto program = analyze(source);
  expect(program.unitStatus() == CompilationUnitCheckStatus::Valid);
  const auto *contract = contractOf(program, function);
  expect(contract != nullptr);
  if (contract != nullptr) {
    expect(contract->hasTrivialSingleNormalResultContract());
    expect(contract->ordinaryResultType().has_value() &&
           *contract->ordinaryResultType() ==
               FunctionResultValueType::mvm(type));
  }
}

} // namespace

int main() {
  // N1.4-B: the static construction authority. sqrt of a perfect square
  // is Rational; otherwise Irrational.
  expectTrivialResult(R"duj(
function f() -> Rational
    sqrt(0)
end
)duj",
                      "f", rational);
  expectTrivialResult(R"duj(
function f() -> Rational
    sqrt(1)
end
)duj",
                      "f", rational);
  expectTrivialResult(R"duj(
function f() -> Rational
    sqrt(4)
end
)duj",
                      "f", rational);
  expectTrivialResult(R"duj(
function f() -> Rational
    sqrt(9)
end
)duj",
                      "f", rational);
  expectTrivialResult(R"duj(
function f() -> Rational
    sqrt(1_6)
end
)duj",
                      "f", rational);
  expectTrivialResult(R"duj(
function f() -> Irrational
    sqrt(2)
end
)duj",
                      "f", irrational);
  expectTrivialResult(R"duj(
function f() -> Irrational
    sqrt(3)
end
)duj",
                      "f", irrational);
  expectTrivialResult(R"duj(
function f() -> Irrational
    sqrt(5)
end
)duj",
                      "f", irrational);
  // Boundary literals: the largest square <= INT64_MAX is Rational;
  // INT64_MAX itself is Irrational.
  expectTrivialResult(R"duj(
function f() -> Rational
    sqrt(9223372030926249001)
end
)duj",
                      "f", rational);
  expectTrivialResult(R"duj(
function f() -> Irrational
    sqrt(9223372036854775807)
end
)duj",
                      "f", irrational);

  // N1.4-C: construction authority -> semantic result -> assignment
  // compatibility. The expected type NEVER classifies.
  expectValid(R"duj(
function main() -> Unit
    Rational x = sqrt(4)
    ()
end
)duj");
  expectValid(R"duj(
function main() -> Unit
    Irrational x = sqrt(2)
    ()
end
)duj");
  // Rational x = sqrt(2) must fail; Irrational x = sqrt(4) must fail.
  expectInvalid(R"duj(
function main() -> Unit
    Rational x = sqrt(2)
    ()
end
)duj",
                SourceDiagnosticKind::AssignmentTypeMismatch);
  expectInvalid(R"duj(
function main() -> Unit
    Irrational x = sqrt(4)
    ()
end
)duj",
                SourceDiagnosticKind::AssignmentTypeMismatch);

  // The v0 construction contract: exactly one nonnegative Int64
  // literal. Non-literal, wrong-arity, and wrong-type arguments are
  // rejected.
  expectInvalid(R"duj(
function main() -> Unit
    Int64 n = 2
    Irrational x = sqrt(n)
    ()
end
)duj",
                SourceDiagnosticKind::CallArgumentMismatch);
  expectInvalid(R"duj(
function main() -> Unit
    Irrational x = sqrt(2, 3)
    ()
end
)duj",
                SourceDiagnosticKind::CallArgumentMismatch);
  expectInvalid(R"duj(
function main() -> Unit
    Irrational x = sqrt("two")
    ()
end
)duj",
                SourceDiagnosticKind::CallArgumentMismatch);

  // Shadowing law (host-callable precedent): a user-declared function
  // named sqrt shadows the intrinsic at its own call sites.
  expectValid(R"duj(
function sqrt(Int64 n) -> Int64
    n
end

function main() -> Unit
    Int64 x = sqrt(2)
    ()
end
)duj");

  // The intrinsic is an ordinary trivial single-NORMAL producer:
  // handle on it is rejected exactly like any trivial call.
  expectInvalid(R"duj(
function main() -> Unit
    handle sqrt(2)
    case Irrational value
        ()
    end
    ()
end
)duj",
                SourceDiagnosticKind::ResultHandlerTrivialOrdinaryCall);

  std::cerr << "exact-sqrt-source: " << assertions << " assertions, "
            << failures << " failures\n";
  return failures == 0 ? 0 : 1;
}
