// DualJ 0.0.1 Reference Executor regenerated coverage suite.
//
// This file is specification-driven.  It intentionally does not preserve the
// layout, function names, or assertion numbering of the damaged historical
// test.  Every source program uses the frozen required-result spelling:
// `function name(Type parameter) -> Result`.
//
// COVERAGE MANIFEST
//   numericExecution
//     Int64 executable arithmetic and wrapping; Float64 arithmetic/IEEE
//     comparison; Int64 comparison; Bool ==/!=; payload and support facts.
//   callArgumentsAreLeftToRight
//     Observable host output proves call arguments execute left-to-right.
//   eagerBinaryOperandsAreLeftToRight
//     Pure operands prove binary results without observing/fixing operand
//     evaluation order.  No trace-order assertion is made for binary nodes.
//   stringOwnershipAndInvalidOperators
//     UTF-8 String output, borrow, Consume SAME-V evidence, cleanup, and the
//     SourceInvalid (not NotExec) status of every String binary family.
//   moveSelfAssignmentPreservesCarrier
//     Direct Move self-assignment is a transactional SAME-V transfer: no
//     premature cleanup/Consume, payload survives, and scope exit cleans once.
//   parameterRebindingRetiresBorrowExactlyOnce
//     Assign-to-parameter and compound-assign-to-parameter (gcd-shaped while
//     loop) rebind a CallerRetains borrowed slot: the borrow ends, the
//     caller's value survives, and the replacement is retired exactly once.
//   unitDiscardTailAndControl
//     Unit, empty/bare return, typed reinitialization, discard expression and
//     tail/non-tail/nested-branch discard blocks, explicit results, and
//     if/while/break/continue/loop locals.
//   structConstructionAndProjection
//     Construction, field order, nested projection, validated Struct calls,
//     Copy result freshness, and consuming-boundary identity evidence.
//   capabilityAndValiditySeparation
//     Int64 division and nominal comparison Valid/NotExec, reachable versus
//     unreachable unsupported callables, for iteration, external binding,
//     and unsupported runtime-type reasons.
//   faultProvenanceAndApiMisuse
//     Cross-analysis provenance, arity/type/unknown-symbol misuse, and
//     compile-time non-forgeability of readiness certificates (N1.5.1:
//     the certificate is a closed value type, so the historical forged-
//     certificate EngineFault case is no longer expressible).
//   budgetOutcomes
//     ResourceExhaustion, HostCancellation, and unbounded normal completion.
//   deterministicExecution
//     Re-execution value and complete trace tuple equality.
//   readinessEntryAndNestedCallable
//     Root entry readiness/Normal and capture-free nested callable execution.
//   main manifest guard
//     The suite cannot pass with fewer than 207 audited assertions.

#include "DualJ/Runtime/ReferenceExecutor.h"
#include "DualJ/Runtime/ReferenceExecutionContext.h"
#include "DualJ/Runtime/RuntimeOutputSink.h"
#include "DualJ/Source/StandardHostCallables.h"

#include <cmath>
#include <cstdint>
#include <iostream>
#include <limits>
#include <optional>
#include <source_location>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <vector>

using namespace dualj::runtime;
using namespace dualj::semantics;
using namespace dualj::source;

namespace {

std::size_t assertionCount = 0;
std::size_t failureCount = 0;

bool expect(
    bool condition,
    std::source_location location = std::source_location::current()) {
  ++assertionCount;
  if (!condition) {
    ++failureCount;
    std::cerr << "failed regenerated reference-execution assertion at "
              << location.line() << '\n';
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

class Int64Iteration final : public SourceIterationAuthority {
public:
  [[nodiscard]] SourceIterationResolution
  resolve(const SourceIterationQuery &query) const override {
    if (query.iterableType ==
        FunctionResultValueType::mvm(BuiltinTypeKind::Int64))
      return SourceIterationResolution::knownFreshOwnedElement(
          FunctionResultValueType::mvm(BuiltinTypeKind::Float64));
    return SourceIterationResolution::unknown();
  }
};

AllowDiscard allowDiscard;
UnknownIteration unknownIteration;
Int64Iteration int64Iteration;

[[nodiscard]] SourceProgramSemanticAnalysis
analyze(std::string_view source,
        const SourceIterationAuthority &iteration = unknownIteration) {
  const SourceSemanticAuthorities authorities{{}, allowDiscard, iteration,
                                               {}};
  return analyzeDualJSourceProgramSemantics(source, authorities);
}

[[nodiscard]] SourceProgramSemanticAnalysis analyzeWithLegacyCallables(
    std::string_view source, std::vector<SourceKnownCallable> callables) {
  const SourceSemanticAuthorities authorities{
      std::move(callables), allowDiscard, unknownIteration, {}};
  return analyzeDualJSourceProgramSemantics(source, authorities);
}

[[nodiscard]] std::optional<CallableSymbolId>
symbol(const SourceProgramSemanticAnalysis &program, std::string_view name,
       bool rootOnly = true) {
  for (const auto &declaration : program.analysis().program.lexical.declarations) {
    if (declaration.kind != SourceLexicalDeclarationKind::FunctionSymbol ||
        declaration.name != name || !declaration.symbol)
      continue;
    const auto *scope =
        program.analysis().program.lexical.findScope(declaration.scope);
    if (scope == nullptr)
      continue;
    if (rootOnly && scope->kind != SourceLexicalScopeKind::ProgramRoot)
      continue;
    if (!rootOnly && scope->kind == SourceLexicalScopeKind::ProgramRoot)
      continue;
    return declaration.symbol;
  }
  return std::nullopt;
}

[[nodiscard]] ReferenceInvocationResult
invoke(const ReferenceProgramPreparation &preparation,
       CallableSymbolId callable,
       std::initializer_list<ReferenceValidatedArgument> arguments = {},
       const ReferenceExecutionControls &controls = {}) {
  auto verified = controls;
  verified.rootAccountingEnabled = true;
  return invokeValidatedCallable(preparation, callable, arguments, verified);
}

[[nodiscard]] std::optional<std::int64_t>
intResult(const ReferenceProgramPreparation &preparation,
          CallableSymbolId callable,
          std::initializer_list<std::int64_t> arguments = {}) {
  std::vector<ReferenceValidatedArgument> values;
  for (const auto argument : arguments)
    values.push_back(ReferenceValidatedArgument::int64(argument));
  ReferenceExecutionControls controls;
  controls.rootAccountingEnabled = true;
  const auto result =
      invokeValidatedCallable(preparation, callable, values, controls);
  if (!result.isNormal() || !result.value ||
      result.value->kind != ReferenceValidatedArgument::Kind::Int64)
    return std::nullopt;
  return result.value->int64Value;
}

class CapturedSink final : public RuntimeOutputSink {
public:
  // Gate B.1: the ONE output primitive. println_int is gone; all output
  // (Int64 included) arrives as presented text.
  void writeUtf8(std::string_view bytes) override {
    output.append(bytes.data(), bytes.size());
  }
  std::string output;
};

struct HostedRun {
  SourceProgramSemanticAnalysis analysis;
  ReferenceProgramPreparation preparation;
  SourceProgramExecutionReadiness readiness;
  ReferenceExecutionResult execution;
  std::string output;
};

[[nodiscard]] HostedRun runHosted(std::string_view source) {
  const auto declarations = standardHostCallableDeclarations();
  const SourceSemanticAuthorities authorities{{}, allowDiscard,
                                               unknownIteration,
                                               declarations};
  auto analysis = analyzeDualJSourceProgramSemantics(source, authorities);
  CapturedSink sink;
  auto preparation = prepareReferenceProgram(analysis, {}, &sink);
  const ReferenceEngineCapabilityAuthority capability{preparation};
  auto readiness = analyzeProgramExecutionReadiness(
      analysis, SourceEntrySelectionRequest::defaultRootMain(), capability);
  ReferenceExecutionControls controls;
  controls.maxSteps = 100000;
  controls.traceEnabled = true;
  controls.rootAccountingEnabled = true;
  auto execution = readiness.ready()
                       ? executeReferenceProgram(preparation,
                                                 *readiness.certificate,
                                                 controls)
                       : ReferenceExecutionResult{};
  return HostedRun{std::move(analysis), std::move(preparation),
                   std::move(readiness), std::move(execution),
                   std::move(sink.output)};
}

bool numericExecution() {
  constexpr std::string_view source = R"duj(
function iadd(Int64 a, Int64 b) -> Int64
    a + b
end
function isub(Int64 a, Int64 b) -> Int64
    a - b
end
function imul(Int64 a, Int64 b) -> Int64
    a * b
end
function ilt(Int64 a, Int64 b) -> Bool
    a < b
end
function ile(Int64 a, Int64 b) -> Bool
    a <= b
end
function ieq(Int64 a, Int64 b) -> Bool
    a == b
end
function ine(Int64 a, Int64 b) -> Bool
    a != b
end
function fadd(Float64 a, Float64 b) -> Float64
    a + b
end
function fsub(Float64 a, Float64 b) -> Float64
    a - b
end
function fmul(Float64 a, Float64 b) -> Float64
    a * b
end
function fdiv(Float64 a, Float64 b) -> Float64
    a / b
end
function flt(Float64 a, Float64 b) -> Bool
    a < b
end
function fle(Float64 a, Float64 b) -> Bool
    a <= b
end
function feq(Float64 a, Float64 b) -> Bool
    a == b
end
function fne(Float64 a, Float64 b) -> Bool
    a != b
end
function beq(Bool a, Bool b) -> Bool
    a == b
end
function bne(Bool a, Bool b) -> Bool
    a != b
end
function nan_eq() -> Bool
    value = 0.0 / 0.0
    value == value
end
function igt(Int64 a, Int64 b) -> Bool
    a > b
end
function ige(Int64 a, Int64 b) -> Bool
    a >= b
end
function fgt(Float64 a, Float64 b) -> Bool
    a > b
end
function fge(Float64 a, Float64 b) -> Bool
    a >= b
end
function ineg(Int64 value) -> Int64
    -value
end
function fneg(Float64 value) -> Float64
    -value
end
function scientific() -> Float64
    1E2 + 2.5e-1
end
function separatedInt() -> Int64
    1_000
end
function separatedFloat() -> Float64
    0.000_001
end
function minimum() -> Int64
    -9_223_372_036_854_775_808
end
function tiny() -> Float64
    1.0e-1_000
end
function huge() -> Float64
    1e10_000
end
function choose(Int64 value) -> Int64
    if value < 0
        -1
    elseif value == 0
        0
    elseif value > 10
        10
    else
        1
    end
end
function main() -> Unit
end
)duj";
  const auto analysis = analyze(source);
  expect(analysis.unitStatus() == CompilationUnitCheckStatus::Valid);
  expect(analysis.parsed() && analysis.parsed()->complete());
  const auto preparation = prepareReferenceProgram(analysis);

  constexpr std::string_view names[]{
      "iadd", "isub", "imul", "ilt", "ile", "ieq", "ine",
      "fadd", "fsub", "fmul", "fdiv", "flt", "fle", "feq",
      "fne",  "beq",  "bne",  "nan_eq", "igt", "ige", "fgt",
      "fge", "ineg", "fneg", "scientific", "separatedInt",
      "separatedFloat", "minimum", "tiny", "huge", "choose", "main"};
  std::vector<CallableSymbolId> ids;
  for (const auto name : names) {
    const auto found = symbol(analysis, name);
    expect(found.has_value());
    if (found) {
      expect(preparation.isSupported(*found));
      expect(preparation.findUnsupported(*found) == nullptr);
      ids.push_back(*found);
    }
  }
  if (ids.size() != std::size(names))
    return false;

  expect(intResult(preparation, ids[0], {20, 22}) == 42);
  expect(intResult(preparation, ids[1], {20, 22}) == -2);
  expect(intResult(preparation, ids[2], {6, 7}) == 42);
  expect(intResult(preparation, ids[0],
                   {std::numeric_limits<std::int64_t>::max(), 1}) ==
         std::numeric_limits<std::int64_t>::min());
  expect(intResult(preparation, ids[1],
                   {std::numeric_limits<std::int64_t>::min(), 1}) ==
         std::numeric_limits<std::int64_t>::max());
  expect(intResult(preparation, ids[2],
                   {std::numeric_limits<std::int64_t>::min(), -1}) ==
         std::numeric_limits<std::int64_t>::min());

  const auto boolInt = [&](std::size_t index, std::int64_t a,
                           std::int64_t b) {
    return invoke(preparation, ids[index],
                  {ReferenceValidatedArgument::int64(a),
                   ReferenceValidatedArgument::int64(b)});
  };
  auto result = boolInt(3, -1, 2);
  expect(result.isNormal());
  expect(result.value &&
         result.value->kind == ReferenceValidatedArgument::Kind::Bool);
  expect(result.value && result.value->boolValue);
  result = boolInt(4, 2, 2);
  expect(result.isNormal() && result.value && result.value->boolValue);
  result = boolInt(5, 2, 2);
  expect(result.isNormal() && result.value && result.value->boolValue);
  result = boolInt(6, 2, 3);
  expect(result.isNormal() && result.value && result.value->boolValue);

  const auto floatCall = [&](std::size_t index, double a, double b) {
    return invoke(preparation, ids[index],
                  {ReferenceValidatedArgument::float64(a),
                   ReferenceValidatedArgument::float64(b)});
  };
  result = floatCall(7, 1.5, 2.25);
  expect(result.isNormal() && result.value &&
         result.value->kind == ReferenceValidatedArgument::Kind::Float64);
  expect(result.value && result.value->float64Value == 3.75);
  result = floatCall(8, 5.5, 2.0);
  expect(result.isNormal() && result.value &&
         result.value->float64Value == 3.5);
  result = floatCall(9, 1.5, 4.0);
  expect(result.isNormal() && result.value &&
         result.value->float64Value == 6.0);
  result = floatCall(10, 7.0, 2.0);
  expect(result.isNormal() && result.value &&
         result.value->float64Value == 3.5);
  result = floatCall(10, 0.0, 0.0);
  expect(result.isNormal() && result.value &&
         std::isnan(result.value->float64Value));
  for (const auto &[index, a, b, expected] :
       std::vector<std::tuple<std::size_t, double, double, bool>>{
           {11, 1.0, 2.0, true}, {12, 2.0, 2.0, true},
           {13, 2.0, 2.0, true}, {14, 2.0, 3.0, true}}) {
    result = floatCall(index, a, b);
    expect(result.isNormal());
    expect(result.value &&
           result.value->kind == ReferenceValidatedArgument::Kind::Bool);
    expect(result.value && result.value->boolValue == expected);
  }
  result = invoke(preparation, ids[15],
                  {ReferenceValidatedArgument::boolean(true),
                   ReferenceValidatedArgument::boolean(true)});
  expect(result.isNormal() && result.value && result.value->boolValue);
  result = invoke(preparation, ids[15],
                  {ReferenceValidatedArgument::boolean(true),
                   ReferenceValidatedArgument::boolean(false)});
  expect(result.isNormal() && result.value && !result.value->boolValue);
  result = invoke(preparation, ids[16],
                  {ReferenceValidatedArgument::boolean(true),
                   ReferenceValidatedArgument::boolean(false)});
  expect(result.isNormal() && result.value && result.value->boolValue);
  result = invoke(preparation, ids[17]);
  expect(result.isNormal() && result.value && !result.value->boolValue);

  result = boolInt(18, 3, 2);
  expect(result.isNormal() && result.value && result.value->boolValue);
  result = boolInt(19, 3, 3);
  expect(result.isNormal() && result.value && result.value->boolValue);
  result = floatCall(20, 3.0, 2.0);
  expect(result.isNormal() && result.value && result.value->boolValue);
  result = floatCall(21, 3.0, 3.0);
  expect(result.isNormal() && result.value && result.value->boolValue);
  result = floatCall(21, std::numeric_limits<double>::quiet_NaN(), 1.0);
  expect(result.isNormal() && result.value && !result.value->boolValue);

  expect(intResult(preparation, ids[22],
                   {std::numeric_limits<std::int64_t>::min()}) ==
         std::numeric_limits<std::int64_t>::min());
  expect(intResult(preparation, ids[25]) == 1000);
  expect(intResult(preparation, ids[27]) ==
         std::numeric_limits<std::int64_t>::min());

  const auto unaryFloat = [&](double value) {
    return invoke(preparation, ids[23],
                  {ReferenceValidatedArgument::float64(value)});
  };
  result = unaryFloat(0.0);
  expect(result.isNormal() && result.value &&
         result.value->float64Value == 0.0 &&
         std::signbit(result.value->float64Value));
  result = unaryFloat(-0.0);
  expect(result.isNormal() && result.value &&
         result.value->float64Value == 0.0 &&
         !std::signbit(result.value->float64Value));
  result = unaryFloat(std::numeric_limits<double>::infinity());
  expect(result.isNormal() && result.value &&
         std::isinf(result.value->float64Value) &&
         std::signbit(result.value->float64Value));
  const auto quietNaN = std::numeric_limits<double>::quiet_NaN();
  result = unaryFloat(quietNaN);
  expect(result.isNormal() && result.value &&
         std::isnan(result.value->float64Value) &&
         std::signbit(result.value->float64Value) != std::signbit(quietNaN));

  const auto noArgumentFloat = [&](std::size_t index) {
    return invoke(preparation, ids[index]);
  };
  result = noArgumentFloat(24);
  expect(result.isNormal() && result.value &&
         result.value->float64Value == 100.25);
  result = noArgumentFloat(26);
  expect(result.isNormal() && result.value &&
         result.value->float64Value == 0.000001);
  result = noArgumentFloat(28);
  expect(result.isNormal() && result.value &&
         result.value->float64Value == 0.0 &&
         !std::signbit(result.value->float64Value));
  result = noArgumentFloat(29);
  expect(result.isNormal() && result.value &&
         std::isinf(result.value->float64Value) &&
         !std::signbit(result.value->float64Value));
  expect(intResult(preparation, ids[30], {-1}) == -1);
  expect(intResult(preparation, ids[30], {0}) == 0);
  expect(intResult(preparation, ids[30], {5}) == 1);
  expect(intResult(preparation, ids[30], {11}) == 10);

  for (const auto type : {"Float32", "Rational", "Irrational"}) {
    const std::string invalid = "function bad(" + std::string(type) +
                                " value) -> " + type +
                                "\n    -value\nend\n";
    const auto rejected = analyze(invalid);
    expect(rejected.unitStatus() == CompilationUnitCheckStatus::Invalid);
    expect(rejected.parsed() && rejected.parsed()->complete());
  }
  for (const auto spelling : {"1e", "1e+", "1e_5", "1._0"}) {
    const std::string invalid =
        "function bad() -> Float64\n    " + std::string(spelling) +
        "\nend\n";
    const auto rejected = analyze(invalid);
    expect(rejected.unitStatus() == CompilationUnitCheckStatus::Invalid);
    expect(rejected.parsed() && !rejected.parsed()->complete());
  }
  return true;
}

bool callArgumentsAreLeftToRight() {
  constexpr std::string_view source = R"duj(
function emit(Int64 value) -> Int64
    println(value)
    value
end
function combine(Int64 first, Int64 second) -> Int64
    first * 10 + second
end
function main() -> Unit
    discard combine(emit(1), emit(2))
end
)duj";
  const auto run = runHosted(source);
  expect(run.analysis.unitStatus() == CompilationUnitCheckStatus::Valid);
  expect(run.analysis.parsed() && run.analysis.parsed()->complete());
  expect(run.readiness.ready());
  expect(run.execution.isNormal());
  expect(run.execution.outcome.kind == ReferenceExecutionOutcomeKind::Normal);
  expect(run.output == "1\n2\n");
  const auto emit = symbol(run.analysis, "emit");
  const auto combine = symbol(run.analysis, "combine");
  const auto main = symbol(run.analysis, "main");
  expect(emit && combine && main);
  if (emit && combine && main) {
    expect(run.preparation.isSupported(*emit));
    expect(run.preparation.isSupported(*combine));
    expect(run.preparation.isSupported(*main));
    expect(intResult(run.preparation, *combine, {4, 2}) == 42);
  }
  std::size_t callEnters = 0;
  std::size_t callExits = 0;
  for (const auto &event : run.execution.trace) {
    callEnters += event.kind == ReferenceTraceEventKind::CallEnter;
    callExits += event.kind == ReferenceTraceEventKind::CallExit;
  }
  // main + combine + the two observable emit calls.
  expect(callEnters >= 4);
  expect(callEnters == callExits);
  return true;
}

bool eagerBinaryOperandsAreLeftToRight() {
  // EO-0: eager binary leaves evaluate left-to-right according to the parsed
  // tree.  Each visible host effect occurs once before its enclosing operator.
  constexpr std::string_view source = R"duj(
function emit(Int64 value) -> Int64
    println(value)
    value
end
function ordered() -> Int64
    emit(1) + emit(2) * emit(3)
end
function main() -> Unit
    discard ordered()
end
)duj";
  const auto run = runHosted(source);
  expect(run.analysis.unitStatus() == CompilationUnitCheckStatus::Valid);
  expect(run.readiness.ready());
  expect(run.execution.isNormal());
  expect(run.output == "1\n2\n3\n");
  const auto ordered = symbol(run.analysis, "ordered");
  expect(ordered.has_value());
  if (ordered)
    expect(run.preparation.isSupported(*ordered));
  return true;
}

bool stringOwnershipAndInvalidOperators() {
  constexpr std::string_view source = R"duj(
function identity(consuming String text) -> String
    text
end
function main() -> Unit
    message = "hello"
    println(message)
    message = identity(consuming message)
    println(message)
end
)duj";
  const auto run = runHosted(source);
  expect(run.analysis.unitStatus() == CompilationUnitCheckStatus::Valid);
  expect(run.analysis.parsed() && run.analysis.parsed()->complete());
  expect(run.readiness.ready());
  expect(run.execution.isNormal());
  expect(run.output == "hello\nhello\n");
  const auto identity = symbol(run.analysis, "identity");
  const auto main = symbol(run.analysis, "main");
  expect(identity && main);
  if (identity && main) {
    expect(run.preparation.isSupported(*identity));
    expect(run.preparation.isSupported(*main));
    const auto *callable = run.preparation.findCallable(*identity);
    expect(callable != nullptr);
    if (callable != nullptr) {
      expect(callable->parameters.size() == 1);
      expect(callable->parameters[0].ownership ==
             BoundaryOwnership::OwnershipTransferred);
      expect(callable->sameValueParameter.has_value() &&
             *callable->sameValueParameter == 0);
      expect(callable->resultTransfer &&
             *callable->resultTransfer == FunctionResultTransferMode::Move);
    }
  }

  std::uint64_t consumed = 0;
  bool stagedSame = false;
  std::size_t cleanupCount = 0;
  for (const auto &event : run.execution.trace) {
    if (event.kind == ReferenceTraceEventKind::Consume && consumed == 0)
      consumed = event.value;
    if (event.kind == ReferenceTraceEventKind::ResultStage &&
        consumed != 0 && event.value == consumed)
      stagedSame = true;
    if (event.kind == ReferenceTraceEventKind::Cleanup)
      ++cleanupCount;
  }
  expect(consumed != 0);
  expect(stagedSame);
  expect(cleanupCount >= 1);

  constexpr std::string_view operators[]{"+", "-", "*",  "/", "<",
                                          "<=", ">", ">=", "==", "!="};
  for (const auto operation : operators) {
    const std::string invalid =
        "function bad(String a, String b) -> Bool\n    a " +
        std::string(operation) + " b\nend\n";
    const auto rejected = analyze(invalid);
    expect(rejected.unitStatus() == CompilationUnitCheckStatus::Invalid);
    expect(rejected.parsed() && rejected.parsed()->complete());
    std::size_t diagnosticCount =
        rejected.analysis().program.programDiagnostics.size();
    for (const auto &function : rejected.analysis().program.functions)
      diagnosticCount += function.diagnostics.size();
    expect(diagnosticCount != 0);
  }
  return true;
}

bool moveSelfAssignmentPreservesCarrier() {
  constexpr std::string_view source = R"duj(
function main() -> Unit
    String text = "self"
    text = text
    println(text)
end
)duj";
  const auto run = runHosted(source);
  expect(run.analysis.unitStatus() == CompilationUnitCheckStatus::Valid);
  expect(run.readiness.ready());
  expect(run.execution.isNormal());
  expect(run.output == "self\n");

  std::uint64_t textValue = 0;
  std::size_t establishments = 0;
  std::size_t consumes = 0;
  std::size_t cleanups = 0;
  for (const auto &event : run.execution.trace) {
    if (event.kind == ReferenceTraceEventKind::BindingEstablished &&
        textValue == 0)
      textValue = event.value;
    if (textValue == 0 || event.value != textValue)
      continue;
    if (event.kind == ReferenceTraceEventKind::BindingEstablished)
      ++establishments;
    if (event.kind == ReferenceTraceEventKind::Consume)
      ++consumes;
    if (event.kind == ReferenceTraceEventKind::Cleanup)
      ++cleanups;
  }
  expect(textValue != 0);
  expect(establishments == 2);
  expect(consumes == 0);
  expect(cleanups == 1);
  return true;
}

bool parameterRebindingRetiresBorrowExactlyOnce() {
  // Rebinding a CallerRetains (borrowed) parameter: the overwrite ends the
  // BorrowedSlot pin instead of retiring the caller-owned value (RM-R2
  // wrong-carrier fault), and the fresh replacement is owned by the callee
  // slot and retired exactly once at frame exit.
  constexpr std::string_view source = R"duj(
function rebind(Int64 a) -> Int64
    a = 5
    a
end
function gcd(Int64 a, Int64 b) -> Int64
    while a != b
        if a < b
            b -= a
        else
            a -= b
        end
    end
    a
end
function main() -> Unit
    Int64 x = 41
    println(rebind(x))
    println(x)
    println(gcd(48, 18))
end
)duj";
  const auto run = runHosted(source);
  expect(run.analysis.unitStatus() == CompilationUnitCheckStatus::Valid);
  expect(run.readiness.ready());
  expect(run.execution.isNormal());
  expect(run.execution.outcome.kind == ReferenceExecutionOutcomeKind::Normal);
  // The caller's borrowed argument is untouched by the callee's rebinding.
  expect(run.output == "5\n41\n6\n");
  const auto gcdSymbol = symbol(run.analysis, "gcd");
  expect(gcdSymbol.has_value());
  if (gcdSymbol) {
    expect(run.preparation.isSupported(*gcdSymbol));
    expect(intResult(run.preparation, *gcdSymbol, {48, 18}) == 6);
    expect(intResult(run.preparation, *gcdSymbol, {17, 5}) == 1);
  }
  return true;
}

bool unitDiscardTailAndControl() {
  constexpr std::string_view source = R"duj(
function unitLiteral() -> Unit
    ()
end
function bareReturn() -> Unit
    return
end
function empty() -> Unit
end
function reinitialized() -> Int64
    Int64 value
    value = 42
    value
end
function tail() -> Int64
    42
end
function explicitResult(Bool zero) -> Int64
    if zero
        return 0
    else
        42
    end
end
function discardExpression() -> Unit
    discard 1 + 1
end
function discardBlock() -> Unit
    discard
        2 + 2
    end
end
function nonTailDiscardBlock() -> Int64
    Int64 value = 0
    discard
        3 + 3
    end
    value = 7
    value
end
function branchDiscardBlock(Bool flag) -> Int64
    Int64 value = 0
    if flag
        discard
            4 + 4
        end
        value = 7
    else
        value = 3
    end
    value
end
function loopLocal() -> Int64
    sum = 0
    i = 0
    while i < 8
        i = i + 1
        Int64 local = i
        if i == 3
            continue
        end
        if i == 7
            break
        end
        sum = sum + local
    end
    sum
end
function main() -> Unit
    unitLiteral()
    bareReturn()
    empty()
    discard reinitialized()
    discard tail()
    discard explicitResult(false)
    discardExpression()
    discardBlock()
    discard nonTailDiscardBlock()
    discard branchDiscardBlock(true)
    discard loopLocal()
end
)duj";
  const auto analysis = analyze(source);
  expect(analysis.unitStatus() == CompilationUnitCheckStatus::Valid);
  expect(analysis.parsed() && analysis.parsed()->complete());
  const auto preparation = prepareReferenceProgram(analysis);
  constexpr std::string_view names[]{
      "unitLiteral", "bareReturn", "empty", "reinitialized", "tail",
      "explicitResult", "discardExpression", "discardBlock",
      "nonTailDiscardBlock", "branchDiscardBlock", "loopLocal", "main"};
  std::vector<CallableSymbolId> ids;
  for (const auto name : names) {
    const auto found = symbol(analysis, name);
    expect(found.has_value());
    if (found) {
      expect(preparation.isSupported(*found));
      ids.push_back(*found);
    }
  }
  if (ids.size() != std::size(names))
    return false;
  for (std::size_t i = 0; i < 3; ++i) {
    const auto result = invoke(preparation, ids[i]);
    expect(result.isNormal());
    expect(result.value &&
           result.value->kind == ReferenceValidatedArgument::Kind::Unit);
  }
  expect(intResult(preparation, ids[3]) == 42);
  expect(intResult(preparation, ids[4]) == 42);
  auto result = invoke(preparation, ids[5],
                       {ReferenceValidatedArgument::boolean(true)});
  expect(result.isNormal() && result.value && result.value->int64Value == 0);
  result = invoke(preparation, ids[5],
                  {ReferenceValidatedArgument::boolean(false)});
  expect(result.isNormal() && result.value && result.value->int64Value == 42);
  // CERT-M: the expression form and tail block both complete normally as
  // Unit; the tail block's inner value cannot leak as the outward result.
  for (std::size_t i = 6; i <= 7; ++i) {
    result = invoke(preparation, ids[i]);
    expect(result.isNormal());
    expect(result.value &&
           result.value->kind == ReferenceValidatedArgument::Kind::Unit);
  }
  // The non-tail block must continue into the assignment and tail expression;
  // Normal/Unit alone would not prove that the following statement executed.
  result = invoke(preparation, ids[8]);
  expect(result.isNormal());
  expect(result.value &&
         result.value->kind == ReferenceValidatedArgument::Kind::Int64);
  expect(result.value && result.value->int64Value == 7);
  // Taken and untaken paths have distinct observable values.  The true path
  // proves continuation after the nested discard block; the false path proves
  // that the taken branch was not executed.
  for (const bool flag : {true, false}) {
    result = invoke(preparation, ids[9],
                    {ReferenceValidatedArgument::boolean(flag)});
    expect(result.isNormal());
    expect(result.value &&
           result.value->kind == ReferenceValidatedArgument::Kind::Int64);
    expect(result.value && result.value->int64Value == (flag ? 7 : 3));
  }
  // 1+2+4+5+6: iteration 3 continues, iteration 7 breaks.
  expect(intResult(preparation, ids[10]) == 18);
  const ReferenceEngineCapabilityAuthority capability{preparation};
  const auto readiness = analyzeProgramExecutionReadiness(
      analysis, SourceEntrySelectionRequest::defaultRootMain(), capability);
  expect(readiness.ready());
  if (readiness.ready()) {
    const auto execution =
        executeReferenceProgram(preparation, *readiness.certificate);
    expect(execution.isNormal());
    expect(execution.outcome.kind == ReferenceExecutionOutcomeKind::Normal);
  }
  return true;
}

bool structConstructionAndProjection() {
  constexpr std::string_view source = R"duj(
struct Inner
    Int64 value
end
struct Outer
    Inner inner
    Int64 extra
end
function total(Outer item) -> Int64
    item.inner.value + item.extra
end
function copyThrough(consuming Outer item) -> Outer
    item
end
function build() -> Outer
    output = Outer(inner=Inner(value=20), extra=22)
    output = copyThrough(consuming output)
    output
end
function selfCopy() -> Int64
    value = Outer(inner=Inner(value=20), extra=22)
    value = value
    total(value)
end
function main() -> Unit
    value = build()
    discard total(value)
end
)duj";
  const auto analysis = analyze(source);
  expect(analysis.unitStatus() == CompilationUnitCheckStatus::Valid);
  expect(analysis.parsed() && analysis.parsed()->complete());
  expect(analysis.analysis().typeContext != nullptr);
  const auto preparation = prepareReferenceProgram(analysis);
  expect(preparation.structs().size() == 2);
  if (preparation.structs().size() == 2) {
    expect(preparation.structs()[0].name == "Inner");
    expect(preparation.structs()[0].fields.size() == 1);
    expect(preparation.structs()[0].fields[0].name == "value");
    expect(preparation.structs()[0].fields[0].slot == 0);
    expect(preparation.structs()[1].name == "Outer");
    expect(preparation.structs()[1].fields.size() == 2);
    expect(preparation.structs()[1].fields[0].name == "inner");
    expect(preparation.structs()[1].fields[0].slot == 0);
    expect(preparation.structs()[1].fields[1].name == "extra");
    expect(preparation.structs()[1].fields[1].slot == 1);
  }
  const auto total = symbol(analysis, "total");
  const auto copyThrough = symbol(analysis, "copyThrough");
  const auto build = symbol(analysis, "build");
  const auto selfCopy = symbol(analysis, "selfCopy");
  const auto main = symbol(analysis, "main");
  expect(total && copyThrough && build && selfCopy && main);
  if (!(total && copyThrough && build && selfCopy && main))
    return false;
  expect(preparation.isSupported(*total));
  expect(preparation.isSupported(*copyThrough));
  expect(preparation.isSupported(*build));
  expect(preparation.isSupported(*selfCopy));
  expect(preparation.isSupported(*main));

  const auto inner = ReferenceValidatedArgument::structure(
      {ReferenceValidatedArgument::int64(20)});
  const auto outer = ReferenceValidatedArgument::structure(
      {inner, ReferenceValidatedArgument::int64(22)});
  auto result = invoke(preparation, *total, {outer});
  expect(result.isNormal());
  expect(result.value &&
         result.value->kind == ReferenceValidatedArgument::Kind::Int64);
  expect(result.value && result.value->int64Value == 42);
  result = invoke(preparation, *copyThrough, {outer});
  expect(result.isNormal());
  expect(result.value &&
         result.value->kind == ReferenceValidatedArgument::Kind::Struct);
  if (result.value) {
    expect(result.value->fields.size() == 2);
    expect(result.value->fields[0].kind ==
           ReferenceValidatedArgument::Kind::Struct);
    expect(result.value->fields[0].fields.size() == 1);
    expect(result.value->fields[0].fields[0].int64Value == 20);
    expect(result.value->fields[1].int64Value == 22);
  }

  const auto *record = analysis.findFormationRecord(*copyThrough);
  expect(record && record->contract);
  if (record && record->contract) {
    expect(record->contract->result().ownership == ResultOwnership::Owned);
    expect(record->contract->result().relation.kind() ==
           ResultRelation::Kind::SemanticallyIndependent);
    expect(record->contract->resultTransfer() &&
           *record->contract->resultTransfer() ==
               FunctionResultTransferMode::Copy);
  }

  ReferenceExecutionControls controls;
  controls.traceEnabled = true;
  result = invoke(preparation, *build, {}, controls);
  expect(result.isNormal());
  expect(result.value &&
         result.value->kind == ReferenceValidatedArgument::Kind::Struct);
  std::uint64_t firstBuilt = 0;
  std::uint64_t copied = 0;
  bool consumed = false;
  bool staged = false;
  for (const auto &event : result.trace) {
    if (event.kind == ReferenceTraceEventKind::BindingEstablished &&
        firstBuilt == 0)
      firstBuilt = event.value;
    if (event.kind == ReferenceTraceEventKind::Consume &&
        event.value == firstBuilt)
      consumed = true;
    if (event.kind == ReferenceTraceEventKind::ResultStage &&
        event.value == firstBuilt)
      staged = true;
    if (event.kind == ReferenceTraceEventKind::Copy &&
        event.a == firstBuilt)
      copied = event.value;
  }
  expect(firstBuilt != 0);
  expect(consumed);
  expect(staged);
  expect(copied != 0 && copied != firstBuilt);

  ReferenceExecutionControls selfControls;
  selfControls.traceEnabled = true;
  result = invoke(preparation, *selfCopy, {}, selfControls);
  expect(result.isNormal());
  expect(result.value &&
         result.value->kind == ReferenceValidatedArgument::Kind::Int64);
  expect(result.value && result.value->int64Value == 42);
  std::uint64_t selfSource = 0;
  std::uint64_t selfFresh = 0;
  for (const auto &event : result.trace) {
    if (event.kind == ReferenceTraceEventKind::BindingEstablished &&
        selfSource == 0)
      selfSource = event.value;
    if (event.kind == ReferenceTraceEventKind::Copy &&
        event.a == selfSource && selfFresh == 0)
      selfFresh = event.value;
  }
  expect(selfSource != 0);
  expect(selfFresh != 0 && selfFresh != selfSource);

  const ReferenceEngineCapabilityAuthority capability{preparation};
  const auto readiness = analyzeProgramExecutionReadiness(
      analysis, SourceEntrySelectionRequest::defaultRootMain(), capability);
  expect(readiness.ready());
  if (readiness.ready())
    expect(executeReferenceProgram(preparation, *readiness.certificate)
               .isNormal());
  return true;
}

bool capabilityAndValiditySeparation() {
  constexpr std::string_view divisionSource = R"duj(
function half(Int64 a, Int64 b) -> Int64
    a / b
end
function main() -> Unit
    discard half(10, 2)
end
)duj";
  const auto division = analyze(divisionSource);
  expect(division.unitStatus() == CompilationUnitCheckStatus::Valid);
  expect(division.parsed() && division.parsed()->complete());
  const auto divisionPreparation = prepareReferenceProgram(division);
  const auto half = symbol(division, "half");
  const auto divisionMain = symbol(division, "main");
  expect(half && divisionMain);
  if (!(half && divisionMain))
    return false;
  expect(!divisionPreparation.isSupported(*half));
  const auto *unsupported = divisionPreparation.findUnsupported(*half);
  expect(unsupported != nullptr);
  if (unsupported != nullptr) {
    expect(unsupported->reason ==
           ReferenceUnsupportedReasonKind::UnsupportedPrimitiveOperation);
    expect(unsupported->detail.find("Int64 division") != std::string::npos);
  }
  const ReferenceEngineCapabilityAuthority divisionCapability{
      divisionPreparation};
  const auto divisionReadiness = analyzeProgramExecutionReadiness(
      division, SourceEntrySelectionRequest::defaultRootMain(),
      divisionCapability);
  expect(!divisionReadiness.ready());
  expect(!divisionReadiness.diagnostics.empty());

  constexpr std::string_view unreachableSource = R"duj(
function half(Int64 a, Int64 b) -> Int64
    a / b
end
function main() -> Unit
end
)duj";
  const auto unreachable = analyze(unreachableSource);
  expect(unreachable.unitStatus() == CompilationUnitCheckStatus::Valid);
  const auto unreachablePreparation = prepareReferenceProgram(unreachable);
  const auto unreachableHalf = symbol(unreachable, "half");
  const auto unreachableMain = symbol(unreachable, "main");
  expect(unreachableHalf && unreachableMain);
  if (unreachableHalf && unreachableMain) {
    expect(!unreachablePreparation.isSupported(*unreachableHalf));
    expect(unreachablePreparation.isSupported(*unreachableMain));
    const ReferenceEngineCapabilityAuthority capability{
        unreachablePreparation};
    const auto readiness = analyzeProgramExecutionReadiness(
        unreachable, SourceEntrySelectionRequest::defaultRootMain(),
        capability);
    expect(readiness.ready());
    if (readiness.ready())
      expect(executeReferenceProgram(unreachablePreparation,
                                     *readiness.certificate)
                 .isNormal());
  }

  constexpr std::string_view nominalSource = R"duj(
struct Pair
    Int64 x
end
function same(Pair a, Pair b) -> Bool
    a == b
end
function main() -> Unit
end
)duj";
  const auto nominal = analyze(nominalSource);
  expect(nominal.unitStatus() == CompilationUnitCheckStatus::Valid);
  const auto nominalPreparation = prepareReferenceProgram(nominal);
  const auto same = symbol(nominal, "same");
  const auto nominalMain = symbol(nominal, "main");
  expect(same && nominalMain);
  if (same && nominalMain) {
    expect(!nominalPreparation.isSupported(*same));
    expect(nominalPreparation.isSupported(*nominalMain));
    const auto *reason = nominalPreparation.findUnsupported(*same);
    expect(reason != nullptr);
    if (reason)
      expect(reason->reason ==
             ReferenceUnsupportedReasonKind::UnsupportedPrimitiveOperation);
    const ReferenceEngineCapabilityAuthority capability{nominalPreparation};
    const auto readiness = analyzeProgramExecutionReadiness(
        nominal, SourceEntrySelectionRequest::defaultRootMain(), capability);
    expect(readiness.ready());
  }

  constexpr std::string_view forSource = R"duj(
function iterate(Int64 n) -> Float64
    sum = 0.0
    for item in n
        sum = sum + item
    end
    sum
end
function main() -> Unit
    discard iterate(3)
end
)duj";
  const auto iteration = analyze(forSource, int64Iteration);
  expect(iteration.unitStatus() == CompilationUnitCheckStatus::Valid);
  const auto iterationPreparation = prepareReferenceProgram(iteration);
  const auto iterate = symbol(iteration, "iterate");
  expect(iterate.has_value());
  if (iterate) {
    const auto *reason = iterationPreparation.findUnsupported(*iterate);
    expect(reason != nullptr);
    if (reason)
      expect(reason->reason ==
             ReferenceUnsupportedReasonKind::UnsupportedIterationProtocol);
  }

  constexpr std::string_view externalSource = R"duj(
function main() -> Unit
    value = read_byte()
    discard value
end
)duj";
  const std::vector<SourceKnownCallable> legacy{
      {"read_byte", {},
       SourceExternalResultSemantic::normal(
           FunctionResultValueType::mvm(BuiltinTypeKind::Int64),
           FunctionResultOwnership::Owned,
           SourceExternalRelationKind::SemanticallyIndependent, std::nullopt,
           SourceExternalOwnedTransferKind::Copy)}};
  const auto external = analyzeWithLegacyCallables(externalSource, legacy);
  expect(external.unitStatus() == CompilationUnitCheckStatus::Valid);
  const auto externalPreparation = prepareReferenceProgram(external);
  const auto externalMain = symbol(external, "main");
  expect(externalMain.has_value());
  if (externalMain) {
    const auto *reason = externalPreparation.findUnsupported(*externalMain);
    expect(reason != nullptr);
    if (reason)
      expect(reason->reason ==
             ReferenceUnsupportedReasonKind::ExternalBindingUnavailable);
  }

  constexpr std::string_view vectorSource = R"duj(
struct Holder
    VectorFloat64 values
end
function identity(Holder value) -> Holder
    value
end
function main() -> Unit
end
)duj";
  const auto vector = analyze(vectorSource);
  expect(vector.unitStatus() == CompilationUnitCheckStatus::Valid);
  const auto vectorPreparation = prepareReferenceProgram(vector);
  const auto identity = symbol(vector, "identity");
  const auto vectorMain = symbol(vector, "main");
  expect(identity && vectorMain);
  if (identity && vectorMain) {
    const auto *reason = vectorPreparation.findUnsupported(*identity);
    expect(reason != nullptr);
    if (reason)
      expect(reason->reason ==
             ReferenceUnsupportedReasonKind::UnsupportedRuntimeStruct);
    expect(vectorPreparation.isSupported(*vectorMain));
  }

  constexpr std::string_view moveSelfSource = R"duj(
struct MoveHolder
    VectorFloat64 values
end
function selfMove(consuming MoveHolder value) -> Unit
    value = value
    ()
end
function main() -> Unit
end
)duj";
  const auto moveSelf = analyze(moveSelfSource);
  expect(moveSelf.unitStatus() == CompilationUnitCheckStatus::Valid);
  const auto moveSelfPreparation = prepareReferenceProgram(moveSelf);
  const auto selfMove = symbol(moveSelf, "selfMove");
  const auto moveSelfMain = symbol(moveSelf, "main");
  expect(selfMove && moveSelfMain);
  if (selfMove && moveSelfMain) {
    const auto *reason = moveSelfPreparation.findUnsupported(*selfMove);
    expect(reason != nullptr);
    if (reason)
      expect(reason->reason ==
             ReferenceUnsupportedReasonKind::UnsupportedRuntimeStruct);
    expect(moveSelfPreparation.isSupported(*moveSelfMain));
  }
  return true;
}

bool faultProvenanceAndApiMisuse() {
  constexpr std::string_view source = R"duj(
function add(Int64 a, Int64 b) -> Int64
    a + b
end
function half(Int64 a, Int64 b) -> Int64
    a / b
end
function main() -> Unit
    discard add(1, 2)
end
)duj";
  const auto analysisA = analyze(source);
  const auto analysisB = analyze(source);
  expect(analysisA.unitStatus() == CompilationUnitCheckStatus::Valid);
  expect(analysisB.unitStatus() == CompilationUnitCheckStatus::Valid);
  expect(analysisA.instanceId() != analysisB.instanceId());
  const auto preparationA = prepareReferenceProgram(analysisA);
  const auto add = symbol(analysisA, "add");
  const auto half = symbol(analysisA, "half");
  expect(add && half);
  if (!(add && half))
    return false;

  auto result = invoke(preparationA, *add,
                       {ReferenceValidatedArgument::int64(1)});
  expect(!result.isNormal());
  expect(result.outcome.kind == ReferenceExecutionOutcomeKind::EngineFault);
  expect(result.outcome.message == "direct invocation argument count mismatch");

  result = invoke(preparationA, *add,
                  {ReferenceValidatedArgument::int64(1),
                   ReferenceValidatedArgument::float64(2.0)});
  expect(!result.isNormal());
  expect(result.outcome.kind == ReferenceExecutionOutcomeKind::EngineFault);
  expect(result.outcome.message ==
         "direct invocation argument is not an Int64 value");

  result = invoke(preparationA, CallableSymbolId{424242});
  expect(!result.isNormal());
  expect(result.outcome.kind == ReferenceExecutionOutcomeKind::EngineFault);
  expect(!result.outcome.message.empty());

  const ReferenceEngineCapabilityAuthority capabilityA{preparationA};
  const auto readinessB = analyzeProgramExecutionReadiness(
      analysisB, SourceEntrySelectionRequest::defaultRootMain(), capabilityA);
  expect(readinessB.ready());
  if (readinessB.ready()) {
    const auto execution =
        executeReferenceProgram(preparationA, *readinessB.certificate);
    expect(!execution.isNormal());
    expect(execution.outcome.kind ==
           ReferenceExecutionOutcomeKind::EngineFault);
    expect(execution.outcome.message.find("provenance") != std::string::npos);
  }

  expect(!preparationA.isSupported(*half));
  // N1.5.1 second pass: a hand-forged certificate can no longer be
  // expressed at all — the certificate is not an aggregate and has no
  // public constructor. The historical forged-unsupported-entry case is
  // now closed at compile time; the runtime entry-shape guards remain as
  // defense in depth.
  static_assert(!std::is_aggregate_v<SourceExecutionReadinessCertificate>);
  static_assert(
      !std::is_default_constructible_v<SourceExecutionReadinessCertificate>);
  return true;
}

bool budgetOutcomes() {
  constexpr std::string_view source = R"duj(
function sumTo(Int64 limit) -> Int64
    sum = 0
    i = 0
    while i < limit
        i = i + 1
        sum = sum + i
    end
    sum
end
function main() -> Unit
end
)duj";
  const auto analysis = analyze(source);
  expect(analysis.unitStatus() == CompilationUnitCheckStatus::Valid);
  const auto preparation = prepareReferenceProgram(analysis);
  const auto sumTo = symbol(analysis, "sumTo");
  expect(sumTo.has_value());
  if (!sumTo)
    return false;
  expect(preparation.isSupported(*sumTo));

  ReferenceExecutionControls budget;
  budget.maxSteps = 10;
  auto result = invoke(preparation, *sumTo,
                       {ReferenceValidatedArgument::int64(1000)}, budget);
  expect(!result.isNormal());
  expect(result.outcome.kind ==
         ReferenceExecutionOutcomeKind::ResourceExhaustion);
  expect(!result.outcome.message.empty());

  std::size_t polls = 0;
  ReferenceExecutionControls cancellation;
  cancellation.cancelled = [&polls]() { return ++polls > 20; };
  result = invoke(preparation, *sumTo,
                  {ReferenceValidatedArgument::int64(1000)}, cancellation);
  expect(!result.isNormal());
  expect(result.outcome.kind ==
         ReferenceExecutionOutcomeKind::HostCancellation);
  expect(!result.outcome.message.empty());
  expect(polls > 20);

  result = invoke(preparation, *sumTo,
                  {ReferenceValidatedArgument::int64(1000)});
  expect(result.isNormal());
  expect(result.outcome.kind == ReferenceExecutionOutcomeKind::Normal);
  expect(result.value &&
         result.value->kind == ReferenceValidatedArgument::Kind::Int64);
  expect(result.value && result.value->int64Value == 500500);
  return true;
}

bool deterministicExecution() {
  constexpr std::string_view source = R"duj(
function calculate(Int64 a, Int64 b) -> Int64
    value = a + b
    value = value * 2
    value
end
function main() -> Unit
end
)duj";
  const auto analysis = analyze(source);
  expect(analysis.unitStatus() == CompilationUnitCheckStatus::Valid);
  const auto preparation = prepareReferenceProgram(analysis);
  const auto calculate = symbol(analysis, "calculate");
  expect(calculate.has_value());
  if (!calculate)
    return false;

  ReferenceExecutionControls controls;
  controls.traceEnabled = true;
  const auto first = invoke(preparation, *calculate,
                            {ReferenceValidatedArgument::int64(10),
                             ReferenceValidatedArgument::int64(11)},
                            controls);
  const auto second = invoke(preparation, *calculate,
                             {ReferenceValidatedArgument::int64(10),
                              ReferenceValidatedArgument::int64(11)},
                             controls);
  expect(first.isNormal());
  expect(second.isNormal());
  expect(first.outcome.kind == second.outcome.kind);
  expect(first.outcome.message == second.outcome.message);
  expect(first.value && second.value);
  if (first.value && second.value) {
    expect(first.value->kind == second.value->kind);
    expect(first.value->int64Value == 42);
    expect(second.value->int64Value == 42);
  }
  expect(!first.trace.empty());
  expect(first.trace.size() == second.trace.size());
  const auto compared = std::min(first.trace.size(), second.trace.size());
  for (std::size_t i = 0; i < compared; ++i) {
    expect(first.trace[i].kind == second.trace[i].kind);
    expect(first.trace[i].value == second.trace[i].value);
    expect(first.trace[i].a == second.trace[i].a);
    expect(first.trace[i].b == second.trace[i].b);
    expect(first.trace[i].symbol == second.trace[i].symbol);
  }
  return true;
}

bool readinessEntryAndNestedCallable() {
  constexpr std::string_view source = R"duj(
function main() -> Unit
    function nested(Int64 value) -> Int64
        value + 1
    end
    discard nested(41)
end
)duj";
  const auto analysis = analyze(source);
  expect(analysis.unitStatus() == CompilationUnitCheckStatus::Valid);
  expect(analysis.parsed() && analysis.parsed()->complete());
  const auto preparation = prepareReferenceProgram(analysis);
  const auto main = symbol(analysis, "main");
  const auto nested = symbol(analysis, "nested", false);
  expect(main.has_value());
  expect(nested.has_value());
  if (!(main && nested))
    return false;
  expect(preparation.isSupported(*main));
  expect(preparation.isSupported(*nested));
  expect(preparation.findCallable(*main) != nullptr);
  expect(preparation.findCallable(*nested) != nullptr);
  expect(preparation.findUnsupported(*main) == nullptr);
  expect(preparation.findUnsupported(*nested) == nullptr);
  expect(intResult(preparation, *nested, {41}) == 42);
  const ReferenceEngineCapabilityAuthority capability{preparation};
  const auto readiness = analyzeProgramExecutionReadiness(
      analysis, SourceEntrySelectionRequest::defaultRootMain(), capability);
  expect(readiness.ready());
  expect(readiness.certificate.has_value());
  if (readiness.certificate) {
    expect(readiness.certificate->instanceId() == analysis.instanceId());
    expect(readiness.certificate->entry() == *main);
    const auto execution =
        executeReferenceProgram(preparation, *readiness.certificate);
    expect(execution.isNormal());
    expect(execution.outcome.kind == ReferenceExecutionOutcomeKind::Normal);
    expect(execution.outcome.message.empty());
  }
  return true;
}

bool rootAccountingStressCertificates() {
  constexpr std::string_view source = R"duj(
struct Pair
    Int64 first
    Int64 second
end
function choose(Bool error) -> Int64 ? Bool!
    if error
        false
    else
        7
    end
end
function partial(Bool error, Int64 seed) -> Pair ? Bool!
    Pair(first=seed, second=try choose(error))
end
function bounded(Int64 limit) -> Int64
    i = 0
    sum = 0
    while i < limit
        local = (i + 1) * 2
        if local > 10
            sum = sum + local
        end
        i = i + 1
    end
    sum
end
function main() -> Unit
end
)duj";
  const auto analysis = analyze(source);
  expect(analysis.unitStatus() == CompilationUnitCheckStatus::Valid);
  const auto preparation = prepareReferenceProgram(analysis);
  const auto bounded = symbol(analysis, "bounded");
  const auto partial = symbol(analysis, "partial");
  expect(bounded.has_value() && partial.has_value());
  if (!bounded || !partial)
    return false;

  const auto run = [&](std::int64_t iterations, bool trace) {
    std::optional<RuntimeValueRootAccountingSnapshot> final;
    ReferenceExecutionControls controls;
    controls.traceEnabled = trace;
    controls.rootAccountingEnabled = true;
    controls.rootAccountingObserver =
        [&](const RuntimeValueRootAccountingSnapshot &snapshot) {
          final = snapshot;
        };
    auto result = invokeValidatedCallable(
        preparation, *bounded,
        {ReferenceValidatedArgument::int64(iterations)}, controls);
    expect(result.isNormal());
    expect(final.has_value());
    if (final) {
      expect(final->consistent);
      // RM-R2: the retained production store tracks the live set and is
      // EMPTY at normal completion; mint history is monotonic issuance.
      expect(final->retainedStoreEntries == 0);
      expect(final->totalMinted > 0);
      expect(final->currentOwnerRoots == 0);
      expect(final->currentBorrowPins == 0);
      expect(final->currentAggregateEdges == 0);
      expect(final->transitiveAddressableValueInstances == 0);
      expect(final->currentOrphanMintedValues == 0);
    }
    return std::pair{std::move(result), std::move(final)};
  };

  const auto [shortRun, shortAccounting] = run(32, false);
  const auto [longRun, longAccounting] = run(4096, true);
  expect(shortAccounting && longAccounting);
  if (shortAccounting && longAccounting) {
    expect(longAccounting->totalMinted > shortAccounting->totalMinted * 100);
    expect(longAccounting->highWaterOwnerRoots ==
           shortAccounting->highWaterOwnerRoots);
    expect(longAccounting->highWaterAddressableValues ==
           shortAccounting->highWaterAddressableValues);
    expect(longAccounting->highWaterAddressableValues < 16);
    // RM-R2 bounded-population certificate: iteration count scales mint
    // history 100x, but the retained production high water is identical
    // and bounded by the frame working set.
    expect(longAccounting->highWaterRetainedStoreEntries ==
           shortAccounting->highWaterRetainedStoreEntries);
    expect(longAccounting->highWaterRetainedStoreEntries < 16);
    expect(longAccounting->retainedStoreEntries == 0);
  }
  expect(shortRun.trace.empty());
  expect(!longRun.trace.empty());

  std::optional<RuntimeValueRootAccountingSnapshot> unwind;
  ReferenceExecutionControls budget;
  budget.maxSteps = 10;
  budget.rootAccountingEnabled = true;
  budget.rootAccountingObserver =
      [&](const RuntimeValueRootAccountingSnapshot &snapshot) {
        unwind = snapshot;
      };
  const auto exhausted = invokeValidatedCallable(
      preparation, *bounded, {ReferenceValidatedArgument::int64(4096)},
      budget);
  expect(exhausted.outcome.kind ==
         ReferenceExecutionOutcomeKind::ResourceExhaustion);
  expect(unwind && unwind->consistent);
  expect(unwind && unwind->unwindRetiredValues != 0);
  expect(unwind && unwind->transitiveAddressableValueInstances == 0);

  std::optional<RuntimeValueRootAccountingSnapshot> partialAccounting;
  ReferenceExecutionControls partialControls;
  partialControls.rootAccountingEnabled = true;
  partialControls.rootAccountingObserver =
      [&](const RuntimeValueRootAccountingSnapshot &snapshot) {
        partialAccounting = snapshot;
      };
  const auto partialResult = invokeValidatedCallable(
      preparation, *partial,
      {ReferenceValidatedArgument::boolean(true),
       ReferenceValidatedArgument::int64(7)},
      partialControls);
  expect(partialResult.isNormal());
  expect(partialResult.alternative &&
         partialResult.alternative->role ==
             FunctionResultAlternativeRole::Error);
  expect(partialAccounting && partialAccounting->consistent);
  expect(partialAccounting && partialAccounting->partialFailureValues == 1);
  expect(partialAccounting &&
         partialAccounting->transitiveAddressableValueInstances == 0);
  // RM-R2 transactional rollback: the partially minted construction
  // prefix left NO production entries behind.
  expect(partialAccounting && partialAccounting->retainedStoreEntries == 0);
  return true;
}

// RM-R2 live-store reclamation certificates: across the everyday death
// points (scalar temporaries, unary/binary chains, condition temporaries,
// assignment overwrite, frame/loop-local teardown, staged/discarded
// results, nested aggregate recursive retirement, aggregate fresh Copy,
// Copy/Move self-assignment, while initializer), the retained production
// population tracks the bounded live working set and normal completion
// leaves an EMPTY store, while monotonic mint history grows.
bool liveStoreReclamationCertificates() {
  constexpr std::string_view source = R"duj(
struct Pair
    Int64 first
    Int64 second
end
struct Nested
    Pair inner
    Int64 tag
end
function churn(Int64 rounds) -> Int64
    i = 0
    acc = 0
    while i < rounds
        tmp = -(-(i + 1) * 2 + 3)
        if tmp > 4
            acc = acc + tmp
        end
        p = Pair(first=i, second=acc)
        n = Nested(inner=p, tag=tmp)
        q = n
        r = q
        acc = acc + r.inner.second - n.tag
        i += 1
    end
    acc
end
function main() -> Unit
end
)duj";
  const auto analysis = analyze(source);
  expect(analysis.unitStatus() == CompilationUnitCheckStatus::Valid);
  const auto preparation = prepareReferenceProgram(analysis);
  const auto churn = symbol(analysis, "churn");
  expect(churn.has_value());
  if (!churn)
    return false;

  const auto run = [&](std::int64_t rounds) {
    std::optional<RuntimeValueRootAccountingSnapshot> final;
    ReferenceExecutionControls controls;
    controls.rootAccountingEnabled = true;
    controls.rootAccountingObserver =
        [&](const RuntimeValueRootAccountingSnapshot &snapshot) {
          final = snapshot;
        };
    auto result = invokeValidatedCallable(
        preparation, *churn, {ReferenceValidatedArgument::int64(rounds)},
        controls);
    expect(result.isNormal());
    expect(final.has_value() && final->consistent);
    return final;
  };

  const auto small = run(4);
  const auto large = run(4096);
  expect(small.has_value() && large.has_value());
  if (small && large) {
    // Mint history scales with rounds; the addressable live high water
    // and the retained production high water do not.
    expect(large->totalMinted > small->totalMinted * 100);
    expect(large->highWaterAddressableValues ==
           small->highWaterAddressableValues);
    expect(large->highWaterRetainedStoreEntries ==
           small->highWaterRetainedStoreEntries);
    expect(large->highWaterRetainedStoreEntries < 32);
    expect(large->retainedStoreEntries == 0);
    expect(large->currentAggregateEdges == 0);
    expect(large->currentOrphanMintedValues == 0);
  }
  return true;
}

} // namespace

int main() {
  numericExecution();
  callArgumentsAreLeftToRight();
  eagerBinaryOperandsAreLeftToRight();
  stringOwnershipAndInvalidOperators();
  moveSelfAssignmentPreservesCarrier();
  parameterRebindingRetiresBorrowExactlyOnce();
  unitDiscardTailAndControl();
  structConstructionAndProjection();
  capabilityAndValiditySeparation();
  faultProvenanceAndApiMisuse();
  budgetOutcomes();
  deterministicExecution();
  readinessEntryAndNestedCallable();
  rootAccountingStressCertificates();
  liveStoreReclamationCertificates();

  // The historical suite reported 207.  The regenerated suite may grow but
  // is not allowed to shrink silently below that audited floor.
  const bool manifestCountSatisfied = assertionCount >= 207;
  expect(manifestCountSatisfied);
  if (!manifestCountSatisfied)
    std::cerr << "coverage manifest requires >=207 assertions; observed "
              << (assertionCount - 1) << '\n';

  if (failureCount != 0)
    return 1;
  std::cout << "REFERENCE_EXECUTION_PASS assertions=" << assertionCount
            << '\n';
  return 0;
}
