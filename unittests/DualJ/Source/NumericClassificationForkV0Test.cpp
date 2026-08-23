#include "DualJ/Runtime/ReferenceExecutor.h"
#include "DualJ/Source/ProductionSourceDiscardabilityAuthority.h"

#include <iostream>
#include <optional>
#include <source_location>
#include <string_view>

using namespace dualj::runtime;
using namespace dualj::semantics;
using namespace dualj::source;

// Numeric classification fork v0 (N1): real-source pipeline coverage for
// the SECOND producer kind of the unresolved-outcome machinery. A
// mathematically non-closed operation over the exact-real classification
// classes produces the same closed two-alternative NORMAL fork a
// nontrivial-contract call produces; every downstream consumer is
// producer-kind-agnostic, so tail/return forwarding, handle elimination,
// and the ordinary value-context rejections behave exactly as they do
// for calls.

namespace {

std::size_t assertions = 0;
std::size_t failures = 0;

bool expect(bool condition,
            std::source_location where = std::source_location::current()) {
  ++assertions;
  if (!condition) {
    ++failures;
    std::cerr << "failed numeric-classification-fork assertion at "
              << where.line() << "\n";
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

bool hasDiagnostic(const SourceProgramSemanticAnalysis &program,
                   SourceDiagnosticKind kind) {
  for (const auto &function : program.analysis().program.functions)
    for (const auto &diagnostic : function.diagnostics)
      if (diagnostic.kind == kind)
        return true;
  return false;
}

void expectValid(std::string_view source) {
  const auto program = analyze(source);
  expect(program.unitStatus() == CompilationUnitCheckStatus::Valid);
}

void expectInvalid(std::string_view source, SourceDiagnosticKind kind) {
  const auto program = analyze(source);
  expect(program.unitStatus() == CompilationUnitCheckStatus::Invalid);
  expect(hasDiagnostic(program, kind));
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

bool hasAlternative(const CanonicalCallableContract &contract,
                    SemanticType payload,
                    FunctionResultAlternativeRole role) {
  for (const auto &alternative : contract.resultAlternatives())
    if (alternative.payloadType ==
            FunctionResultValueType::mvm(payload) &&
        alternative.role == role)
      return true;
  return false;
}

constexpr SemanticType rational =
    SemanticType::builtin(BuiltinTypeKind::Rational);
constexpr SemanticType irrational =
    SemanticType::builtin(BuiltinTypeKind::Irrational);

SourceProgramExecutionReadiness
readinessOf(const SourceProgramSemanticAnalysis &program) {
  const auto preparation = prepareReferenceProgram(program);
  const ReferenceEngineCapabilityAuthority capability(preparation);
  return analyzeProgramExecutionReadiness(
      program, SourceEntrySelectionRequest::defaultRootMain(), capability);
}

bool hasReadinessDiagnostic(
    const SourceProgramExecutionReadiness &readiness,
    SourceProgramReadinessDiagnosticKind kind) {
  for (const auto &diagnostic : readiness.diagnostics)
    if (diagnostic.kind == kind)
      return true;
  return false;
}

} // namespace

int main() {
  // POSITIVE: Irrational * Irrational is a genuine mathematical fork
  // (sqrt(2)*sqrt(2) = 2 in Q; sqrt(2)*sqrt(3) in I) and direct-forwards
  // at tail position into the enclosing two-alternative contract.
  {
    const auto program = analyze(R"duj(
function multiply(Irrational x, Irrational y) -> Irrational ? Rational
    x * y
end

function main() -> Unit
    ()
end
)duj");
    expect(program.unitStatus() == CompilationUnitCheckStatus::Valid);
    const auto *contract = contractOf(program, "multiply");
    expect(contract != nullptr);
    if (contract != nullptr) {
      expect(contract->hasNontrivialResultContract());
      expect(contract->resultAlternatives().size() == 2);
      expect(hasAlternative(*contract, irrational,
                            FunctionResultAlternativeRole::Normal));
      expect(hasAlternative(*contract, rational,
                            FunctionResultAlternativeRole::Normal));
      // A nontrivial protocol has no singular ordinary projection.
      expect(!contract->resultType().has_value());
    }
  }

  // POSITIVE: the same fork forwards through an explicit return.
  {
    const auto program = analyze(R"duj(
function multiply(Irrational x, Irrational y) -> Irrational ? Rational
    return x * y
end

function main() -> Unit
    ()
end
)duj");
    expect(program.unitStatus() == CompilationUnitCheckStatus::Valid);
    const auto *contract = contractOf(program, "multiply");
    expect(contract != nullptr && contract->resultAlternatives().size() == 2);
  }

  // POSITIVE: alternative identity is set-like; source order is
  // presentation-only. Both header orders form equivalent contracts.
  {
    const auto forward = analyze(R"duj(
function multiply(Irrational x, Irrational y) -> Irrational ? Rational
    x * y
end
)duj");
    const auto reversed = analyze(R"duj(
function multiply(Irrational x, Irrational y) -> Rational ? Irrational
    x * y
end
)duj");
    expect(forward.unitStatus() == CompilationUnitCheckStatus::Valid);
    expect(reversed.unitStatus() == CompilationUnitCheckStatus::Valid);
    const auto *forwardContract = contractOf(forward, "multiply");
    const auto *reversedContract = contractOf(reversed, "multiply");
    expect(forwardContract != nullptr && reversedContract != nullptr);
    if (forwardContract != nullptr && reversedContract != nullptr)
      expect(forwardContract->hasSameResultProtocol(*reversedContract));
  }

  // POSITIVE: closed rows never mint a fork. Rational + Rational is
  // closed in Q: an ordinary single-NORMAL Rational contract, exactly
  // like an Int64 arithmetic result.
  {
    const auto program = analyze(R"duj(
function addQ(Rational a, Rational b) -> Rational
    a + b
end

function main() -> Unit
    ()
end
)duj");
    expect(program.unitStatus() == CompilationUnitCheckStatus::Valid);
    const auto *contract = contractOf(program, "addQ");
    expect(contract != nullptr);
    if (contract != nullptr) {
      expect(contract->hasTrivialSingleNormalResultContract());
      expect(contract->ordinaryResultType().has_value() &&
             *contract->ordinaryResultType() ==
                 FunctionResultValueType::mvm(rational));
    }
  }

  // POSITIVE: mixed Irrational + Rational is closed in I (rational +
  // irrational is always irrational): an ordinary Irrational result, no
  // fork. This is the ONLY mixed case the authority accepts.
  {
    const auto program = analyze(R"duj(
function addIR(Irrational x, Rational q) -> Irrational
    x + q
end

function main() -> Unit
    ()
end
)duj");
    expect(program.unitStatus() == CompilationUnitCheckStatus::Valid);
    const auto *contract = contractOf(program, "addIR");
    expect(contract != nullptr);
    if (contract != nullptr) {
      expect(contract->hasTrivialSingleNormalResultContract());
      expect(contract->ordinaryResultType().has_value() &&
             *contract->ordinaryResultType() ==
                 FunctionResultValueType::mvm(irrational));
    }
  }

  // POSITIVE (Phase F handler integration): the caller eliminates the
  // fork with the EXISTING handle/case protocol on the call. The
  // producer at the caller is the call, so the parser's Call-only handle
  // gate is satisfied unchanged.
  {
    expectValid(R"duj(
function multiply(Irrational x, Irrational y) -> Irrational ? Rational
    x * y
end

function caller(Irrational a, Irrational b) -> Unit
    handle multiply(a, b)
    case Irrational value
        ()
    case Rational value
        ()
    end
end

function main() -> Unit
    ()
end
)duj");
  }

  // POSITIVE (readiness gate, unreachable): a Valid unit whose fork
  // callables are unreachable from main certifies execution readiness —
  // readiness is reachability-gated, and the fork functions never enter
  // the reachable closure.
  {
    const auto program = analyze(R"duj(
function multiply(Irrational x, Irrational y) -> Irrational ? Rational
    x * y
end

function main() -> Unit
    ()
end
)duj");
    expect(program.unitStatus() == CompilationUnitCheckStatus::Valid);
    const auto readiness = readinessOf(program);
    expect(readiness.ready());
  }

  // POSITIVE (execution gate, reachable): Irrational values cannot be
  // CONSTRUCTED from source in the exact island's v0 surface except
  // through the compiler-owned construction authority, but an
  // uninitialized `Irrational x` declaration is source-expressible,
  // Valid, and reachable from main. Backend availability gates
  // EXECUTION only: with the backend OFF the preparation authority
  // fails closed (UnsupportedRuntimeType) and readiness reports the
  // reachable binding missing; with the backend ON the exact island is
  // executable. Source Validity is identical in both builds.
  {
    const auto program = analyze(R"duj(
function main() -> Unit
    Irrational x
    ()
end
)duj");
    expect(program.unitStatus() == CompilationUnitCheckStatus::Valid);
    const auto preparation = prepareReferenceProgram(program);
    const auto main = findSymbol(program, "main");
    expect(main.has_value());
#if defined(DUALJ_EXACT_ALGEBRAIC_BACKEND)
    expect(preparation.isSupported(*main));
    const auto readiness = readinessOf(program);
    expect(readiness.ready());
#else
    expect(!preparation.isSupported(*main));
    const auto *unsupported = preparation.findUnsupported(*main);
    expect(unsupported != nullptr);
    if (unsupported != nullptr)
      expect(unsupported->reason ==
             ReferenceUnsupportedReasonKind::UnsupportedRuntimeType);
    const auto readiness = readinessOf(program);
    expect(!readiness.ready());
    expect(hasReadinessDiagnostic(
        readiness,
        SourceProgramReadinessDiagnosticKind::ReachableExecutionBindingMissing));
#endif
  }

  // ENGINE-CONSISTENT TOLERANCE (not a fork rejection): a closed row
  // whose declared contract carries an extra alternative is Valid. The
  // declared signature is the contract authority and the v0.0.1 engine
  // tolerates declared-but-unevidenced alternatives for CALL producers
  // identically (`-> Int64 ? String!` with body `42` is Valid), so the
  // producer-kind-agnostic fork must behave the same. What the engine
  // DOES guarantee: the closed row itself never mints fork evidence —
  // no `Irrational` payload ever flows at runtime.
  {
    const auto program = analyze(R"duj(
function f(Rational a, Rational b) -> Rational ? Irrational
    a * b
end
)duj");
    expect(program.unitStatus() == CompilationUnitCheckStatus::Valid);
    const auto *contract = contractOf(program, "f");
    expect(contract != nullptr && contract->resultAlternatives().size() == 2);
  }

  // N1.1 PIN — Completion Contract over-approximation (call producer)
  // stays legal: the declared signature is the caller-visible authority
  // and a declared alternative without body evidence is tolerated. This
  // is the COMPLETION CONTRACT law and is deliberately distinct from the
  // CLASSIFICATION CONTRACT law: the numeric authority itself must never
  // mint a non-minimal verdict, but function signatures of either
  // producer kind may conservatively over-approximate. Neither law may
  // be imposed on the other contract kind.
  {
    const auto program = analyze(R"duj(
function f() -> Int64 ? String!
    42
end
)duj");
    expect(program.unitStatus() == CompilationUnitCheckStatus::Valid);
    const auto *contract = contractOf(program, "f");
    expect(contract != nullptr && contract->resultAlternatives().size() == 2);
  }

  // NEGATIVE: expected type must not filter the fork. A declaration
  // initializer is an ordinary value context; the unresolved outcome is
  // rejected exactly like an unresolved call.
  expectInvalid(R"duj(
function f(Irrational x, Irrational y) -> Irrational ? Rational
    Irrational z = x * y
    x * y
end
)duj",
                SourceDiagnosticKind::UnresolvedResultAlternatives);

  // NEGATIVE: an unresolved fork cannot be a binary operand.
  expectInvalid(R"duj(
function f(Irrational x, Irrational y) -> Irrational ? Rational
    (x * y) + 1
end
)duj",
                SourceDiagnosticKind::UnresolvedResultAlternatives);

  // NEGATIVE: an unresolved fork cannot be a call argument; it must be
  // resolved at its own callable boundary.
  expectInvalid(R"duj(
function g(Int64 v) -> Int64
    v
end

function f(Irrational x, Irrational y) -> Irrational ? Rational
    g(x * y)
end
)duj",
                SourceDiagnosticKind::UnresolvedResultAlternatives);

  // NEGATIVE: an unresolved fork cannot be an assignment right-hand
  // side.
  expectInvalid(R"duj(
function f(Irrational x, Irrational y) -> Irrational ? Rational
    Irrational z
    z = x * y
    x * y
end
)duj",
                SourceDiagnosticKind::UnresolvedResultAlternatives);

  // NEGATIVE: a genuine fork must not collapse. try requires exactly one
  // NORMAL alternative; the fork has two.
  expectInvalid(R"duj(
function f(Irrational x, Irrational y) -> Irrational ? Rational
    try (x * y)
end
)duj",
                SourceDiagnosticKind::TryRequiresOneNormalAlternative);

  // NEGATIVE: numeric v0 forks carry no ERROR role. Direct forwarding
  // into an ERROR alternative mismatches the canonical role target.
  expectInvalid(R"duj(
function f(Irrational x, Irrational y) -> Irrational ? Rational!
    x * y
end
)duj",
                SourceDiagnosticKind::DirectResultForwardingMismatch);

  // ENGINE-CONSISTENT TOLERANCE (same law as the closed-row case): a
  // third declared alternative without body evidence is tolerated for
  // call producers in v0.1, so it is tolerated here; the fork evidence
  // itself stays exactly the two NORMAL classes.
  {
    const auto program = analyze(R"duj(
function f(Irrational x, Irrational y) -> Irrational ? Rational ? Float64
    x * y
end
)duj");
    expect(program.unitStatus() == CompilationUnitCheckStatus::Valid);
    const auto *contract = contractOf(program, "f");
    expect(contract != nullptr && contract->resultAlternatives().size() == 3);
  }

  // NEGATIVE: forwarding requires exact canonical targets. A single
  // Irrational contract cannot absorb the Rational branch of the fork.
  expectInvalid(R"duj(
function f(Irrational x, Irrational y) -> Irrational
    x * y
end
)duj",
                SourceDiagnosticKind::DirectResultForwardingMismatch);

  // NEGATIVE: handler case coverage is exact. A missing declared
  // alternative is rejected.
  expectInvalid(R"duj(
function multiply(Irrational x, Irrational y) -> Irrational ? Rational
    x * y
end

function caller(Irrational a, Irrational b) -> Unit
    handle multiply(a, b)
    case Irrational value
        ()
    end
end
)duj",
                SourceDiagnosticKind::ResultHandlerMissingCase);

  // NEGATIVE: a handler case absent from the protocol is rejected.
  expectInvalid(R"duj(
function multiply(Irrational x, Irrational y) -> Irrational ? Rational
    x * y
end

function caller(Irrational a, Irrational b) -> Unit
    handle multiply(a, b)
    case Irrational value
        ()
    case Rational value
        ()
    case Float64 value
        ()
    end
end
)duj",
                SourceDiagnosticKind::ResultHandlerExtraCase);

  // NEGATIVE: case roles must match the declared alternative roles; the
  // fork has no ERROR branch.
  expectInvalid(R"duj(
function multiply(Irrational x, Irrational y) -> Irrational ? Rational
    x * y
end

function caller(Irrational a, Irrational b) -> Unit
    handle multiply(a, b)
    case Irrational! value
        ()
    case Rational value
        ()
    end
end
)duj",
                SourceDiagnosticKind::ResultHandlerRoleMismatch);

  // NEGATIVE: `A ? B` remains impossible in TypeExpr positions. The
  // fork is completion evidence, never a source union type: parameter
  // types, variable types, and struct field types all reject the
  // protocol spelling structurally.
  {
    const auto parameter = analyze(R"duj(
function f(Int64 ? Int64 x) -> Unit
    ()
end
)duj");
    expect(parameter.unitStatus() == CompilationUnitCheckStatus::Invalid);
    const auto variable = analyze(R"duj(
function main() -> Unit
    Int64 ? Int64 x
    ()
end
)duj");
    expect(variable.unitStatus() == CompilationUnitCheckStatus::Invalid);
    const auto field = analyze(R"duj(
struct S
    Int64 ? Int64 field
end

function main() -> Unit
    ()
end
)duj");
    expect(field.unitStatus() == CompilationUnitCheckStatus::Invalid);
  }

  std::cerr << "numeric-classification-fork-v0: " << assertions
            << " assertions, " << failures << " failures\n";
  return failures == 0 ? 0 : 1;
}
