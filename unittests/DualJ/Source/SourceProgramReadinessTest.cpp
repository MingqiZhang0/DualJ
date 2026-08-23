#include <algorithm>
#include <atomic>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <limits>
#include <optional>
#include <set>
#include <source_location>
#include <sstream>
#include <string>
#include <string_view>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>

#include "DualJ/Source/SourceProgramReadiness.h"

using namespace dualj::semantics;
using namespace dualj::source;

#ifndef DUALJ_SOURCE_FIXTURE_DIR
#error "DUALJ_SOURCE_FIXTURE_DIR must name the source fixture directory"
#endif

namespace {

std::size_t assertionCount = 0;
std::size_t realSourceFixtures = 0;
std::size_t classificationCertificates = 0;
std::size_t unitStatusMatrixCases = 0;
std::size_t eligibilityMatrixCases = 0;
std::size_t readinessMatrixCases = 0;
std::size_t determinismCases = 0;
std::size_t graphCases = 0;
std::size_t externalBindingCases = 0;
std::size_t stressFunctions = 0;
std::size_t provenanceCases = 0;
std::size_t crossProgramCases = 0;
std::size_t sameSourceReanalysisCases = 0;
std::size_t copyMoveLineageCases = 0;
std::size_t provenanceIssuanceCases = 0;
std::size_t provenanceExhaustionCases = 0;
std::size_t provenanceConcurrencyCases = 0;

[[nodiscard]] bool
expect(bool condition,
       std::source_location location = std::source_location::current()) {
  ++assertionCount;
  if (!condition)
    std::cerr << "failed program-readiness assertion at " << location.line()
              << "\n";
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
ConservativeSourceDiscardabilityAuthority conservativeDiscard;
UnknownIteration unknownIteration;

// TEST-ONLY synthetic execution capability authority. It exists to exercise
// the readiness algebra; it is not an execution engine and proves only that
// readiness responds correctly to per-callable availability answers.
class SyntheticExecutionCapabilityAuthority final
    : public SourceExecutionCapabilityAuthority {
public:
  explicit SyntheticExecutionCapabilityAuthority(bool supportAll)
      : supportAll_(supportAll) {}

  void support(ResolvedCallableIdentity identity) {
    supported_.insert(
        {static_cast<int>(identity.kind()), identity.value()});
  }

  [[nodiscard]] SourceExecutionAvailabilityAnswer
  queryExecutionAvailability(ResolvedCallableIdentity callable) const override {
    if (supportAll_ ||
        supported_.contains(
            {static_cast<int>(callable.kind()), callable.value()}))
      return {SourceExecutionAvailability::Supported, {}};
    return {SourceExecutionAvailability::Unavailable,
            "synthetic test authority: no binding registered"};
  }

private:
  bool supportAll_;
  std::set<std::pair<int, std::uint64_t>> supported_;
};

[[nodiscard]] std::string fixture(std::string_view name) {
  std::ifstream input(std::string{DUALJ_SOURCE_FIXTURE_DIR} + "/" +
                      std::string{name});
  std::ostringstream buffer;
  buffer << input.rdbuf();
  return buffer.str();
}

[[nodiscard]] ObservableSemantics strictObservable() {
  return ObservableSemantics{IoPermission::NoIO, PanicPermission::NoPanic,
                             NumericContract::Strict};
}

// () -> Unit external declaration contract.
[[nodiscard]] CanonicalCallableContract unitActionContract() {
  return CanonicalCallableContract{
      {},
      FunctionResultValueType::unit(),
      {},
      ResultContract{ResultOwnership::Owned,
                     ResultRelation::semanticallyIndependent()},
      {},
      {},
      {},
      strictObservable(),
      CallableCompletion::NormalOnly,
      std::nullopt};
}

[[nodiscard]] SourceProgramSemanticAnalysis
analyze(std::string_view source,
        const SourceDiscardabilityAuthority &discardability) {
  const SourceSemanticAuthorities authorities{{}, discardability,
                                              unknownIteration, {}};
  return analyzeDualJSourceProgramSemantics(source, authorities);
}

[[nodiscard]] SourceProgramSemanticAnalysis
analyze(std::string_view source) { return analyze(source, allowDiscard); }

[[nodiscard]] std::optional<CallableSymbolId>
findFunctionSymbol(const SourceProgramSemanticAnalysis &program,
                   std::string_view name, bool rootOnly) {
  for (const auto &declaration : program.analysis().program.lexical.declarations) {
    if (declaration.kind != SourceLexicalDeclarationKind::FunctionSymbol ||
        declaration.name != name || !declaration.symbol.has_value())
      continue;
    if (rootOnly) {
      const auto *scope =
          program.analysis().program.lexical.findScope(declaration.scope);
      if (scope == nullptr ||
          scope->kind != SourceLexicalScopeKind::ProgramRoot)
        continue;
    }
    return declaration.symbol;
  }
  return std::nullopt;
}

[[nodiscard]] bool hasReadinessDiagnostic(
    const SourceProgramExecutionReadiness &readiness,
    SourceProgramReadinessDiagnosticKind kind) {
  return std::any_of(readiness.diagnostics.begin(), readiness.diagnostics.end(),
                     [&](const auto &diagnostic) {
                       return diagnostic.kind == kind;
                     });
}

[[nodiscard]] std::vector<SourceProgramReadinessDiagnosticKind>
readinessDiagnosticKinds(
    const SourceProgramExecutionReadiness &readiness) {
  std::vector<SourceProgramReadinessDiagnosticKind> kinds;
  for (const auto &diagnostic : readiness.diagnostics)
    kinds.push_back(diagnostic.kind);
  return kinds;
}

[[nodiscard]] std::vector<std::uint64_t>
identityValues(std::span<const CallableSymbolId> symbols) {
  std::vector<std::uint64_t> values;
  for (const auto symbol : symbols)
    values.push_back(symbol.value());
  return values;
}

[[nodiscard]] std::vector<std::uint64_t>
identityValues(std::initializer_list<CallableSymbolId> symbols) {
  return identityValues(
      std::span<const CallableSymbolId>{symbols.begin(), symbols.size()});
}

[[nodiscard]] bool
sameEdges(const SourceProgramSemanticAnalysis &lhs,
          const SourceProgramSemanticAnalysis &rhs) {
  if (lhs.callEdges().size() != rhs.callEdges().size())
    return false;
  for (std::size_t i = 0; i < lhs.callEdges().size(); ++i) {
    const auto &a = lhs.callEdges()[i];
    const auto &b = rhs.callEdges()[i];
    if (!(a.caller == b.caller) || !(a.callee == b.callee) ||
        !(a.span == b.span))
      return false;
  }
  return true;
}

// ---------------------------------------------------------------------------
// Diagnostic classification certificates: every existing diagnostic kind is
// classified explicitly; no future kind may default to nonblocking.
// ---------------------------------------------------------------------------

[[nodiscard]] bool classificationCertificatesHold() {
  bool ok = true;
  const std::vector<std::pair<SourceSyntaxDiagnosticKind,
                              SourceProgramDiagnosticDisposition>>
      syntaxCases{
          {SourceSyntaxDiagnosticKind::UnknownCharacter,
           SourceProgramDiagnosticDisposition::SourceInvalid},
          {SourceSyntaxDiagnosticKind::MalformedBackslashRun,
           SourceProgramDiagnosticDisposition::SourceInvalid},
          {SourceSyntaxDiagnosticKind::MissingQuantityCommand,
           SourceProgramDiagnosticDisposition::SourceInvalid},
          {SourceSyntaxDiagnosticKind::InvalidQuantitySymbol,
           SourceProgramDiagnosticDisposition::SourceInvalid},
          {SourceSyntaxDiagnosticKind::MalformedQuantityIdentitySuffix,
           SourceProgramDiagnosticDisposition::SourceInvalid},
          {SourceSyntaxDiagnosticKind::MalformedQuantityElementSuffix,
           SourceProgramDiagnosticDisposition::SourceInvalid},
          {SourceSyntaxDiagnosticKind::MalformedQuantityIterationSuffix,
           SourceProgramDiagnosticDisposition::SourceInvalid},
          {SourceSyntaxDiagnosticKind::LeadingZeroDecimalLabel,
           SourceProgramDiagnosticDisposition::SourceInvalid},
          {SourceSyntaxDiagnosticKind::IllegalWhitespaceInQuantityOccurrence,
           SourceProgramDiagnosticDisposition::SourceInvalid},
          {SourceSyntaxDiagnosticKind::UnsupportedSymbolicQuantityLabel,
           SourceProgramDiagnosticDisposition::SourceInvalid},
          {SourceSyntaxDiagnosticKind::QuantityFunctionDeclarationUnsupported,
           SourceProgramDiagnosticDisposition::SourceInvalid},
          {SourceSyntaxDiagnosticKind::UnexpectedToken,
           SourceProgramDiagnosticDisposition::SourceInvalid},
          {SourceSyntaxDiagnosticKind::ExpectedExpression,
           SourceProgramDiagnosticDisposition::SourceInvalid},
          {SourceSyntaxDiagnosticKind::ExpectedIdentifier,
           SourceProgramDiagnosticDisposition::SourceInvalid},
          {SourceSyntaxDiagnosticKind::ExpectedTypeReference,
           SourceProgramDiagnosticDisposition::SourceInvalid},
          {SourceSyntaxDiagnosticKind::MissingEnd,
           SourceProgramDiagnosticDisposition::SourceInvalid},
          {SourceSyntaxDiagnosticKind::UnmatchedElse,
           SourceProgramDiagnosticDisposition::SourceInvalid},
          // TD-02 closure: the remaining enumerators complete this table to
          // 100% of SourceSyntaxDiagnosticKind. When -Werror=switch forces a
          // production classifier update for a NEW enumerator, add its
          // expected disposition here in the same change.
          {SourceSyntaxDiagnosticKind::ExpectedFieldInitializer,
           SourceProgramDiagnosticDisposition::SourceInvalid},
          {SourceSyntaxDiagnosticKind::NestedStructDeclarationUnsupported,
           SourceProgramDiagnosticDisposition::SourceInvalid},
          {SourceSyntaxDiagnosticKind::ColonDeclarationSyntaxRemoved,
           SourceProgramDiagnosticDisposition::SourceInvalid},
          {SourceSyntaxDiagnosticKind::UnterminatedStringLiteral,
           SourceProgramDiagnosticDisposition::SourceInvalid},
          {SourceSyntaxDiagnosticKind::RawNewlineInStringLiteral,
           SourceProgramDiagnosticDisposition::SourceInvalid},
          {SourceSyntaxDiagnosticKind::UnknownStringEscape,
           SourceProgramDiagnosticDisposition::SourceInvalid},
          {SourceSyntaxDiagnosticKind::InvalidStringLiteralUtf8,
           SourceProgramDiagnosticDisposition::SourceInvalid},
      };
  for (const auto &[kind, disposition] : syntaxCases) {
    ok &= expect(classifySourceProgramDiagnostic(kind) == disposition);
    ++classificationCertificates;
  }

  const std::vector<std::pair<SourceLexicalDiagnosticKind,
                              SourceProgramDiagnosticDisposition>>
      lexicalCases{
          {SourceLexicalDiagnosticKind::DuplicateBindingInScope,
           SourceProgramDiagnosticDisposition::SourceInvalid},
          {SourceLexicalDiagnosticKind::AssignmentTargetResolutionError,
           SourceProgramDiagnosticDisposition::SourceInvalid},
          {SourceLexicalDiagnosticKind::CaptureSemanticsUnavailable,
           SourceProgramDiagnosticDisposition::SemanticAnalysisUnavailable},
          {SourceLexicalDiagnosticKind::UnknownQuantityBaseBinding,
           SourceProgramDiagnosticDisposition::SourceInvalid},
      };
  for (const auto &[kind, disposition] : lexicalCases) {
    ok &= expect(classifySourceProgramDiagnostic(kind) == disposition);
    ++classificationCertificates;
  }

  const auto invalid = SourceProgramDiagnosticDisposition::SourceInvalid;
  const auto unavailable =
      SourceProgramDiagnosticDisposition::SemanticAnalysisUnavailable;
  const std::vector<std::pair<SourceDiagnosticKind,
                              SourceProgramDiagnosticDisposition>>
      sourceCases{
          {SourceDiagnosticKind::ReturnOutsideCallable, invalid},
          {SourceDiagnosticKind::BreakOutsideLoop, invalid},
          {SourceDiagnosticKind::ContinueOutsideLoop, invalid},
          {SourceDiagnosticKind::MissingParameterType, invalid},
          {SourceDiagnosticKind::UnresolvedSourceType, invalid},
          {SourceDiagnosticKind::UnsupportedSourceType, invalid},
          {SourceDiagnosticKind::UnknownIdentifier, invalid},
          {SourceDiagnosticKind::UnknownCallable, invalid},
          {SourceDiagnosticKind::CallArgumentMismatch, invalid},
          {SourceDiagnosticKind::InvalidOperandType, invalid},
          {SourceDiagnosticKind::UseOfUninitializedBinding, invalid},
          {SourceDiagnosticKind::UseAfterMove, invalid},
          {SourceDiagnosticKind::PossiblyUninitializedUse, invalid},
          {SourceDiagnosticKind::PossiblyMovedUse, invalid},
          {SourceDiagnosticKind::LoopCarriedMovedValue, invalid},
          {SourceDiagnosticKind::AssignmentTypeMismatch, invalid},
          {SourceDiagnosticKind::AssignmentTransferUnavailable, unavailable},
          {SourceDiagnosticKind::AssignmentControlFlowUnsupported, unavailable},
          {SourceDiagnosticKind::ExpressionEffectUnavailable, unavailable},
          {SourceDiagnosticKind::IterableEffectUnavailable, unavailable},
          {SourceDiagnosticKind::DuplicateBindingInScope, invalid},
          {SourceDiagnosticKind::AssignmentTargetResolutionError, invalid},
          {SourceDiagnosticKind::CaptureSemanticsUnavailable, unavailable},
          {SourceDiagnosticKind::UnknownQuantityBaseBinding, invalid},
          {SourceDiagnosticKind::NotCallable, invalid},
          {SourceDiagnosticKind::ElementReferenceSemanticsUnavailable,
           unavailable},
          {SourceDiagnosticKind::ElementAssignmentSemanticsUnavailable,
           unavailable},
          {SourceDiagnosticKind::IterationReferenceSemanticsUnavailable,
           unavailable},
          {SourceDiagnosticKind::IterationAssignmentSemanticsUnavailable,
           unavailable},
          {SourceDiagnosticKind::IterationSemanticsUnavailable, unavailable},
          {SourceDiagnosticKind::IterationSemanticsUnsupported, unavailable},
          {SourceDiagnosticKind::InvalidIterationSemantics, invalid},
          {SourceDiagnosticKind::MixedExplicitReturnDiscard, invalid},
          {SourceDiagnosticKind::MissingValueInDemandedIfBranch, invalid},
          {SourceDiagnosticKind::DiscardForbidden, invalid},
          {SourceDiagnosticKind::DiscardabilityUnknown, unavailable},
          {SourceDiagnosticKind::ResultTypeConflict, invalid},
          {SourceDiagnosticKind::ExplicitResultTypeMismatch, invalid},
          {SourceDiagnosticKind::InferenceUnavailableAllDiverging, unavailable},
          {SourceDiagnosticKind::InvalidBorrowedResultEscape, invalid},
          {SourceDiagnosticKind::ConsumedParameterBorrowedResult, invalid},
          {SourceDiagnosticKind::BorrowedResultLifetimeUnknown, unavailable},
          {SourceDiagnosticKind::ResultTransferUnavailable, unavailable},
          {SourceDiagnosticKind::OwnershipTransferUnavailable, unavailable},
          {SourceDiagnosticKind::LifetimeViolation, invalid},
          {SourceDiagnosticKind::AliasConsumeConflict, invalid},
          {SourceDiagnosticKind::UseAfterConsume, invalid},
          {SourceDiagnosticKind::ResultRelationUnavailable, unavailable},
          {SourceDiagnosticKind::AnalysisIncomplete, unavailable},
          // TD-02 closure: the remaining enumerators complete this table to
          // 100% of SourceDiagnosticKind (see the syntax table note).
          {SourceDiagnosticKind::ArgumentAuthorityExpired, invalid},
          {SourceDiagnosticKind::ConstructionEvaluationUnavailable,
           unavailable},
          {SourceDiagnosticKind::AmbiguousCallConstructionHead, invalid},
          {SourceDiagnosticKind::InvalidConstruction, invalid},
          {SourceDiagnosticKind::FieldProjectionUnavailable, invalid},
          {SourceDiagnosticKind::MissingOwnershipTransferAcknowledgement,
           invalid},
          {SourceDiagnosticKind::UnexpectedOwnershipTransferAcknowledgement,
           invalid},
          {SourceDiagnosticKind::DuplicateResultAlternative, invalid},
          {SourceDiagnosticKind::ResultAlternativeTypeMismatch, invalid},
          {SourceDiagnosticKind::UnresolvedResultAlternatives, invalid},
          {SourceDiagnosticKind::TryRequiresOneNormalAlternative, invalid},
          {SourceDiagnosticKind::MissingErrorPropagationTarget, invalid},
          {SourceDiagnosticKind::ResultHandlerMissingCase, invalid},
          {SourceDiagnosticKind::ResultHandlerExtraCase, invalid},
          {SourceDiagnosticKind::ResultHandlerDuplicateCase, invalid},
          {SourceDiagnosticKind::ResultHandlerRoleMismatch, invalid},
          {SourceDiagnosticKind::ResultHandlerTrivialOrdinaryCall, invalid},
          {SourceDiagnosticKind::UnitResultBinder, invalid},
          {SourceDiagnosticKind::DirectResultForwardingMismatch, invalid},
      };
  for (const auto &[kind, disposition] : sourceCases) {
    ok &= expect(classifySourceProgramDiagnostic(kind) == disposition);
    ++classificationCertificates;
  }

  const std::vector<std::pair<SourceContractFormationDiagnosticKind,
                              SourceProgramDiagnosticDisposition>>
      formationCases{
          {SourceContractFormationDiagnosticKind::MissingDeclarationEvidence,
           invalid},
          {SourceContractFormationDiagnosticKind::IncompleteBodyEvidence,
           unavailable},
          {SourceContractFormationDiagnosticKind::ContractNotRepresentable,
           unavailable},
          {SourceContractFormationDiagnosticKind::ProjectedContractInvalid,
           invalid},
          {SourceContractFormationDiagnosticKind::ContractViolation, invalid},
          {SourceContractFormationDiagnosticKind::OwnershipRequirementViolation,
           invalid},
          {SourceContractFormationDiagnosticKind::RecursiveContractRequired,
           unavailable},
          {SourceContractFormationDiagnosticKind::RecursiveContractMismatch,
           invalid},
          {SourceContractFormationDiagnosticKind::CallableStructureUnavailable,
           unavailable},
          // TD-02 closure: completes the table to 100% of
          // SourceContractFormationDiagnosticKind (see the syntax table note).
          {SourceContractFormationDiagnosticKind::
               BoundaryOwnershipDeclarationMismatch,
           invalid},
      };
  for (const auto &[kind, disposition] : formationCases) {
    ok &= expect(classifySourceProgramDiagnostic(kind) == disposition);
    ++classificationCertificates;
  }

  // TD-02 closure: every nominal formation diagnostic is a source validity
  // error; this table is 100% of SourceNominalFormationDiagnosticKind.
  const std::vector<std::pair<SourceNominalFormationDiagnosticKind,
                              SourceProgramDiagnosticDisposition>>
      nominalCases{
          {SourceNominalFormationDiagnosticKind::DuplicateNominalTypeName,
           invalid},
          {SourceNominalFormationDiagnosticKind::DuplicateFieldName, invalid},
          {SourceNominalFormationDiagnosticKind::UnknownFieldType, invalid},
          {SourceNominalFormationDiagnosticKind::RecursiveByValueTypeCycle,
           invalid},
      };
  for (const auto &[kind, disposition] : nominalCases) {
    ok &= expect(classifySourceProgramDiagnostic(kind) == disposition);
    ++classificationCertificates;
  }
  return ok;
}

} // namespace

namespace {

// ---------------------------------------------------------------------------
// Real source fixtures through the full frontend.
// ---------------------------------------------------------------------------

[[nodiscard]] bool fixtureTestsHold() {
  bool ok = true;
  SyntheticExecutionCapabilityAuthority supportAll{true};
  SyntheticExecutionCapabilityAuthority supportNone{false};
  AbsentExecutionCapabilityAuthority absent;

  {
    // A fully valid library unit: Valid, but no entry anywhere.
    const auto program = analyze(fixture("program_valid_library.duj"));
    ++realSourceFixtures;
    ok &= expect(program.unitStatus() == CompilationUnitCheckStatus::Valid);
    ok &= expect(program.callEdges().size() == 1);
    const auto resolution =
        resolveProgramEntry(program, SourceEntrySelectionRequest::none());
    ok &= expect(resolution.kind == SourceEntryResolutionKind::NoSelection);
    // Even an everything-supported engine cannot create readiness without a
    // selection: Valid library units are simply NotExecutable.
    const auto readiness = analyzeProgramExecutionReadiness(
        program, SourceEntrySelectionRequest::none(), supportAll);
    ok &= expect(!readiness.ready());
    ok &= expect(readinessDiagnosticKinds(readiness) ==
                 std::vector{SourceProgramReadinessDiagnosticKind::
                                 NoEntrySelection});
    // DefaultRootMain does not fall back to the first function.
    const auto defaultResolution = resolveProgramEntry(
        program, SourceEntrySelectionRequest::defaultRootMain());
    ok &= expect(defaultResolution.kind ==
                 SourceEntryResolutionKind::SelectionNotFound);
    const auto defaultReadiness = analyzeProgramExecutionReadiness(
        program, SourceEntrySelectionRequest::defaultRootMain(), supportAll);
    ok &= expect(hasReadinessDiagnostic(
        defaultReadiness,
        SourceProgramReadinessDiagnosticKind::EntrySelectionNotFound));
    ok &= expect(program.unitStatus() == CompilationUnitCheckStatus::Valid);
  }

  {
    // Minimal Unit entry: Valid + Selected + Eligible + Closed, readiness
    // decided purely by the capability authority.
    const auto program = analyze(fixture("program_main_unit.duj"));
    ++realSourceFixtures;
    ok &= expect(program.unitStatus() == CompilationUnitCheckStatus::Valid);
    const auto main = findFunctionSymbol(program, "main", true);
    ok &= expect(main.has_value());
    // A function named main is NOT an entry without a selection request.
    const auto noSelection = analyzeProgramExecutionReadiness(
        program, SourceEntrySelectionRequest::none(), supportAll);
    ok &= expect(!noSelection.ready());
    ok &= expect(hasReadinessDiagnostic(
        noSelection, SourceProgramReadinessDiagnosticKind::NoEntrySelection));

    const auto resolution = resolveProgramEntry(
        program, SourceEntrySelectionRequest::defaultRootMain());
    ok &= expect(resolution.kind == SourceEntryResolutionKind::Selected &&
                 resolution.symbol == main);
    const auto eligibility = evaluateSourceEntryEligibility(program, *main);
    ok &= expect(eligibility.eligible());
    const auto closure = evaluateSourceSemanticClosure(program, *main);
    ok &= expect(closure.closed());
    ok &= expect(identityValues(closure.reachability.reachableInternal) ==
                 identityValues({*main}));
    ok &= expect(closure.reachability.reachableExternal.empty());

    // No real engine: never Ready.
    const auto noEngine = analyzeProgramExecutionReadiness(
        program, SourceEntrySelectionRequest::defaultRootMain(), absent);
    ok &= expect(!noEngine.ready());
    ok &= expect(hasReadinessDiagnostic(
        noEngine, SourceProgramReadinessDiagnosticKind::
                      ReachableExecutionBindingMissing));
    // Synthetic supporting test engine: certificate may exist (this is not
    // program execution).
    const auto ready = analyzeProgramExecutionReadiness(
        program, SourceEntrySelectionRequest::defaultRootMain(), supportAll);
    ok &= expect(ready.ready());
    ok &= expect(ready.diagnostics.empty());
    if (ready.certificate.has_value()) {
      ok &= expect(ready.certificate->entry() == *main);
      ok &= expect(identityValues(ready.certificate->reachableInternal()) ==
                   identityValues({*main}));
      ok &= expect(ready.certificate->reachableExternal().empty());
    }
  }

  {
    // Missing result annotation is source-invalid under the frozen contract.
    const auto program = analyze(fixture("program_main_inferred.duj"));
    ++realSourceFixtures;
    ok &= expect(program.unitStatus() == CompilationUnitCheckStatus::Invalid);
    const auto readiness = analyzeProgramExecutionReadiness(
        program, SourceEntrySelectionRequest::defaultRootMain(), supportAll);
    ok &= expect(!readiness.ready());
    ok &= expect(hasReadinessDiagnostic(
        readiness, SourceProgramReadinessDiagnosticKind::UnitInvalid));
  }

  {
    // Explicit selection of a non-main callable: entry is solve, not main.
    const auto program = analyze(fixture("program_explicit_solve.duj"));
    ++realSourceFixtures;
    ok &= expect(program.unitStatus() == CompilationUnitCheckStatus::Valid);
    const auto solve = findFunctionSymbol(program, "solve", true);
    const auto main = findFunctionSymbol(program, "main", true);
    ok &= expect(solve.has_value() && main.has_value());
    const auto resolution = resolveProgramEntry(
        program, SourceEntrySelectionRequest::explicitSymbol(*solve));
    ok &= expect(resolution.kind == SourceEntryResolutionKind::Selected &&
                 resolution.symbol == solve && resolution.symbol != main);
    const auto readiness = analyzeProgramExecutionReadiness(
        program, SourceEntrySelectionRequest::explicitSymbol(*solve),
        supportAll);
    ok &= expect(readiness.ready());
    if (readiness.ready())
      ok &= expect(readiness.certificate->entry() == *solve);
    // An explicit symbol that names nothing of this unit: SelectionNotFound,
    // never a source UnknownCallable.
    const auto missing = analyzeProgramExecutionReadiness(
        program,
        SourceEntrySelectionRequest::explicitSymbol(CallableSymbolId{424242}),
        supportAll);
    ok &= expect(!missing.ready());
    ok &= expect(hasReadinessDiagnostic(
        missing,
        SourceProgramReadinessDiagnosticKind::EntrySelectionNotFound));
  }

  {
    // Unknown callable in an unreachable function: unit-wide Invalid.
    const auto program = analyze(fixture("program_broken_unreachable.duj"));
    ++realSourceFixtures;
    ok &= expect(program.unitStatus() == CompilationUnitCheckStatus::Invalid);
    const auto readiness = analyzeProgramExecutionReadiness(
        program, SourceEntrySelectionRequest::defaultRootMain(), supportAll);
    ok &= expect(!readiness.ready());
    ok &= expect(readinessDiagnosticKinds(readiness) ==
                 std::vector{
                     SourceProgramReadinessDiagnosticKind::UnitInvalid});
  }

  {
    // Call-before-declaration: no retroactive repair, Invalid even though
    // the callee exists later and the caller is unreachable from main.
    const auto program = analyze(fixture("program_forward_ref.duj"));
    ++realSourceFixtures;
    ok &= expect(program.unitStatus() == CompilationUnitCheckStatus::Invalid);
    const auto readiness = analyzeProgramExecutionReadiness(
        program, SourceEntrySelectionRequest::defaultRootMain(), supportAll);
    ok &= expect(!readiness.ready() &&
                 hasReadinessDiagnostic(
                     readiness,
                     SourceProgramReadinessDiagnosticKind::UnitInvalid));
  }

  {
    // Parameterized main: selected by tool default, ineligible.
    const auto program = analyze(fixture("program_main_parameterized.duj"));
    ++realSourceFixtures;
    ok &= expect(program.unitStatus() == CompilationUnitCheckStatus::Valid);
    const auto resolution = resolveProgramEntry(
        program, SourceEntrySelectionRequest::defaultRootMain());
    ok &= expect(resolution.kind == SourceEntryResolutionKind::Selected);
    const auto eligibility =
        evaluateSourceEntryEligibility(program, *resolution.symbol);
    ok &= expect(eligibility.failures ==
                 std::vector{
                     SourceEntryEligibilityFailure::HasSourceParameters});
    const auto readiness = analyzeProgramExecutionReadiness(
        program, SourceEntrySelectionRequest::defaultRootMain(), supportAll);
    ok &= expect(hasReadinessDiagnostic(
        readiness,
        SourceProgramReadinessDiagnosticKind::EntryHasSourceParameters));
  }

  {
    // Scalar termination results are rejected; the function stays legal.
    const auto program = analyze(fixture("program_main_scalar.duj"));
    ++realSourceFixtures;
    ok &= expect(program.unitStatus() == CompilationUnitCheckStatus::Valid);
    const auto resolution = resolveProgramEntry(
        program, SourceEntrySelectionRequest::defaultRootMain());
    ok &= expect(resolution.kind == SourceEntryResolutionKind::Selected);
    const auto readiness = analyzeProgramExecutionReadiness(
        program, SourceEntrySelectionRequest::defaultRootMain(), supportAll);
    ok &= expect(!readiness.ready());
    ok &= expect(hasReadinessDiagnostic(
        readiness, SourceProgramReadinessDiagnosticKind::
                       UnsupportedTerminationResult));
  }

  {
    // Reachable vs unreachable engine gaps.
    const auto program = analyze(fixture("program_main_helpers.duj"));
    ++realSourceFixtures;
    ok &= expect(program.unitStatus() == CompilationUnitCheckStatus::Valid);
    const auto main = findFunctionSymbol(program, "main", true);
    const auto used = findFunctionSymbol(program, "used", true);
    const auto unused = findFunctionSymbol(program, "unused", true);
    ok &= expect(main.has_value() && used.has_value() && unused.has_value());
    const auto closure = evaluateSourceSemanticClosure(program, *main);
    ok &= expect(closure.closed());
    auto reachable = identityValues(closure.reachability.reachableInternal);
    ok &= expect(std::is_sorted(reachable.begin(), reachable.end()));
    ok &= expect(reachable.size() == 2);
    ok &= expect(std::find(reachable.begin(), reachable.end(), main->value()) !=
                     reachable.end() &&
                 std::find(reachable.begin(), reachable.end(), used->value()) !=
                     reachable.end() &&
                 std::find(reachable.begin(), reachable.end(),
                           unused->value()) == reachable.end());
    // Reachable engine gap blocks readiness.
    SyntheticExecutionCapabilityAuthority mainOnly{false};
    mainOnly.support(ResolvedCallableIdentity::internal(*main));
    const auto blocked = analyzeProgramExecutionReadiness(
        program, SourceEntrySelectionRequest::defaultRootMain(), mainOnly);
    ok &= expect(!blocked.ready());
    ok &= expect(hasReadinessDiagnostic(
        blocked, SourceProgramReadinessDiagnosticKind::
                     ReachableExecutionBindingMissing));
    // The unreachable helper's engine gap does NOT block readiness.
    SyntheticExecutionCapabilityAuthority reachableOnly{false};
    reachableOnly.support(ResolvedCallableIdentity::internal(*main));
    reachableOnly.support(ResolvedCallableIdentity::internal(*used));
    const auto ready = analyzeProgramExecutionReadiness(
        program, SourceEntrySelectionRequest::defaultRootMain(), reachableOnly);
    ok &= expect(ready.ready());
    if (ready.ready())
      ok &= expect(ready.certificate->reachableInternal().size() == 2);
  }

  {
    // Recognized-but-unimplemented capture semantics: no Valid certificate,
    // and no engine can repair it.
    const auto program = analyze(fixture("program_capture_unavailable.duj"));
    ++realSourceFixtures;
    ok &= expect(program.unitStatus() ==
                 CompilationUnitCheckStatus::AnalysisUnavailable);
    const auto readiness = analyzeProgramExecutionReadiness(
        program, SourceEntrySelectionRequest::defaultRootMain(), supportAll);
    ok &= expect(!readiness.ready());
    ok &= expect(readinessDiagnosticKinds(readiness) ==
                 std::vector{SourceProgramReadinessDiagnosticKind::
                                 UnitAnalysisUnavailable});
  }

  {
    // Discardability gap: the conservative authority cannot prove the
    // discard, so the unit is AnalysisUnavailable; an allowing authority
    // keeps the same source Valid.
    const auto unavailable =
        analyze(fixture("program_discard_unknown.duj"), conservativeDiscard);
    ++realSourceFixtures;
    ok &= expect(unavailable.unitStatus() ==
                 CompilationUnitCheckStatus::AnalysisUnavailable);
    const auto blocked = analyzeProgramExecutionReadiness(
        unavailable, SourceEntrySelectionRequest::defaultRootMain(),
        supportAll);
    ok &= expect(!blocked.ready() &&
                 hasReadinessDiagnostic(
                     blocked, SourceProgramReadinessDiagnosticKind::
                                  UnitAnalysisUnavailable));
    const auto valid =
        analyze(fixture("program_discard_unknown.duj"), allowDiscard);
    ok &= expect(valid.unitStatus() == CompilationUnitCheckStatus::Valid);
  }

  {
    // A nested main is invisible to DefaultRootMain.
    const auto program = analyze(fixture("program_nested_main.duj"));
    ++realSourceFixtures;
    ok &= expect(program.unitStatus() == CompilationUnitCheckStatus::Valid);
    const auto resolution = resolveProgramEntry(
        program, SourceEntrySelectionRequest::defaultRootMain());
    ok &= expect(resolution.kind ==
                 SourceEntryResolutionKind::SelectionNotFound);
    // Explicitly selecting the nested symbol resolves but is ineligible.
    const auto nested = findFunctionSymbol(program, "main", false);
    ok &= expect(nested.has_value());
    const auto eligibility =
        evaluateSourceEntryEligibility(program, *nested);
    ok &= expect(std::find(eligibility.failures.begin(),
                           eligibility.failures.end(),
                           SourceEntryEligibilityFailure::NotRootLevel) !=
                 eligibility.failures.end());
    const auto readiness = analyzeProgramExecutionReadiness(
        program, SourceEntrySelectionRequest::explicitSymbol(*nested),
        supportAll);
    ok &= expect(hasReadinessDiagnostic(
        readiness, SourceProgramReadinessDiagnosticKind::EntryNotRootLevel));
  }

  {
    // Quantity identifiers are ordinary bindings for program purposes.
    const std::string_view source =
        "function main() -> Unit\n"
        "    Int64 \\\\psi\n"
        "    \\\\psi = 1\n"
        "    ()\n"
        "end\n";
    const auto program = analyze(source);
    ++realSourceFixtures;
    ok &= expect(program.unitStatus() == CompilationUnitCheckStatus::Valid);
    const auto readiness = analyzeProgramExecutionReadiness(
        program, SourceEntrySelectionRequest::defaultRootMain(), supportAll);
    ok &= expect(readiness.ready());
  }
  return ok;
}

} // namespace

namespace {

// ---------------------------------------------------------------------------
// Generated unit-status matrix: diagnostics x placement x engine.
// ---------------------------------------------------------------------------

[[nodiscard]] bool unitStatusMatrixHold() {
  bool ok = true;
  SyntheticExecutionCapabilityAuthority supportAll{true};
  AbsentExecutionCapabilityAuthority absent;
  for (const bool invalid : {false, true})
    for (const bool unavailable : {false, true})
      for (const bool reachable : {false, true})
        for (const bool engineAll : {false, true}) {
          std::string source;
          std::string calls;
          if (invalid) {
            source +=
                "function bad_invalid() -> Unit\n    missing()\nend\n\n";
            if (reachable)
              calls += "    bad_invalid()\n";
          }
          if (unavailable) {
            source += "function bad_unavailable() -> Unit\n"
                      "    Int64 x\n"
                      "    x = 1\n"
                      "    discard x\n"
                      "    ()\n"
                      "end\n\n";
            if (reachable)
              calls += "    bad_unavailable()\n";
          }
          source += "function main() -> Unit\n" + calls + "    ()\nend\n";
          const auto program = analyze(source, conservativeDiscard);
          const auto expectedStatus =
              invalid ? CompilationUnitCheckStatus::Invalid
              : unavailable
                  ? CompilationUnitCheckStatus::AnalysisUnavailable
                  : CompilationUnitCheckStatus::Valid;
          ok &= expect(program.unitStatus() == expectedStatus);
          const auto readiness = analyzeProgramExecutionReadiness(
              program, SourceEntrySelectionRequest::defaultRootMain(),
              engineAll ? static_cast<const SourceExecutionCapabilityAuthority
                                      &>(supportAll)
                        : static_cast<const SourceExecutionCapabilityAuthority
                                      &>(absent));
          const bool expectReady =
              expectedStatus == CompilationUnitCheckStatus::Valid && engineAll;
          ok &= expect(readiness.ready() == expectReady);
          if (!expectReady) {
            ok &= expect(!readiness.certificate.has_value());
            const auto kinds = readinessDiagnosticKinds(readiness);
            const auto expectedFirst =
                invalid ? SourceProgramReadinessDiagnosticKind::UnitInvalid
                : unavailable
                    ? SourceProgramReadinessDiagnosticKind::
                          UnitAnalysisUnavailable
                    : SourceProgramReadinessDiagnosticKind::
                          ReachableExecutionBindingMissing;
            ok &= expect(!kinds.empty() && kinds.front() == expectedFirst);
          }
          ++unitStatusMatrixCases;
        }
  return ok;
}

// ---------------------------------------------------------------------------
// Generated entry-eligibility matrix.
// ---------------------------------------------------------------------------

[[nodiscard]] bool eligibilityMatrixHold() {
  bool ok = true;
  SyntheticExecutionCapabilityAuthority supportAll{true};
  enum class ResultForm { Missing, Unit, Float64, Int64, Bool };
  const std::vector<std::pair<ResultForm, std::string>> results{
      {ResultForm::Missing, ""},
      {ResultForm::Unit, " -> Unit"},
      {ResultForm::Float64, " -> Float64"},
      {ResultForm::Int64, " -> Int64"},
      {ResultForm::Bool, " -> Bool"},
  };
  for (const bool nested : {false, true})
    for (const bool parameterized : {false, true})
      for (const auto &[form, annotation] : results)
        for (const bool broken : {false, true}) {
          std::string body;
          if (broken) {
            body = "missing()";
          } else {
            switch (form) {
            case ResultForm::Missing:
            case ResultForm::Unit:
              body = "()";
              break;
            case ResultForm::Float64:
              body = "1.0";
              break;
            case ResultForm::Int64:
              body = "1";
              break;
            case ResultForm::Bool:
              body = "true";
              break;
            }
          }
          const std::string entry =
              std::string{"function entry"} +
              (parameterized ? "(Int64 x)" : "()") + annotation + "\n    " +
              body + "\nend\n";
          const std::string source =
              nested ? "function outer() -> Unit\n    " + entry + "    ()\nend\n"
                     : entry;
          const auto program = analyze(source);
          if (form == ResultForm::Missing) {
            ok &= expect(program.unitStatus() ==
                         CompilationUnitCheckStatus::Invalid);
            const auto readiness = analyzeProgramExecutionReadiness(
                program, SourceEntrySelectionRequest::defaultRootMain(),
                supportAll);
            ok &= expect(!readiness.ready());
            ok &= expect(hasReadinessDiagnostic(
                readiness, SourceProgramReadinessDiagnosticKind::UnitInvalid));
            ++eligibilityMatrixCases;
            continue;
          }
          const auto symbol = findFunctionSymbol(program, "entry", false);
          ok &= expect(symbol.has_value());
          if (!symbol.has_value())
            continue;
          std::vector<SourceEntryEligibilityFailure> expected;
          if (nested)
            expected.push_back(SourceEntryEligibilityFailure::NotRootLevel);
          if (parameterized)
            expected.push_back(
                SourceEntryEligibilityFailure::HasSourceParameters);
          if (form == ResultForm::Float64 || form == ResultForm::Int64 ||
              form == ResultForm::Bool)
            expected.push_back(
                SourceEntryEligibilityFailure::UnsupportedTerminationResult);
          if (broken)
            expected.push_back(
                SourceEntryEligibilityFailure::ContractIncomplete);
          const auto eligibility =
              evaluateSourceEntryEligibility(program, *symbol);
          ok &= expect(eligibility.failures == expected);
          ok &= expect(eligibility.eligible() == expected.empty());
          ++eligibilityMatrixCases;
        }

  {
    // Capture evidence: the nested inner of the capture fixture carries a
    // capture candidate, so it is never entry-eligible.
    const auto program = analyze(fixture("program_capture_unavailable.duj"));
    const auto inner = findFunctionSymbol(program, "inner", false);
    ok &= expect(inner.has_value());
    if (inner.has_value()) {
      const auto eligibility = evaluateSourceEntryEligibility(program, *inner);
      ok &= expect(std::find(eligibility.failures.begin(),
                             eligibility.failures.end(),
                             SourceEntryEligibilityFailure::CapturedEntry) !=
                   eligibility.failures.end());
      ok &= expect(std::find(eligibility.failures.begin(),
                             eligibility.failures.end(),
                             SourceEntryEligibilityFailure::NotRootLevel) !=
                   eligibility.failures.end());
      ++eligibilityMatrixCases;
    }
  }
  return ok;
}

// ---------------------------------------------------------------------------
// Generated readiness matrix: unit status x selection x engine. The only
// certificate-issuing combination is Valid + Selected + Eligible + Closed +
// fully supported reachable set.
// ---------------------------------------------------------------------------

[[nodiscard]] bool readinessMatrixHold() {
  bool ok = true;
  const std::string validSource =
      "function used() -> Unit\n    ()\nend\n\n"
      "function unused(Float64 x) -> Float64\n    x * x\nend\n\n"
      "function main() -> Unit\n    used()\nend\n";
  const std::string invalidSource =
      "function broken() -> Unit\n    missing()\nend\n\n" + validSource;
  const std::string unavailableSource =
      "function shaky() -> Unit\n"
      "    Int64 x\n"
      "    x = 1\n"
      "    discard x\n"
      "    ()\n"
      "end\n\n" +
      validSource;
  const std::string omittedResultSource = "function main()\n    ()\nend\n";

  const std::vector<std::pair<std::string, CompilationUnitCheckStatus>>
      sources{
          {validSource, CompilationUnitCheckStatus::Valid},
          {invalidSource, CompilationUnitCheckStatus::Invalid},
          {unavailableSource, CompilationUnitCheckStatus::AnalysisUnavailable},
      };
  enum class SelectionForm { None, Unknown, DefaultMain };
  enum class EngineForm { None, Partial, All };
  for (const auto &[source, status] : sources)
    for (const auto selection :
         {SelectionForm::None, SelectionForm::Unknown,
          SelectionForm::DefaultMain})
      for (const auto engine :
           {EngineForm::None, EngineForm::Partial, EngineForm::All}) {
        const auto program = analyze(source, conservativeDiscard);
        ok &= expect(program.unitStatus() == status);
        const auto main = findFunctionSymbol(program, "main", true);
        const auto used = findFunctionSymbol(program, "used", true);
        const auto unused = findFunctionSymbol(program, "unused", true);
        SyntheticExecutionCapabilityAuthority synthetic{engine ==
                                                        EngineForm::All};
        if (engine == EngineForm::Partial && main.has_value())
          synthetic.support(ResolvedCallableIdentity::internal(*main));
        const auto request =
            selection == SelectionForm::None
                ? SourceEntrySelectionRequest::none()
            : selection == SelectionForm::Unknown
                ? SourceEntrySelectionRequest::explicitSymbol(
                      CallableSymbolId{424242})
                : SourceEntrySelectionRequest::defaultRootMain();
        const auto readiness =
            analyzeProgramExecutionReadiness(program, request, synthetic);
        const bool expectReady =
            status == CompilationUnitCheckStatus::Valid &&
            selection == SelectionForm::DefaultMain &&
            engine == EngineForm::All;
        ok &= expect(readiness.ready() == expectReady);
        if (expectReady) {
          ok &= expect(readiness.certificate.has_value() &&
                       readiness.certificate->entry() == *main &&
                       readiness.certificate->reachableInternal().size() == 2);
        } else {
          ok &= expect(!readiness.certificate.has_value());
          const auto kinds = readinessDiagnosticKinds(readiness);
          SourceProgramReadinessDiagnosticKind expectedFirst;
          if (status == CompilationUnitCheckStatus::Invalid)
            expectedFirst = SourceProgramReadinessDiagnosticKind::UnitInvalid;
          else if (status == CompilationUnitCheckStatus::AnalysisUnavailable)
            expectedFirst = SourceProgramReadinessDiagnosticKind::
                UnitAnalysisUnavailable;
          else if (selection == SelectionForm::None)
            expectedFirst =
                SourceProgramReadinessDiagnosticKind::NoEntrySelection;
          else if (selection == SelectionForm::Unknown)
            expectedFirst =
                SourceProgramReadinessDiagnosticKind::EntrySelectionNotFound;
          else
            expectedFirst = SourceProgramReadinessDiagnosticKind::
                ReachableExecutionBindingMissing;
          ok &= expect(!kinds.empty() && kinds.front() == expectedFirst);
          if (status == CompilationUnitCheckStatus::Valid &&
              selection == SelectionForm::DefaultMain &&
              engine == EngineForm::Partial && used.has_value()) {
            // The reachable helper's missing binding is reported; the
            // unreachable helper's is not.
            bool reportedUsed = false;
            bool reportedUnused = false;
            for (const auto &diagnostic : readiness.diagnostics) {
              if (!diagnostic.related.has_value())
                continue;
              reportedUsed =
                  reportedUsed ||
                  (used.has_value() &&
                   diagnostic.related->value() == used->value());
              reportedUnused =
                  reportedUnused ||
                  (unused.has_value() &&
                   diagnostic.related->value() == unused->value());
            }
            ok &= expect(reportedUsed && !reportedUnused);
          }
        }
        ++readinessMatrixCases;
      }

  {
    // Missing result syntax is invalid before entry eligibility is considered.
    const auto program = analyze(omittedResultSource);
    SyntheticExecutionCapabilityAuthority supportAll{true};
    const auto readiness = analyzeProgramExecutionReadiness(
        program, SourceEntrySelectionRequest::defaultRootMain(), supportAll);
    ok &= expect(program.unitStatus() == CompilationUnitCheckStatus::Invalid);
    ok &= expect(!readiness.ready() && hasReadinessDiagnostic(
                                         readiness,
                                         SourceProgramReadinessDiagnosticKind::
                                             UnitInvalid));
    ++readinessMatrixCases;
  }
  return ok;
}

} // namespace

namespace {

// ---------------------------------------------------------------------------
// External runtime bindings: contract completeness is not implementation.
// ---------------------------------------------------------------------------

[[nodiscard]] bool externalBindingHold() {
  bool ok = true;
  std::vector<SourceCanonicalCallableDeclaration> externals{
      {ExternalCallableId{100}, "host_log", unitActionContract()},
  };
  const SourceSemanticAuthorities authorities{{}, allowDiscard,
                                              unknownIteration, externals};
  const auto externalIdentity =
      ResolvedCallableIdentity::external(ExternalCallableId{100});

  {
    // Reachable external: complete contract, missing runtime binding.
    const auto program = analyzeDualJSourceProgramSemantics(fixture("program_external_call.duj"), authorities);
    ++realSourceFixtures;
    ++externalBindingCases;
    ok &= expect(program.unitStatus() == CompilationUnitCheckStatus::Valid);
    const auto main = findFunctionSymbol(program, "main", true);
    ok &= expect(main.has_value());
    ok &= expect(program.callEdges().size() == 1 &&
                 program.callEdges().front().callee == externalIdentity);
    const auto closure = evaluateSourceSemanticClosure(program, *main);
    // Semantic closure is complete; readiness is not.
    ok &= expect(closure.closed());
    ok &= expect(closure.reachability.reachableExternal ==
                 std::vector{ExternalCallableId{100}});
    SyntheticExecutionCapabilityAuthority internalOnly{false};
    internalOnly.support(ResolvedCallableIdentity::internal(*main));
    const auto blocked = analyzeProgramExecutionReadiness(
        program, SourceEntrySelectionRequest::defaultRootMain(), internalOnly);
    ok &= expect(!blocked.ready());
    bool externalReported = false;
    for (const auto &diagnostic : blocked.diagnostics)
      externalReported =
          externalReported ||
          (diagnostic.kind == SourceProgramReadinessDiagnosticKind::
                                  ReachableExecutionBindingMissing &&
           diagnostic.related.has_value() &&
           *diagnostic.related == externalIdentity);
    ok &= expect(externalReported);
    // With the runtime binding present, readiness holds.
    SyntheticExecutionCapabilityAuthority bound{false};
    bound.support(ResolvedCallableIdentity::internal(*main));
    bound.support(externalIdentity);
    const auto ready = analyzeProgramExecutionReadiness(
        program, SourceEntrySelectionRequest::defaultRootMain(), bound);
    ok &= expect(ready.ready());
    if (ready.ready()) {
      const auto external = ready.certificate->reachableExternal();
      ok &= expect(std::vector<ExternalCallableId>(external.begin(),
                                                   external.end()) ==
                   std::vector{ExternalCallableId{100}});
    }
    ++externalBindingCases;
  }

  {
    // Unreachable external with no binding: readiness unaffected.
    const auto program = analyzeDualJSourceProgramSemantics(fixture("program_external_unreachable.duj"), authorities);
    ++realSourceFixtures;
    ok &= expect(program.unitStatus() == CompilationUnitCheckStatus::Valid);
    const auto main = findFunctionSymbol(program, "main", true);
    ok &= expect(main.has_value());
    SyntheticExecutionCapabilityAuthority mainOnly{false};
    mainOnly.support(ResolvedCallableIdentity::internal(*main));
    const auto ready = analyzeProgramExecutionReadiness(
        program, SourceEntrySelectionRequest::defaultRootMain(), mainOnly);
    ok &= expect(ready.ready());
    ++externalBindingCases;
  }

  {
    // Always-diverging explicit Unit entry: legal entry declaration, no
    // ResultMismatch, no fake Never. Readiness still needs the engine.
    std::vector<SourceCanonicalCallableDeclaration> diverging{
        {ExternalCallableId{4},
         "panic",
         CanonicalCallableContract{
             {},
             std::nullopt,
             {},
             ResultContract{ResultOwnership::Owned,
                            ResultRelation::semanticallyIndependent()},
             {},
             {},
             {},
             ObservableSemantics{IoPermission::NoIO,
                                 PanicPermission::MayPanic,
                                 NumericContract::Strict},
             CallableCompletion::AlwaysDiverges,
             std::nullopt}},
    };
    const SourceSemanticAuthorities panicAuthorities{
        {}, allowDiscard, unknownIteration, diverging};
    const std::string_view source =
        "function main() -> Unit\n    panic()\nend\n";
    const auto program =
        analyzeDualJSourceProgramSemantics(source, panicAuthorities);
    ++realSourceFixtures;
    ok &= expect(program.unitStatus() == CompilationUnitCheckStatus::Valid);
    const auto main = findFunctionSymbol(program, "main", true);
    ok &= expect(main.has_value());
    const auto *record = program.findFormationRecord(*main);
    ok &= expect(record != nullptr && record->contract.has_value() &&
                 record->contract->completion() ==
                     CallableCompletion::AlwaysDiverges &&
                 !record->contract->resultType().has_value());
    const auto eligibility = evaluateSourceEntryEligibility(program, *main);
    ok &= expect(eligibility.eligible());
    SyntheticExecutionCapabilityAuthority supportAll{true};
    const auto ready = analyzeProgramExecutionReadiness(
        program, SourceEntrySelectionRequest::defaultRootMain(), supportAll);
    ok &= expect(ready.ready());
    ++externalBindingCases;
  }
  return ok;
}

// ---------------------------------------------------------------------------
// Graph behavior: cycles, self-edges, deterministic traversal.
// ---------------------------------------------------------------------------

[[nodiscard]] bool graphHold() {
  bool ok = true;
  const auto edge = [](std::uint64_t caller, std::uint64_t callee) {
    return SourceProgramCallEdge{CallableSymbolId{caller},
                                 ResolvedCallableIdentity::internal(
                                     CallableSymbolId{callee}),
                                 SourceSpan{}};
  };
  {
    // Self-edge terminates immediately.
    const std::vector edges{edge(1, 1)};
    const auto reach =
        computeProgramReachability(CallableSymbolId{1}, edges);
    ok &= expect(identityValues(reach.reachableInternal) ==
                 std::vector<std::uint64_t>{1});
    ++graphCases;
  }
  {
    // Two-cycle.
    const std::vector edges{edge(1, 2), edge(2, 1)};
    const auto reach =
        computeProgramReachability(CallableSymbolId{1}, edges);
    ok &= expect(identityValues(reach.reachableInternal) ==
                 std::vector<std::uint64_t>{1, 2});
    ++graphCases;
  }
  {
    // Cycle with entry tail; traversal terminates, output sorted.
    const std::vector edges{edge(1, 2), edge(2, 3), edge(3, 2), edge(3, 4)};
    const auto reach =
        computeProgramReachability(CallableSymbolId{1}, edges);
    ok &= expect(identityValues(reach.reachableInternal) ==
                 std::vector<std::uint64_t>{1, 2, 3, 4});
    ++graphCases;
  }
  {
    // Edge order does not change the result.
    const std::vector forward{edge(1, 2), edge(1, 3), edge(2, 4), edge(3, 4)};
    std::vector reversed(forward.rbegin(), forward.rend());
    const auto a = computeProgramReachability(CallableSymbolId{1}, forward);
    const auto b = computeProgramReachability(CallableSymbolId{1}, reversed);
    ok &= expect(identityValues(a.reachableInternal) ==
                     identityValues(b.reachableInternal) &&
                 identityValues(a.reachableInternal) ==
                     std::vector<std::uint64_t>{1, 2, 3, 4});
    ++graphCases;
  }
  {
    // External edges are collected, not traversed.
    const std::vector edges{
        edge(1, 2),
        SourceProgramCallEdge{CallableSymbolId{2},
                              ResolvedCallableIdentity::external(
                                  ExternalCallableId{9}),
                              SourceSpan{}}};
    const auto reach =
        computeProgramReachability(CallableSymbolId{1}, edges);
    ok &= expect(identityValues(reach.reachableInternal) ==
                     std::vector<std::uint64_t>{1, 2} &&
                 reach.reachableExternal ==
                     std::vector{ExternalCallableId{9}});
    ++graphCases;
  }
  {
    // Real-source self-edge: a direct recursion completed through a
    // provisional declared contract records f -> f. The graph layer never
    // feeds back into contract solving.
    const std::string_view source =
        "function f(Int64 n) -> Int64\n    f(n)\nend\n\n"
        "function main() -> Unit\n    ()\nend\n";
    auto parsed = parseDualJSource(source);
    auto lexical = resolveSourceSyntaxLexically(parsed);
    std::optional<CallableSymbolId> recursive;
    for (const auto &declaration : lexical.declarations)
      if (declaration.kind == SourceLexicalDeclarationKind::FunctionSymbol &&
          declaration.name == "f" && declaration.symbol.has_value())
        recursive = declaration.symbol;
    ok &= expect(recursive.has_value());
    if (!recursive.has_value())
      return false;
    std::vector<std::pair<CallableSymbolId, CanonicalCallableContract>>
        declared;
    declared.emplace_back(
        *recursive,
        CanonicalCallableContract{
            {FunctionResultValueType::mvm(MvmTypeKind::Int64)},
            FunctionResultValueType::mvm(MvmTypeKind::Int64),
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
            strictObservable(),
            CallableCompletion::NormalOnly,
            FunctionResultTransferMode::Copy});
    const SourceSemanticAuthorities authorities{{}, allowDiscard,
                                                unknownIteration, {}};
    const auto program =
        analyzeDualJSourceProgramSemantics(source, authorities, declared);
    ++realSourceFixtures;
    ok &= expect(program.unitStatus() == CompilationUnitCheckStatus::Valid);
    bool selfEdge = false;
    for (const auto &edgeRecord : program.callEdges())
      selfEdge = selfEdge || (edgeRecord.caller == *recursive &&
                              edgeRecord.callee ==
                                  ResolvedCallableIdentity::internal(
                                      *recursive));
    ok &= expect(selfEdge);
    const auto fromSelf =
        evaluateSourceSemanticClosure(program, *recursive);
    ok &= expect(fromSelf.closed());
    ok &= expect(identityValues(fromSelf.reachability.reachableInternal) ==
                 std::vector{recursive->value()});
    const auto main = findFunctionSymbol(program, "main", true);
    ok &= expect(main.has_value());
    const auto fromMain = evaluateSourceSemanticClosure(program, *main);
    ok &= expect(identityValues(fromMain.reachability.reachableInternal) ==
                 std::vector{main->value()});
    ++graphCases;
  }
  return ok;
}

// ---------------------------------------------------------------------------
// Determinism: repeated analyses are bit-identical at the program layer.
// ---------------------------------------------------------------------------

[[nodiscard]] bool determinismHold() {
  bool ok = true;
  SyntheticExecutionCapabilityAuthority supportAll{true};
  const std::vector<std::string> sources{
      fixture("program_main_helpers.duj"),
      fixture("program_capture_unavailable.duj"),
      fixture("program_broken_unreachable.duj"),
  };
  for (const auto &source : sources) {
    const auto first = analyze(source);
    const auto second = analyze(source);
    ok &= expect(first.unitStatus() == second.unitStatus());
    ok &= expect(sameEdges(first, second));
    const auto resolutionFirst = resolveProgramEntry(
        first, SourceEntrySelectionRequest::defaultRootMain());
    const auto resolutionSecond = resolveProgramEntry(
        second, SourceEntrySelectionRequest::defaultRootMain());
    ok &= expect(resolutionFirst.kind == resolutionSecond.kind &&
                 resolutionFirst.symbol == resolutionSecond.symbol);
    const auto readinessFirst = analyzeProgramExecutionReadiness(
        first, SourceEntrySelectionRequest::defaultRootMain(), supportAll);
    const auto readinessSecond = analyzeProgramExecutionReadiness(
        second, SourceEntrySelectionRequest::defaultRootMain(), supportAll);
    ok &= expect(readinessFirst.ready() == readinessSecond.ready());
    ok &= expect(readinessDiagnosticKinds(readinessFirst) ==
                 readinessDiagnosticKinds(readinessSecond));
    ++determinismCases;
    ++realSourceFixtures;
  }
  return ok;
}

// ---------------------------------------------------------------------------
// Large graph stress: chain + fan-out + unreachable cluster.
// ---------------------------------------------------------------------------

[[nodiscard]] std::string buildStressSource(std::size_t chain,
                                            std::size_t fanoutBase,
                                            std::size_t unreachable) {
  std::string source = "function f0() -> Unit\n    ()\nend\n\n";
  for (std::size_t i = 1; i < chain; ++i) {
    source += "function f" + std::to_string(i) + "() -> Unit\n";
    if (i >= fanoutBase)
      source += "    f" + std::to_string(i - fanoutBase) + "()\n";
    source += "    f" + std::to_string(i - 1) + "()\nend\n\n";
  }
  source += "function u0() -> Unit\n    ()\nend\n\n";
  for (std::size_t i = 1; i < unreachable; ++i)
    source += "function u" + std::to_string(i) + "() -> Unit\n    u" +
              std::to_string(i - 1) + "()\nend\n\n";
  source += "function main() -> Unit\n    f" + std::to_string(chain - 1) +
            "()\nend\n";
  return source;
}

[[nodiscard]] bool stressHold() {
  bool ok = true;
  constexpr std::size_t chain = 400;
  constexpr std::size_t unreachable = 50;
  const auto source = buildStressSource(chain, 200, unreachable);
  stressFunctions = chain + unreachable + 1;
  SyntheticExecutionCapabilityAuthority supportAll{true};

  const auto first = analyze(source);
  const auto second = analyze(source);
  ok &= expect(first.unitStatus() == CompilationUnitCheckStatus::Valid);
  // 399 chain edges + 200 fan-out edges + 49 unreachable-chain edges + 1
  // entry edge.
  ok &= expect(first.callEdges().size() == 399 + 200 + 49 + 1);
  ok &= expect(sameEdges(first, second));

  const auto main = findFunctionSymbol(first, "main", true);
  ok &= expect(main.has_value());
  const auto closure = evaluateSourceSemanticClosure(first, *main);
  ok &= expect(closure.closed());
  ok &= expect(closure.reachability.reachableInternal.size() == chain + 1);
  ok &= expect(std::is_sorted(
      closure.reachability.reachableInternal.begin(),
      closure.reachability.reachableInternal.end(),
      [](CallableSymbolId a, CallableSymbolId b) { return a.value() < b.value(); }));
  const auto closureSecond = evaluateSourceSemanticClosure(second, *main);
  ok &= expect(identityValues(closure.reachability.reachableInternal) ==
               identityValues(closureSecond.reachability.reachableInternal));

  const auto ready = analyzeProgramExecutionReadiness(
      first, SourceEntrySelectionRequest::defaultRootMain(), supportAll);
  ok &= expect(ready.ready());
  if (ready.ready())
    ok &= expect(ready.certificate->reachableInternal().size() == chain + 1);
  AbsentExecutionCapabilityAuthority absent;
  const auto blocked = analyzeProgramExecutionReadiness(
      first, SourceEntrySelectionRequest::defaultRootMain(), absent);
  ok &= expect(!blocked.ready());
  ok &= expect(blocked.diagnostics.size() == chain + 1);
  return ok;
}

} // namespace

namespace {

// ---------------------------------------------------------------------------
// Step 238-B: program-analysis-instance provenance.
// ---------------------------------------------------------------------------

// Compile-time strong-type isolation: the provenance token cannot mix with
// any semantic identity domain or with raw integers.
static_assert(!std::is_convertible_v<ProgramAnalysisInstanceId,
                                     CallableSymbolId>);
static_assert(!std::is_convertible_v<CallableSymbolId,
                                     ProgramAnalysisInstanceId>);
static_assert(
    !std::is_convertible_v<ProgramAnalysisInstanceId, BindingId>);
static_assert(
    !std::is_convertible_v<ProgramAnalysisInstanceId, ValueInstanceId>);
static_assert(
    !std::is_convertible_v<ProgramAnalysisInstanceId, StorageObjectId>);
static_assert(
    !std::is_convertible_v<ProgramAnalysisInstanceId, CleanupScopeId>);
static_assert(
    !std::is_convertible_v<ProgramAnalysisInstanceId, StagingId>);
static_assert(
    !std::is_convertible_v<ProgramAnalysisInstanceId, LexicalScopeId>);
static_assert(
    !std::is_convertible_v<std::uint64_t, ProgramAnalysisInstanceId>);
static_assert(
    !std::is_convertible_v<ProgramAnalysisInstanceId, std::uint64_t>);
static_assert(!std::is_integral_v<ProgramAnalysisInstanceId>);

[[nodiscard]] bool provenanceHold() {
  bool ok = true;
  SyntheticExecutionCapabilityAuthority supportAll{true};
  const std::string mainUnit =
      "function main() -> Unit\n    ()\nend\n";

  {
    // Fresh analysis carries issued provenance.
    const auto program = analyze(mainUnit);
    ok &= expect(program.instanceId().issued());
    ++provenanceCases;
  }

  for (const std::string &source :
       {mainUnit, std::string{fixture("program_main_helpers.duj")}}) {
    // Same source analyzed twice: semantically identical, provenance
    // distinct. The instance id is not a source fingerprint.
    const auto a = analyze(source);
    const auto b = analyze(source);
    ok &= expect(a.instanceId().issued() && b.instanceId().issued());
    ok &= expect(a.instanceId() != b.instanceId());
    ok &= expect(
        !isProgramAnalysisProvenanceMatch(a.instanceId(), b.instanceId()));
    // Semantic projection equality: status, edges, readiness outcome.
    ok &= expect(a.unitStatus() == b.unitStatus() && sameEdges(a, b));
    const auto ra = analyzeProgramExecutionReadiness(
        a, SourceEntrySelectionRequest::defaultRootMain(), supportAll);
    const auto rb = analyzeProgramExecutionReadiness(
        b, SourceEntrySelectionRequest::defaultRootMain(), supportAll);
    ok &= expect(ra.ready() == rb.ready());
    ok &= expect(readinessDiagnosticKinds(ra) ==
                 readinessDiagnosticKinds(rb));
    if (ra.ready() && rb.ready()) {
      // Same numeric entry and reachable ids across both analyses...
      ok &= expect(ra.certificate->entry() == rb.certificate->entry());
      ok &= expect(identityValues(ra.certificate->reachableInternal()) ==
                   identityValues(rb.certificate->reachableInternal()));
      // ...but each certificate belongs only to its own analysis lineage.
      ok &= expect(isProgramAnalysisProvenanceMatch(
          a.instanceId(), ra.certificate->instanceId()));
      ok &= expect(isProgramAnalysisProvenanceMatch(
          b.instanceId(), rb.certificate->instanceId()));
      ok &= expect(!isProgramAnalysisProvenanceMatch(
          a.instanceId(), rb.certificate->instanceId()));
      ok &= expect(!isProgramAnalysisProvenanceMatch(
          b.instanceId(), ra.certificate->instanceId()));
      crossProgramCases += 2;
    }
    ++sameSourceReanalysisCases;
    ++provenanceCases;
  }

  {
    // Copy/move of one analysis preserves its lineage.
    auto original = analyze(mainUnit);
    const auto copied = original;
    ok &= expect(copied.instanceId() == original.instanceId());
    ok &= expect(isProgramAnalysisProvenanceMatch(copied.instanceId(),
                                                  original.instanceId()));
    ++copyMoveLineageCases;
    const auto moved = std::move(original);
    ok &= expect(moved.instanceId() == copied.instanceId());
    ++copyMoveLineageCases;
    // Transitivity: a certificate issued from the moved artifact matches
    // the copy's provenance too.
    const auto readiness = analyzeProgramExecutionReadiness(
        moved, SourceEntrySelectionRequest::defaultRootMain(), supportAll);
    ok &= expect(readiness.ready() &&
                 isProgramAnalysisProvenanceMatch(
                     copied.instanceId(),
                     readiness.certificate->instanceId()));
    ++provenanceCases;
  }

  {
    // Repeated readiness from one analysis: identical provenance.
    const auto program = analyze(mainUnit);
    const auto first = analyzeProgramExecutionReadiness(
        program, SourceEntrySelectionRequest::defaultRootMain(), supportAll);
    const auto second = analyzeProgramExecutionReadiness(
        program, SourceEntrySelectionRequest::defaultRootMain(), supportAll);
    ok &= expect(first.ready() && second.ready());
    ok &= expect(first.certificate->instanceId() == program.instanceId());
    ok &= expect(second.certificate->instanceId() == program.instanceId());
    ok &= expect(first.certificate->instanceId() ==
                 second.certificate->instanceId());
    ++provenanceCases;
  }

  {
    // Entry selection does not affect provenance: explicit solve, default
    // main, and explicit main share the analysis lineage while selecting
    // different entries.
    const auto program = analyze(fixture("program_explicit_solve.duj"));
    const auto solve = findFunctionSymbol(program, "solve", true);
    const auto main = findFunctionSymbol(program, "main", true);
    ok &= expect(solve.has_value() && main.has_value());
    const auto bySolve = analyzeProgramExecutionReadiness(
        program, SourceEntrySelectionRequest::explicitSymbol(*solve),
        supportAll);
    const auto byDefault = analyzeProgramExecutionReadiness(
        program, SourceEntrySelectionRequest::defaultRootMain(), supportAll);
    const auto byExplicitMain = analyzeProgramExecutionReadiness(
        program, SourceEntrySelectionRequest::explicitSymbol(*main),
        supportAll);
    ok &= expect(bySolve.ready() && byDefault.ready() &&
                 byExplicitMain.ready());
    ok &= expect(bySolve.certificate->entry() == *solve &&
                 byDefault.certificate->entry() == *main &&
                 byExplicitMain.certificate->entry() == *main);
    ok &= expect(bySolve.certificate->instanceId() == program.instanceId() &&
                 byDefault.certificate->instanceId() == program.instanceId() &&
                 byExplicitMain.certificate->instanceId() ==
                     program.instanceId());
    ++realSourceFixtures;
    ++provenanceCases;
  }

  {
    // Cross-program same-numeric-symbol adversary: both programs give main
    // the same CallableSymbolId value, but provenance separates them.
    const std::string programB =
        mainUnit + "\nfunction extra(Int64 x) -> Int64\n    x + 1\nend\n";
    const auto a = analyze(mainUnit);
    const auto b = analyze(programB);
    const auto certA = analyzeProgramExecutionReadiness(
        a, SourceEntrySelectionRequest::defaultRootMain(), supportAll);
    const auto certB = analyzeProgramExecutionReadiness(
        b, SourceEntrySelectionRequest::defaultRootMain(), supportAll);
    ok &= expect(certA.ready() && certB.ready());
    ok &= expect(certA.certificate->entry() == certB.certificate->entry());
    ok &= expect(certA.certificate->instanceId() !=
                 certB.certificate->instanceId());
    ok &= expect(isProgramAnalysisProvenanceMatch(
        a.instanceId(), certA.certificate->instanceId()));
    ok &= expect(isProgramAnalysisProvenanceMatch(
        b.instanceId(), certB.certificate->instanceId()));
    ok &= expect(!isProgramAnalysisProvenanceMatch(
        a.instanceId(), certB.certificate->instanceId()));
    ok &= expect(!isProgramAnalysisProvenanceMatch(
        b.instanceId(), certA.certificate->instanceId()));
    crossProgramCases += 2;
    ++provenanceCases;
  }

  {
    // Invalid analysis: provenance exists, no certificate is issued.
    const auto broken = analyze(fixture("program_broken_unreachable.duj"));
    ok &= expect(broken.instanceId().issued());
    const auto readiness = analyzeProgramExecutionReadiness(
        broken, SourceEntrySelectionRequest::defaultRootMain(), supportAll);
    ok &= expect(!readiness.ready() && !readiness.certificate.has_value());
    ++realSourceFixtures;
    ++provenanceCases;
  }

  {
    // Invalid omitted-result source: no certificate or provenance artifact.
    const auto omitted = analyze(fixture("program_main_inferred.duj"));
    const auto readiness = analyzeProgramExecutionReadiness(
        omitted, SourceEntrySelectionRequest::defaultRootMain(),
        supportAll);
    ok &= expect(!readiness.ready() && !readiness.certificate.has_value());
    ++realSourceFixtures;
    ++provenanceCases;
  }

  {
    // Unissued/default provenance fails closed: it never matches anything,
    // not even itself or another unissued token.
    // N1.5.1 second pass: the certificate is an invariant-bearing value
    // type — not an aggregate, not default-constructible. A fabricated
    // certificate cannot be expressed through the public API at all; only
    // analyzeProgramExecutionReadiness issues one. Copying an authentic
    // certificate remains legal.
    static_assert(!std::is_aggregate_v<SourceExecutionReadinessCertificate>);
    static_assert(
        !std::is_default_constructible_v<SourceExecutionReadinessCertificate>);
    static_assert(
        std::is_copy_constructible_v<SourceExecutionReadinessCertificate>);
    const ProgramAnalysisInstanceId unissued;
    const ProgramAnalysisInstanceId alsoUnissued;
    ok &= expect(!unissued.issued());
    ok &= expect(!isProgramAnalysisProvenanceMatch(unissued, unissued));
    ok &= expect(
        !isProgramAnalysisProvenanceMatch(unissued, alsoUnissued));
    const auto program = analyze(mainUnit);
    ok &= expect(
        !isProgramAnalysisProvenanceMatch(unissued, program.instanceId()));
    ++provenanceCases;
  }

  {
    // Reflexive lineage law: a certificate always matches its own issuing
    // analysis.
    const auto program = analyze(mainUnit);
    const auto readiness = analyzeProgramExecutionReadiness(
        program, SourceEntrySelectionRequest::defaultRootMain(), supportAll);
    ok &= expect(readiness.ready() &&
                 isProgramAnalysisProvenanceMatch(
                     program.instanceId(),
                     readiness.certificate->instanceId()));
    ++provenanceCases;
  }

  {
    // No selection: a valid library unit issues no certificate, hence no
    // provenance artifact, while the analysis itself still carries one.
    const auto program = analyze(fixture("program_valid_library.duj"));
    ok &= expect(program.instanceId().issued());
    const auto readiness = analyzeProgramExecutionReadiness(
        program, SourceEntrySelectionRequest::none(), supportAll);
    ok &= expect(!readiness.ready() && !readiness.certificate.has_value());
    ++realSourceFixtures;
    ++provenanceCases;
  }

  return ok;
}

// ---------------------------------------------------------------------------
// Step 238-B1: atomic issuance exhaustion/wraparound hardening. Every case
// exercises the exact production transition primitive on local counters;
// the global production counter is never reset or seeded.
// ---------------------------------------------------------------------------

[[nodiscard]] bool issuanceHardeningHold() {
  bool ok = true;
  constexpr std::uint64_t max = std::numeric_limits<std::uint64_t>::max();

  {
    // Sequential near-wrap: last issuable value is UINT64_MAX - 1; the
    // sentinel is detected before any mutation and sticks.
    std::atomic<std::uint64_t> counter{max - 2};
    const auto first =
        dualj::source::detail::tryClaimProgramAnalysisIssuanceValue(counter);
    ok &= expect(first.has_value() && *first == max - 2 &&
                 counter == max - 1);
    const auto second =
        dualj::source::detail::tryClaimProgramAnalysisIssuanceValue(counter);
    ok &= expect(second.has_value() && *second == max - 1 && counter == max);
    const auto third =
        dualj::source::detail::tryClaimProgramAnalysisIssuanceValue(counter);
    ok &= expect(!third.has_value() && counter == max);
    const auto fourth =
        dualj::source::detail::tryClaimProgramAnalysisIssuanceValue(counter);
    ok &= expect(!fourth.has_value() && counter == max);
    ok &= expect(counter != 0 && counter != 1);
    ++provenanceExhaustionCases;
  }

  {
    // Sticky exhaustion: 100 further attempts all fail; state never
    // mutates, never wraps to 0 or any low reused value.
    std::atomic<std::uint64_t> counter{max};
    bool anySuccess = false;
    for (int attempt = 0; attempt < 100; ++attempt)
      anySuccess |=
          dualj::source::detail::tryClaimProgramAnalysisIssuanceValue(counter)
              .has_value();
    ok &= expect(!anySuccess && counter == max);
    ++provenanceExhaustionCases;
  }

  {
    // A zero state fails closed and is never claimed from.
    std::atomic<std::uint64_t> counter{0};
    const auto claimed =
        dualj::source::detail::tryClaimProgramAnalysisIssuanceValue(counter);
    ok &= expect(!claimed.has_value() && counter == 0);
    ++provenanceExhaustionCases;
  }

  // Concurrent near-wrap: the final slot has exactly one winner, the state
  // settles on the sentinel, and zero is never published. Repeated for
  // flakiness evidence.
  for (int round = 0; round < 50; ++round) {
    std::atomic<std::uint64_t> counter{max - 1};
    constexpr int kThreads = 8;
    std::atomic<int> ready{0};
    std::atomic<bool> start{false};
    std::vector<std::optional<std::uint64_t>> results(kThreads);
    std::vector<std::thread> threads;
    threads.reserve(kThreads);
    for (int t = 0; t < kThreads; ++t)
      threads.emplace_back([&, t] {
        ready.fetch_add(1, std::memory_order_relaxed);
        while (!start.load(std::memory_order_relaxed)) {
        }
        results[t] =
            dualj::source::detail::tryClaimProgramAnalysisIssuanceValue(counter);
      });
    while (ready.load(std::memory_order_relaxed) != kThreads) {
    }
    start.store(true, std::memory_order_relaxed);
    for (auto &thread : threads)
      thread.join();
    int successes = 0;
    for (const auto &result : results) {
      if (result.has_value()) {
        ++successes;
        ok &= expect(*result == max - 1);
      }
    }
    ok &= expect(successes == 1 && counter == max && counter != 0);
    ++provenanceConcurrencyCases;
  }

  {
    // Normal concurrent uniqueness: 8 threads x 1000 claims, all nonzero,
    // all distinct, counter ends exactly past the last claim.
    constexpr int kThreads = 8;
    constexpr int kClaims = 1000;
    std::atomic<std::uint64_t> counter{1};
    std::atomic<int> ready{0};
    std::atomic<bool> start{false};
    std::vector<std::vector<std::uint64_t>> claimed(kThreads);
    std::vector<std::thread> threads;
    threads.reserve(kThreads);
    for (int t = 0; t < kThreads; ++t)
      threads.emplace_back([&, t] {
        ready.fetch_add(1, std::memory_order_relaxed);
        while (!start.load(std::memory_order_relaxed)) {
        }
        for (int i = 0; i < kClaims; ++i) {
          const auto value =
              dualj::source::detail::tryClaimProgramAnalysisIssuanceValue(
                  counter);
          if (value.has_value())
            claimed[t].push_back(*value);
        }
      });
    while (ready.load(std::memory_order_relaxed) != kThreads) {
    }
    start.store(true, std::memory_order_relaxed);
    for (auto &thread : threads)
      thread.join();
    std::set<std::uint64_t> all;
    std::size_t total = 0;
    for (const auto &perThread : claimed) {
      total += perThread.size();
      all.insert(perThread.begin(), perThread.end());
    }
    ok &= expect(total == static_cast<std::size_t>(kThreads * kClaims));
    ok &= expect(all.size() == total);
    ok &= expect(!all.contains(0));
    ok &= expect(counter ==
                 static_cast<std::uint64_t>(kThreads * kClaims) + 1);
    ++provenanceConcurrencyCases;
  }

  {
    // The canonical production issuer still issues distinct valid tokens.
    const auto first = issueProgramAnalysisInstanceId();
    const auto second = issueProgramAnalysisInstanceId();
    ok &= expect(first.issued() && second.issued() && !(first == second));
    ++provenanceIssuanceCases;
  }
  return ok;
}

} // namespace

int main() {
  if (!classificationCertificatesHold() || !fixtureTestsHold() ||
      !unitStatusMatrixHold() || !eligibilityMatrixHold() ||
      !readinessMatrixHold() || !externalBindingHold() || !graphHold() ||
      !determinismHold() || !stressHold() || !provenanceHold() ||
      !issuanceHardeningHold())
    return 1;
  std::cout << "SOURCE_PROGRAM_READINESS_TESTS_PASS assertions="
            << assertionCount << " fixtures=" << realSourceFixtures
            << " classification_certificates=" << classificationCertificates
            << " unit_status_matrix_cases=" << unitStatusMatrixCases
            << " eligibility_matrix_cases=" << eligibilityMatrixCases
            << " readiness_matrix_cases=" << readinessMatrixCases
            << " external_binding_cases=" << externalBindingCases
            << " graph_cases=" << graphCases
            << " determinism_cases=" << determinismCases
            << " stress_functions=" << stressFunctions
            << " provenance_cases=" << provenanceCases
            << " cross_program_cases=" << crossProgramCases
            << " same_source_reanalysis_cases=" << sameSourceReanalysisCases
            << " copy_move_lineage_cases=" << copyMoveLineageCases
            << " provenance_issuance_cases=" << provenanceIssuanceCases
            << " provenance_exhaustion_cases=" << provenanceExhaustionCases
            << " provenance_concurrency_cases="
            << provenanceConcurrencyCases << "\n";
  return 0;
}
