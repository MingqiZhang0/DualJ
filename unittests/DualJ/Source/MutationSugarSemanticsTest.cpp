// DualJ 0.0.1 TYPE-FIRST mutation-sugar semantic certificates. Every
// certificate runs REAL DualJ source through the production front end:
//
//   parse -> semantic analysis -> prepareReferenceProgram ->
//   analyzeProgramExecutionReadiness -> executeReferenceProgram /
//   invokeValidatedCallable
//
//   MUT-1   compound assignment arithmetic (+= -= *=) == 24
//   MUT-2   multi-declarator left-to-right visibility (b == 2)
//   MUT-3   Float64 /= executable (8.0 / 2.0 == 4.0)
//   MUT-4   tail-position i++ and i += 1 complete as Unit
//   MUT-5   canonical Fibonacci reality test (fibonacci(10) == 55)
//   MUT-6   loop-local multi-declarator discharge + in-loop compound
//   MUT-7   struct multi-field line + consuming parameter + construction
//   MUT-N*  permanent negatives (old syntax, undeclared/uninitialized
//           targets, Float64/String domain rejections, duplicates,
//           backward visibility, grouped parameters, expression use,
//           chaining, prefix ++/--)
//   MUT-C1  Int64 /= is language-valid but Reference Engine NotExec
//   MUT-C2  unreachable Int64 /= does not block a Unit entry

#include "DualJ/Runtime/ReferenceExecutor.h"
#include "DualJ/Runtime/ReferenceExecutionContext.h"

#include <cstdint>
#include <iostream>
#include <optional>
#include <source_location>
#include <string_view>
#include <vector>

using namespace dualj::semantics;
using namespace dualj::source;
using namespace dualj::runtime;

namespace {

std::size_t assertionCount = 0;
std::size_t failureCount = 0;

[[nodiscard]] bool
expect(bool condition,
        std::source_location location = std::source_location::current()) {
  ++assertionCount;
  if (!condition) {
    ++failureCount;
    std::cerr << "failed mutation-sugar assertion at " << location.line()
              << "\n";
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

[[nodiscard]] SourceProgramSemanticAnalysis
analyze(std::string_view source) {
  const SourceSemanticAuthorities authorities{{}, allowDiscard,
                                               unknownIteration, {}};
  return analyzeDualJSourceProgramSemantics(source, authorities);
}

[[nodiscard]] std::optional<CallableSymbolId>
findSymbol(const SourceProgramSemanticAnalysis &program,
           std::string_view name) {
  for (const auto &declaration :
       program.analysis().program.lexical.declarations) {
    if (declaration.kind != SourceLexicalDeclarationKind::FunctionSymbol ||
        declaration.name != name || !declaration.symbol.has_value())
      continue;
    const auto *scope =
        program.analysis().program.lexical.findScope(declaration.scope);
    if (scope == nullptr ||
        scope->kind != SourceLexicalScopeKind::ProgramRoot)
      continue;
    return declaration.symbol;
  }
  return std::nullopt;
}

[[nodiscard]] std::optional<std::int64_t>
invokeInt64(const ReferenceProgramPreparation &preparation,
            CallableSymbolId symbol,
            std::initializer_list<std::int64_t> arguments) {
  std::vector<ReferenceValidatedArgument> validated;
  for (const auto argument : arguments)
    validated.push_back(ReferenceValidatedArgument::int64(argument));
  auto result = invokeValidatedCallable(preparation, symbol, validated);
  if (!result.isNormal() || !result.value.has_value() ||
      result.value->kind != ReferenceValidatedArgument::Kind::Int64)
    return std::nullopt;
  return result.value->int64Value;
}

[[nodiscard]] std::optional<double>
invokeFloat64(const ReferenceProgramPreparation &preparation,
              CallableSymbolId symbol) {
  auto result = invokeValidatedCallable(preparation, symbol, {});
  if (!result.isNormal() || !result.value.has_value() ||
      result.value->kind != ReferenceValidatedArgument::Kind::Float64)
    return std::nullopt;
  return result.value->float64Value;
}

// ---------------------------------------------------------------------
// MUT-1: compound assignment reuses the frozen arithmetic authority.
// ---------------------------------------------------------------------

bool mut1() {
  constexpr std::string_view source = R"duj(function evolve() -> Int64
    Int64 x = 10
    x += 2
    x -= 4
    x *= 3
    x
end

function main() -> Unit
    discard evolve()
end
)duj";
  const auto analysis = analyze(source);
  expect(analysis.unitStatus() == CompilationUnitCheckStatus::Valid);
  const auto preparation = prepareReferenceProgram(analysis);
  const auto evolve = findSymbol(analysis, "evolve");
  expect(evolve.has_value() && preparation.isSupported(*evolve));
  if (evolve.has_value() && preparation.isSupported(*evolve)) {
    const auto result = invokeInt64(preparation, *evolve, {});
    expect(result.has_value() && *result == 24);
  }
  const ReferenceEngineCapabilityAuthority capability{preparation};
  const auto readiness = analyzeProgramExecutionReadiness(
      analysis, SourceEntrySelectionRequest::defaultRootMain(), capability);
  expect(readiness.ready());
  if (readiness.ready())
    expect(executeReferenceProgram(preparation, *readiness.certificate)
               .isNormal());
  return true;
}

// ---------------------------------------------------------------------
// MUT-2: multi-declarator left-to-right visibility.
// ---------------------------------------------------------------------

bool mut2() {
  constexpr std::string_view source = R"duj(function pair_values() -> Int64
    Int64 a = 1, b = a + 1, c
    b
end

function main() -> Unit
    discard pair_values()
end
)duj";
  const auto analysis = analyze(source);
  expect(analysis.unitStatus() == CompilationUnitCheckStatus::Valid);
  const auto preparation = prepareReferenceProgram(analysis);
  const auto pairValues = findSymbol(analysis, "pair_values");
  expect(pairValues.has_value() && preparation.isSupported(*pairValues));
  if (pairValues.has_value() && preparation.isSupported(*pairValues)) {
    const auto result = invokeInt64(preparation, *pairValues, {});
    expect(result.has_value() && *result == 2);
  }
  return true;
}

// ---------------------------------------------------------------------
// MUT-3: Float64 /= is executable (Int64 /= stays NotExec, see MUT-C1).
// ---------------------------------------------------------------------

bool mut3() {
  constexpr std::string_view source = R"duj(function half() -> Float64
    Float64 y = 8.0
    y /= 2.0
    y
end

function main() -> Unit
    discard half()
end
)duj";
  const auto analysis = analyze(source);
  expect(analysis.unitStatus() == CompilationUnitCheckStatus::Valid);
  const auto preparation = prepareReferenceProgram(analysis);
  const auto half = findSymbol(analysis, "half");
  expect(half.has_value() && preparation.isSupported(*half));
  if (half.has_value() && preparation.isSupported(*half)) {
    const auto result = invokeFloat64(preparation, *half);
    expect(result.has_value() && *result == 4.0);
  }
  return true;
}

// ---------------------------------------------------------------------
// MUT-4: tail-position mutation sugar completes as Unit, never as an
// Int64 function result.
// ---------------------------------------------------------------------

bool mut4() {
  constexpr std::string_view source = R"duj(function tail_inc() -> Unit
    Int64 i = 0
    i++
end

function tail_compound() -> Unit
    Int64 i = 0
    i += 1
end

function main() -> Unit
    tail_inc()
    tail_compound()
end
)duj";
  const auto analysis = analyze(source);
  expect(analysis.unitStatus() == CompilationUnitCheckStatus::Valid);
  const auto preparation = prepareReferenceProgram(analysis);
  const ReferenceEngineCapabilityAuthority capability{preparation};
  const auto readiness = analyzeProgramExecutionReadiness(
      analysis, SourceEntrySelectionRequest::defaultRootMain(), capability);
  expect(readiness.ready());
  if (readiness.ready())
    expect(executeReferenceProgram(preparation, *readiness.certificate)
               .isNormal());
  return true;
}

// ---------------------------------------------------------------------
// MUT-5: canonical Fibonacci reality test — multi-declarator, type-first,
// loop-local declaration, postfix increment in ONE program.
// ---------------------------------------------------------------------

bool mut5() {
  constexpr std::string_view source = R"duj(function fibonacci(Int64 n) -> Int64
    Int64 a = 0, b = 1, i = 0

    while i < n
        Int64 next = a + b

        a = b
        b = next
        i++
    end

    a
end

function main() -> Unit
    discard fibonacci(10)
end
)duj";
  const auto analysis = analyze(source);
  expect(analysis.unitStatus() == CompilationUnitCheckStatus::Valid);
  const auto preparation = prepareReferenceProgram(analysis);
  const auto fibonacci = findSymbol(analysis, "fibonacci");
  expect(fibonacci.has_value() && preparation.isSupported(*fibonacci));
  if (fibonacci.has_value() && preparation.isSupported(*fibonacci)) {
    const auto result = invokeInt64(preparation, *fibonacci, {10});
    expect(result.has_value() && *result == 55);
  }
  const ReferenceEngineCapabilityAuthority capability{preparation};
  const auto readiness = analyzeProgramExecutionReadiness(
      analysis, SourceEntrySelectionRequest::defaultRootMain(), capability);
  expect(readiness.ready());
  if (readiness.ready())
    expect(executeReferenceProgram(preparation, *readiness.certificate)
               .isNormal());
  return true;
}

// ---------------------------------------------------------------------
// MUT-6: a multi-declarator statement inside a loop introduces all of
// its BindingIds into the existing loop-local discharge mechanism;
// compound assignment inside the loop mutates existing bindings.
// ---------------------------------------------------------------------

bool mut6() {
  constexpr std::string_view source = R"duj(function pair_sums(Int64 n) -> Int64
    Int64 s = 0, i = 0
    while i < n
        Int64 a = i, b = i + 1
        s += a + b
        i++
    end
    s
end

function main() -> Unit
    discard pair_sums(10)
end
)duj";
  const auto analysis = analyze(source);
  expect(analysis.unitStatus() == CompilationUnitCheckStatus::Valid);
  const auto preparation = prepareReferenceProgram(analysis);
  const auto pairSums = findSymbol(analysis, "pair_sums");
  expect(pairSums.has_value() && preparation.isSupported(*pairSums));
  if (pairSums.has_value() && preparation.isSupported(*pairSums)) {
    const auto result = invokeInt64(preparation, *pairSums, {10});
    // (0+1)+(1+2)+...+(9+10) = 100
    expect(result.has_value() && *result == 100);
  }
  return true;
}

// ---------------------------------------------------------------------
// MUT-7: struct multi-field line, consuming parameter, construction.
// ---------------------------------------------------------------------

bool mut7() {
  constexpr std::string_view source = R"duj(struct Point
    Float64 x, y
end

function pass(consuming Point p) -> Point
    p
end

function sum_x(Point p) -> Float64
    p.x
end

function main() -> Unit
    Point p = Point(x = 1.0, y = 2.0)
    p = pass(consuming p)
    discard sum_x(p)
end
)duj";
  const auto analysis = analyze(source);
  expect(analysis.unitStatus() == CompilationUnitCheckStatus::Valid);
  const auto preparation = prepareReferenceProgram(analysis);
  const ReferenceEngineCapabilityAuthority capability{preparation};
  const auto readiness = analyzeProgramExecutionReadiness(
      analysis, SourceEntrySelectionRequest::defaultRootMain(), capability);
  expect(readiness.ready());
  if (readiness.ready())
    expect(executeReferenceProgram(preparation, *readiness.certificate)
               .isNormal());
  return true;
}

// ---------------------------------------------------------------------
// MUT-N: permanent negatives — each must be SourceInvalid (never a
// capability gap, never a warning-then-accept).
// ---------------------------------------------------------------------

bool mutNegatives() {
  struct Case {
    std::string_view name;
    std::string_view source;
  };
  constexpr Case cases[] = {
      // Old colon-typed declarations are REMOVED in every position.
      {"old-local",
       "function main() -> Unit\n  x : Int64\nend\n"},
      {"old-local-init",
       "function main() -> Unit\n  x : Int64 = 1\nend\n"},
      {"old-param",
       "function f(x : Int64) -> Int64\n  x\nend\n"},
      {"old-consuming-param",
       "function f(consuming s : String) -> Unit\n  ()\nend\n"},
      {"old-field",
       "struct P\n  x : Float64\nend\nfunction main() -> Unit\n  ()\nend\n"},
      // Compound assignment never implicit-first-binds.
      {"compound-undeclared",
       "function main() -> Unit\n  x += 1\nend\n"},
      // Compound assignment requires an initialized target.
      {"compound-uninitialized",
       "function main() -> Unit\n  Int64 x\n  x += 1\nend\n"},
      // Increment domain: Int64 only (no Float64/Bool unit authority).
      {"increment-float",
       "function main() -> Unit\n  Float64 x = 1.0\n  x++\nend\n"},
      {"increment-bool",
       "function main() -> Unit\n  Bool b = true\n  b++\nend\n"},
      // String has no operators: compound concatenation is Invalid.
      {"string-compound",
       "function main() -> Unit\n  String s = \"hi\"\n  s += \"x\"\nend\n"},
      // Vector arithmetic is Invalid, so Vector compound is Invalid.
      {"vector-compound",
       "function main() -> Unit\n  VectorFloat64 v\n  v += v\nend\n"},
      // Same-statement duplicate declarator.
      {"duplicate-declarator",
       "function main() -> Unit\n  Int64 a = 1, a = 2\nend\n"},
      // A declarator initializer cannot see a LATER declarator.
      {"backward-visibility",
       "function f() -> Unit\n  Int64 a = b + 1, b = 1\nend\n"},
      // One statement = ONE TypeExpr; mixed types are not a form.
      {"mixed-type-declarators",
       "function main() -> Unit\n  Int64 a, Float64 b\nend\n"},
      // Grouped parameter shorthand is forbidden.
      {"grouped-parameters",
       "function f(Int64 a, b) -> Int64\n  a\nend\n"},
      // Compound assignment is a statement, never an expression.
      {"compound-expression",
       "function main() -> Unit\n  Int64 x = 10\n  Int64 y = (x += 1)\nend\n"},
      {"compound-call-argument",
       "function main() -> Unit\n  Int64 x = 10\n  println(x += 1)\nend\n"},
      // Postfix increment is a statement, never an expression.
      {"increment-expression",
       "function main() -> Unit\n  Int64 i = 0\n  Int64 x = i++\nend\n"},
      // Chained increment and prefix forms are CLOSED.
      {"chain",
       "function main() -> Unit\n  Int64 i = 0\n  i++++\nend\n"},
      {"prefix-inc",
       "function main() -> Unit\n  Int64 i = 0\n  ++i\nend\n"},
      {"prefix-dec",
       "function main() -> Unit\n  Int64 i = 0\n  --i\nend\n"},
      {"mixed-chain",
       "function main() -> Unit\n  Int64 i = 0\n  ++i++\nend\n"},
  };
  for (const auto &test : cases) {
    const auto analysis = analyze(test.source);
    if (!expect(analysis.unitStatus() == CompilationUnitCheckStatus::Invalid,
                std::source_location::current()))
      std::cerr << "negative case '" << test.name << "' was not Invalid\n";
  }
  return true;
}

// ---------------------------------------------------------------------
// MUT-C1: Int64 /= is language-valid but the Reference Engine reports
// NotExecutable (the frozen capability matrix is inherited, never
// upgraded).
// ---------------------------------------------------------------------

bool mutC1() {
  constexpr std::string_view source = R"duj(function half_ints(Int64 a, Int64 b) -> Int64
    a /= b
    a
end

function main() -> Unit
    discard half_ints(10, 2)
end
)duj";
  const auto analysis = analyze(source);
  expect(analysis.unitStatus() == CompilationUnitCheckStatus::Valid);
  const auto preparation = prepareReferenceProgram(analysis);
  const auto halfInts = findSymbol(analysis, "half_ints");
  expect(halfInts.has_value());
  if (halfInts.has_value())
    expect(!preparation.isSupported(*halfInts));
  const ReferenceEngineCapabilityAuthority capability{preparation};
  const auto readiness = analyzeProgramExecutionReadiness(
      analysis, SourceEntrySelectionRequest::defaultRootMain(), capability);
  expect(!readiness.ready());
  bool mentionsDivision = false;
  for (const auto &diagnostic : readiness.diagnostics)
    mentionsDivision = mentionsDivision ||
                       diagnostic.message.find("Int64 division") !=
                           std::string::npos;
  expect(mentionsDivision);
  return true;
}

// ---------------------------------------------------------------------
// MUT-C2: an UNREACHABLE Int64 /= does not block an otherwise supported
// Unit entry (reachability remains Step 238's authority).
// ---------------------------------------------------------------------

bool mutC2() {
  constexpr std::string_view source = R"duj(function half_ints(Int64 a, Int64 b) -> Int64
    a /= b
    a
end

function main() -> Unit
    ()
end
)duj";
  const auto analysis = analyze(source);
  expect(analysis.unitStatus() == CompilationUnitCheckStatus::Valid);
  const auto preparation = prepareReferenceProgram(analysis);
  const ReferenceEngineCapabilityAuthority capability{preparation};
  const auto readiness = analyzeProgramExecutionReadiness(
      analysis, SourceEntrySelectionRequest::defaultRootMain(), capability);
  expect(readiness.ready());
  if (readiness.ready())
    expect(executeReferenceProgram(preparation, *readiness.certificate)
               .isNormal());
  return true;
}

} // namespace

int main() {
  mut1();
  mut2();
  mut3();
  mut4();
  mut5();
  mut6();
  mut7();
  mutNegatives();
  mutC1();
  mutC2();
  if (failureCount != 0) {
    std::cerr << "MUTATION_SUGAR_SEMANTICS_FAIL failures=" << failureCount
              << "\n";
    return 1;
  }
  std::cout << "MUTATION_SUGAR_SEMANTICS_PASS assertions=" << assertionCount
            << "\n";
  return 0;
}
