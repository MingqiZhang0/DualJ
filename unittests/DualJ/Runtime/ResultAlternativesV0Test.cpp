#include "DualJ/Runtime/ReferenceExecutor.h"
#include "DualJ/Source/ProductionSourceDiscardabilityAuthority.h"

#include <iostream>
#include <optional>
#include <source_location>
#include <string_view>

using namespace dualj::runtime;
using namespace dualj::semantics;
using namespace dualj::source;

namespace {

std::size_t assertions = 0;
std::size_t failures = 0;

bool expect(bool condition,
            std::source_location where = std::source_location::current()) {
  ++assertions;
  if (!condition) {
    ++failures;
    std::cerr << "failed result-alternatives assertion at " << where.line()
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

ReferenceInvocationResult invokeBool(const SourceProgramSemanticAnalysis &a,
                                     std::string_view name, bool argument) {
  const auto preparation = prepareReferenceProgram(a);
  const auto symbol = findSymbol(a, name);
  if (!symbol.has_value())
    return {ReferenceExecutionOutcome::engineFault("missing symbol"),
            std::nullopt, {}};
  ReferenceExecutionControls controls{10000, {}, true};
  return invokeValidatedCallable(
      preparation, *symbol, {ReferenceValidatedArgument::boolean(argument)},
      controls);
}

ReferenceInvocationResult invokeNoArgs(const SourceProgramSemanticAnalysis &a,
                                       std::string_view name) {
  const auto preparation = prepareReferenceProgram(a);
  const auto symbol = findSymbol(a, name);
  if (!symbol.has_value())
    return {ReferenceExecutionOutcome::engineFault("missing symbol"),
            std::nullopt, {}};
  ReferenceExecutionControls controls{10000, {}, true};
  return invokeValidatedCallable(preparation, *symbol, {}, controls);
}

std::size_t countTrace(const ReferenceInvocationResult &result,
                       ReferenceTraceEventKind kind) {
  std::size_t count = 0;
  for (const auto &event : result.trace)
    if (event.kind == kind)
      ++count;
  return count;
}

struct TransportTraceSummary {
  std::size_t copies = 0;
  std::size_t consumes = 0;
  std::size_t stages = 0;
  std::size_t cleanups = 0;

  friend bool operator==(const TransportTraceSummary &,
                         const TransportTraceSummary &) = default;
};

TransportTraceSummary
transportSummary(const ReferenceInvocationResult &result) {
  return TransportTraceSummary{
      countTrace(result, ReferenceTraceEventKind::Copy),
      countTrace(result, ReferenceTraceEventKind::Consume),
      countTrace(result, ReferenceTraceEventKind::ResultStage),
      countTrace(result, ReferenceTraceEventKind::Cleanup)};
}

bool sameSemanticAlternative(
    const std::optional<FunctionResultAlternative> &lhs,
    const std::optional<FunctionResultAlternative> &rhs) {
  return lhs.has_value() && rhs.has_value() &&
         lhs->payloadType == rhs->payloadType && lhs->role == rhs->role;
}

void expectInvalid(std::string_view source, SourceDiagnosticKind kind) {
  const auto program = analyze(source);
  expect(program.unitStatus() == CompilationUnitCheckStatus::Invalid);
  expect(hasDiagnostic(program, kind));
}

} // namespace

int main() {
  // The owning canonical representation erases legacy singular projections
  // even when an older builder attempts to provide a first-alternative
  // representative. A trivial single NORMAL contract keeps its projection.
  {
    const auto intType = FunctionResultValueType::mvm(
        SemanticType::builtin(BuiltinTypeKind::Int64));
    const auto stringType = FunctionResultValueType::mvm(
        SemanticType::builtin(BuiltinTypeKind::String));
    const ResultContract ownedIndependent{
        ResultOwnership::Owned,
        ResultRelation::semanticallyIndependent()};
    CanonicalCallableContract nontrivial{
        {}, intType, {}, ownedIndependent, {}, {}, {},
        ObservableSemantics{IoPermission::NoIO, PanicPermission::NoPanic,
                            NumericContract::Strict},
        CallableCompletion::NormalOnly, FunctionResultTransferMode::Copy,
        {{intType, FunctionResultAlternativeRole::Normal, 0},
         {stringType, FunctionResultAlternativeRole::Error, 1}}};
    expect(nontrivial.hasNontrivialResultContract());
    expect(!nontrivial.hasTrivialSingleNormalResultContract());
    expect(!nontrivial.resultType().has_value());
    expect(!nontrivial.resultTransfer().has_value());
    expect(!nontrivial.ordinaryResultType().has_value());
    expect(!nontrivial.ordinaryResultTransfer().has_value());
    expect(!nontrivial.singleNormalResultAlternative().has_value());
    expect(isCanonicalCallableContractWellFormed(nontrivial));

    CanonicalCallableContract trivial{
        {}, intType, {}, ownedIndependent, {}, {}, {},
        ObservableSemantics{IoPermission::NoIO, PanicPermission::NoPanic,
                            NumericContract::Strict},
        CallableCompletion::NormalOnly, FunctionResultTransferMode::Copy};
    expect(trivial.hasTrivialSingleNormalResultContract());
    expect(trivial.ordinaryResultType() == intType);
    expect(trivial.ordinaryResultTransfer() ==
           FunctionResultTransferMode::Copy);
    expect(trivial.singleNormalResultAlternative().has_value());
    expect(isCanonicalCallableContractWellFormed(trivial));
  }

  // Contract formation preserves source order only as metadata. Dispatch is
  // exact semantic payload identity plus role, never ordinal-tag matching.
  {
    const auto program = analyze(R"duj(
function choose(Bool error) -> Int64 ? Bool!
    if error
        false
    else
        42
    end
end
)duj");
    expect(program.unitStatus() == CompilationUnitCheckStatus::Valid);
    const auto symbol = findSymbol(program, "choose");
    const auto *record = symbol ? program.findFormationRecord(*symbol) : nullptr;
    expect(record != nullptr && record->contract.has_value());
    if (record != nullptr && record->contract.has_value()) {
      const auto alternatives = record->contract->resultAlternatives();
      expect(alternatives.size() == 2);
      expect(alternatives[0].role == FunctionResultAlternativeRole::Normal);
      expect(alternatives[1].role == FunctionResultAlternativeRole::Error);
      expect(alternatives[0].sourceOrder == 0 && alternatives[1].sourceOrder == 1);
      expect(!record->contract->resultType().has_value());
      expect(!record->contract->resultTransfer().has_value());
    }
    const auto preparation = prepareReferenceProgram(program);
    const auto *prepared = symbol ? preparation.findCallable(*symbol) : nullptr;
    expect(prepared != nullptr && !prepared->resultType.has_value() &&
           !prepared->resultTransfer.has_value() &&
           !prepared->sameValueParameter.has_value());
    auto normal = invokeBool(program, "choose", false);
    auto error = invokeBool(program, "choose", true);
    expect(normal.isNormal() && normal.alternative.has_value());
    expect(error.isNormal() && error.alternative.has_value());
    if (normal.alternative && error.alternative) {
      expect(normal.alternative->role == FunctionResultAlternativeRole::Normal);
      expect(error.alternative->role == FunctionResultAlternativeRole::Error);
    }
  }

  // Header source order cannot select transport authority. These two
  // protocols have identical semantic alternatives but put Copy Int64 and
  // Move+cleanup String in opposite source positions. NORMAL, ERROR, direct
  // forwarding, try, handlers and discard must remain observationally equal.
  {
    const auto program = analyze(R"duj(
function ordered(Bool error) -> Int64 ? String!
    if error
        "bad"
    else
        41
    end
end
function reordered(Bool error) -> String! ? Int64
    if error
        "bad"
    else
        41
    end
end
function forwardOrdered(Bool error) -> String! ? Int64
    return ordered(error)
end
function forwardReordered(Bool error) -> Int64 ? String!
    return reordered(error)
end
function tryOrdered(Bool error) -> String! ? Int64
    return try ordered(error)
end
function tryReordered(Bool error) -> Int64 ? String!
    return try reordered(error)
end
function handleOrdered(Bool error) -> Int64
    handle ordered(error)
    case Int64 value
        return value
    case String!
        return 0
    end
end
function handleReordered(Bool error) -> Int64
    handle reordered(error)
    case String!
        return 0
    case Int64 value
        return value
    end
end
function handleForwardOrdered(Bool error) -> Int64
    handle forwardOrdered(error)
    case String!
        return 0
    case Int64 value
        return value
    end
end
function handleForwardReordered(Bool error) -> Int64
    handle forwardReordered(error)
    case Int64 value
        return value
    case String!
        return 0
    end
end
function handleTryOrdered(Bool error) -> Int64
    handle tryOrdered(error)
    case Int64 value
        return value
    case String!
        return 0
    end
end
function handleTryReordered(Bool error) -> Int64
    handle tryReordered(error)
    case String!
        return 0
    case Int64 value
        return value
    end
end
function discardOrdered(Bool error) -> Unit
    discard ordered(error)
end
function discardReordered(Bool error) -> Unit
    discard reordered(error)
end
)duj");
    expect(program.unitStatus() == CompilationUnitCheckStatus::Valid);

    const auto orderedNormal = invokeBool(program, "ordered", false);
    const auto reorderedNormal = invokeBool(program, "reordered", false);
    expect(orderedNormal.value && reorderedNormal.value &&
           orderedNormal.value->kind ==
               ReferenceValidatedArgument::Kind::Int64 &&
           reorderedNormal.value->kind ==
               ReferenceValidatedArgument::Kind::Int64 &&
           orderedNormal.value->int64Value == 41 &&
           reorderedNormal.value->int64Value == 41);
    expect(sameSemanticAlternative(orderedNormal.alternative,
                                   reorderedNormal.alternative));
    expect(transportSummary(orderedNormal) ==
           transportSummary(reorderedNormal));
    expect(transportSummary(orderedNormal).copies > 0);

    for (const std::string_view name : {
             "handleOrdered", "handleReordered",
             "handleForwardOrdered", "handleForwardReordered",
             "handleTryOrdered", "handleTryReordered"}) {
      const auto normal = invokeBool(program, name, false);
      const auto error = invokeBool(program, name, true);
      expect(normal.isNormal() && normal.value &&
             normal.value->kind == ReferenceValidatedArgument::Kind::Int64 &&
             normal.value->int64Value == 41);
      expect(error.isNormal() && error.value &&
             error.value->kind == ReferenceValidatedArgument::Kind::Int64 &&
             error.value->int64Value == 0);
    }

    const auto expectHandlerPair = [&](std::string_view lhs,
                                       std::string_view rhs) {
      for (const bool error : {false, true}) {
        const auto left = invokeBool(program, lhs, error);
        const auto right = invokeBool(program, rhs, error);
        expect(left.isNormal() && right.isNormal());
        expect(transportSummary(left) == transportSummary(right));
        if (error) {
          expect(transportSummary(left).stages > 0);
          expect(transportSummary(left).cleanups == 1);
        }
      }
    };
    expectHandlerPair("handleOrdered", "handleReordered");
    expectHandlerPair("handleForwardOrdered", "handleForwardReordered");
    expectHandlerPair("handleTryOrdered", "handleTryReordered");

    const auto discardOrdered = invokeBool(program, "discardOrdered", true);
    const auto discardReordered =
        invokeBool(program, "discardReordered", true);
    const auto orderedSummary = transportSummary(discardOrdered);
    const auto reorderedSummary = transportSummary(discardReordered);
    expect(discardOrdered.isNormal() && discardReordered.isNormal());
    expect(orderedSummary == reorderedSummary);
    expect(orderedSummary.cleanups == 1);

    const auto preparation = prepareReferenceProgram(program);
    const auto orderedSymbol = findSymbol(program, "ordered");
    const auto reorderedSymbol = findSymbol(program, "reordered");
    const auto *orderedRecord = orderedSymbol.has_value()
                                    ? program.findFormationRecord(*orderedSymbol)
                                    : nullptr;
    const auto *reorderedRecord =
        reorderedSymbol.has_value()
            ? program.findFormationRecord(*reorderedSymbol)
            : nullptr;
    expect(orderedRecord != nullptr && reorderedRecord != nullptr &&
           orderedRecord->contract.has_value() &&
           reorderedRecord->contract.has_value() &&
           orderedRecord->contract->hasSameResultProtocol(
               *reorderedRecord->contract) &&
           *orderedRecord->contract == *reorderedRecord->contract);
    for (const std::string_view name : {"ordered", "reordered",
                                        "forwardOrdered", "forwardReordered",
                                        "tryOrdered", "tryReordered"}) {
      const auto symbol = findSymbol(program, name);
      const auto *callable =
          symbol.has_value() ? preparation.findCallable(*symbol) : nullptr;
      expect(callable != nullptr && !callable->resultType.has_value() &&
             !callable->resultTransfer.has_value() &&
             !callable->sameValueParameter.has_value() &&
             callable->resultAlternatives.size() == 2 &&
             callable->resultAlternativeSemantics.size() == 2);
      if (callable == nullptr)
        continue;
      for (std::size_t i = 0; i < callable->resultAlternatives.size(); ++i) {
        const auto &alternative = callable->resultAlternatives[i];
        const auto semantics = callable->resultAlternativeSemantics[i];
        expect(semantics.has_value());
        if (!semantics.has_value())
          continue;
        if (alternative.payloadType ==
            FunctionResultValueType::mvm(
                SemanticType::builtin(BuiltinTypeKind::Int64))) {
          expect(semantics->assignmentMode == AssignmentMode::Copy);
          expect(!semantics->requiresCleanup);
        } else if (alternative.payloadType ==
                   FunctionResultValueType::mvm(
                       SemanticType::builtin(BuiltinTypeKind::String))) {
          expect(semantics->assignmentMode == AssignmentMode::Move);
          expect(semantics->requiresCleanup);
        } else {
          expect(false);
        }
      }
    }
  }

  // try exposes the sole NORMAL payload and propagates exact ERROR outcomes.
  {
    const auto program = analyze(R"duj(
function choose(Bool error) -> Int64 ? Bool!
    if error
        false
    else
        42
    end
end
function outer(Bool error) -> Int64 ? Bool!
    return try choose(error)
end
)duj");
    expect(program.unitStatus() == CompilationUnitCheckStatus::Valid);
    auto normal = invokeBool(program, "outer", false);
    auto error = invokeBool(program, "outer", true);
    expect(normal.isNormal() && normal.value &&
           normal.value->kind == ReferenceValidatedArgument::Kind::Int64 &&
           normal.value->int64Value == 42);
    expect(error.isNormal() && error.alternative &&
           error.alternative->role == FunctionResultAlternativeRole::Error);
    std::size_t visiblePropagationEdges = 0;
    for (const auto &function : program.analysis().program.controlFlow.functions)
      for (const auto &edge : function.abrupt)
        if (edge.kind == SourceAbruptFlowKind::StructuredPropagation &&
            edge.resultAlternative.has_value() &&
            edge.resultAlternative->role == FunctionResultAlternativeRole::Error)
          ++visiblePropagationEdges;
    expect(visiblePropagationEdges >= 1);
  }

  // A handler discharges the old role; returning its binder is ordinary
  // production in the enclosing function.
  {
    const auto program = analyze(R"duj(
function makeError() -> Bool!
    false
end
function discharge() -> Bool
    handle makeError()
    case Bool! error
        return error
    end
end
)duj");
    expect(program.unitStatus() == CompilationUnitCheckStatus::Valid);
    const auto preparation = prepareReferenceProgram(program);
    const auto symbol = findSymbol(program, "discharge");
    auto result = invokeValidatedCallable(preparation, *symbol, {});
    expect(result.isNormal() && result.value &&
           result.value->kind == ReferenceValidatedArgument::Kind::Bool &&
           !result.value->boolValue && !result.alternative.has_value());
  }

  // Exact forwarding succeeds independently of header source order.
  {
    const auto program = analyze(R"duj(
function inner(Bool error) -> Int64 ? Bool!
    if error
        false
    else
        7
    end
end
function forward(Bool error) -> Bool! ? Int64
    return inner(error)
end
)duj");
    expect(program.unitStatus() == CompilationUnitCheckStatus::Valid);
    auto normal = invokeBool(program, "forward", false);
    auto error = invokeBool(program, "forward", true);
    expect(normal.alternative && normal.alternative->role ==
                                     FunctionResultAlternativeRole::Normal);
    expect(error.alternative && error.alternative->role ==
                                    FunctionResultAlternativeRole::Error);
  }

  // Handler source order is irrelevant, redundant try on an ordinary call
  // is identity, and binderless Unit alternatives are legal.
  {
    const auto program = analyze(R"duj(
function ordinary() -> Int64
    5
end
function choose(Bool error) -> Int64 ? Bool!
    if error
        false
    else
        try ordinary()
    end
end
function reordered(Bool error) -> Int64
    handle choose(error)
    case Bool! problem
        return 0
    case Int64 value
        return value
    end
end
function unitChoice(Bool error) -> Unit ? Bool!
    if error
        false
    else
        ()
    end
end
function consumeUnit(Bool error) -> Unit
    handle unitChoice(error)
    case Bool!
    case Unit
    end
end
)duj");
    expect(program.unitStatus() == CompilationUnitCheckStatus::Valid);
    auto normal = invokeBool(program, "reordered", false);
    auto error = invokeBool(program, "reordered", true);
    expect(normal.value && normal.value->int64Value == 5);
    expect(error.value && error.value->int64Value == 0);
  }

  // discard try does not swallow propagation. The final assignment/store is
  // absent on the ERROR path, while prior effects remain visible in trace.
  {
    const auto program = analyze(R"duj(
function choose(Bool error) -> Int64 ? Bool!
    if error
        false
    else
        9
    end
end
function assign(Bool error) -> Unit ? Bool!
    Int64 destination = 1
    destination = try choose(error)
    ()
end
function compound(Bool error) -> Unit ? Bool!
    Int64 destination = 1
    destination += try choose(error)
    ()
end
function discardTry(Bool error) -> Unit ? Bool!
    discard try choose(error)
end
)duj");
    expect(program.unitStatus() == CompilationUnitCheckStatus::Valid);
    auto assignError = invokeBool(program, "assign", true);
    auto compoundError = invokeBool(program, "compound", true);
    auto discardError = invokeBool(program, "discardTry", true);
    if (!assignError.isNormal() || !compoundError.isNormal() ||
        !discardError.isNormal())
      std::cerr << "propagation runtime: assign='" << assignError.outcome.message
                << "' compound='" << compoundError.outcome.message
                << "' discard='" << discardError.outcome.message << "'\n";
    expect(assignError.alternative && assignError.alternative->role ==
                                          FunctionResultAlternativeRole::Error);
    expect(compoundError.alternative && compoundError.alternative->role ==
                                            FunctionResultAlternativeRole::Error);
    expect(discardError.alternative && discardError.alternative->role ==
                                           FunctionResultAlternativeRole::Error);
    const auto assignStores =
        countTrace(assignError, ReferenceTraceEventKind::BindingEstablished);
    const auto compoundStores =
        countTrace(compoundError, ReferenceTraceEventKind::BindingEstablished);
    if (assignStores != 1 || compoundStores != 1)
      std::cerr << "propagation stores: assign=" << assignStores
                << " compound=" << compoundStores << "\n";
    expect(assignStores == 1);
    expect(compoundStores == 1);
  }

  // Binderless cleanup occurs before the selected branch body and exactly
  // once for a cleanup-bearing String payload.
  {
    const auto program = analyze(R"duj(
function error() -> String!
    "owned"
end
function forwardError() -> String!
    return error()
end
function main() -> Unit
    handle forwardError()
    case String!
        ()
    end
end
)duj");
    expect(program.unitStatus() == CompilationUnitCheckStatus::Valid);
    const auto preparation = prepareReferenceProgram(program);
    const ReferenceEngineCapabilityAuthority capability{preparation};
    const auto readiness = analyzeProgramExecutionReadiness(
        program, SourceEntrySelectionRequest::defaultRootMain(), capability);
    expect(readiness.ready());
    if (readiness.ready()) {
      ReferenceExecutionControls controls{10000, {}, true};
      const auto execution = executeReferenceProgram(
          preparation, *readiness.certificate, controls);
      expect(execution.isNormal());
      std::size_t cleanups = 0;
      for (const auto &event : execution.trace)
        if (event.kind == ReferenceTraceEventKind::Cleanup)
          ++cleanups;
      expect(cleanups == 1);
    }
  }

  // REPAIR-A REG-A1..A4: compose nominal Result Alternatives with a case
  // binder field read, while retaining the helper, binderless, and ordinary
  // local-field controls. OwnedBox additionally provides a semantic
  // certificate that case-binder root provenance is not restricted to
  // cleanup-free nominal payloads. TD-10: that aggregate shape is an
  // EXPLICIT deferred reference-runtime capability (String struct fields
  // have no aggregate Copy/Move/cleanup runtime authority yet); the
  // fail-closed boundary is asserted below, not left ambiguous.
  {
    const auto program = analyze(R"duj(
struct Box
    Int64 value
end
struct OwnedBox
    String owner
    Int64 value
end
function produce(Bool fail) -> Box ? String!
    if fail
        "failed"
    else
        Box(value=42)
    end
end
function produceOwned(Bool fail) -> OwnedBox ? Bool!
    if fail
        false
    else
        OwnedBox(owner="owned", value=42)
    end
end
function acknowledgeBox(Box box) -> Unit
    ()
end
function directFieldRead(Bool fail) -> Int64
    handle produce(fail)
    case Box box
        Int64 value = box.value
        return value
    case String! error
        return 0
    end
end
function helperControl(Bool ignored) -> Unit
    handle produce(false)
    case Box box
        acknowledgeBox(box)
    case String! error
        ()
    end
end
function binderlessControl(Bool ignored) -> Unit
    handle produce(false)
    case Box
        ()
    case String!
        ()
    end
end
function ordinaryFieldBaseline(Bool ignored) -> Int64
    Box box = Box(value=42)
    box.value
end
function cleanupBearingFieldRead(Bool fail) -> Int64
    handle produceOwned(fail)
    case OwnedBox box
        return box.value
    case Bool! error
        return 0
    end
end
)duj");
    expect(program.unitStatus() == CompilationUnitCheckStatus::Valid);
    expect(!hasDiagnostic(program, SourceDiagnosticKind::AnalysisIncomplete));

    const auto direct = invokeBool(program, "directFieldRead", false);
    expect(direct.isNormal() && direct.value &&
           direct.value->kind == ReferenceValidatedArgument::Kind::Int64 &&
           direct.value->int64Value == 42);
    const auto directError = invokeBool(program, "directFieldRead", true);
    expect(directError.isNormal() && directError.value &&
           directError.value->kind ==
               ReferenceValidatedArgument::Kind::Int64 &&
           directError.value->int64Value == 0);

    const auto helper = invokeBool(program, "helperControl", false);
    const auto binderless = invokeBool(program, "binderlessControl", false);
    expect(helper.isNormal());
    expect(binderless.isNormal());

    const auto ordinary = invokeBool(program, "ordinaryFieldBaseline", false);
    expect(ordinary.isNormal() && ordinary.value &&
           ordinary.value->kind == ReferenceValidatedArgument::Kind::Int64 &&
           ordinary.value->int64Value == 42);

    // TD-10 closure: the cleanup-bearing case-binder field read is an
    // EXPLICIT deferred runtime capability, not an ambiguous gap. The
    // semantic layer fully accepts the shape (Valid, no AnalysisIncomplete
    // above); the reference engine fails closed at the frozen preparation
    // authority (String struct fields have no aggregate Copy/Move/cleanup
    // runtime authority yet). When that authority gains the shape, replace
    // this with the full runtime trace: binder established exactly once,
    // field read correct, cleanup exactly once, no leak.
    const auto cleanupBearing =
        invokeBool(program, "cleanupBearingFieldRead", false);
    expect(!cleanupBearing.isNormal() &&
           cleanupBearing.outcome.message.find("not runtime-supported") !=
               std::string::npos);

  }

  // REPAIR-B REG-B6: structured branch-local -> nominal construction ->
  // nominal result alternative. The construction repair is independent of
  // Result Alternatives; exact payload-role dispatch and Repair-A case-binder
  // field provenance remain the downstream authorities.
  {
    const auto program = analyze(R"duj(
struct Box
    Int64 value
end
function produce(Bool fail) -> Box ? String!
    if fail
        "failed"
    else
        Int64 localValue = 42
        Box(value=localValue)
    end
end
function read(Bool fail) -> Int64
    handle produce(fail)
    case Box box
        return box.value
    case String! error
        return 0
    end
end
)duj");
    expect(program.unitStatus() == CompilationUnitCheckStatus::Valid);
    expect(!hasDiagnostic(program, SourceDiagnosticKind::AnalysisIncomplete));
    const auto normal = invokeBool(program, "read", false);
    const auto error = invokeBool(program, "read", true);
    expect(normal.isNormal() && normal.value &&
           normal.value->kind == ReferenceValidatedArgument::Kind::Int64 &&
           normal.value->int64Value == 42);
    expect(error.isNormal() && error.value &&
           error.value->kind == ReferenceValidatedArgument::Kind::Int64 &&
           error.value->int64Value == 0);
  }

  // REPAIR-C REG-C1/C5/C6/C8/C9/C10: a typed or explicitly
  // uninitialized destination has no current ValueInstance while its RHS is
  // evaluated.  Consuming another same-typed source cannot expire that
  // no-value destination; the independent result establishes its own current
  // authority.  The implicit-first and try paths are controls over the same
  // underlying rule.
  {
    const auto program = analyze(R"duj(
struct Box
    Int64 value
end
function rebuild(consuming Box input) -> Box
    Box(value=input.value)
end
function rebuildResult(consuming Box input) -> Box ? String!
    Box(value=input.value)
end
function increment(consuming Int64 input) -> Int64
    input + 1
end
function typedFreshChain() -> Int64
    Box first = Box(value=41)
    Box next = rebuild(consuming first)
    Box final = rebuild(consuming next)
    final.value
end
function scalarFreshChain() -> Int64
    Int64 first = 40
    Int64 next = increment(consuming first)
    Int64 final = increment(consuming next)
    final
end
function explicitReinitialization() -> Int64
    Box destination
    Box source = Box(value=43)
    destination = rebuild(consuming source)
    Box final = rebuild(consuming destination)
    final.value
end
function implicitFirstControl() -> Int64
    Box first = Box(value=44)
    next = rebuild(consuming first)
    final = rebuild(consuming next)
    final.value
end
function withTry() -> Int64 ? String!
    Box first = Box(value=45)
    Box next = try rebuildResult(consuming first)
    Box final = try rebuildResult(consuming next)
    final.value
end
function readTry() -> Int64
    handle withTry()
    case Int64 value
        return value
    case String! error
        return 0
    end
end
)duj");
    expect(program.unitStatus() == CompilationUnitCheckStatus::Valid);
    expect(!hasDiagnostic(program, SourceDiagnosticKind::UseAfterConsume));
    const auto typed = invokeNoArgs(program, "typedFreshChain");
    const auto scalar = invokeNoArgs(program, "scalarFreshChain");
    const auto reinitialized =
        invokeNoArgs(program, "explicitReinitialization");
    const auto implicit = invokeNoArgs(program, "implicitFirstControl");
    const auto tried = invokeNoArgs(program, "readTry");
    const auto isInt = [](const ReferenceInvocationResult &result,
                          std::int64_t expected) {
      return result.isNormal() && result.value &&
             result.value->kind == ReferenceValidatedArgument::Kind::Int64 &&
             result.value->int64Value == expected;
    };
    expect(isInt(typed, 41));
    expect(isInt(scalar, 42));
    expect(isInt(reinitialized, 43));
    expect(isInt(implicit, 44));
    expect(isInt(tried, 45));
  }

  // REPAIR-C REG-C4: the old consumed source is not resurrected by the new
  // destination authority.
  {
    const auto invalid = analyze(R"duj(
struct Box
    Int64 value
end
function rebuild(consuming Box input) -> Box
    Box(value=input.value)
end
function illegalReuse() -> Int64
    Box first = Box(value=41)
    Box next = rebuild(consuming first)
    first.value
end
)duj");
    expect(invalid.unitStatus() == CompilationUnitCheckStatus::Invalid);
    expect(hasDiagnostic(invalid, SourceDiagnosticKind::UseAfterMove));
  }

  // REPAIR-C REG-C7 — SEMANTIC CERTIFICATE.  Move/cleanup nominal runtime
  // preparation is intentionally unsupported, so certify source ownership
  // instead: three distinct consuming boundaries retire the old carriers,
  // every named source is moved exactly once, and no caller cleanup remains
  // active.  No execution claim is made for this aggregate shape.
  {
    const auto program = analyze(R"duj(
struct Label
    String text
end
function rebuildLabel(consuming Label input) -> Label
    Label(text="new")
end
function retireLabel(consuming Label input) -> Unit
    ()
end
function moveCleanupChain() -> Unit
    Label first = Label(text="old")
    Label next = rebuildLabel(consuming first)
    Label final = rebuildLabel(consuming next)
    retireLabel(consuming final)
    ()
end
)duj");
    expect(program.unitStatus() == CompilationUnitCheckStatus::Valid);
    const SourceFunctionResultAnalysis *function = nullptr;
    for (const auto &candidate : program.analysis().program.functions)
      if (candidate.name == "moveCleanupChain")
        function = &candidate;
    expect(function != nullptr && function->diagnostics.empty());
    if (function != nullptr) {
      std::size_t consumedBindings = 0;
      for (const auto &binding : function->finalBindings)
        if ((binding.name == "first" || binding.name == "next" ||
             binding.name == "final") &&
            binding.init == InitState::Uninitialized &&
            binding.lastMovedValue.has_value())
          ++consumedBindings;
      expect(function->callEffects.size() == 3);
      expect(consumedBindings == 3);
      expect(function->activeCleanupCount == 0);
    }
  }

  // Permanent negative semantic matrix.
  expectInvalid("function f() -> Int64 ? Int64\n    1\nend\n",
                SourceDiagnosticKind::DuplicateResultAlternative);
  expectInvalid("function f() -> Int64! ? Int64!\n    1\nend\n",
                SourceDiagnosticKind::DuplicateResultAlternative);
  expectInvalid("function f() -> Int64 ? Int64!\n    1\nend\n",
                SourceDiagnosticKind::DuplicateResultAlternative);
  expectInvalid(R"duj(
struct Error
end
function f() -> Error ? Error!
    Error()
end
)duj", SourceDiagnosticKind::DuplicateResultAlternative);
  expectInvalid(R"duj(
function e() -> Bool!
    false
end
function f() -> Int64 ? Bool!
    return try e()
end
)duj", SourceDiagnosticKind::TryRequiresOneNormalAlternative);
  expectInvalid(R"duj(
function g(Bool b) -> Int64 ? Float64 ? Bool!
    if b
        1
    else
        2.0
    end
end
function f() -> Int64 ? Bool!
    return try g(true)
end
)duj", SourceDiagnosticKind::TryRequiresOneNormalAlternative);
  expectInvalid(R"duj(
function g() -> Int64 ? Bool!
    1
end
function f() -> Int64
    return try g()
end
)duj", SourceDiagnosticKind::MissingErrorPropagationTarget);
  expectInvalid(R"duj(
function g() -> Int64 ? Bool!
    1
end
function f() -> Int64
    Int64 x = g()
    x
end
)duj", SourceDiagnosticKind::UnresolvedResultAlternatives);
  expectInvalid(R"duj(
function inner() -> Int64 ? Bool!
    1
end
function outer(Int64 value) -> Int64
    value
end
function f() -> Int64 ? Bool!
    return try outer(inner())
end
)duj", SourceDiagnosticKind::UnresolvedResultAlternatives);
  expectInvalid(R"duj(
function inner() -> Int64 ? Bool!
    1
end
function outer() -> Float64 ? Bool!
    return inner()
end
)duj", SourceDiagnosticKind::DirectResultForwardingMismatch);
  // `return try` deliberately takes ordinary production rather than the
  // direct-forwarding shortcut. DualJ 0.0.1 has no implicit numeric
  // conversion, so the same payload mismatch is rejected by the ordinary
  // result-alternative formation diagnostic instead.
  expectInvalid(R"duj(
function inner() -> Int64 ? Bool!
    1
end
function outer() -> Float64 ? Bool!
    return try inner()
end
)duj", SourceDiagnosticKind::ResultAlternativeTypeMismatch);
  expectInvalid(R"duj(
function g() -> Int64 ? Bool!
    1
end
function f() -> Int64
    handle g()
    case Int64 value
        return value
    end
end
)duj", SourceDiagnosticKind::ResultHandlerMissingCase);
  expectInvalid(R"duj(
function g() -> Int64 ? Bool!
    1
end
function f() -> Int64
    handle g()
    case Int64 value
        return value
    case Bool! error
        return 0
    case Float64 extra
        return 0
    end
end
)duj", SourceDiagnosticKind::ResultHandlerExtraCase);
  expectInvalid(R"duj(
function g() -> Int64 ? Bool!
    1
end
function f() -> Int64
    handle g()
    case Int64 value
        return value
    case Bool! error
        return 0
    case Bool! duplicate
        return 0
    end
end
)duj", SourceDiagnosticKind::ResultHandlerDuplicateCase);
  expectInvalid(R"duj(
function g() -> Int64 ? Bool!
    1
end
function f() -> Int64
    handle g()
    case Int64! value
        return value
    case Bool! error
        return 0
    end
end
)duj", SourceDiagnosticKind::ResultHandlerRoleMismatch);
  expectInvalid(R"duj(
function ordinary() -> Int64
    42
end
function f() -> Int64
    handle ordinary()
    case Int64 value
        return value
    end
end
)duj", SourceDiagnosticKind::ResultHandlerTrivialOrdinaryCall);
  {
    const auto singleError = analyze(R"duj(
function onlyError() -> String!
    "failed"
end
function main() -> Unit
    handle onlyError()
    case String!
    end
end
)duj");
    expect(singleError.unitStatus() == CompilationUnitCheckStatus::Valid);
  }
  expectInvalid(R"duj(
function g() -> Unit ? Bool!
    ()
end
function f() -> Unit
    handle g()
    case Unit value
    case Bool!
    end
end
)duj", SourceDiagnosticKind::UnitResultBinder);
  expectInvalid(R"duj(
function g() -> Int64 ? Unit!
    ()
end
function f() -> Int64
    handle g()
    case Int64 value
        return value
    case Unit! error
        return 0
    end
end
)duj", SourceDiagnosticKind::UnitResultBinder);

  // The parser keeps !/? out of ordinary TypeExpr. Malformed forms are
  // syntax-invalid without crashing; they intentionally have no semantic
  // diagnostic-kind assertion.
  expect(analyze("function f(String! x) -> Int64\n    1\nend\n").unitStatus() ==
         CompilationUnitCheckStatus::Invalid);
  expect(analyze("function f() -> Unit\n    String! x\nend\n").unitStatus() ==
         CompilationUnitCheckStatus::Invalid);
  expect(analyze("function f(Vector<Int64 ? String> x) -> Unit\n    ()\nend\n")
             .unitStatus() == CompilationUnitCheckStatus::Invalid);
  expect(analyze(R"duj(
function g() -> Int64
    1
end
function f() -> Unit
    Int64 x = result g()
end
)duj").unitStatus() == CompilationUnitCheckStatus::Invalid);
  expect(analyze("function f() -> ? Int64\n    1\nend\n").unitStatus() ==
         CompilationUnitCheckStatus::Invalid);
  expect(analyze("function f() -> Int64 ?\n    1\nend\n").unitStatus() ==
         CompilationUnitCheckStatus::Invalid);
  expect(analyze("function f() -> Int64!!\n    1\nend\n").unitStatus() ==
         CompilationUnitCheckStatus::Invalid);

  std::cout << "Result Alternatives v0: " << assertions << " assertions, "
            << failures << " failures\n";
  return failures == 0 ? 0 : 1;
}
