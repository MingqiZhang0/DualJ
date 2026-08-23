// N1.5.1 third pass — semantic-premise (provenance) integrity audit.
//
// One layer above certificate integrity: ProgramAnalysisInstanceId pairs
// artifacts of one SourceProgramSemanticAnalysis LINEAGE. That pairing is
// sound only if every semantic fact covered by the lineage is immutable
// after issuance. These adversaries test whether a caller can copy an
// authentic analysis, mutate its premises, keep the provenance token,
// and obtain authentic downstream artifacts from the mutated copy:
//
//   G1  mutated callEdges     -> weakened Reach_A(e) -> authentic Ready
//   G2  mutated unitStatus    -> Invalid washed out under same token
//   G3  mutated retained external contract -> the second semantic
//       authority moves into the caller-mutable artifact
//
// Pre-fix these are behavioral adversaries (fail-before). Post-fix the
// mutations are NOT EXPRESSIBLE: the analysis is a closed value type,
// so the compile-time assertions below are the proof, and the runtime
// cases certify that honest flows are unchanged.
//
// Also covered:
//   legacy-path retention equivalence (section 7): the legacy
//   SourceKnownCallable -> canonical conversion exists exactly once (in
//   the resolver); retention holds the authority's own canonical
//   declarations verbatim, and legacy-minted identities fail closed at
//   the host join;
//   host exception edge (section 9): a non-std throw (`throw 42`) is
//   contained as EngineFault.

#include "DualJ/Runtime/ReferenceExecutor.h"
#include "DualJ/Runtime/ReferenceExecutionContext.h"
#include "DualJ/Runtime/RuntimeOutputSink.h"
#include "DualJ/Source/StandardHostCallables.h"

#include <cstdint>
#include <iostream>
#include <optional>
#include <source_location>
#include <stdexcept>
#include <string>
#include <string_view>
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
    std::cerr << "failed premise-integrity assertion at " << location.line()
              << '\n';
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

void record(std::string_view label, const ReferenceExecutionResult &result) {
  std::cout << "  [" << label << "] outcome="
            << (result.outcome.kind == ReferenceExecutionOutcomeKind::Normal
                    ? "Normal"
                : result.outcome.kind ==
                        ReferenceExecutionOutcomeKind::EngineFault
                    ? "EngineFault"
                : result.outcome.kind ==
                        ReferenceExecutionOutcomeKind::ResourceExhaustion
                    ? "ResourceExhaustion"
                    : "HostCancellation");
  if (!result.outcome.message.empty())
    std::cout << " message=\"" << result.outcome.message << "\"";
  std::cout << '\n';
}

[[nodiscard]] SourceCanonicalCallableDeclaration makeUnitHostDeclaration(
    std::uint64_t id, std::string name, BuiltinTypeKind parameterKind,
    std::optional<ObservableSemantics> observable = std::nullopt) {
  return SourceCanonicalCallableDeclaration{
      ExternalCallableId{id},
      std::move(name),
      CanonicalCallableContract{
          {FunctionResultValueType::mvm(
              SemanticType::builtin(parameterKind))},
          FunctionResultValueType::unit(),
          {ParameterContract{ContractParameterIndex{0},
                             BoundaryOwnership::CallerRetains,
                             AccessPermission::Read,
                             ShapePermission::ShapeStable,
                             StoragePermission::StorageStable}},
          ResultContract{ResultOwnership::Owned,
                         ResultRelation::semanticallyIndependent()},
          {},
          {},
          {},
          observable.value_or(ObservableSemantics{IoPermission::MayIO,
                                                  PanicPermission::NoPanic,
                                                  NumericContract::Strict}),
          CallableCompletion::NormalOnly,
          std::nullopt}};
}

// -------------------------------------------------------------------
// G1 — same provenance, mutated reachability.
// -------------------------------------------------------------------

constexpr std::string_view premiseSource = R"duj(
function helper() -> Unit
    host_emit(1)
end
function main() -> Unit
    if false
        helper()
    end
end
)duj";

bool adversaryG1() {
  // Compile-time closure: the analysis is a closed value type — not an
  // aggregate, not default-constructible — so no caller can mutate
  // callEdges / unitStatus / externalDeclarations / instanceId after
  // issuance, nor hand-build a divergent artifact around a copied token.
  static_assert(!std::is_aggregate_v<SourceProgramSemanticAnalysis>);
  static_assert(
      !std::is_default_constructible_v<SourceProgramSemanticAnalysis>);
  static_assert(
      std::is_copy_constructible_v<SourceProgramSemanticAnalysis>);
  static_assert(
      std::is_copy_assignable_v<SourceProgramSemanticAnalysis>);
  // Accessors yield const views only: no mutation through them.
  static_assert(std::is_const_v<
                std::remove_reference_t<decltype(*std::declval<
                    const SourceProgramSemanticAnalysis &>()
                        .callEdges().begin())>>);
  static_assert(std::is_const_v<
                std::remove_reference_t<decltype(*std::declval<
                    const SourceProgramSemanticAnalysis &>()
                        .externalDeclarations().begin())>>);

  const std::vector<SourceCanonicalCallableDeclaration> declarations{
      makeUnitHostDeclaration(100, "host_emit", BuiltinTypeKind::Int64)};
  const SourceSemanticAuthorities authorities{{}, allowDiscard,
                                               unknownIteration, declarations};
  auto analysisA = analyzeDualJSourceProgramSemantics(premiseSource,
                                                      authorities);
  expect(analysisA.unitStatus() == CompilationUnitCheckStatus::Valid);

  auto preparation = prepareReferenceProgram(analysisA); // NO host binding
  const ReferenceEngineCapabilityAuthority capability{preparation};
  auto honest = analyzeProgramExecutionReadiness(
      analysisA, SourceEntrySelectionRequest::defaultRootMain(), capability);
  expect(!honest.ready()); // honest: missing binding blocks Ready

  // Copy-lineage law: a copy shares the token AND the (now immutable)
  // premises; readiness over the copy re-derives the SAME NotReady.
  auto analysisB = analysisA;
  expect(analysisB.instanceId() == analysisA.instanceId());
  auto copyReadiness = analyzeProgramExecutionReadiness(
      analysisB, SourceEntrySelectionRequest::defaultRootMain(), capability);
  expect(!copyReadiness.ready());
  return true;
}

// -------------------------------------------------------------------
// G2 — same provenance, mutated unit status. Unit validity is
// reachability-blind; no mutation may wash out Invalid.
// -------------------------------------------------------------------

constexpr std::string_view invalidUnitSource = R"duj(
function broken(Int64 a) -> Int64
    a + true
end
function main() -> Unit
end
)duj";

bool adversaryG2() {
  const SourceSemanticAuthorities authorities{{}, allowDiscard,
                                               unknownIteration, {}};
  auto analysisA =
      analyzeDualJSourceProgramSemantics(invalidUnitSource, authorities);
  expect(analysisA.unitStatus() == CompilationUnitCheckStatus::Invalid);
  if (analysisA.unitStatus() != CompilationUnitCheckStatus::Invalid)
    return false;

  auto preparation = prepareReferenceProgram(analysisA);
  const ReferenceEngineCapabilityAuthority capability{preparation};
  auto honest = analyzeProgramExecutionReadiness(
      analysisA, SourceEntrySelectionRequest::defaultRootMain(), capability);
  expect(!honest.ready()); // Invalid blocks everything, reachability-blind

  // unitStatus is not caller-mutable (G1 static_asserts); a copy keeps
  // the SAME Invalid verdict under the same token.
  auto analysisB = analysisA;
  expect(analysisB.unitStatus() == CompilationUnitCheckStatus::Invalid);
  auto copyReadiness = analyzeProgramExecutionReadiness(
      analysisB, SourceEntrySelectionRequest::defaultRootMain(), capability);
  expect(!copyReadiness.ready());
  return true;
}

// -------------------------------------------------------------------
// G3 — same provenance, mutated retained external contract. The second
// semantic authority must not survive inside the caller-mutable artifact.
// -------------------------------------------------------------------

constexpr std::string_view hostVerbSource = R"duj(
function main() -> Unit
    host_verb(7)
end
)duj";

bool adversaryG3() {
  std::vector<SourceCanonicalCallableDeclaration> declarations{
      makeUnitHostDeclaration(13, "host_verb", BuiltinTypeKind::Int64)};
  const SourceSemanticAuthorities authorities{{}, allowDiscard,
                                               unknownIteration, declarations};
  auto analysisA =
      analyzeDualJSourceProgramSemantics(hostVerbSource, authorities);
  expect(analysisA.unitStatus() == CompilationUnitCheckStatus::Valid);

  // Binding carrying the contract the analysis ACTUALLY used (MayIO).
  auto contractB = makeUnitHostDeclaration(
      13, "host_verb", BuiltinTypeKind::Int64,
      ObservableSemantics{IoPermission::NoIO, PanicPermission::NoPanic,
                          NumericContract::Strict});

  // Post-closure: the retained external contract domain is not
  // caller-mutable (G1 static_asserts), so the second semantic authority
  // cannot be reintroduced through a copied artifact. The honest join
  // with the UNMUTATED lineage works: the binding carries a semantically
  // equal contract copy and execution succeeds.
  std::vector<ReferenceHostCallableBinding> bindings{
      ReferenceHostCallableBinding{declarations.front(), [](std::int64_t) {},
                                   {}}};
  auto preparation = prepareReferenceProgram(analysisA, bindings);
  const ReferenceEngineCapabilityAuthority capability{preparation};
  auto readiness = analyzeProgramExecutionReadiness(
      analysisA, SourceEntrySelectionRequest::defaultRootMain(), capability);
  expect(readiness.ready());
  if (readiness.ready()) {
    auto execution = executeReferenceProgram(preparation,
                                             *readiness.certificate);
    record("G3 honest join", execution);
    expect(execution.isNormal());
  }
  // And a binding carrying the DIFFERENT contract B is rejected against
  // the unmutated lineage (second-pass adversary F, intact).
  std::vector<ReferenceHostCallableBinding> badBindings{
      ReferenceHostCallableBinding{contractB, [](std::int64_t) {}, {}}};
  auto badPreparation = prepareReferenceProgram(analysisA, badBindings);
  expect(badPreparation.findHostCallable(ExternalCallableId{13}) == nullptr);
  return true;
}

// -------------------------------------------------------------------
// Section 7 — legacy-path retention equivalence. The legacy
// SourceKnownCallable -> canonical conversion exists ONLY in the
// resolver; retention holds canonical declarations verbatim. A host
// binding for a legacy-minted positional identity has no retained
// canonical contract and fails closed.
// -------------------------------------------------------------------

bool legacyRetentionEquivalence() {
  constexpr std::string_view source = R"duj(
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
  const SourceSemanticAuthorities authorities{
      legacy, allowDiscard, unknownIteration, {}};
  auto analysis = analyzeDualJSourceProgramSemantics(source, authorities);
  expect(analysis.unitStatus() == CompilationUnitCheckStatus::Valid);
  // Nothing is retained for the legacy path: the canonical retention
  // table holds exactly the authorities' canonical declarations.
  expect(analysis.externalDeclarations().empty());
  // The legacy call was still resolved and recorded (positional id 1).
  bool sawLegacyEdge = false;
  for (const auto &edge : analysis.callEdges())
    if (edge.callee.kind() == ResolvedCallableKind::External)
      sawLegacyEdge = true;
  expect(sawLegacyEdge);
  // A binding for that identity cannot validate: fail closed.
  auto declaration = makeUnitHostDeclaration(1, "read_byte",
                                             BuiltinTypeKind::Int64);
  declaration.contract = CanonicalCallableContract{
      {},
      FunctionResultValueType::mvm(
          SemanticType::builtin(BuiltinTypeKind::Int64)),
      {},
      ResultContract{ResultOwnership::Owned,
                     ResultRelation::semanticallyIndependent()},
      {},
      {},
      {},
      ObservableSemantics{IoPermission::NoIO, PanicPermission::NoPanic,
                          NumericContract::Strict},
      CallableCompletion::NormalOnly,
      FunctionResultTransferMode::Copy};
  std::vector<ReferenceHostCallableBinding> bindings{
      ReferenceHostCallableBinding{declaration, [](std::int64_t) {}, {}}};
  auto preparation = prepareReferenceProgram(analysis, bindings);
  expect(preparation.findHostCallable(ExternalCallableId{1}) == nullptr);
  const auto reason =
      preparation.rejectedHostCallableReason(ExternalCallableId{1});
  expect(reason.has_value());
  if (reason.has_value())
    expect(reason->find("no analysis-lineage") != std::string_view::npos);
  return true;
}

// -------------------------------------------------------------------
// Section 9 — host exception edge: a NON-std throw (`throw 42`) from an
// embedding callback is contained as EngineFault; nothing escapes the
// public execution API. (abort/terminate/signals remain outside the
// mechanically enforceable boundary — trusted embedding model.)
// -------------------------------------------------------------------

bool hostExceptionEdge() {
  const std::vector<SourceCanonicalCallableDeclaration> declarations{
      makeUnitHostDeclaration(100, "host_emit", BuiltinTypeKind::Int64)};
  const SourceSemanticAuthorities authorities{{}, allowDiscard,
                                               unknownIteration, declarations};
  constexpr std::string_view source = R"duj(
function main() -> Unit
    host_emit(1)
end
)duj";
  auto analysis = analyzeDualJSourceProgramSemantics(source, authorities);
  expect(analysis.unitStatus() == CompilationUnitCheckStatus::Valid);
  std::vector<ReferenceHostCallableBinding> bindings;
  for (const auto &declaration : declarations)
    if (declaration.identity == ExternalCallableId{100})
      bindings.push_back(ReferenceHostCallableBinding{
          declaration, [](std::int64_t) { throw 42; }, {}});
  auto preparation = prepareReferenceProgram(analysis, bindings);
  const ReferenceEngineCapabilityAuthority capability{preparation};
  auto readiness = analyzeProgramExecutionReadiness(
      analysis, SourceEntrySelectionRequest::defaultRootMain(), capability);
  expect(readiness.ready());
  if (!readiness.ready())
    return false;
  auto execution =
      executeReferenceProgram(preparation, *readiness.certificate);
  record("host throw-42", execution);
  expect(execution.outcome.kind == ReferenceExecutionOutcomeKind::EngineFault);
  expect(execution.outcome.message.find("host callable implementation") !=
         std::string::npos);
  return true;
}

} // namespace

int main() {
  adversaryG1();
  adversaryG2();
  adversaryG3();
  legacyRetentionEquivalence();
  hostExceptionEdge();

  if (failureCount != 0)
    return 1;
  std::cout << "READINESS_PREMISE_INTEGRITY_PASS assertions="
            << assertionCount << '\n';
  return 0;
}
