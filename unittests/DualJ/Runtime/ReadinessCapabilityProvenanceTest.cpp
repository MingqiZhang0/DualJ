// N1.5.1 readiness/capability provenance adversarial audit.
//
// Step 238-B binds a readiness certificate to its ANALYSIS lineage
// (ProgramAnalysisInstanceId). N1.5.1 asks the next question: is a Ready
// certificate also bound to the EXECUTION CAPABILITY against which Ready
// was proven? Two preparations of ONE analysis can differ in execution
// capability (host runtime bindings are preparation inputs), so analysis
// provenance alone cannot carry the certificate's engine condition:
//
//   certificate says: every reachable callable is supported by the
//   authority Ready was proven against.
//
// Replaying that certificate against a capability-DIFFERENT preparation
// of the same analysis must be rejected at the preparation/certificate
// boundary, BEFORE execution — never degrade into a deep EngineFault at
// the point of use, and NEVER silently complete Normal when the
// unsupported callable happens to be unreachable at runtime.
//
// Adversaries:
//   A  same analysis, preparation without the host binding the
//      certificate's capability had;
//   B  synthetic test authority claiming support the real preparation
//      does not have, same analysis provenance;
//   C  same analysis, two capability-EQUIVALENT preparations: the
//      legitimate case that must keep working (capability equivalence,
//      not artifact identity, is the invariant).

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
    std::cerr << "failed readiness-capability-provenance assertion at "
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

// ADVERSARY B authority: a synthetic test authority that claims support
// for EVERY resolved callable. The Source layer permits this for tests;
// the certificate it issues is genuinely Ready under THIS authority.
class OptimisticSyntheticAuthority final
    : public SourceExecutionCapabilityAuthority {
public:
  [[nodiscard]] SourceExecutionAvailabilityAnswer
  queryExecutionAvailability(ResolvedCallableIdentity) const override {
    return {SourceExecutionAvailability::Supported, {}};
  }
};

AllowDiscard allowDiscard;
UnknownIteration unknownIteration;

[[nodiscard]] ReferenceExecutionControls tracedControls() {
  ReferenceExecutionControls controls;
  controls.traceEnabled = true;
  return controls;
}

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
                    : "HostCancellation")
            << " traceEvents=" << result.trace.size();
  if (!result.outcome.message.empty())
    std::cout << " message=\"" << result.outcome.message << "\"";
  std::cout << '\n';
}

// Forward declaration: the shared host-declaration helper is defined
// below; adversary A needs it for its test-owned host_emit callable.
[[nodiscard]] SourceCanonicalCallableDeclaration makeUnitHostDeclaration(
    std::uint64_t id, std::string name, BuiltinTypeKind parameterKind,
    std::optional<ObservableSemantics> observable = std::nullopt);

// -------------------------------------------------------------------
// ADVERSARY A — same analysis, different host capabilities.
//
// One Valid program whose reachable closure includes the test-owned
// host callable host_emit (the standard host-callable set is empty
// since Gate B.1). preparation A carries the host binding;
// preparation B does not. The Ready certificate is issued against
// capability A, then intentionally replayed against preparation B.
// -------------------------------------------------------------------

constexpr std::string_view hostSource = R"duj(
function emit() -> Unit
    host_emit(42)
end
function main() -> Unit
    emit()
end
)duj";

// Same shape, but the unbacked host call sits behind a runtime-false
// condition: static call-graph reachability still covers it (readiness
// legitimately requires support), yet execution never reaches it.
constexpr std::string_view hostSourceUnreached = R"duj(
function emit() -> Unit
    host_emit(42)
end
function main() -> Unit
    if false
        emit()
    end
end
)duj";

bool adversaryA() {
  const std::vector<SourceCanonicalCallableDeclaration> declarations{
      makeUnitHostDeclaration(100, "host_emit", BuiltinTypeKind::Int64)};
  const SourceSemanticAuthorities authorities{{}, allowDiscard,
                                               unknownIteration, declarations};

  auto buildPreparationWithBinding =
      [&](const SourceProgramSemanticAnalysis &analysis) {
        std::vector<ReferenceHostCallableBinding> bindings;
        for (const auto &declaration : declarations)
          if (declaration.identity == ExternalCallableId{100})
            bindings.push_back(ReferenceHostCallableBinding{
                declaration, [](std::int64_t) {}, {}});
        return prepareReferenceProgram(analysis, bindings);
      };

  // --- A0: honest pairing with capability B stays NotReady. ---
  {
    auto analysis = analyzeDualJSourceProgramSemantics(hostSource,
                                                       authorities);
    expect(analysis.unitStatus() == CompilationUnitCheckStatus::Valid);
    auto preparationB = prepareReferenceProgram(analysis);
    const ReferenceEngineCapabilityAuthority capabilityB{preparationB};
    auto readinessB = analyzeProgramExecutionReadiness(
        analysis, SourceEntrySelectionRequest::defaultRootMain(),
        capabilityB);
    expect(!readinessB.ready());
    bool sawMissingBinding = false;
    for (const auto &diagnostic : readinessB.diagnostics)
      if (diagnostic.kind == SourceProgramReadinessDiagnosticKind::
                                 ReachableExecutionBindingMissing)
        sawMissingBinding = true;
    expect(sawMissingBinding);
  }

  for (const auto &[label, source] :
       {std::pair{"A1-reached", hostSource},
        std::pair{"A2-unreached", hostSourceUnreached}}) {
    auto analysis = analyzeDualJSourceProgramSemantics(source, authorities);
    expect(analysis.unitStatus() == CompilationUnitCheckStatus::Valid);
    auto preparationA = buildPreparationWithBinding(analysis);
    auto preparationB = prepareReferenceProgram(analysis); // no bindings
    expect(preparationA.analysisInstanceId() ==
           preparationB.analysisInstanceId());

    const ReferenceEngineCapabilityAuthority capabilityA{preparationA};
    auto readinessA = analyzeProgramExecutionReadiness(
        analysis, SourceEntrySelectionRequest::defaultRootMain(),
        capabilityA);
    expect(readinessA.ready());
    if (!readinessA.ready())
      continue;

    // Sanity: the honest pairing executes normally.
    auto honest = executeReferenceProgram(preparationA,
                                          *readinessA.certificate,
                                          tracedControls());
    record(std::string(label) + " honest(A,A)", honest);
    expect(honest.isNormal());

    // THE REPLAY: certificate proven under capability A, preparation B.
    auto replayed = executeReferenceProgram(preparationB,
                                            *readinessA.certificate,
                                            tracedControls());
    record(std::string(label) + " replay(B,certA)", replayed);
    // Intended contract: fail-closed EngineFault at the
    // preparation/certificate boundary, BEFORE any execution step — the
    // certificate's reachable-capability claims do not hold of this
    // preparation. Never a deep point-of-use fault, never silent Normal.
    expect(replayed.outcome.kind == ReferenceExecutionOutcomeKind::EngineFault);
    expect(replayed.trace.empty());
    expect(replayed.outcome.message.find(
               "readiness certificate capability mismatch") !=
           std::string::npos);
  }
  return true;
}

// -------------------------------------------------------------------
// ADVERSARY B — synthetic capability vs the Reference preparation.
//
// One Valid program with a reachable internal callable the Reference
// engine cannot prepare (Int64 division). The REAL capability authority
// (correctly) refuses Ready. A synthetic test authority claims support;
// the certificate it issues shares the SAME analysis provenance. The
// Reference executor must not honor that certificate's capability claim.
// -------------------------------------------------------------------

constexpr std::string_view syntheticSource = R"duj(
function half(Int64 a) -> Int64
    a / 2
end
function main() -> Unit
    discard half(4)
end
)duj";

constexpr std::string_view syntheticSourceUnreached = R"duj(
function half(Int64 a) -> Int64
    a / 2
end
function main() -> Unit
    if false
        discard half(4)
    end
end
)duj";

bool adversaryB() {
  const SourceSemanticAuthorities authorities{{}, allowDiscard,
                                               unknownIteration, {}};
  const OptimisticSyntheticAuthority optimistic;

  for (const auto &[label, source] :
       {std::pair{"B1-reached", syntheticSource},
        std::pair{"B2-unreached", syntheticSourceUnreached}}) {
    auto analysis = analyzeDualJSourceProgramSemantics(source, authorities);
    expect(analysis.unitStatus() == CompilationUnitCheckStatus::Valid);
    auto preparation = prepareReferenceProgram(analysis);

    // The real authority honestly refuses: half is not preparable.
    const ReferenceEngineCapabilityAuthority real{preparation};
    auto realReadiness = analyzeProgramExecutionReadiness(
        analysis, SourceEntrySelectionRequest::defaultRootMain(), real);
    expect(!realReadiness.ready());

    // The synthetic authority proves Ready under its own claims.
    auto syntheticReadiness = analyzeProgramExecutionReadiness(
        analysis, SourceEntrySelectionRequest::defaultRootMain(),
        optimistic);
    expect(syntheticReadiness.ready());
    if (!syntheticReadiness.ready())
      continue;
    expect(syntheticReadiness.certificate->instanceId() ==
           preparation.analysisInstanceId());

    auto replayed = executeReferenceProgram(
        preparation, *syntheticReadiness.certificate, tracedControls());
    record(std::string(label) + " replay(real,certSynthetic)", replayed);
    // Same intended contract as adversary A.
    expect(replayed.outcome.kind == ReferenceExecutionOutcomeKind::EngineFault);
    expect(replayed.trace.empty());
    expect(replayed.outcome.message.find(
               "readiness certificate capability mismatch") !=
           std::string::npos);
  }
  return true;
}

// -------------------------------------------------------------------
// ADVERSARY C — same analysis, capability-EQUIVALENT preparations.
//
// Two independently built preparations with identical host bindings are
// execution-capability equivalent. A certificate proven against one must
// remain usable with the other: the invariant is capability equivalence,
// not artifact identity. No new identity coupling may be introduced.
// -------------------------------------------------------------------

bool adversaryC() {
  const std::vector<SourceCanonicalCallableDeclaration> declarations{
      makeUnitHostDeclaration(100, "host_emit", BuiltinTypeKind::Int64)};
  const SourceSemanticAuthorities authorities{{}, allowDiscard,
                                               unknownIteration, declarations};
  auto analysis = analyzeDualJSourceProgramSemantics(hostSource, authorities);
  expect(analysis.unitStatus() == CompilationUnitCheckStatus::Valid);

  auto buildBound = [&]() {
    std::vector<ReferenceHostCallableBinding> bindings;
    for (const auto &declaration : declarations)
      if (declaration.identity == ExternalCallableId{100})
        bindings.push_back(ReferenceHostCallableBinding{
            declaration, [](std::int64_t) {}, {}});
    return prepareReferenceProgram(analysis, bindings);
  };
  auto preparationA = buildBound();
  auto preparationB = buildBound();

  const ReferenceEngineCapabilityAuthority capabilityA{preparationA};
  auto readinessA = analyzeProgramExecutionReadiness(
      analysis, SourceEntrySelectionRequest::defaultRootMain(), capabilityA);
  expect(readinessA.ready());
  if (!readinessA.ready())
    return false;

  auto crossExecution = executeReferenceProgram(preparationB,
                                                *readinessA.certificate,
                                                tracedControls());
  record("C cross(capA-cert, prepB)", crossExecution);
  expect(crossExecution.isNormal());
  return true;
}

// -------------------------------------------------------------------
// Shared helper: one (paramType) -> Unit canonical host declaration in
// the standard v0 shape (CallerRetains/Read, MayIO, NormalOnly), with an
// optional observable-semantics override for adversary F.
// -------------------------------------------------------------------

[[nodiscard]] SourceCanonicalCallableDeclaration makeUnitHostDeclaration(
    std::uint64_t id, std::string name, BuiltinTypeKind parameterKind,
    std::optional<ObservableSemantics> observable) {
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

[[nodiscard]] SourceCanonicalCallableDeclaration
makePairHostDeclaration(std::uint64_t id, std::string name) {
  const auto int64Type = FunctionResultValueType::mvm(
      SemanticType::builtin(BuiltinTypeKind::Int64));
  return SourceCanonicalCallableDeclaration{
      ExternalCallableId{id},
      std::move(name),
      CanonicalCallableContract{
          {int64Type, int64Type},
          FunctionResultValueType::unit(),
          {ParameterContract{ContractParameterIndex{0},
                             BoundaryOwnership::CallerRetains,
                             AccessPermission::Read,
                             ShapePermission::ShapeStable,
                             StoragePermission::StorageStable},
           ParameterContract{ContractParameterIndex{1},
                             BoundaryOwnership::CallerRetains,
                             AccessPermission::Read,
                             ShapePermission::ShapeStable,
                             StoragePermission::StorageStable}},
          ResultContract{ResultOwnership::Owned,
                         ResultRelation::semanticallyIndependent()},
          {},
          {},
          {},
          ObservableSemantics{IoPermission::MayIO, PanicPermission::NoPanic,
                              NumericContract::Strict},
          CallableCompletion::NormalOnly,
          std::nullopt}};
}

// -------------------------------------------------------------------
// ADVERSARY D — certificate requirement integrity.
//
// The certificate's reachable vectors ARE the proof statement
// (Req(C) = Reach_A(entry)). If a caller could copy a certificate and
// shrink its requirements, the executor's satisfaction check would
// validate the shrunk set and the first-pass fix would be bypassed.
// The certificate is therefore a closed value type: only readiness
// issuance constructs one; copying is legal; mutation and aggregate
// forgery are not expressible.
// -------------------------------------------------------------------

bool adversaryD() {
  static_assert(!std::is_aggregate_v<SourceExecutionReadinessCertificate>);
  static_assert(
      !std::is_default_constructible_v<SourceExecutionReadinessCertificate>);
  static_assert(
      std::is_copy_constructible_v<SourceExecutionReadinessCertificate>);
  static_assert(
      std::is_copy_assignable_v<SourceExecutionReadinessCertificate>);

  const std::vector<SourceCanonicalCallableDeclaration> declarations{
      makeUnitHostDeclaration(100, "host_emit", BuiltinTypeKind::Int64)};
  const SourceSemanticAuthorities authorities{{}, allowDiscard,
                                               unknownIteration, declarations};
  auto analysis = analyzeDualJSourceProgramSemantics(hostSource, authorities);
  expect(analysis.unitStatus() == CompilationUnitCheckStatus::Valid);

  std::vector<ReferenceHostCallableBinding> bindings;
  for (const auto &declaration : declarations)
    if (declaration.identity == ExternalCallableId{100})
      bindings.push_back(ReferenceHostCallableBinding{
          declaration, [](std::int64_t) {}, {}});
  auto preparationA = prepareReferenceProgram(analysis, bindings);
  const ReferenceEngineCapabilityAuthority capabilityA{preparationA};
  auto readinessA = analyzeProgramExecutionReadiness(
      analysis, SourceEntrySelectionRequest::defaultRootMain(), capabilityA);
  expect(readinessA.ready());
  if (!readinessA.ready())
    return false;

  // Requirement integrity at issuance: Req(C) = Reach_A(main) covers the
  // internal helper and the external host_emit.
  expect(!readinessA.certificate->reachableInternal().empty());
  expect(readinessA.certificate->reachableExternal().size() == 1);

  // A verbatim COPY of an authentic certificate is authentic: executes.
  const SourceExecutionReadinessCertificate copy = *readinessA.certificate;
  auto copyExecution =
      executeReferenceProgram(preparationA, copy, tracedControls());
  record("D authentic-copy", copyExecution);
  expect(copyExecution.isNormal());
  // Requirement-shrink / entry-swap / hand-forgery attacks are not
  // expressible through the public API (the static_asserts above are the
  // proof); there is no runtime case left to bypass.
  return true;
}

// -------------------------------------------------------------------
// ADVERSARY E1 — empty callback: a binding OBJECT is not a capability.
// -------------------------------------------------------------------

bool adversaryE1() {
  const std::vector<SourceCanonicalCallableDeclaration> declarations{
      makeUnitHostDeclaration(100, "host_emit", BuiltinTypeKind::Int64)};
  const SourceSemanticAuthorities authorities{{}, allowDiscard,
                                               unknownIteration, declarations};
  auto analysis = analyzeDualJSourceProgramSemantics(hostSource, authorities);
  expect(analysis.unitStatus() == CompilationUnitCheckStatus::Valid);

  std::vector<ReferenceHostCallableBinding> bindings;
  for (const auto &declaration : declarations)
    if (declaration.identity == ExternalCallableId{100})
      bindings.push_back(
          ReferenceHostCallableBinding{declaration, {}, {}}); // EMPTY
  auto preparation = prepareReferenceProgram(analysis, bindings);
  expect(preparation.findHostCallable(ExternalCallableId{100}) ==
         nullptr);
  expect(preparation
             .rejectedHostCallableReason(ExternalCallableId{100})
             .has_value());

  const ReferenceEngineCapabilityAuthority capability{preparation};
  const auto answer = capability.queryExecutionAvailability(
      ResolvedCallableIdentity::external(ExternalCallableId{100}));
  expect(!answer.supported());
  auto readiness = analyzeProgramExecutionReadiness(
      analysis, SourceEntrySelectionRequest::defaultRootMain(), capability);
  expect(!readiness.ready());
  // No std::bad_function_call can escape: there is no certificate, hence
  // no execution, and the adapter never reaches the executor.
  return true;
}

// -------------------------------------------------------------------
// ADVERSARY E1b — throwing host callback: embedding exceptions must not
// escape the public execution API (mapped to EngineFault at the host
// boundary). The adapter itself is valid; its BEHAVIOR violates the
// trusted-embedding contract.
// -------------------------------------------------------------------

bool adversaryE1b() {
  const std::vector<SourceCanonicalCallableDeclaration> declarations{
      makeUnitHostDeclaration(100, "host_emit", BuiltinTypeKind::Int64)};
  const SourceSemanticAuthorities authorities{{}, allowDiscard,
                                               unknownIteration, declarations};
  auto analysis = analyzeDualJSourceProgramSemantics(hostSource, authorities);
  expect(analysis.unitStatus() == CompilationUnitCheckStatus::Valid);

  std::vector<ReferenceHostCallableBinding> bindings;
  for (const auto &declaration : declarations)
    if (declaration.identity == ExternalCallableId{100})
      bindings.push_back(ReferenceHostCallableBinding{
          declaration,
          [](std::int64_t) { throw std::runtime_error("embedding bug"); },
          {}});
  auto preparation = prepareReferenceProgram(analysis, bindings);
  const ReferenceEngineCapabilityAuthority capability{preparation};
  auto readiness = analyzeProgramExecutionReadiness(
      analysis, SourceEntrySelectionRequest::defaultRootMain(), capability);
  expect(readiness.ready());
  if (!readiness.ready())
    return false;
  auto execution = executeReferenceProgram(preparation,
                                           *readiness.certificate,
                                           tracedControls());
  record("E1b throwing-callback", execution);
  expect(execution.outcome.kind == ReferenceExecutionOutcomeKind::EngineFault);
  expect(execution.outcome.message.find("host callable implementation") !=
         std::string::npos);
  return true;
}

// -------------------------------------------------------------------
// ADVERSARY E2 — unsupported host adapter shapes: (Bool) -> Unit and
// (Int64, Int64) -> Unit must be Unavailable BEFORE Ready is issued.
// -------------------------------------------------------------------

constexpr std::string_view hostBoolSource = R"duj(
function main() -> Unit
    host_bool(true)
end
)duj";

constexpr std::string_view hostPairSource = R"duj(
function main() -> Unit
    host_pair(1, 2)
end
)duj";

bool adversaryE2() {
  {
    std::vector<SourceCanonicalCallableDeclaration> declarations{
        makeUnitHostDeclaration(10, "host_bool", BuiltinTypeKind::Bool)};
    const SourceSemanticAuthorities authorities{{}, allowDiscard,
                                                 unknownIteration,
                                                 declarations};
    auto analysis =
        analyzeDualJSourceProgramSemantics(hostBoolSource, authorities);
    expect(analysis.unitStatus() == CompilationUnitCheckStatus::Valid);
    std::vector<ReferenceHostCallableBinding> bindings{
        ReferenceHostCallableBinding{declarations.front(),
                                     [](std::int64_t) {}, {}}};
    auto preparation = prepareReferenceProgram(analysis, bindings);
    expect(preparation.findHostCallable(ExternalCallableId{10}) == nullptr);
    const auto reason =
        preparation.rejectedHostCallableReason(ExternalCallableId{10});
    expect(reason.has_value());
    const ReferenceEngineCapabilityAuthority capability{preparation};
    auto readiness = analyzeProgramExecutionReadiness(
        analysis, SourceEntrySelectionRequest::defaultRootMain(), capability);
    expect(!readiness.ready());
  }
  {
    std::vector<SourceCanonicalCallableDeclaration> declarations{
        makePairHostDeclaration(11, "host_pair")};
    const SourceSemanticAuthorities authorities{{}, allowDiscard,
                                                 unknownIteration,
                                                 declarations};
    auto analysis =
        analyzeDualJSourceProgramSemantics(hostPairSource, authorities);
    expect(analysis.unitStatus() == CompilationUnitCheckStatus::Valid);
    std::vector<ReferenceHostCallableBinding> bindings{
        ReferenceHostCallableBinding{declarations.front(),
                                     [](std::int64_t) {}, {}}};
    auto preparation = prepareReferenceProgram(analysis, bindings);
    expect(preparation.findHostCallable(ExternalCallableId{11}) == nullptr);
    const ReferenceEngineCapabilityAuthority capability{preparation};
    auto readiness = analyzeProgramExecutionReadiness(
        analysis, SourceEntrySelectionRequest::defaultRootMain(), capability);
    expect(!readiness.ready());
  }
  return true;
}

// -------------------------------------------------------------------
// ADVERSARY E3 — exact-specific host shape. With the exact backend ON,
// (Irrational) -> Unit must remain honestly NotExecutable: N1.5.1
// representation support never widens the host execution boundary.
// -------------------------------------------------------------------

constexpr std::string_view exactSinkSource = R"duj(
function main() -> Unit
    sink_exact(sqrt(2))
end
)duj";

bool adversaryE3() {
  std::vector<SourceCanonicalCallableDeclaration> declarations{
      makeUnitHostDeclaration(12, "sink_exact", BuiltinTypeKind::Irrational)};
  const SourceSemanticAuthorities authorities{{}, allowDiscard,
                                               unknownIteration, declarations};
  auto analysis =
      analyzeDualJSourceProgramSemantics(exactSinkSource, authorities);
  expect(analysis.unitStatus() == CompilationUnitCheckStatus::Valid);
  std::vector<ReferenceHostCallableBinding> bindings{
      ReferenceHostCallableBinding{declarations.front(), {},
                                   [](std::string_view) {}}};
  auto preparation = prepareReferenceProgram(analysis, bindings);
  expect(preparation.findHostCallable(ExternalCallableId{12}) == nullptr);
  const auto reason =
      preparation.rejectedHostCallableReason(ExternalCallableId{12});
  expect(reason.has_value());
#if defined(DUALJ_EXACT_ALGEBRAIC_BACKEND)
  // Backend ON: the rejection is the adapter-shape gate, NOT the missing
  // representation — the representation exists and the boundary stays shut.
  expect(reason->find("not executable in v0") != std::string_view::npos);
#endif
  const ReferenceEngineCapabilityAuthority capability{preparation};
  auto readiness = analyzeProgramExecutionReadiness(
      analysis, SourceEntrySelectionRequest::defaultRootMain(), capability);
  expect(!readiness.ready());
  return true;
}

// -------------------------------------------------------------------
// ADVERSARY F — a host binding must not become semantic authority.
//
// Same ExternalCallableId, but the binding's declaration contract B
// differs (ObservableSemantics axis) from the contract A the semantic
// analysis resolved against. The binding must be rejected; preparation
// must never prepare/execute through B. Positive control: an
// INDEPENDENT but semantically EQUAL copy of A remains acceptable.
// -------------------------------------------------------------------

constexpr std::string_view hostVerbSource = R"duj(
function main() -> Unit
    host_verb(7)
end
)duj";

bool adversaryF() {
  std::vector<SourceCanonicalCallableDeclaration> declarations{
      makeUnitHostDeclaration(13, "host_verb", BuiltinTypeKind::Int64)};
  const SourceSemanticAuthorities authorities{{}, allowDiscard,
                                               unknownIteration, declarations};
  auto analysis =
      analyzeDualJSourceProgramSemantics(hostVerbSource, authorities);
  expect(analysis.unitStatus() == CompilationUnitCheckStatus::Valid);

  // Negative: conflicting contract B (NoIO vs the analyzed MayIO).
  auto conflicting = makeUnitHostDeclaration(
      13, "host_verb", BuiltinTypeKind::Int64,
      ObservableSemantics{IoPermission::NoIO, PanicPermission::NoPanic,
                          NumericContract::Strict});
  {
    std::vector<ReferenceHostCallableBinding> bindings{
        ReferenceHostCallableBinding{conflicting, [](std::int64_t) {}, {}}};
    auto preparation = prepareReferenceProgram(analysis, bindings);
    expect(preparation.findHostCallable(ExternalCallableId{13}) == nullptr);
    const auto reason =
        preparation.rejectedHostCallableReason(ExternalCallableId{13});
    expect(reason.has_value());
    if (reason.has_value())
      expect(reason->find("contradicts") != std::string_view::npos);
    const ReferenceEngineCapabilityAuthority capability{preparation};
    auto readiness = analyzeProgramExecutionReadiness(
        analysis, SourceEntrySelectionRequest::defaultRootMain(),
        capability);
    expect(!readiness.ready());
  }
  // Positive control: a fresh, semantically equal copy is accepted and
  // executes (semantic equality, never C++ object identity).
  {
    auto equalCopy =
        makeUnitHostDeclaration(13, "host_verb", BuiltinTypeKind::Int64);
    std::vector<ReferenceHostCallableBinding> bindings{
        ReferenceHostCallableBinding{equalCopy, [](std::int64_t) {}, {}}};
    auto preparation = prepareReferenceProgram(analysis, bindings);
    const ReferenceEngineCapabilityAuthority capability{preparation};
    auto readiness = analyzeProgramExecutionReadiness(
        analysis, SourceEntrySelectionRequest::defaultRootMain(),
        capability);
    expect(readiness.ready());
    if (readiness.ready()) {
      auto execution = executeReferenceProgram(preparation,
                                               *readiness.certificate,
                                               tracedControls());
      record("F equal-contract-copy", execution);
      expect(execution.isNormal());
    }
  }
  return true;
}

// -------------------------------------------------------------------
// External-identity uniqueness (N1.5.1 section 9): conflicting retained
// declarations and duplicate runtime bindings both fail closed.
// -------------------------------------------------------------------

bool externalIdUniqueness() {
  // Duplicate RUNTIME bindings for one identity: both fail closed.
  {
    const std::vector<SourceCanonicalCallableDeclaration> declarations{
      makeUnitHostDeclaration(100, "host_emit", BuiltinTypeKind::Int64)};
    const SourceSemanticAuthorities authorities{{}, allowDiscard,
                                                 unknownIteration,
                                                 declarations};
    auto analysis =
        analyzeDualJSourceProgramSemantics(hostSource, authorities);
    std::vector<ReferenceHostCallableBinding> bindings;
    for (const auto &declaration : declarations)
      if (declaration.identity == ExternalCallableId{100}) {
        bindings.push_back(ReferenceHostCallableBinding{
            declaration, [](std::int64_t) {}, {}});
        bindings.push_back(ReferenceHostCallableBinding{
            declaration, [](std::int64_t) {}, {}}); // duplicate
      }
    auto preparation = prepareReferenceProgram(analysis, bindings);
    expect(preparation.findHostCallable(ExternalCallableId{100}) ==
           nullptr);
    const ReferenceEngineCapabilityAuthority capability{preparation};
    auto readiness = analyzeProgramExecutionReadiness(
        analysis, SourceEntrySelectionRequest::defaultRootMain(),
        capability);
    expect(!readiness.ready());
  }
  // Conflicting RETAINED declarations for one identity (different
  // spellings, same id, differing contracts): the identity is poisoned;
  // even a binding matching ONE of them fails closed.
  {
    std::vector<SourceCanonicalCallableDeclaration> declarations{
        makeUnitHostDeclaration(14, "dup_a", BuiltinTypeKind::Int64),
        makeUnitHostDeclaration(
            14, "dup_b", BuiltinTypeKind::Int64,
            ObservableSemantics{IoPermission::NoIO, PanicPermission::NoPanic,
                                NumericContract::Strict})};
    constexpr std::string_view source = R"duj(
function main() -> Unit
    dup_a(1)
end
)duj";
    const SourceSemanticAuthorities authorities{{}, allowDiscard,
                                                 unknownIteration,
                                                 declarations};
    auto analysis = analyzeDualJSourceProgramSemantics(source, authorities);
    expect(analysis.unitStatus() == CompilationUnitCheckStatus::Valid);
    std::vector<ReferenceHostCallableBinding> bindings{
        ReferenceHostCallableBinding{declarations.front(),
                                     [](std::int64_t) {}, {}}};
    auto preparation = prepareReferenceProgram(analysis, bindings);
    expect(preparation.findHostCallable(ExternalCallableId{14}) == nullptr);
    const auto reason =
        preparation.rejectedHostCallableReason(ExternalCallableId{14});
    expect(reason.has_value());
    if (reason.has_value())
      expect(reason->find("conflicting") != std::string_view::npos);
  }
  return true;
}

} // namespace

int main() {
  adversaryA();
  adversaryB();
  adversaryC();
  adversaryD();
  adversaryE1();
  adversaryE1b();
  adversaryE2();
  adversaryE3();
  adversaryF();
  externalIdUniqueness();

  if (failureCount != 0)
    return 1;
  std::cout << "READINESS_CAPABILITY_PROVENANCE_PASS assertions="
            << assertionCount << '\n';
  return 0;
}
