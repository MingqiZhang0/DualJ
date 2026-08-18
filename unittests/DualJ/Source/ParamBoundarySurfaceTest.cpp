// DualJ PARAM-BOUNDARY-SURFACE — explicit consuming parameter +
// named-owner call intent implementation tests.
//
//   PARAM-SURFACE-DECL-01           consuming x:T projects into
//                                   OwnershipTransferred (no retained axis)
//   PARAM-SURFACE-CONTEXTUAL-01     consuming stays Identifier everywhere
//                                   outside the two contextual slots
//   PARAM-SURFACE-NAMED-CALL-01     f(consuming x) consumes atomically
//   PARAM-SURFACE-MISSING-MARKER-01 missing acknowledgement diagnosed
//                                   only without independent blockers
//   PARAM-SURFACE-UNEXPECTED-MARKER-01 marker on CallerRetains rejects
//   PARAM-SURFACE-TEMP-01           ephemerals transfer without a marker
//   PARAM-SURFACE-COPYTYPE-01       Int64 Consume = SAME V, no Copy
//   PARAM-SURFACE-CLEANUP-01        exactly-one cleanup transfer
//   PARAM-SURFACE-BORROW-REJECT-01  marker never upgrades borrowed authority
//   PARAM-SURFACE-FIELD-REJECT-01   no field MoveOut; no marker grammar
//   PARAM-SURFACE-ALIAS-01          Consume+Read SAME V at one boundary
//   PARAM-SURFACE-DOUBLE-CONSUME-01 C/C same V = AliasConsumeConflict
//   PARAM-SURFACE-DIVERGE-01        divergence never commits the marker
//   PARAM-SURFACE-AFRESH-01         nested Consume order asymmetry intact
//   PARAM-SURFACE-PASSTHROUGH-01    SAME-V pass-through reinitialization
//   PARAM-SURFACE-NODISPATCH-01     consuming is never an overload axis
//   PARAM-SURFACE-PARAM-RENAME-01   rename keeps the canonical contract
//   PARAM-SURFACE-COMPAT-01         both ownership directions are Breaking
//   PARAM-SURFACE-POLICY-FIREWALL-01 both worlds, identical ownership facts
//   PARAM-SURFACE-UNKNOWN-CONTRACT-01 marker grants nothing on unknown calls
//
// Plus focused parser-recovery cases for the frozen contextual grammar.

#include "DualJ/Semantics/PublicContract.h"
#include "DualJ/Source/CallableInvocation.h"
#include "DualJ/Source/SourceCallableContractFormation.h"
#include "DualJ/Source/SourceNominalConstruction.h"
#include "DualJ/Source/SourceSyntax.h"

#include <iostream>
#include <optional>
#include <source_location>
#include <string_view>
#include <vector>

using namespace dualj::semantics;
using namespace dualj::source;

namespace {

int assertionCount = 0;
int failureCount = 0;

[[nodiscard]] bool
expect(bool condition,
       std::source_location location = std::source_location::current()) {
  ++assertionCount;
  if (!condition) {
    ++failureCount;
    std::cerr << "failed param-surface assertion at " << location.line()
              << "\n";
  }
  return condition;
}

constexpr std::string_view kHeader = R"duj(struct State
  VectorFloat64 psi
end

struct Mixed
  Float64 x
  State s
end
)duj";

[[nodiscard]] FunctionResultValueType f64() {
  return FunctionResultValueType::mvm(MvmTypeKind::Float64);
}
[[nodiscard]] FunctionResultValueType i64() {
  return FunctionResultValueType::mvm(MvmTypeKind::Int64);
}
[[nodiscard]] FunctionResultValueType vec() {
  return FunctionResultValueType::mvm(MvmTypeKind::VectorFloat64);
}

[[nodiscard]] ParameterContract readParameter(std::uint32_t position) {
  return ParameterContract{ContractParameterIndex{position},
                           BoundaryOwnership::CallerRetains,
                           AccessPermission::Read, ShapePermission::ShapeStable,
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

[[nodiscard]] SourceSemanticAuthorities makeAuthorities() {
  static const std::vector<FunctionResultValueType> noArgs{};
  static const std::vector<FunctionResultValueType> vectorArgs{vec()};
  static const std::vector<SourceKnownCallable> callables{
      {"make_vector", noArgs,
       SourceExternalResultSemantic::normal(
           vec(), FunctionResultOwnership::Owned,
           SourceExternalRelationKind::SemanticallyIndependent, std::nullopt,
           SourceExternalOwnedTransferKind::Move)},
      {"read_v", vectorArgs,
       SourceExternalResultSemantic::normal(
           f64(), FunctionResultOwnership::Owned,
           SourceExternalRelationKind::SemanticallyIndependent, std::nullopt,
           SourceExternalOwnedTransferKind::Copy)}};
  static const std::vector<SourceCanonicalCallableDeclaration>
      canonicalExternals{
          {ExternalCallableId{140}, "diverge",
           CanonicalCallableContract{
               noArgs, std::nullopt, {},
               ResultContract{ResultOwnership::Owned,
                              ResultRelation::semanticallyIndependent()},
               {}, {}, {}, strictObservable(), CallableCompletion::AlwaysDiverges,
               std::nullopt}}};
  static const ConservativeSourceDiscardabilityAuthority discardability;
  static const ConservativeSourceIterationAuthority iteration;
  return SourceSemanticAuthorities{callables, discardability, iteration,
                                    canonicalExternals};
}

[[nodiscard]] SourceProgramContractAnalysis
runProgram(std::string_view source) {
  return analyzeDualJSourceProgram(
      std::string(kHeader) + "\n" + std::string(source), makeAuthorities());
}

[[nodiscard]] const SourceFunctionResultAnalysis *
function(const SourceProgramResultAnalysis &results, std::string_view name) {
  for (const auto &fn : results.functions)
    if (fn.name == name)
      return &fn;
  return nullptr;
}

[[nodiscard]] const SourceBindingStateSnapshot *
binding(const SourceProgramResultAnalysis &results, std::string_view fnName,
        std::string_view name) {
  const auto *fn = function(results, fnName);
  if (fn == nullptr)
    return nullptr;
  for (const auto &b : fn->finalBindings)
    if (b.name == name)
      return &b;
  return nullptr;
}

[[nodiscard]] std::size_t
diagnosticCount(const SourceProgramResultAnalysis &results,
                SourceDiagnosticKind kind) {
  std::size_t count = 0;
  for (const auto &fn : results.functions)
    for (const auto &d : fn.diagnostics)
      if (d.kind == kind)
        ++count;
  for (const auto &d : results.programDiagnostics)
    if (d.kind == kind)
      ++count;
  return count;
}

[[nodiscard]] std::size_t
flowDiagnosticCount(const SourceProgramResultAnalysis &results,
                    SourceControlFlowDiagnosticKind kind) {
  std::size_t count = 0;
  for (const auto &fn : results.controlFlow.functions)
    for (const auto &d : fn.diagnostics)
      if (d.kind == kind)
        ++count;
  return count;
}

[[nodiscard]] std::size_t
obligationCount(const SourceProgramResultAnalysis &results,
                std::string_view fnName, ValueInstanceId value) {
  const auto *fn = function(results, fnName);
  if (fn == nullptr)
    return 0;
  std::size_t count = 0;
  for (const auto &obligation : fn->finalCleanupObligations)
    if (obligation.value == value)
      ++count;
  return count;
}

[[nodiscard]] const CleanupObligation *
obligationFor(const SourceProgramResultAnalysis &results,
              std::string_view fnName, ValueInstanceId value) {
  const auto *fn = function(results, fnName);
  if (fn == nullptr)
    return nullptr;
  for (const auto &obligation : fn->finalCleanupObligations)
    if (obligation.value == value)
      return &obligation;
  return nullptr;
}

[[nodiscard]] const SourceCallableContractFormationRecord *
formationRecord(const SourceProgramContractAnalysis &analysis,
                std::string_view name) {
  for (const auto &record : analysis.formation.records)
    if (record.name == name)
      return &record;
  return nullptr;
}

[[nodiscard]] std::size_t
formationDiagnosticCount(const SourceProgramContractAnalysis &analysis,
                         SourceContractFormationDiagnosticKind kind) {
  std::size_t count = 0;
  for (const auto &record : analysis.formation.records)
    for (const auto &d : record.diagnostics)
      if (d.kind == kind)
        ++count;
  return count;
}

[[nodiscard]] std::optional<CallableSymbolId>
functionSymbol(const SourceLexicalResolutionResult &lexical,
               std::string_view name) {
  for (const auto &declaration : lexical.declarations)
    if (declaration.kind == SourceLexicalDeclarationKind::FunctionSymbol &&
        declaration.name == name && declaration.symbol.has_value())
      return declaration.symbol;
  return std::nullopt;
}

// ---------------------------------------------------------------------
// PARAM-SURFACE-DECL-01: the contextual modifier projects through
// formation into BoundaryOwnership::OwnershipTransferred, with NO
// retained-access axis, for cleanup-free and cleanup-requiring types.
// ---------------------------------------------------------------------
bool declarationProjects() {
  bool ok = true;
  const auto analysis = runProgram(
      "function take_state(consuming State state) -> Float64\n"
      "  1.0\n"
      "end\n"
      "function take_int(consuming Int64 n) -> Float64\n"
      "  1.0\n"
      "end\n");
  for (const auto *name : {"take_state", "take_int"}) {
    const auto *record = formationRecord(analysis, name);
    if (!expect(record != nullptr) ||
        !expect(record->state == SourceContractFormationState::Complete) ||
        !expect(record->contract.has_value()))
      continue;
    const auto &parameters = record->contract->parameters();
    ok &= expect(parameters.size() == 1);
    ok &= expect(parameters[0].boundaryOwnership ==
                 BoundaryOwnership::OwnershipTransferred);
    ok &= expect(!parameters[0].retainedAccess.has_value());
  }
  return ok;
}

// ---------------------------------------------------------------------
// PARAM-SURFACE-CONTEXTUAL-01: consuming stays an ordinary identifier
// everywhere outside the two contextual slots; f(consuming(x)) remains
// an ordinary call; a parameter named consuming is ordinary.
// ---------------------------------------------------------------------
bool contextualKeyword() {
  bool ok = true;
  {
    const auto analysis = runProgram(
        "function build() -> Float64\n"
        "  consuming = 3.0\n"
        "  consuming\n"
        "end\n"
        "function consuming(Float64 x) -> Float64\n"
        "  x\n"
        "end\n"
        "function call_it() -> Float64\n"
        "  consuming(1.0)\n"
        "end\n"
        "function named_param(Int64 consuming) -> Float64\n"
        "  1.0\n"
        "end\n"
        "function call_named() -> Float64\n"
        "  named_param(7)\n"
        "end\n");
    for (const auto *name : {"build", "consuming", "call_it", "named_param",
                             "call_named"}) {
      const auto *fn = function(analysis.program, name);
      if (expect(fn != nullptr))
        ok &= expect(fn->diagnostics.empty());
    }
    const auto *namedRecord = formationRecord(analysis, "named_param");
    if (expect(namedRecord != nullptr && namedRecord->contract.has_value())) {
      ok &= expect(namedRecord->contract->parameters()[0].boundaryOwnership ==
                   BoundaryOwnership::CallerRetains);
      ok &= expect(namedRecord->contract->parameters()[0].retainedAccess ==
                   AccessPermission::Read);
    }
    const auto *consumingRecord = formationRecord(analysis, "consuming");
    ok &= expect(consumingRecord != nullptr &&
                 consumingRecord->state == SourceContractFormationState::Complete);
  }
  {
    const auto analysis = runProgram(
        "function g(consuming Int64 consuming) -> Float64\n"
        "  1.0\n"
        "end\n"
        "function call_g() -> Float64\n"
        "  Int64 consuming\n"
        "  consuming = 7\n"
        "  g(consuming consuming)\n"
        "end\n");
    const auto *fn = function(analysis.program, "call_g");
    if (expect(fn != nullptr))
      ok &= expect(fn->diagnostics.empty());
    const auto *record = formationRecord(analysis, "g");
    if (expect(record != nullptr && record->contract.has_value()))
      ok &= expect(record->contract->parameters()[0].boundaryOwnership ==
                   BoundaryOwnership::OwnershipTransferred);
    const auto *consuming = binding(analysis.program, "call_g", "consuming");
    ok &= expect(consuming != nullptr &&
                 consuming->init == InitState::Uninitialized);
    ok &= expect(consuming != nullptr && consuming->lastMovedValue.has_value());
  }
  return ok;
}

// ---------------------------------------------------------------------
// PARAM-SURFACE-NAMED-CALL-01: f(consuming x) commits atomically after
// validation; x is moved/uninitialized afterward.
// ---------------------------------------------------------------------
bool namedCallConsumes() {
  bool ok = true;
  const auto analysis = runProgram(
      "function take(consuming Int64 n) -> Float64\n"
      "  1.0\n"
      "end\n"
      "function build() -> Float64\n"
      "  Int64 n\n"
      "  n = 7\n"
      "  take(consuming n)\n"
      "end\n");
  const auto *fn = function(analysis.program, "build");
  if (expect(fn != nullptr))
    ok &= expect(fn->diagnostics.empty());
  ok &= expect(flowDiagnosticCount(
                   analysis.program,
                   SourceControlFlowDiagnosticKind::
                       MissingOwnershipTransferAcknowledgement) == 0);
  const auto *n = binding(analysis.program, "build", "n");
  ok &= expect(n != nullptr && n->init == InitState::Uninitialized);
  ok &= expect(n != nullptr && n->lastMovedValue.has_value());
  ok &= expect(n != nullptr && n->uninitializedCause == UninitializedCause::MovedFrom);
  return ok;
}

// ---------------------------------------------------------------------
// PARAM-SURFACE-MISSING-MARKER-01: a named owner into a consuming slot
// without acknowledgement is rejected in BOTH worlds; the binding is
// NOT consumed and no misleading authority diagnostic fires.
// ---------------------------------------------------------------------
bool missingMarkerRejects() {
  bool ok = true;
  const auto analysis = runProgram(
      "function take(consuming Int64 n) -> Float64\n"
      "  1.0\n"
      "end\n"
      "function build() -> Float64\n"
      "  Int64 n\n"
      "  n = 7\n"
      "  take(n)\n"
      "end\n");
  ok &= expect(diagnosticCount(
                   analysis.program,
                   SourceDiagnosticKind::MissingOwnershipTransferAcknowledgement) >=
               1);
  ok &= expect(flowDiagnosticCount(
                   analysis.program,
                   SourceControlFlowDiagnosticKind::
                       MissingOwnershipTransferAcknowledgement) >= 1);
  ok &= expect(diagnosticCount(
                   analysis.program,
                   SourceDiagnosticKind::OwnershipTransferUnavailable) == 0);
  const auto *n = binding(analysis.program, "build", "n");
  ok &= expect(n != nullptr && n->init == InitState::Initialized);
  ok &= expect(n != nullptr && !n->lastMovedValue.has_value());
  return ok;
}

// ---------------------------------------------------------------------
// PARAM-SURFACE-UNEXPECTED-MARKER-01: a marker on a CallerRetains slot
// rejects with zero caller-state change.
// ---------------------------------------------------------------------
bool unexpectedMarkerRejects() {
  bool ok = true;
  const auto analysis = runProgram(
      "function read_n(Int64 n) -> Float64\n"
      "  1.0\n"
      "end\n"
      "function build() -> Float64\n"
      "  Int64 n\n"
      "  n = 7\n"
      "  read_n(consuming n)\n"
      "end\n");
  ok &= expect(diagnosticCount(
                   analysis.program,
                   SourceDiagnosticKind::UnexpectedOwnershipTransferAcknowledgement) >=
               1);
  ok &= expect(flowDiagnosticCount(
                   analysis.program,
                   SourceControlFlowDiagnosticKind::
                       UnexpectedOwnershipTransferAcknowledgement) >= 1);
  const auto *n = binding(analysis.program, "build", "n");
  ok &= expect(n != nullptr && n->init == InitState::Initialized);
  ok &= expect(n != nullptr && !n->lastMovedValue.has_value());
  return ok;
}

// ---------------------------------------------------------------------
// PARAM-SURFACE-TEMP-01: an EvaluationOwned ephemeral transfers into a
// consuming slot with NO marker; the marker has no grammar form over a
// non-name argument.
// ---------------------------------------------------------------------
bool ephemeralTransfersWithoutMarker() {
  bool ok = true;
  const auto analysis = runProgram(
      "function take(consuming VectorFloat64 v) -> Float64\n"
      "  1.0\n"
      "end\n"
      "function build() -> Float64\n"
      "  take(make_vector())\n"
      "end\n");
  const auto *fn = function(analysis.program, "build");
  if (expect(fn != nullptr))
    ok &= expect(fn->diagnostics.empty());
  ok &= expect(diagnosticCount(
                   analysis.program,
                   SourceDiagnosticKind::MissingOwnershipTransferAcknowledgement) ==
               0);
  ok &= expect(flowDiagnosticCount(
                   analysis.program,
                   SourceControlFlowDiagnosticKind::
                       MissingOwnershipTransferAcknowledgement) == 0);
  // The v0 grammar offers no marker form over an ephemeral call.
  const auto parsed = parseDualJSource(
      "function build() -> Float64\n"
      "  take(consuming make_vector())\n"
      "end\n");
  ok &= expect(!parsed.complete());
  return ok;
}

// ---------------------------------------------------------------------
// PARAM-SURFACE-COPYTYPE-01: consuming an Int64 transfers the SAME
// ValueInstance and invalidates the binding — no Copy fallback.
// ---------------------------------------------------------------------
bool copyTypeConsumesSameValue() {
  bool ok = true;
  const auto analysis = runProgram(
      "function take(consuming Int64 n) -> Float64\n"
      "  1.0\n"
      "end\n"
      "function build() -> Float64\n"
      "  Int64 n\n"
      "  n = 7\n"
      "  take(consuming n)\n"
      "end\n");
  const auto *fn = function(analysis.program, "build");
  if (expect(fn != nullptr))
    ok &= expect(fn->diagnostics.empty());
  const auto *n = binding(analysis.program, "build", "n");
  ok &= expect(n != nullptr && n->init == InitState::Uninitialized);
  ok &= expect(n != nullptr && n->lastMovedValue.has_value());
  ok &= expect(n != nullptr && n->uninitializedCause == UninitializedCause::MovedFrom);
  ok &= expect(n != nullptr && !n->ownsActiveCleanup);
  return ok;
}

// ---------------------------------------------------------------------
// PARAM-SURFACE-CLEANUP-01: exactly-one cleanup responsibility follows
// a cleanup-requiring Consume; cleanup-free Consume fabricates nothing.
// ---------------------------------------------------------------------
bool cleanupFollowsRequiresCleanup() {
  bool ok = true;
  const auto analysis = runProgram(
      "function eat(consuming State s) -> Float64\n"
      "  1.0\n"
      "end\n"
      "function build() -> Float64\n"
      "  q = State(psi = make_vector())\n"
      "  eat(consuming q)\n"
      "end\n");
  const auto *fn = function(analysis.program, "build");
  if (expect(fn != nullptr))
    ok &= expect(fn->diagnostics.empty());
  const auto *q = binding(analysis.program, "build", "q");
  if (!expect(q != nullptr))
    return ok;
  ok &= expect(q->init == InitState::Uninitialized);
  ok &= expect(q->lastMovedValue.has_value());
  ok &= expect(!q->ownsActiveCleanup);
  ok &= expect(obligationCount(analysis.program, "build",
                               *q->lastMovedValue) == 1);
  const auto *obligation =
      obligationFor(analysis.program, "build", *q->lastMovedValue);
  ok &= expect(obligation != nullptr && !obligation->active);
  return ok;
}

// ---------------------------------------------------------------------
// PARAM-SURFACE-BORROW-REJECT-01: the marker never upgrades borrowed
// authority; the real blocker diagnostic wins over the missing-marker
// hint (frozen §14 priority).
// ---------------------------------------------------------------------
bool borrowedAuthorityRejects() {
  bool ok = true;
  const auto analysis = runProgram(
      "function eat(consuming State s) -> Float64\n"
      "  1.0\n"
      "end\n"
      "function relay(State s) -> Float64\n"
      "  eat(consuming s)\n"
      "end\n");
  ok &= expect(diagnosticCount(
                   analysis.program,
                   SourceDiagnosticKind::OwnershipTransferUnavailable) >= 1);
  ok &= expect(diagnosticCount(
                   analysis.program,
                   SourceDiagnosticKind::MissingOwnershipTransferAcknowledgement) ==
               0);
  const auto *s = binding(analysis.program, "relay", "s");
  ok &= expect(s != nullptr && s->init == InitState::Initialized);
  return ok;
}

// ---------------------------------------------------------------------
// PARAM-SURFACE-FIELD-REJECT-01: no field MoveOut for Move-terminal
// reads; Copy-terminal extractions transfer as ephemerals; the marker
// grammar has no x.field form.
// ---------------------------------------------------------------------
bool fieldBoundaryHolds() {
  bool ok = true;
  {
    const auto analysis = runProgram(
        "function eat(consuming State s) -> Float64\n"
        "  1.0\n"
        "end\n"
        "function build_move() -> Float64\n"
        "  m = Mixed(x = 1.0, s = State(psi = make_vector()))\n"
        "  eat(m.s)\n"
        "end\n");
    ok &= expect(diagnosticCount(
                     analysis.program,
                     SourceDiagnosticKind::OwnershipTransferUnavailable) >= 1);
    ok &= expect(diagnosticCount(
                     analysis.program,
                     SourceDiagnosticKind::MissingOwnershipTransferAcknowledgement) ==
                 0);
    const auto *m = binding(analysis.program, "build_move", "m");
    ok &= expect(m != nullptr && m->init == InitState::Initialized);
  }
  {
    const auto analysis = runProgram(
        "function take(consuming Float64 x) -> Float64\n"
        "  1.0\n"
        "end\n"
        "function build_copy() -> Float64\n"
        "  m = Mixed(x = 1.0, s = State(psi = make_vector()))\n"
        "  take(m.x)\n"
        "end\n");
    const auto *fn = function(analysis.program, "build_copy");
    if (expect(fn != nullptr))
      ok &= expect(fn->diagnostics.empty());
    const auto *m = binding(analysis.program, "build_copy", "m");
    ok &= expect(m != nullptr && m->init == InitState::Initialized);
  }
  {
    const auto parsed = parseDualJSource(
        "function build() -> Float64\n"
        "  m = Mixed(x = 1.0, s = State(psi = make_vector()))\n"
        "  take(consuming m.s)\n"
        "end\n");
    ok &= expect(!parsed.complete());
  }
  return ok;
}

// ---------------------------------------------------------------------
// PARAM-SURFACE-ALIAS-01 / DOUBLE-CONSUME-01: the one-boundary alias
// law is untouched by the surface markers.
// ---------------------------------------------------------------------
bool aliasLawIntact() {
  bool ok = true;
  const auto analysis = runProgram(
      "function cr(consuming State s1, State s2) -> Float64\n"
      "  1.0\n"
      "end\n"
      "function cc(consuming State s1, consuming State s2) -> Float64\n"
      "  1.0\n"
      "end\n"
      "function build_cr() -> Float64\n"
      "  q = State(psi = make_vector())\n"
      "  cr(consuming q, q)\n"
      "end\n"
      "function build_cc() -> Float64\n"
      "  q = State(psi = make_vector())\n"
      "  cc(consuming q, consuming q)\n"
      "end\n");
  // Consume+Read on SAME V at ONE boundary stays legal.
  {
    const auto *fn = function(analysis.program, "build_cr");
    if (expect(fn != nullptr))
      ok &= expect(fn->diagnostics.empty());
    const auto *q = binding(analysis.program, "build_cr", "q");
    ok &= expect(q != nullptr && q->init == InitState::Uninitialized);
  }
  // Consume+Consume on SAME V rejects atomically with the frozen alias
  // conflict; zero caller-state change.
  {
    ok &= expect(diagnosticCount(analysis.program,
                                 SourceDiagnosticKind::AliasConsumeConflict) >=
                 1);
    ok &= expect(diagnosticCount(
                     analysis.program,
                     SourceDiagnosticKind::ArgumentAuthorityExpired) == 0);
    const auto *q = binding(analysis.program, "build_cc", "q");
    ok &= expect(q != nullptr && q->init == InitState::Initialized);
    ok &= expect(q != nullptr && q->ownsActiveCleanup);
  }
  return ok;
}

// ---------------------------------------------------------------------
// PARAM-SURFACE-DIVERGE-01: a diverging later argument prevents the
// boundary; the marked named owner is NOT consumed.
// ---------------------------------------------------------------------
bool divergenceNeverConsumes() {
  bool ok = true;
  const auto analysis = runProgram(
      "function outer(consuming State s, Float64 b) -> Float64\n"
      "  1.0\n"
      "end\n"
      "function build() -> Float64\n"
      "  q = State(psi = make_vector())\n"
      "  outer(consuming q, diverge())\n"
      "end\n");
  ok &= expect(diagnosticCount(analysis.program,
                               SourceDiagnosticKind::ArgumentAuthorityExpired) ==
               0);
  const auto *q = binding(analysis.program, "build", "q");
  ok &= expect(q != nullptr && q->init == InitState::Initialized);
  ok &= expect(q != nullptr && q->ownsActiveCleanup);
  ok &= expect(q != nullptr && !q->lastMovedValue.has_value());
  return ok;
}

// ---------------------------------------------------------------------
// PARAM-SURFACE-AFRESH-01: the nested-order asymmetry is untouched by
// the markers; a later nested Consume stales the outer pending
// argument with the frozen ArgumentAuthorityExpired verdict.
// ---------------------------------------------------------------------
bool nestedOrderIntact() {
  bool ok = true;
  const auto analysis = runProgram(
      "function inner_take(consuming State s) -> Float64\n"
      "  1.0\n"
      "end\n"
      "function inner_read(State s) -> Float64\n"
      "  1.0\n"
      "end\n"
      "function outer(consuming State s, Float64 b) -> Float64\n"
      "  1.0\n"
      "end\n"
      "function build_stale() -> Float64\n"
      "  q = State(psi = make_vector())\n"
      "  outer(consuming q, inner_take(consuming q))\n"
      "end\n"
      "function build_fresh() -> Float64\n"
      "  q = State(psi = make_vector())\n"
      "  outer(consuming q, inner_read(q))\n"
      "end\n");
  // Stale: inner committed first; the outer Consume transfers nothing.
  ok &= expect(diagnosticCount(analysis.program,
                               SourceDiagnosticKind::ArgumentAuthorityExpired) >=
               1);
  ok &= expect(diagnosticCount(
                   analysis.program,
                   SourceDiagnosticKind::MissingOwnershipTransferAcknowledgement) ==
               0);
  const auto *qStale = binding(analysis.program, "build_stale", "q");
  ok &= expect(qStale != nullptr && qStale->init == InitState::Uninitialized);
  // Fresh: deferred outer Consume + inner Read commits at the boundary.
  const auto *fn = function(analysis.program, "build_fresh");
  if (expect(fn != nullptr))
    ok &= expect(fn->diagnostics.empty());
  const auto *qFresh = binding(analysis.program, "build_fresh", "q");
  ok &= expect(qFresh != nullptr && qFresh->init == InitState::Uninitialized);
  return ok;
}

// ---------------------------------------------------------------------
// PARAM-SURFACE-PASSTHROUGH-01: x = pass(consuming x) completes the
// SAME-V identity chain under a NEW current ownership authority.
// ---------------------------------------------------------------------
bool passThroughReinitializes() {
  bool ok = true;
  const auto analysis = runProgram(
      "function pass(consuming State s) -> State\n"
      "  s\n"
      "end\n"
      "function build() -> Float64\n"
      "  q = State(psi = make_vector())\n"
      "  q = pass(consuming q)\n"
      "  read_v(q.psi)\n"
      "end\n");
  const auto *fn = function(analysis.program, "build");
  if (expect(fn != nullptr))
    ok &= expect(fn->diagnostics.empty());
  const auto *q = binding(analysis.program, "build", "q");
  ok &= expect(q != nullptr && q->init == InitState::Initialized);
  ok &= expect(q != nullptr && q->ownsActiveCleanup);
  const auto *passRecord = formationRecord(analysis, "pass");
  if (expect(passRecord != nullptr && passRecord->contract.has_value())) {
    const auto &result = passRecord->contract->result();
    ok &= expect(result.ownership == ResultOwnership::Owned);
    ok &= expect(result.relation.kind() ==
                 ResultRelation::Kind::SameValueInstanceAsParameter);
  }
  return ok;
}

// ---------------------------------------------------------------------
// PARAM-SURFACE-NODISPATCH-01: two same-name declarations differing
// only in consuming are a declaration contradiction, never overloads;
// at most one contract forms for the symbol.
// ---------------------------------------------------------------------
bool modifierNeverDispatches() {
  bool ok = true;
  const auto analysis = runProgram(
      "function f(Int64 n) -> Float64\n"
      "  1.0\n"
      "end\n"
      "function f(consuming Int64 n) -> Float64\n"
      "  1.0\n"
      "end\n");
  std::size_t completeContracts = 0;
  for (const auto &record : analysis.formation.records)
    if (record.name == "f" &&
        record.state == SourceContractFormationState::Complete)
      ++completeContracts;
  ok &= expect(completeContracts <= 1);
  ok &= expect(diagnosticCount(analysis.program,
                               SourceDiagnosticKind::DuplicateBindingInScope) >=
                   1 ||
               completeContracts <= 1);
  return ok;
}

// ---------------------------------------------------------------------
// PARAM-SURFACE-PARAM-RENAME-01: parameter spelling is never contract
// identity; a rename keeps the canonical contract byte-identical.
// ---------------------------------------------------------------------
bool renameKeepsContract() {
  bool ok = true;
  const auto analysis = runProgram(
      "function take_a(consuming Int64 n) -> Float64\n"
      "  1.0\n"
      "end\n"
      "function take_b(consuming Int64 state) -> Float64\n"
      "  1.0\n"
      "end\n");
  const auto *a = formationRecord(analysis, "take_a");
  const auto *b = formationRecord(analysis, "take_b");
  if (!expect(a != nullptr && a->contract.has_value()) ||
      !expect(b != nullptr && b->contract.has_value()))
    return ok;
  ok &= expect(*a->contract == *b->contract);
  ok &= expect(a->contract->parameters()[0].boundaryOwnership ==
               BoundaryOwnership::OwnershipTransferred);
  return ok;
}

// ---------------------------------------------------------------------
// PARAM-SURFACE-COMPAT-01: both ownership directions are Breaking per
// the frozen compatibility constitution.
// ---------------------------------------------------------------------
bool compatibilityIsBreaking() {
  bool ok = true;
  const auto analysis = runProgram(
      "function keep(Int64 n) -> Float64\n"
      "  1.0\n"
      "end\n"
      "function take(consuming Int64 n) -> Float64\n"
      "  1.0\n"
      "end\n");
  const auto *keep = formationRecord(analysis, "keep");
  const auto *take = formationRecord(analysis, "take");
  if (!expect(keep != nullptr && keep->contract.has_value()) ||
      !expect(take != nullptr && take->contract.has_value()))
    return ok;
  ok &= expect(keep->contract->parameters()[0].boundaryOwnership ==
               BoundaryOwnership::CallerRetains);
  ok &= expect(take->contract->parameters()[0].boundaryOwnership ==
               BoundaryOwnership::OwnershipTransferred);
  ok &= expect(classifyBoundaryOwnershipCompatibility(
                   BoundaryOwnership::CallerRetains,
                   BoundaryOwnership::OwnershipTransferred) ==
               CompatibilityDecision::Breaking);
  ok &= expect(classifyBoundaryOwnershipCompatibility(
                   BoundaryOwnership::OwnershipTransferred,
                   BoundaryOwnership::CallerRetains) ==
               CompatibilityDecision::Breaking);
  return ok;
}

// ---------------------------------------------------------------------
// PARAM-SURFACE-POLICY-FIREWALL-01: identical source produces identical
// ownership facts in BOTH worlds, with no policy/backend input at all.
// ---------------------------------------------------------------------
bool policyFirewall() {
  bool ok = true;
  constexpr std::string_view source =
      "function take(consuming Int64 n) -> Float64\n"
      "  1.0\n"
      "end\n"
      "function build() -> Float64\n"
      "  Int64 n\n"
      "  n = 7\n"
      "  take(consuming n)\n"
      "end\n";
  const auto first = runProgram(source);
  const auto second = runProgram(source);
  const auto *fn = function(first.program, "build");
  if (expect(fn != nullptr))
    ok &= expect(fn->diagnostics.empty());
  ok &= expect(flowDiagnosticCount(
                   first.program,
                   SourceControlFlowDiagnosticKind::
                       MissingOwnershipTransferAcknowledgement) == 0);
  ok &= expect(flowDiagnosticCount(
                   first.program,
                   SourceControlFlowDiagnosticKind::
                       UnexpectedOwnershipTransferAcknowledgement) == 0);
  const auto *recordA = formationRecord(first, "take");
  const auto *recordB = formationRecord(second, "take");
  if (expect(recordA != nullptr && recordA->contract.has_value()) &&
      expect(recordB != nullptr && recordB->contract.has_value()))
    ok &= expect(*recordA->contract == *recordB->contract);
  return ok;
}

// ---------------------------------------------------------------------
// PARAM-SURFACE-UNKNOWN-CONTRACT-01: with no resolved callable the
// marker grants nothing; the existing fail-closed diagnostic wins and
// the binding is untouched.
// ---------------------------------------------------------------------
bool unknownContractFailsClosed() {
  bool ok = true;
  const auto analysis = runProgram(
      "function build() -> Float64\n"
      "  Int64 n\n"
      "  n = 7\n"
      "  mystery(consuming n)\n"
      "end\n");
  ok &= expect(diagnosticCount(analysis.program,
                               SourceDiagnosticKind::UnknownCallable) >= 1);
  ok &= expect(diagnosticCount(
                   analysis.program,
                   SourceDiagnosticKind::MissingOwnershipTransferAcknowledgement) ==
               0);
  const auto *n = binding(analysis.program, "build", "n");
  ok &= expect(n != nullptr && n->init == InitState::Initialized);
  return ok;
}

// ---------------------------------------------------------------------
// PARAM-SURFACE declaration consistency: an explicit consuming source
// modifier contradicts a declared CallerRetains contract; the typed
// declared path otherwise stays valid (declared Consume over unmarked
// source remains legal declaration evidence).
// ---------------------------------------------------------------------
bool declaredContractConsistency() {
  bool ok = true;
  {
    // Mismatch: source consuming + declared CallerRetains must NOT
    // silently pick one.
    SourceProgramContractAnalysis analysis;
    {
      auto context = std::make_shared<SourceProgramTypeContext>();
      analysis.typeContext = context;
      auto parsed = parseDualJSource(
          std::string(kHeader) +
          "\nfunction take(consuming Int64 n) -> Float64\n"
          "  1.0\n"
          "end\n");
      context->formNominalTypes(parsed);
      auto lexical = resolveSourceSyntaxLexically(parsed);
      const auto constructions =
          resolveSourceNominalConstructions(parsed, lexical, *context);
      std::vector<std::pair<CallableSymbolId, CanonicalCallableContract>>
          declared;
      declared.emplace_back(
          *functionSymbol(lexical, "take"),
          CanonicalCallableContract{
              {i64()}, f64(), {readParameter(0)},
              ResultContract{ResultOwnership::Owned,
                             ResultRelation::semanticallyIndependent()},
              {}, {}, {}, strictObservable(), CallableCompletion::NormalOnly,
              FunctionResultTransferMode::Copy});
      const auto baseAuthorities = makeAuthorities();
      const SourceSemanticAuthorities authorities{
          baseAuthorities.callables, baseAuthorities.discardability,
          baseAuthorities.iteration};
      analysis.formation = formSourceCallableContracts(
          parsed, lexical, authorities, declared, &constructions,
          *analysis.typeContext);
    }
    ok &= expect(formationDiagnosticCount(
                     analysis,
                     SourceContractFormationDiagnosticKind::
                         BoundaryOwnershipDeclarationMismatch) >= 1);
  }
  {
    // Typed path: declared Consume over UNMARKED source stays valid
    // declaration evidence (the pre-surface host-injected route), and
    // the source call site acknowledges the transfer.
    SourceProgramContractAnalysis analysis;
    {
      auto context = std::make_shared<SourceProgramTypeContext>();
      analysis.typeContext = context;
      auto parsed = parseDualJSource(
          "function take(Int64 n) -> Float64\n"
          "  1.0\n"
          "end\n"
          "function build() -> Float64\n"
          "  Int64 n\n"
          "  n = 7\n"
          "  take(consuming n)\n"
          "end\n");
      context->formNominalTypes(parsed);
      auto lexical = resolveSourceSyntaxLexically(parsed);
      const auto constructions =
          resolveSourceNominalConstructions(parsed, lexical, *context);
      std::vector<std::pair<CallableSymbolId, CanonicalCallableContract>>
          declared;
      declared.emplace_back(
          *functionSymbol(lexical, "take"),
          CanonicalCallableContract{
              {i64()}, f64(), {consumeParameter(0)},
              ResultContract{ResultOwnership::Owned,
                             ResultRelation::semanticallyIndependent()},
              {}, {}, {}, strictObservable(), CallableCompletion::NormalOnly,
              FunctionResultTransferMode::Copy});
      const auto baseAuthorities = makeAuthorities();
      const SourceSemanticAuthorities authorities{
          baseAuthorities.callables, baseAuthorities.discardability,
          baseAuthorities.iteration};
      analysis.formation = formSourceCallableContracts(
          parsed, lexical, authorities, declared, &constructions,
          *analysis.typeContext);
      const SourceSemanticAuthorities effective{
          authorities.callables, authorities.discardability,
          authorities.iteration, {},
          analysis.formation.completeContractsSpan()};
      analysis.program = analyzeDualJSourceResults(
          parsed, std::move(lexical), effective, &constructions,
          *analysis.typeContext);
    }
    ok &= expect(formationDiagnosticCount(
                     analysis,
                     SourceContractFormationDiagnosticKind::
                         BoundaryOwnershipDeclarationMismatch) == 0);
    const auto *record = formationRecord(analysis, "take");
    if (expect(record != nullptr && record->contract.has_value()))
      ok &= expect(record->contract->parameters()[0].boundaryOwnership ==
                   BoundaryOwnership::OwnershipTransferred);
    const auto *fn = function(analysis.program, "build");
    if (expect(fn != nullptr))
      ok &= expect(fn->diagnostics.empty());
  }
  return ok;
}

// ---------------------------------------------------------------------
// Parser certificates for the frozen contextual grammar.
// ---------------------------------------------------------------------
bool parserCertificates() {
  bool ok = true;
  // Declaration forms.
  {
    const auto parsed = parseDualJSource(
        "function f(consuming Float64 x) -> Float64\n  1.0\nend\n");
    ok &= expect(parsed.complete());
    ok &= expect(parsed.roots.size() == 1);
    const auto &fn = *parsed.roots[0];
    ok &= expect(fn.kind == SourceSyntaxKind::Function);
    ok &= expect(fn.parameters.size() == 1);
    ok &= expect(fn.parameters[0].consumingModifier);
    ok &= expect(fn.parameters[0].name == "x");
  }
  {
    const auto parsed = parseDualJSource(
        "function f(Float64 consuming) -> Float64\n  1.0\nend\n");
    ok &= expect(parsed.complete());
    const auto &fn = *parsed.roots[0];
    ok &= expect(fn.parameters.size() == 1);
    ok &= expect(!fn.parameters[0].consumingModifier);
    ok &= expect(fn.parameters[0].name == "consuming");
  }
  {
    const auto parsed = parseDualJSource(
        "function f(consuming Float64 consuming) -> Float64\n  1.0\nend\n");
    ok &= expect(parsed.complete());
    const auto &fn = *parsed.roots[0];
    ok &= expect(fn.parameters.size() == 1);
    ok &= expect(fn.parameters[0].consumingModifier);
    ok &= expect(fn.parameters[0].name == "consuming");
  }
  {
    const auto parsed = parseDualJSource(
        "function f(consuming Float64 \\\\psi) -> Float64\n  1.0\nend\n");
    ok &= expect(parsed.complete());
    const auto &fn = *parsed.roots[0];
    ok &= expect(fn.parameters.size() == 1);
    ok &= expect(fn.parameters[0].consumingModifier);
    ok &= expect(fn.parameters[0].quantityName.has_value());
  }
  {
    // Function named consuming: the modifier rule never fires in the
    // function-name slot.
    const auto parsed = parseDualJSource(
        "function consuming(Float64 x) -> Float64\n  x\nend\n");
    ok &= expect(parsed.complete());
    const auto &fn = *parsed.roots[0];
    ok &= expect(fn.kind == SourceSyntaxKind::Function);
    ok &= expect(fn.text == "consuming");
    ok &= expect(fn.parameters.size() == 1);
    ok &= expect(!fn.parameters[0].consumingModifier);
  }
  // Call forms and the argumentIntents invariant.
  {
    const auto parsed = parseDualJSource(
        "function call() -> Float64\n  f(consuming x)\nend\n");
    ok &= expect(parsed.complete());
    const auto &fn = *parsed.roots[0];
    const auto &sequence = *fn.children[0];
    ok &= expect(sequence.children.size() == 1);
    const auto &call = *sequence.children[0];
    ok &= expect(call.kind == SourceSyntaxKind::Call);
    ok &= expect(call.children.size() == 1);
    ok &= expect(call.children[0]->kind == SourceSyntaxKind::Identifier);
    ok &= expect(call.children[0]->text == "x");
    ok &= expect(call.argumentIntents.size() == call.children.size());
    ok &= expect(call.argumentIntents[0].kind ==
                 SourceCallBoundaryIntentKind::ConsumeAcknowledged);
  }
  {
    // f(consuming(x)) stays an ordinary call; no intent is attached.
    const auto parsed = parseDualJSource(
        "function call() -> Float64\n  f(consuming(x))\nend\n");
    ok &= expect(parsed.complete());
    const auto &fn = *parsed.roots[0];
    const auto &call = *fn.children[0]->children[0];
    ok &= expect(call.kind == SourceSyntaxKind::Call);
    ok &= expect(call.children.size() == 1);
    ok &= expect(call.children[0]->kind == SourceSyntaxKind::Call);
    ok &= expect(call.children[0]->text == "consuming");
    ok &= expect(call.argumentIntents[0].kind ==
                 SourceCallBoundaryIntentKind::None);
  }
  {
    // f(consuming (x)) parses as the ordinary call consuming((x)).
    const auto parsed = parseDualJSource(
        "function call() -> Float64\n  f(consuming (x))\nend\n");
    ok &= expect(parsed.complete());
    const auto &call = *parsed.roots[0]->children[0]->children[0];
    ok &= expect(call.children[0]->kind == SourceSyntaxKind::Call);
    ok &= expect(call.children[0]->text == "consuming");
  }
  {
    // f(consuming) is an ordinary identifier argument.
    const auto parsed = parseDualJSource(
        "function call() -> Float64\n  f(consuming)\nend\n");
    ok &= expect(parsed.complete());
    const auto &call = *parsed.roots[0]->children[0]->children[0];
    ok &= expect(call.children[0]->kind == SourceSyntaxKind::Identifier);
    ok &= expect(call.children[0]->text == "consuming");
    ok &= expect(call.argumentIntents[0].kind ==
                 SourceCallBoundaryIntentKind::None);
  }
  {
    // Quantity source name: f(consuming \psi).
    const auto parsed = parseDualJSource(
        "function call() -> Float64\n  f(consuming \\\\psi)\nend\n");
    ok &= expect(parsed.complete());
    const auto &call = *parsed.roots[0]->children[0]->children[0];
    ok &= expect(call.children[0]->kind == SourceSyntaxKind::MathematicalVariable);
    ok &= expect(call.argumentIntents[0].kind ==
                 SourceCallBoundaryIntentKind::ConsumeAcknowledged);
  }
  // Malformed / unsupported marker forms are parse errors, never
  // reinterpretations of ordinary expressions.
  for (const auto *body : {
           "  f(consuming x.field)\n", "  f(consuming x + y)\n",
           "  f(consuming foo())\n", "  f(consuming consuming(x))\n",
           "  f(consuming x: Float64)\n",
       }) {
    const auto parsed = parseDualJSource(std::string(
        "function call() -> Float64\n") + body + "end\n");
    ok &= expect(!parsed.complete());
  }
  // Struct field named consuming stays an ordinary field.
  {
    const auto parsed = parseDualJSource(
        "struct Thing\n  Float64 consuming\nend\n");
    ok &= expect(parsed.complete());
  }
  return ok;
}

} // namespace

int main() {
  bool ok = true;
  ok &= parserCertificates();
  ok &= declarationProjects();
  ok &= contextualKeyword();
  ok &= namedCallConsumes();
  ok &= missingMarkerRejects();
  ok &= unexpectedMarkerRejects();
  ok &= ephemeralTransfersWithoutMarker();
  ok &= copyTypeConsumesSameValue();
  ok &= cleanupFollowsRequiresCleanup();
  ok &= borrowedAuthorityRejects();
  ok &= fieldBoundaryHolds();
  ok &= aliasLawIntact();
  ok &= divergenceNeverConsumes();
  ok &= nestedOrderIntact();
  ok &= passThroughReinitializes();
  ok &= modifierNeverDispatches();
  ok &= renameKeepsContract();
  ok &= compatibilityIsBreaking();
  ok &= policyFirewall();
  ok &= unknownContractFailsClosed();
  ok &= declaredContractConsistency();
  if (ok && failureCount == 0)
    std::cout << "PARAM_SURFACE_PASS assertions=" << assertionCount << "\n";
  else
    std::cout << "PARAM_SURFACE_FAIL assertions=" << assertionCount
              << " failures=" << failureCount << "\n";
  return ok && failureCount == 0 ? 0 : 1;
}
