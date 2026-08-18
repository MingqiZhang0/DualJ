// DualJ STEP236-AFRESH — semantic argument-authority freshness tests.
//
//   STEP236-FRESH-DIRECT-CONSUME-01   direct source Read goes stale after
//                                     a later Consume
//   STEP236-FRESH-DIRECT-MUTATE-01    direct source stays fresh after a
//                                     later retained Mutate
//   STEP236-FRESH-COPYFIELD-01        Copy field result stays fresh after
//                                     root Consume
//   STEP236-FRESH-MOVEFIELD-01        borrowed Move field goes stale after
//                                     root Consume
//   STEP236-FRESH-COPYTYPE-01         direct Int64 source is stale after
//                                     Consume (no Copy fallback)
//   STEP236-FRESH-BINARY-01           x + 0 stays independent after x
//                                     Consume
//   STEP236-FRESH-BORROWED-CALL-01    borrowed SameValue/View result
//                                     expires with its root
//   STEP236-FRESH-INDEPENDENT-CALL-01 S3 independent result survives
//                                     source Consume
//   STEP236-FRESH-PASSTHROUGH-01      Owned SameValue pass-through has a
//                                     NEW valid authority with SAME V
//   STEP236-FRESH-NONRESURRECT-01     old x observation stays stale
//                                     despite the SAME-V pass-through
//   STEP236-FRESH-SAMEBOUNDARY-01     Consume+Read alias at ONE boundary
//                                     stays legal
//   STEP236-FRESH-CC-ATOMIC-01        C/C same-V rejects with zero outer
//                                     mutation, distinct from freshness
//   STEP236-FRESH-TEMP-01             evaluation-owned ephemeral stays
//                                     valid through later arguments
//   STEP236-FRESH-DIVERGE-01          diverging later argument prevents
//                                     the boundary; no deferred Consume
//   STEP236-FRESH-FLOW-PARITY-01      flow and concrete evaluator produce
//                                     the same freshness verdict
//
// Kernel-level certificates drive applyCanonicalCallSite directly;
// pipeline certificates run the production formation/result pipeline
// with declared canonical contracts (the frozen Consume category).

#include "DualJ/Source/SourceCallableContractFormation.h"
#include "DualJ/Source/SourceFieldRead.h"
#include "DualJ/Source/SourceNominalConstruction.h"

#include <iostream>
#include <memory>
#include <optional>
#include <source_location>
#include <string_view>
#include <utility>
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
    std::cerr << "failed step236-afresh assertion at " << location.line()
              << "\n";
  }
  return condition;
}

constexpr std::string_view kHeader = R"duj(struct Position
  Float64 x
  Float64 y
end

struct State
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
[[nodiscard]] FunctionResultValueType nominal(SemanticType type) {
  return FunctionResultValueType::mvm(type);
}

[[nodiscard]] ParameterContract readParameter(std::uint32_t position) {
  return ParameterContract{ContractParameterIndex{position},
                           BoundaryOwnership::CallerRetains,
                           AccessPermission::Read, ShapePermission::ShapeStable,
                           StoragePermission::StorageStable};
}
[[nodiscard]] ParameterContract mutateParameter(std::uint32_t position) {
  return ParameterContract{ContractParameterIndex{position},
                           BoundaryOwnership::CallerRetains,
                           AccessPermission::Mutate,
                           ShapePermission::ShapeStable,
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

// Builtin-typed canonical externals (static storage — full pipeline).
[[nodiscard]] SourceSemanticAuthorities makeAuthorities() {
  static const std::vector<FunctionResultValueType> noArgs{};
  static const std::vector<FunctionResultValueType> vectorArgs{vec()};
  static const std::vector<FunctionResultValueType> intArgs{i64()};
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
          {ExternalCallableId{40}, "eat",
           CanonicalCallableContract{
               {vec()}, f64(), {consumeParameter(0)},
               ResultContract{ResultOwnership::Owned,
                              ResultRelation::semanticallyIndependent()},
               {}, {}, {}, strictObservable(), CallableCompletion::NormalOnly,
               FunctionResultTransferMode::Copy}},
          {ExternalCallableId{41}, "eat_int",
           CanonicalCallableContract{
               {i64()}, f64(), {consumeParameter(0)},
               ResultContract{ResultOwnership::Owned,
                              ResultRelation::semanticallyIndependent()},
               {}, {}, {}, strictObservable(), CallableCompletion::NormalOnly,
               FunctionResultTransferMode::Copy}},
          {ExternalCallableId{42}, "bump",
           CanonicalCallableContract{
               {vec()}, f64(), {mutateParameter(0)},
               ResultContract{ResultOwnership::Owned,
                              ResultRelation::semanticallyIndependent()},
               {}, {}, {}, strictObservable(), CallableCompletion::NormalOnly,
               FunctionResultTransferMode::Copy}},
          {ExternalCallableId{43}, "diverge",
           CanonicalCallableContract{
               noArgs, std::nullopt, {},
               ResultContract{ResultOwnership::Owned,
                              ResultRelation::semanticallyIndependent()},
               {}, {}, {}, strictObservable(),
               CallableCompletion::AlwaysDiverges, std::nullopt}}};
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

// Manual production-lineage pipeline with a TEST-OWNED type context so
// declared contracts and nominal-typed canonical externals carry THIS
// analysis' nominal identities (the S4 pattern).
[[nodiscard]] SourceProgramContractAnalysis
runDeclared(
    std::string_view source,
    const std::vector<std::pair<CallableSymbolId, CanonicalCallableContract>>
        &declared,
    const std::vector<SourceCanonicalCallableDeclaration> &extraExternals = {}) {
  SourceProgramContractAnalysis result;
  auto context = std::make_shared<SourceProgramTypeContext>();
  result.typeContext = context;
  auto parsed = parseDualJSource(std::string(kHeader) + "\n" +
                                 std::string(source));
  context->formNominalTypes(parsed);
  auto lexical = resolveSourceSyntaxLexically(parsed);
  const auto constructions =
      resolveSourceNominalConstructions(parsed, lexical, *context);
  const auto baseAuthorities = makeAuthorities();
  std::vector<SourceCanonicalCallableDeclaration> externals = extraExternals;
  const SourceSemanticAuthorities authorities{
      baseAuthorities.callables, baseAuthorities.discardability,
      baseAuthorities.iteration, externals};
  result.formation = formSourceCallableContracts(
      parsed, lexical, authorities, declared, &constructions,
      *result.typeContext);
  const SourceSemanticAuthorities effective{
      authorities.callables, authorities.discardability, authorities.iteration,
      authorities.canonicalCallables, result.formation.completeContractsSpan()};
  result.program = analyzeDualJSourceResults(
      parsed, std::move(lexical), effective, &constructions,
      *result.typeContext);
  return result;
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
// Kernel-level certificates: the witness classes validate directly.
// ---------------------------------------------------------------------
bool kernelWitnessCertificates() {
  bool ok = true;
  const auto kernelContract = CanonicalCallableContract{
      {vec()}, f64(), {consumeParameter(0)},
      ResultContract{ResultOwnership::Owned,
                     ResultRelation::semanticallyIndependent()},
      {}, {}, {}, strictObservable(), CallableCompletion::NormalOnly,
      FunctionResultTransferMode::Copy};
  const ResolvedCallable callable{
      ResolvedCallableIdentity::external(ExternalCallableId{7}),
      kernelContract};
  const SourceSpan span{1, 2, 3, 4};

  // A: stale DirectSource — the post-eval caller state shows the
  // binding consumed. The observation-level facts still claim Owned.
  {
    std::vector<CallCallerBindingState> caller{
        {BindingId{1}, MvmTypeKind::VectorFloat64, InitState::Uninitialized,
         IdentityState::none(), IdentityState::none(),
         CallArgumentOwnership::Unknown, false,
         CallCapabilityValidity::Valid}};
    const auto witness = std::make_shared<ArgumentAuthorityWitness>(
        ArgumentAuthorityWitness::directSource(
            BindingId{1}, ValueInstanceId{11}));
    std::vector<EvaluatedCallArgument> arguments{{
        vec(), IdentityState::exact(ValueInstanceId{11}),
        IdentityState::exact(ValueInstanceId{11}), BindingId{1},
        CallArgumentOwnership::Owned, true, false,
        CallCapabilityValidity::Valid, span, std::nullopt, witness}};
    const auto applied = applyCanonicalCallSite(callable, arguments, caller,
                                                span);
    ok &= expect(!applied.application.has_value());
    ok &= expect(applied.diagnostic.has_value() &&
                 applied.diagnostic->kind ==
                     CallSiteDiagnosticKind::ArgumentAuthorityExpired);
    ok &= expect(caller[0].init == InitState::Uninitialized); // unchanged
  }
  // B: evaluation-owned witness stays fresh regardless of any stale
  // unrelated caller binding (SAME-V pass-through: new authority).
  {
    std::vector<CallCallerBindingState> caller{
        {BindingId{1}, MvmTypeKind::VectorFloat64, InitState::Uninitialized,
         IdentityState::none(), IdentityState::none(),
         CallArgumentOwnership::Unknown, false,
         CallCapabilityValidity::Valid}};
    const auto witness = std::make_shared<ArgumentAuthorityWitness>(
        ArgumentAuthorityWitness::evaluationOwned());
    std::vector<EvaluatedCallArgument> arguments{{
        vec(), IdentityState::exact(ValueInstanceId{11}),
        IdentityState::exact(ValueInstanceId{11}), std::nullopt,
        CallArgumentOwnership::Owned, true, true,
        CallCapabilityValidity::Valid, span, std::nullopt, witness}};
    const auto applied = applyCanonicalCallSite(callable, arguments, caller,
                                                span);
    ok &= expect(applied.application.has_value());
  }
  // C: a borrowed-capability witness whose folded root is stale fails
  // closed through the nested witness.
  {
    std::vector<CallCallerBindingState> caller{
        {BindingId{1}, MvmTypeKind::VectorFloat64, InitState::Uninitialized,
         IdentityState::none(), IdentityState::none(),
         CallArgumentOwnership::Unknown, false,
         CallCapabilityValidity::Valid}};
    auto root = std::make_shared<ArgumentAuthorityWitness>(
        ArgumentAuthorityWitness::directSource(
            BindingId{1}, ValueInstanceId{11}));
    const auto witness = std::make_shared<ArgumentAuthorityWitness>(
        ArgumentAuthorityWitness::borrowed(std::move(root)));
    std::vector<EvaluatedCallArgument> arguments{{
        vec(), IdentityState::exact(ValueInstanceId{11}),
        IdentityState::exact(ValueInstanceId{11}), std::nullopt,
        CallArgumentOwnership::Borrowed, false, true,
        CallCapabilityValidity::Valid, span, std::nullopt, witness}};
    const auto applied = applyCanonicalCallSite(callable, arguments, caller,
                                                span);
    ok &= expect(!applied.application.has_value() &&
                 applied.diagnostic.has_value() &&
                 applied.diagnostic->kind ==
                     CallSiteDiagnosticKind::ArgumentAuthorityExpired);
  }
  // D: an unwitnessed borrowed argument fails closed (no authority).
  {
    std::vector<CallCallerBindingState> caller{};
    std::vector<EvaluatedCallArgument> arguments{{
        vec(), IdentityState::exact(ValueInstanceId{11}),
        IdentityState::exact(ValueInstanceId{11}), std::nullopt,
        CallArgumentOwnership::Borrowed, false, true,
        CallCapabilityValidity::Valid, span, std::nullopt, nullptr}};
    const auto applied = applyCanonicalCallSite(callable, arguments, caller,
                                                span);
    ok &= expect(!applied.application.has_value() &&
                 applied.diagnostic.has_value() &&
                 applied.diagnostic->kind ==
                     CallSiteDiagnosticKind::ArgumentAuthorityExpired);
  }
  // E: a fresh DirectSource (post-eval current, same identity) passes
  // and the ordinary Consume machinery proceeds unchanged.
  {
    std::vector<CallCallerBindingState> caller{
        {BindingId{1}, MvmTypeKind::VectorFloat64, InitState::Initialized,
         IdentityState::exact(ValueInstanceId{11}),
         IdentityState::exact(ValueInstanceId{11}),
         CallArgumentOwnership::Owned, true, CallCapabilityValidity::Valid}};
    const auto witness = std::make_shared<ArgumentAuthorityWitness>(
        ArgumentAuthorityWitness::directSource(
            BindingId{1}, ValueInstanceId{11}));
    std::vector<EvaluatedCallArgument> arguments{{
        vec(), IdentityState::exact(ValueInstanceId{11}),
        IdentityState::exact(ValueInstanceId{11}), BindingId{1},
        CallArgumentOwnership::Owned, true, false,
        CallCapabilityValidity::Valid, span, std::nullopt, witness}};
    const auto applied = applyCanonicalCallSite(callable, arguments, caller,
                                                span);
    ok &= expect(applied.application.has_value());
    ok &= expect(applied.application->postCallerState[0].init ==
                 InitState::Uninitialized); // committed normally
  }
  return ok;
}

// ---------------------------------------------------------------------
// STEP236-FRESH-DIRECT-CONSUME-01 + FLOW-PARITY-01: a direct-source Read
// observation is stale after a later nested Consume — the SAME verdict
// in the flow world and the concrete world.
// ---------------------------------------------------------------------
bool directConsumeStale() {
  bool ok = true;
  const auto analysis = runProgram(
      "function pair_v(VectorFloat64 a, Float64 b) -> Float64\n"
      "  b\n"
      "end\n"
      "function build() -> Float64\n"
      "  q = make_vector()\n"
      "  r = pair_v(q, eat(consuming q))\n"
      "  r\n"
      "end\n");
  ok &= expect(diagnosticCount(analysis.program,
                               SourceDiagnosticKind::ArgumentAuthorityExpired) >=
               1);
  ok &= expect(flowDiagnosticCount(
                   analysis.program,
                   SourceControlFlowDiagnosticKind::ArgumentAuthorityExpired) >=
               1);
  const auto *fn = function(analysis.program, "build");
  if (expect(fn != nullptr)) {
    const auto *q = binding(analysis.program, "build", "q");
    ok &= expect(q != nullptr && q->init == InitState::Uninitialized);
    ok &= expect(q != nullptr && q->lastMovedValue.has_value());
    const auto *r = binding(analysis.program, "build", "r");
    ok &= expect(r == nullptr || r->init != InitState::Initialized);
  }
  return ok;
}

// ---------------------------------------------------------------------
// STEP236-FRESH-DIRECT-MUTATE-01: a retained nested Mutate keeps the
// direct-source authority fresh (contents may differ; identity intact).
// ---------------------------------------------------------------------
bool directMutateFresh() {
  bool ok = true;
  const auto analysis = runProgram(
      "function pair_v(VectorFloat64 a, Float64 b) -> Float64\n"
      "  b\n"
      "end\n"
      "function build() -> Float64\n"
      "  q = make_vector()\n"
      "  r = pair_v(q, bump(q))\n"
      "  r\n"
      "end\n");
  ok &= expect(diagnosticCount(analysis.program,
                               SourceDiagnosticKind::ArgumentAuthorityExpired) ==
               0);
  const auto *fn = function(analysis.program, "build");
  if (expect(fn != nullptr))
    ok &= expect(fn->diagnostics.empty());
  const auto *q = binding(analysis.program, "build", "q");
  const auto *r = binding(analysis.program, "build", "r");
  ok &= expect(q != nullptr && q->init == InitState::Initialized);
  ok &= expect(r != nullptr && r->init == InitState::Initialized);
  return ok;
}

// ---------------------------------------------------------------------
// STEP236-FRESH-COPYTYPE-01: a direct Int64 source is stale after a
// nested Consume — AssignmentMode is never a freshness authority.
// STEP236-FRESH-BINARY-01: x + 0 stays independent after x Consume.
// ---------------------------------------------------------------------
bool copyTypeAndBinaryContrast() {
  bool ok = true;
  {
    const auto analysis = runProgram(
        "function pair_64(Int64 a, Float64 b) -> Float64\n"
        "  b\n"
        "end\n"
        "function build() -> Float64\n"
        "  Int64 n\n"
        "  n = 1\n"
        "  r = pair_64(n, eat_int(consuming n))\n"
        "  r\n"
        "end\n");
    ok &= expect(diagnosticCount(analysis.program,
                                 SourceDiagnosticKind::ArgumentAuthorityExpired) >=
                 1);
    const auto *n = binding(analysis.program, "build", "n");
    ok &= expect(n != nullptr && n->init == InitState::Uninitialized);
    ok &= expect(n != nullptr && n->lastMovedValue.has_value());
  }
  {
    const auto analysis = runProgram(
        "function pair_64(Int64 a, Float64 b) -> Float64\n"
        "  b\n"
        "end\n"
        "function build() -> Float64\n"
        "  Int64 n\n"
        "  n = 1\n"
        "  r = pair_64(n + 0, eat_int(consuming n))\n"
        "  r\n"
        "end\n");
    ok &= expect(diagnosticCount(analysis.program,
                                 SourceDiagnosticKind::ArgumentAuthorityExpired) ==
                 0);
    const auto *fn = function(analysis.program, "build");
    if (expect(fn != nullptr))
      ok &= expect(fn->diagnostics.empty());
    const auto *n = binding(analysis.program, "build", "n");
    const auto *r = binding(analysis.program, "build", "r");
    ok &= expect(n != nullptr && n->init == InitState::Uninitialized);
    ok &= expect(r != nullptr && r->init == InitState::Initialized);
  }
  return ok;
}

// ---------------------------------------------------------------------
// STEP236-FRESH-COPYFIELD-01 / MOVEFIELD-01: same FieldAccess syntax,
// opposite freshness — decided by the frozen S2 realization law, never
// by AST shape.
// ---------------------------------------------------------------------
bool copyFieldAndMoveFieldContrast() {
  bool ok = true;
  SourceProgramContractAnalysis analysis;
  {
    auto context = std::make_shared<SourceProgramTypeContext>();
    analysis.typeContext = context;
    auto parsed = parseDualJSource(
        std::string(kHeader) +
        "\nfunction make_state() -> State\n"
        "  State(psi = make_vector())\n"
        "end\n"
        "function want_float(Float64 v, Float64 f) -> Float64\n"
        "  f\n"
        "end\n"
        "function want_state(State st, Float64 f) -> Float64\n"
        "  f\n"
        "end\n"
        "function take_mixed(Mixed m) -> Float64\n"
        "  1.0\n"
        "end\n"
        "function build_copy() -> Float64\n"
        "  m = Mixed(x = 1.0, s = make_state())\n"
        "  r = want_float(m.x, take_mixed(consuming m))\n"
        "  r\n"
        "end\n"
        "function build_move() -> Float64\n"
        "  m = Mixed(x = 1.0, s = make_state())\n"
        "  r = want_state(m.s, take_mixed(consuming m))\n"
        "  r\n"
        "end\n"
        "function build_move_control() -> Float64\n"
        "  m = Mixed(x = 1.0, s = make_state())\n"
        "  r = want_state(m.s, 1.0)\n"
        "  r\n"
        "end\n");
    context->formNominalTypes(parsed);
    auto lexical = resolveSourceSyntaxLexically(parsed);
    const auto constructions =
        resolveSourceNominalConstructions(parsed, lexical, *context);
    const auto mixed = SemanticType::nominal(
        context->findNominalType("Mixed")->instance);
    std::vector<std::pair<CallableSymbolId, CanonicalCallableContract>>
        declared;
    declared.emplace_back(
        *functionSymbol(lexical, "take_mixed"),
        CanonicalCallableContract{
            {FunctionResultValueType::mvm(mixed)}, f64(), {consumeParameter(0)},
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
  // COPYFIELD: fresh — the extraction is an independent value.
  {
    const auto *fn = function(analysis.program, "build_copy");
    if (expect(fn != nullptr))
      ok &= expect(fn->diagnostics.empty());
    const auto *m = binding(analysis.program, "build_copy", "m");
    const auto *r = binding(analysis.program, "build_copy", "r");
    ok &= expect(m != nullptr && m->init == InitState::Uninitialized);
    ok &= expect(r != nullptr && r->init == InitState::Initialized);
  }
  // MOVEFIELD: stale — the borrow dies with the root.
  {
    ok &= expect(diagnosticCount(analysis.program,
                                 SourceDiagnosticKind::ArgumentAuthorityExpired) >=
                 1);
    const auto *fn = function(analysis.program, "build_move");
    if (expect(fn != nullptr)) {
      const auto *m = binding(analysis.program, "build_move", "m");
      ok &= expect(m != nullptr && m->init == InitState::Uninitialized);
    }
  }
  // Control: the borrow with no later Consume stays fresh.
  {
    const auto *fn = function(analysis.program, "build_move_control");
    if (expect(fn != nullptr))
      ok &= expect(fn->diagnostics.empty());
    const auto *m = binding(analysis.program, "build_move_control", "m");
    ok &= expect(m != nullptr && m->init == InitState::Initialized);
  }
  return ok;
}

// ---------------------------------------------------------------------
// STEP236-FRESH-BORROWED-CALL-01: borrowed SameValue/View call results
// expire with their folded authority root.
// ---------------------------------------------------------------------
bool borrowedCallResultExpires() {
  bool ok = true;
  SourceProgramContractAnalysis analysis;
  {
    auto context = std::make_shared<SourceProgramTypeContext>();
    analysis.typeContext = context;
    auto parsed = parseDualJSource(
        std::string(kHeader) +
        "\nfunction make_state() -> State\n"
        "  State(psi = make_vector())\n"
        "end\n"
        "function want_state(State st, Float64 f) -> Float64\n"
        "  f\n"
        "end\n"
        "function build() -> Float64\n"
        "  q = make_state()\n"
        "  r = want_state(same_state(q), eat_state(consuming q))\n"
        "  r\n"
        "end\n"
        "function build_view() -> Float64\n"
        "  q = make_state()\n"
        "  r = want_state(view_state(q), eat_state(consuming q))\n"
        "  r\n"
        "end\n"
        "function build_control() -> Float64\n"
        "  q = make_state()\n"
        "  r = want_state(same_state(q), 1.0)\n"
        "  r\n"
        "end\n");
    context->formNominalTypes(parsed);
    auto lexical = resolveSourceSyntaxLexically(parsed);
    const auto constructions =
        resolveSourceNominalConstructions(parsed, lexical, *context);
    const auto state = SemanticType::nominal(
        context->findNominalType("State")->instance);
    const auto stateArgs =
        std::vector<FunctionResultValueType>{nominal(state)};
    const std::vector<SourceCanonicalCallableDeclaration> externals{
        {ExternalCallableId{50}, "same_state",
         CanonicalCallableContract{
             stateArgs, nominal(state), {readParameter(0)},
             ResultContract{ResultOwnership::Borrowed,
                            ResultRelation::sameValueInstanceAs(
                                ContractParameterIndex{0})},
             {LifetimeDependency{
                 ContractEntityRef::result(),
                 ContractEntityRef::parameter(ContractParameterIndex{0})}},
             {}, {}, strictObservable(), CallableCompletion::NormalOnly,
             std::nullopt}},
        {ExternalCallableId{51}, "view_state",
         CanonicalCallableContract{
             stateArgs, nominal(state), {readParameter(0)},
             ResultContract{ResultOwnership::Borrowed,
                            ResultRelation::viewOf(
                                ContractParameterIndex{0})},
             {LifetimeDependency{
                 ContractEntityRef::result(),
                 ContractEntityRef::parameter(ContractParameterIndex{0})}},
             {}, {}, strictObservable(), CallableCompletion::NormalOnly,
             std::nullopt}},
        {ExternalCallableId{52}, "eat_state",
         CanonicalCallableContract{
             stateArgs, f64(), {consumeParameter(0)},
             ResultContract{ResultOwnership::Owned,
                            ResultRelation::semanticallyIndependent()},
             {}, {}, {}, strictObservable(), CallableCompletion::NormalOnly,
             FunctionResultTransferMode::Copy}}};
    const auto baseAuthorities = makeAuthorities();
    const SourceSemanticAuthorities authorities{
        baseAuthorities.callables, baseAuthorities.discardability,
        baseAuthorities.iteration, externals};
    analysis.formation = formSourceCallableContracts(
        parsed, lexical, authorities, {}, &constructions,
        *analysis.typeContext);
    const SourceSemanticAuthorities effective{
        authorities.callables, authorities.discardability,
        authorities.iteration, externals,
        analysis.formation.completeContractsSpan()};
    analysis.program = analyzeDualJSourceResults(
        parsed, std::move(lexical), effective, &constructions,
        *analysis.typeContext);
  }
  ok &= expect(diagnosticCount(analysis.program,
                               SourceDiagnosticKind::ArgumentAuthorityExpired) >=
               2); // build + build_view both stale
  {
    const auto *fn = function(analysis.program, "build_control");
    if (expect(fn != nullptr))
      ok &= expect(fn->diagnostics.empty());
    const auto *q = binding(analysis.program, "build_control", "q");
    ok &= expect(q != nullptr && q->init == InitState::Initialized);
  }
  return ok;
}

// ---------------------------------------------------------------------
// STEP236-FRESH-INDEPENDENT-CALL-01 + TEMP-01: S3-independent results
// and owned ephemerals keep their own evaluation authority through
// later arguments.
// ---------------------------------------------------------------------
bool independentAndTemporaryFresh() {
  bool ok = true;
  const auto analysis = runProgram(
      "function make_state() -> State\n"
      "  State(psi = make_vector())\n"
      "end\n"
      "function want_state(State st, Float64 f) -> Float64\n"
      "  f\n"
      "end\n"
      "function build_ind() -> Float64\n"
      "  q = make_vector()\n"
      "  r = want_state(make_state(), eat(consuming q))\n"
      "  r\n"
      "end\n"
      "function build_temp() -> Float64\n"
      "  Int64 n\n"
      "  n = 1\n"
      "  r = want_state(make_state(), eat_int(consuming n))\n"
      "  r\n"
      "end\n");
  ok &= expect(diagnosticCount(analysis.program,
                               SourceDiagnosticKind::ArgumentAuthorityExpired) ==
               0);
  for (const auto *name : {"build_ind", "build_temp"}) {
    const auto *fn = function(analysis.program, name);
    if (expect(fn != nullptr))
      ok &= expect(fn->diagnostics.empty());
    const auto *r = binding(analysis.program, name, "r");
    ok &= expect(r != nullptr && r->init == InitState::Initialized);
  }
  const auto *q = binding(analysis.program, "build_ind", "q");
  const auto *n = binding(analysis.program, "build_temp", "n");
  ok &= expect(q != nullptr && q->init == InitState::Uninitialized);
  ok &= expect(n != nullptr && n->init == InitState::Uninitialized);
  return ok;
}

// ---------------------------------------------------------------------
// STEP236-FRESH-PASSTHROUGH-01 / NONRESURRECT-01: Owned SAME-V
// pass-through carries a NEW current authority; an OLD observation of
// the consumed source is never revived.
// ---------------------------------------------------------------------
bool passThroughAndNonResurrection() {
  bool ok = true;
  SourceProgramContractAnalysis analysis;
  {
    auto context = std::make_shared<SourceProgramTypeContext>();
    analysis.typeContext = context;
    auto parsed = parseDualJSource(
        std::string(kHeader) +
        "\nfunction pass_state(State st) -> State\n"
        "  st\n"
        "end\n"
        "function outer_c(State st, Float64 f) -> Float64\n"
        "  f\n"
        "end\n"
        "function want_state(State st, Float64 f) -> Float64\n"
        "  f\n"
        "end\n"
        "function want_pair(State st, State st2) -> Float64\n"
        "  1.0\n"
        "end\n"
        "function build_pass() -> Float64\n"
        "  q = State(psi = make_vector())\n"
        "  p = pass_state(consuming q)\n"
        "  r = outer_c(consuming p, 1.0)\n"
        "  r\n"
        "end\n"
        "function build_resurrect() -> Float64\n"
        "  q = State(psi = make_vector())\n"
        "  r = want_pair(q, pass_state(consuming q))\n"
        "  r\n"
        "end\n");
    context->formNominalTypes(parsed);
    auto lexical = resolveSourceSyntaxLexically(parsed);
    const auto constructions =
        resolveSourceNominalConstructions(parsed, lexical, *context);
    const auto state = SemanticType::nominal(
        context->findNominalType("State")->instance);
    std::vector<std::pair<CallableSymbolId, CanonicalCallableContract>>
        declared;
    declared.emplace_back(
        *functionSymbol(lexical, "pass_state"),
        CanonicalCallableContract{
            {FunctionResultValueType::mvm(state)},
            FunctionResultValueType::mvm(state), {consumeParameter(0)},
            ResultContract{ResultOwnership::Owned,
                           ResultRelation::sameValueInstanceAs(
                               ContractParameterIndex{0})},
            {}, {}, {}, strictObservable(), CallableCompletion::NormalOnly,
            FunctionResultTransferMode::Move});
    declared.emplace_back(
        *functionSymbol(lexical, "outer_c"),
        CanonicalCallableContract{
            {FunctionResultValueType::mvm(state), f64()},
            f64(), {consumeParameter(0), readParameter(1)},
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
  // PASSTHROUGH: SAME V under the NEW result authority is consumable.
  {
    const auto *fn = function(analysis.program, "build_pass");
    if (expect(fn != nullptr))
      ok &= expect(fn->diagnostics.empty());
    const auto *q = binding(analysis.program, "build_pass", "q");
    const auto *p = binding(analysis.program, "build_pass", "p");
    const auto *r = binding(analysis.program, "build_pass", "r");
    if (!expect(q != nullptr) || !expect(p != nullptr) ||
        !expect(r != nullptr))
      return false;
    ok &= expect(q->init == InitState::Uninitialized);
    ok &= expect(q->lastMovedValue.has_value());
    ok &= expect(p->init == InitState::Uninitialized); // consumed by outer
    ok &= expect(p->lastMovedValue.has_value());
    // SAME ValueInstance across the whole chain: q.V == p.V.
    ok &= expect(*q->lastMovedValue == *p->lastMovedValue);
    ok &= expect(r->init == InitState::Initialized);
  }
  // NONRESURRECT: the OLD q observation stays stale even though the
  // SAME V now lives under the pass-through result authority.
  {
    ok &= expect(diagnosticCount(analysis.program,
                                 SourceDiagnosticKind::ArgumentAuthorityExpired) >=
                 1);
    const auto *fn = function(analysis.program, "build_resurrect");
    if (expect(fn != nullptr)) {
      const auto *q = binding(analysis.program, "build_resurrect", "q");
      ok &= expect(q != nullptr && q->init == InitState::Uninitialized);
      const auto *r = binding(analysis.program, "build_resurrect", "r");
      ok &= expect(r == nullptr || r->init != InitState::Initialized);
    }
  }
  return ok;
}

// ---------------------------------------------------------------------
// STEP236-FRESH-SAMEBOUNDARY-01 / CC-ATOMIC-01: the one-boundary alias
// law and the C/C atomic rejection are untouched by freshness.
// ---------------------------------------------------------------------
bool sameBoundaryAndCcAtomic() {
  bool ok = true;
  SourceProgramContractAnalysis analysis;
  {
    auto context = std::make_shared<SourceProgramTypeContext>();
    analysis.typeContext = context;
    auto parsed = parseDualJSource(
        std::string(kHeader) +
        "\nfunction cr_pair(State s1, State s2) -> Float64\n"
        "  read_v(s2.psi)\n"
        "end\n"
        "function cc_pair(State s1, State s2) -> Float64\n"
        "  1.0\n"
        "end\n"
        "function build_cr() -> Float64\n"
        "  q = State(psi = make_vector())\n"
        "  r = cr_pair(consuming q, q)\n"
        "  r\n"
        "end\n"
        "function build_cc() -> Float64\n"
        "  q = State(psi = make_vector())\n"
        "  r = cc_pair(consuming q, consuming q)\n"
        "  r\n"
        "end\n");
    context->formNominalTypes(parsed);
    auto lexical = resolveSourceSyntaxLexically(parsed);
    const auto constructions =
        resolveSourceNominalConstructions(parsed, lexical, *context);
    const auto state = SemanticType::nominal(
        context->findNominalType("State")->instance);
    std::vector<std::pair<CallableSymbolId, CanonicalCallableContract>>
        declared;
    declared.emplace_back(
        *functionSymbol(lexical, "cr_pair"),
        CanonicalCallableContract{
            {FunctionResultValueType::mvm(state),
             FunctionResultValueType::mvm(state)},
            f64(), {consumeParameter(0), readParameter(1)},
            ResultContract{ResultOwnership::Owned,
                           ResultRelation::semanticallyIndependent()},
            {}, {}, {}, strictObservable(), CallableCompletion::NormalOnly,
            FunctionResultTransferMode::Copy});
    declared.emplace_back(
        *functionSymbol(lexical, "cc_pair"),
        CanonicalCallableContract{
            {FunctionResultValueType::mvm(state),
             FunctionResultValueType::mvm(state)},
            f64(), {consumeParameter(0), consumeParameter(1)},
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
  // SAMEBOUNDARY: Consume+Read on SAME V at ONE boundary stays legal.
  {
    const auto *fn = function(analysis.program, "build_cr");
    if (expect(fn != nullptr))
      ok &= expect(fn->diagnostics.empty());
    const auto *q = binding(analysis.program, "build_cr", "q");
    const auto *r = binding(analysis.program, "build_cr", "r");
    ok &= expect(q != nullptr && q->init == InitState::Uninitialized);
    ok &= expect(r != nullptr && r->init == InitState::Initialized);
    // build_cr itself carries no alias-conflict diagnostic (its empty
    // diagnostics already prove the one-boundary legality).
    std::size_t crConflicts = 0;
    if (fn != nullptr)
      for (const auto &d : fn->diagnostics)
        if (d.kind == SourceDiagnosticKind::AliasConsumeConflict)
          ++crConflicts;
    ok &= expect(crConflicts == 0);
  }
  // CC-ATOMIC: C/C same-V rejects with ZERO mutation; the verdict is
  // the frozen alias conflict, NOT a freshness expiry.
  {
    ok &= expect(diagnosticCount(analysis.program,
                                 SourceDiagnosticKind::AliasConsumeConflict) >=
                 1);
    ok &= expect(diagnosticCount(analysis.program,
                                 SourceDiagnosticKind::ArgumentAuthorityExpired) ==
                 0);
    const auto *q = binding(analysis.program, "build_cc", "q");
    ok &= expect(q != nullptr && q->init == InitState::Initialized);
    ok &= expect(q != nullptr && q->ownsActiveCleanup);
  }
  return ok;
}

// ---------------------------------------------------------------------
// STEP236-FRESH-DIVERGE-01: a diverging later argument prevents the
// outer boundary entirely; nothing is deferred-consumed and no
// freshness verdict fires.
// ---------------------------------------------------------------------
bool divergencePreventsBoundary() {
  bool ok = true;
  const auto analysis = runProgram(
      "function pair_64(Int64 a, Float64 b) -> Float64\n"
      "  b\n"
      "end\n"
      "function build() -> Float64\n"
      "  Int64 n\n"
      "  n = 1\n"
      "  pair_64(n, diverge())\n"
      "end\n");
  ok &= expect(diagnosticCount(analysis.program,
                               SourceDiagnosticKind::ArgumentAuthorityExpired) ==
               0);
  const auto *n = binding(analysis.program, "build", "n");
  ok &= expect(n != nullptr && n->init == InitState::Initialized);
  ok &= expect(!n->lastMovedValue.has_value());
  const auto *record = [&]() {
    for (const auto &r : analysis.formation.records)
      if (r.name == "build")
        return &r;
    return static_cast<const SourceCallableContractFormationRecord *>(
        nullptr);
  }();
  ok &= expect(record != nullptr &&
               record->state == SourceContractFormationState::Complete);
  return ok;
}

} // namespace

int main() {
  bool ok = true;
  ok &= kernelWitnessCertificates();
  ok &= directConsumeStale();
  ok &= directMutateFresh();
  ok &= copyTypeAndBinaryContrast();
  ok &= copyFieldAndMoveFieldContrast();
  ok &= borrowedCallResultExpires();
  ok &= independentAndTemporaryFresh();
  ok &= passThroughAndNonResurrection();
  ok &= sameBoundaryAndCcAtomic();
  ok &= divergencePreventsBoundary();
  if (ok && failureCount == 0)
    std::cout << "ARGUMENT_FRESHNESS_PASS assertions=" << assertionCount << "\n";
  else
    std::cout << "ARGUMENT_FRESHNESS_FAIL assertions=" << assertionCount
              << " failures=" << failureCount << "\n";
  return ok && failureCount == 0 ? 0 : 1;
}
