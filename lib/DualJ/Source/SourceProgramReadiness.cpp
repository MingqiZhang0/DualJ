#include "DualJ/Source/SourceProgramReadiness.h"

#include "DualJ/Source/SourceArtifactPromotionOracle.h"

#include "DualJ/Tool/PerfDetail.h"
#include "DualJ/Tool/PerfTrace.h"

#include <atomic>
#include <cstdlib>
#include <set>

namespace dualj::source {

// ---------------------------------------------------------------------------
// Program-analysis-instance provenance issuance
// ---------------------------------------------------------------------------

ProgramAnalysisInstanceId issueProgramAnalysisInstanceId() {
  // Process-local monotone issuance. Each successful claim yields a token
  // never issued before in this process, so no two analyses — including
  // byte-identical reanalyses — share provenance. The transition primitive
  // checks exhaustion BEFORE mutating: the counter can never publish 0 or
  // wrap into the previously issued range, even under concurrent
  // exhaustion. On exhaustion (UINT64_MAX reserved as the sticky sentinel)
  // issuance fails closed by aborting: an internal infrastructure failure,
  // never a user diagnostic.
  static std::atomic<std::uint64_t> next{1};
  const auto claimed = detail::tryClaimProgramAnalysisIssuanceValue(next);
  if (!claimed.has_value())
    std::abort();
  return ProgramAnalysisInstanceId{*claimed};
}

// ---------------------------------------------------------------------------
// Diagnostic classification
// ---------------------------------------------------------------------------

SourceProgramDiagnosticDisposition
classifySourceProgramDiagnostic(SourceSyntaxDiagnosticKind kind) {
  // Every syntax diagnostic is a structural source error: the bytes
  // contradict the frozen grammar or the frozen quantity-spelling rules.
  switch (kind) {
  case SourceSyntaxDiagnosticKind::UnknownCharacter:
  case SourceSyntaxDiagnosticKind::MalformedNumericLiteral:
  case SourceSyntaxDiagnosticKind::MalformedBackslashRun:
  case SourceSyntaxDiagnosticKind::MissingQuantityCommand:
  case SourceSyntaxDiagnosticKind::InvalidQuantitySymbol:
  case SourceSyntaxDiagnosticKind::MalformedQuantityIdentitySuffix:
  case SourceSyntaxDiagnosticKind::MalformedQuantityElementSuffix:
  case SourceSyntaxDiagnosticKind::MalformedQuantityIterationSuffix:
  case SourceSyntaxDiagnosticKind::LeadingZeroDecimalLabel:
  case SourceSyntaxDiagnosticKind::IllegalWhitespaceInQuantityOccurrence:
  case SourceSyntaxDiagnosticKind::UnsupportedSymbolicQuantityLabel:
  case SourceSyntaxDiagnosticKind::QuantityFunctionDeclarationUnsupported:
  case SourceSyntaxDiagnosticKind::UnexpectedToken:
  case SourceSyntaxDiagnosticKind::ExpectedExpression:
  case SourceSyntaxDiagnosticKind::ExpectedIdentifier:
  case SourceSyntaxDiagnosticKind::ExpectedTypeReference:
  case SourceSyntaxDiagnosticKind::ExpectedFieldInitializer:
  case SourceSyntaxDiagnosticKind::MissingEnd:
  case SourceSyntaxDiagnosticKind::UnmatchedElse:
  case SourceSyntaxDiagnosticKind::NestedStructDeclarationUnsupported:
  // TYPE-FIRST 0.0.1: the colon-typed declaration spelling is removed
  // source — a structural contradiction, never a warning or alias.
  case SourceSyntaxDiagnosticKind::ColonDeclarationSyntaxRemoved:
  // String v0 literal defects are structural source errors: the bytes
  // contradict the frozen literal grammar/UTF-8 contract.
  case SourceSyntaxDiagnosticKind::UnterminatedStringLiteral:
  case SourceSyntaxDiagnosticKind::RawNewlineInStringLiteral:
  case SourceSyntaxDiagnosticKind::UnknownStringEscape:
  case SourceSyntaxDiagnosticKind::InvalidStringLiteralUtf8:
  // N2 Gate C: interpolated-String structural defects are the same
  // disposition family as ordinary String literal defects.
  case SourceSyntaxDiagnosticKind::UnterminatedInterpolatedString:
  case SourceSyntaxDiagnosticKind::LoneClosingBraceInInterpolation:
  case SourceSyntaxDiagnosticKind::EmptyInterpolationHole:
  // Gate D: an invalid `Type ? Type` declaration domain is a structural
  // source error: the spelling contradicts the dedicated declaration
  // grammar (the only domain is Rational ? Irrational).
  case SourceSyntaxDiagnosticKind::InvalidExactClassDomain:
  case SourceSyntaxDiagnosticKind::InvalidTypeObservationReceiver:
  case SourceSyntaxDiagnosticKind::InvalidTypeObservationArity:
  case SourceSyntaxDiagnosticKind::InvalidTypeObservationPattern:
    return SourceProgramDiagnosticDisposition::SourceInvalid;
  }
  // TD-02 closure: every classifier switch is intentionally exhaustive with
  // no default, so a newly added enumerator trips -Wswitch at compile time.
  // The abort is the fail-closed runtime backstop (an internal
  // classification infrastructure failure), never a silent fallback.
  std::abort();
}

SourceProgramDiagnosticDisposition
classifySourceProgramDiagnostic(SourceLexicalDiagnosticKind kind) {
  switch (kind) {
  case SourceLexicalDiagnosticKind::DuplicateBindingInScope:
  case SourceLexicalDiagnosticKind::AssignmentTargetResolutionError:
  case SourceLexicalDiagnosticKind::UnknownQuantityBaseBinding:
    return SourceProgramDiagnosticDisposition::SourceInvalid;
  case SourceLexicalDiagnosticKind::CaptureSemanticsUnavailable:
    return SourceProgramDiagnosticDisposition::SemanticAnalysisUnavailable;
  }
  // TD-02 closure: exhaustive switch, no default (see the syntax overload).
  std::abort();
}

SourceProgramDiagnosticDisposition
classifySourceProgramDiagnostic(SourceDiagnosticKind kind) {
  switch (kind) {
  // Structural placement errors.
  case SourceDiagnosticKind::ReturnOutsideCallable:
  case SourceDiagnosticKind::BreakOutsideLoop:
  case SourceDiagnosticKind::ContinueOutsideLoop:
  // Declaration evidence the source was required to provide.
  case SourceDiagnosticKind::MissingParameterType:
  case SourceDiagnosticKind::UnresolvedSourceType:
  case SourceDiagnosticKind::UnsupportedSourceType:
  // Closed single-file v0: unresolved names are source errors, not
  // capability gaps (Step 233 forbids retroactive repair).
  case SourceDiagnosticKind::UnknownIdentifier:
  case SourceDiagnosticKind::UnknownCallable:
  case SourceDiagnosticKind::UnknownQuantityBaseBinding:
  // Semantic contradictions.
  case SourceDiagnosticKind::CallArgumentMismatch:
  case SourceDiagnosticKind::InvalidOperandType:
  case SourceDiagnosticKind::UseOfUninitializedBinding:
  case SourceDiagnosticKind::UseAfterMove:
  case SourceDiagnosticKind::PossiblyUninitializedUse:
  case SourceDiagnosticKind::PossiblyMovedUse:
  case SourceDiagnosticKind::LoopCarriedMovedValue:
  case SourceDiagnosticKind::AssignmentTypeMismatch:
  case SourceDiagnosticKind::DuplicateBindingInScope:
  case SourceDiagnosticKind::AssignmentTargetResolutionError:
  case SourceDiagnosticKind::NotCallable:
  case SourceDiagnosticKind::InvalidIterationSemantics:
  case SourceDiagnosticKind::MixedExplicitReturnDiscard:
  case SourceDiagnosticKind::MissingValueInDemandedIfBranch:
  case SourceDiagnosticKind::ResultTypeConflict:
  case SourceDiagnosticKind::ExplicitResultTypeMismatch:
  case SourceDiagnosticKind::InvalidBorrowedResultEscape:
  case SourceDiagnosticKind::ConsumedParameterBorrowedResult:
  case SourceDiagnosticKind::LifetimeViolation:
  case SourceDiagnosticKind::AliasConsumeConflict:
  case SourceDiagnosticKind::UseAfterConsume:
  // DualJ STEP236-AFRESH: a stale argument authority is a source
  // contradiction (the source consumed/retired the authority before the
  // boundary), not a capability gap.
  case SourceDiagnosticKind::ArgumentAuthorityExpired:
  // DualJ PARAM-BOUNDARY-SURFACE: a missing or unexpected ownership
  // transfer acknowledgement is a source-level contract violation, not
  // a capability gap.
  case SourceDiagnosticKind::MissingOwnershipTransferAcknowledgement:
  case SourceDiagnosticKind::UnexpectedOwnershipTransferAcknowledgement:
  // The discardability authority proved the discard illegal: a contradiction,
  // not a knowledge gap.
  case SourceDiagnosticKind::DiscardForbidden:
  // The frozen S() rule: the source names both a callable and a nominal
  // for the zero-argument form — a source-level name conflict.
  case SourceDiagnosticKind::AmbiguousCallConstructionHead:
  // The frozen construction front-end rejected the source
  // (unknown/duplicate/missing/out-of-order field, unknown nominal).
  case SourceDiagnosticKind::InvalidConstruction:
  // Struct v0 Closure S2: unknown field / invalid projection — a source
  // defect, not a capability gap.
  case SourceDiagnosticKind::FieldProjectionUnavailable:
  case SourceDiagnosticKind::InvalidTypeObservation:
  case SourceDiagnosticKind::DuplicateResultAlternative:
  case SourceDiagnosticKind::ResultAlternativeTypeMismatch:
  case SourceDiagnosticKind::UnresolvedResultAlternatives:
  case SourceDiagnosticKind::TryRequiresOneNormalAlternative:
  case SourceDiagnosticKind::MissingErrorPropagationTarget:
  case SourceDiagnosticKind::ResultHandlerMissingCase:
  case SourceDiagnosticKind::ResultHandlerExtraCase:
  case SourceDiagnosticKind::ResultHandlerDuplicateCase:
  case SourceDiagnosticKind::ResultHandlerRoleMismatch:
  case SourceDiagnosticKind::ResultHandlerTrivialOrdinaryCall:
  case SourceDiagnosticKind::UnitResultBinder:
  case SourceDiagnosticKind::DirectResultForwardingMismatch:
    return SourceProgramDiagnosticDisposition::SourceInvalid;
  // Recognized semantics the current compiler cannot certify.
  case SourceDiagnosticKind::AssignmentTransferUnavailable:
  case SourceDiagnosticKind::AssignmentControlFlowUnsupported:
  case SourceDiagnosticKind::ExpressionEffectUnavailable:
  case SourceDiagnosticKind::IterableEffectUnavailable:
  case SourceDiagnosticKind::CaptureSemanticsUnavailable:
  case SourceDiagnosticKind::ElementReferenceSemanticsUnavailable:
  case SourceDiagnosticKind::ElementAssignmentSemanticsUnavailable:
  case SourceDiagnosticKind::IterationReferenceSemanticsUnavailable:
  case SourceDiagnosticKind::IterationAssignmentSemanticsUnavailable:
  case SourceDiagnosticKind::IterationSemanticsUnavailable:
  case SourceDiagnosticKind::IterationSemanticsUnsupported:
  case SourceDiagnosticKind::DiscardabilityUnknown:
  case SourceDiagnosticKind::InferenceUnavailableAllDiverging:
  case SourceDiagnosticKind::BorrowedResultLifetimeUnknown:
  case SourceDiagnosticKind::ResultTransferUnavailable:
  case SourceDiagnosticKind::OwnershipTransferUnavailable:
  case SourceDiagnosticKind::ResultRelationUnavailable:
  // Recognized construction semantics the current compiler cannot yet
  // evaluate (Phase 5B.2): a capability gap, not a source defect.
  case SourceDiagnosticKind::ConstructionEvaluationUnavailable:
  case SourceDiagnosticKind::AnalysisIncomplete:
    return SourceProgramDiagnosticDisposition::SemanticAnalysisUnavailable;
  }
  // TD-02 closure: exhaustive switch, no default (see the syntax overload).
  std::abort();
}

SourceProgramDiagnosticDisposition
classifySourceProgramDiagnostic(SourceContractFormationDiagnosticKind kind) {
  switch (kind) {
  // Mandatory v0 declaration evidence absent: a source defect.
  case SourceContractFormationDiagnosticKind::MissingDeclarationEvidence:
  // Available evidence contradicts the declaration/contract.
  case SourceContractFormationDiagnosticKind::ProjectedContractInvalid:
  case SourceContractFormationDiagnosticKind::ContractViolation:
  case SourceContractFormationDiagnosticKind::OwnershipRequirementViolation:
  case SourceContractFormationDiagnosticKind::RecursiveContractMismatch:
  // DualJ PARAM-BOUNDARY-SURFACE: an explicit source assertion that
  // contradicts an explicitly supplied declared contract.
  case SourceContractFormationDiagnosticKind::
      BoundaryOwnershipDeclarationMismatch:
    return SourceProgramDiagnosticDisposition::SourceInvalid;
  // Evidence gaps and unsupported structures: capability boundaries. The
  // root-cause body diagnostic is classified on its own stream; when that
  // root cause is Invalid, unit aggregation still reports Invalid because
  // Invalid dominates.
  case SourceContractFormationDiagnosticKind::IncompleteBodyEvidence:
  case SourceContractFormationDiagnosticKind::ContractNotRepresentable:
  case SourceContractFormationDiagnosticKind::RecursiveContractRequired:
  case SourceContractFormationDiagnosticKind::CallableStructureUnavailable:
    return SourceProgramDiagnosticDisposition::SemanticAnalysisUnavailable;
  }
  // TD-02 closure: exhaustive switch, no default (see the syntax overload).
  std::abort();
}

SourceProgramDiagnosticDisposition
classifySourceProgramDiagnostic(SourceNominalFormationDiagnosticKind kind) {
  // Every nominal formation diagnostic is a source validity error: the
  // declarations contradict the frozen nominal type formation rules.
  switch (kind) {
  case SourceNominalFormationDiagnosticKind::DuplicateNominalTypeName:
  case SourceNominalFormationDiagnosticKind::DuplicateFieldName:
  case SourceNominalFormationDiagnosticKind::UnknownFieldType:
  case SourceNominalFormationDiagnosticKind::RecursiveByValueTypeCycle:
    return SourceProgramDiagnosticDisposition::SourceInvalid;
  }
  // TD-02 closure: exhaustive switch, no default (see the syntax overload).
  std::abort();
}

CompilationUnitCheckStatus deriveCompilationUnitCheckStatus(
    const SourceProgramContractAnalysis &analysis) {
  bool unavailable = false;
  const auto absorb = [&](SourceProgramDiagnosticDisposition disposition) {
    if (disposition == SourceProgramDiagnosticDisposition::SourceInvalid)
      return CompilationUnitCheckStatus::Invalid;
    unavailable = true;
    return CompilationUnitCheckStatus::AnalysisUnavailable;
  };
  for (const auto &diagnostic : analysis.program.syntaxDiagnostics)
    if (absorb(classifySourceProgramDiagnostic(diagnostic.kind)) ==
        CompilationUnitCheckStatus::Invalid)
      return CompilationUnitCheckStatus::Invalid;
  if (analysis.typeContext)
    for (const auto &diagnostic : analysis.typeContext->diagnostics())
      if (absorb(classifySourceProgramDiagnostic(diagnostic.kind)) ==
          CompilationUnitCheckStatus::Invalid)
        return CompilationUnitCheckStatus::Invalid;
  for (const auto &diagnostic : analysis.program.lexical.diagnostics)
    if (absorb(classifySourceProgramDiagnostic(diagnostic.kind)) ==
        CompilationUnitCheckStatus::Invalid)
      return CompilationUnitCheckStatus::Invalid;
  for (const auto &diagnostic : analysis.program.programDiagnostics)
    if (absorb(classifySourceProgramDiagnostic(diagnostic.kind)) ==
        CompilationUnitCheckStatus::Invalid)
      return CompilationUnitCheckStatus::Invalid;
  for (const auto &function : analysis.program.functions)
    for (const auto &diagnostic : function.diagnostics)
      if (absorb(classifySourceProgramDiagnostic(diagnostic.kind)) ==
          CompilationUnitCheckStatus::Invalid)
        return CompilationUnitCheckStatus::Invalid;
  for (const auto &record : analysis.formation.records)
    for (const auto &diagnostic : record.diagnostics)
      if (absorb(classifySourceProgramDiagnostic(diagnostic.kind)) ==
          CompilationUnitCheckStatus::Invalid)
        return CompilationUnitCheckStatus::Invalid;
  return unavailable ? CompilationUnitCheckStatus::AnalysisUnavailable
                     : CompilationUnitCheckStatus::Valid;
}

// ---------------------------------------------------------------------------
// Program semantic analysis
// ---------------------------------------------------------------------------

const SourceCallableContractFormationRecord *
SourceProgramSemanticAnalysis::findFormationRecord(
    CallableSymbolId symbol) const {
  return analysis_.formation.find(symbol);
}

const SourceFunctionResultAnalysis *
SourceProgramSemanticAnalysis::findFunctionAnalysis(
    CallableSymbolId symbol) const {
  const auto *record = findFormationRecord(symbol);
  if (record == nullptr)
    return nullptr;
  for (const auto &function : analysis_.program.functions)
    if (function.span == record->span)
      return &function;
  return nullptr;
}

bool SourceProgramSemanticAnalysis::isRootLevelCallable(
    CallableSymbolId symbol) const {
  const auto *record = findFormationRecord(symbol);
  if (record == nullptr)
    return false;
  const auto *callable = analysis_.program.lexical.findCallable(record->span);
  if (callable == nullptr || !callable->declaration.has_value())
    return false;
  const auto *declaration =
      analysis_.program.lexical.findDeclaration(*callable->declaration);
  if (declaration == nullptr)
    return false;
  const auto *scope = analysis_.program.lexical.findScope(declaration->scope);
  return scope != nullptr &&
         scope->kind == SourceLexicalScopeKind::ProgramRoot;
}

SourceProgramSemanticAnalysis analyzeDualJSourceProgramSemantics(
    std::string_view source, const SourceSemanticAuthorities &authorities,
    std::span<const std::pair<CallableSymbolId,
                              semantics::CanonicalCallableContract>>
        declaredContracts) {
  const auto instanceId = issueProgramAnalysisInstanceId();
  // Step 240: the canonical factory runs the SAME production pipeline as
  // analyzeDualJSourceProgram (identical stage order, identical lineage
  // coupling) and additionally RETAINS the parse and nominal-construction
  // resolution artifacts the pipeline consumed. Execution preparation
  // projects authoritative facts from these retained artifacts; it never
  // re-parses or re-resolves. N1.5.1 third pass: everything is built in
  // locals and committed through the ONE private constructor, so no
  // caller-observable state is ever mutable after issuance.
  auto parsed = [&] {
    tool::PerfTrace::Scope parseTimer("parse");
    return std::make_shared<SourceParseResult>(parseDualJSource(source));
  }();
  SourceProgramContractAnalysis contractAnalysis;
  auto typeContext = std::make_unique<SourceProgramTypeContext>();
  {
    tool::PerfTrace::Scope typeFormationTimer("type_formation");
    typeContext->formNominalTypes(*parsed);
  }
  contractAnalysis.typeContext = std::move(typeContext);
  auto lexical = [&] {
    tool::PerfTrace::Scope lexicalResolutionTimer("lexical_resolution");
    return resolveSourceSyntaxLexically(*parsed);
  }();
  auto constructions = [&] {
    tool::PerfTrace::Scope constructionResolutionTimer(
        "construction_resolution");
    return std::make_shared<SourceNominalConstructionResolution>(
        resolveSourceNominalConstructions(*parsed, lexical,
                                          *contractAnalysis.typeContext));
  }();
  {
    tool::PerfTrace::Scope contractFormationTimer("contract_formation");
    contractAnalysis.formation = formSourceCallableContracts(
        *parsed, lexical, authorities, declaredContracts, constructions.get(),
        *contractAnalysis.typeContext);
  }
  SourceSemanticAuthorities effective{
      authorities.callables, authorities.discardability, authorities.iteration,
      authorities.canonicalCallables,
      contractAnalysis.formation.completeContractsSpan()};
  contractAnalysis.program = produceSourceProgramWithArtifactPromotion(
      *parsed, std::move(lexical), effective, constructions.get(),
      contractAnalysis.typeContext.get(),
      contractAnalysis.formation.promotionResearch.get());
  if (contractAnalysis.formation.promotionResearch != nullptr &&
      contractAnalysis.formation.promotionResearch->mode !=
          SourcePromotionResearchMode::Disabled &&
      contractAnalysis.formation.promotionResearch->executionMode ==
          SourcePromotionExecutionMode::Reference) {
    const auto report = evaluateSourcePromotionCandidates(
        *contractAnalysis.formation.promotionResearch,
        contractAnalysis.program, effective, contractAnalysis.typeContext.get());
    emitSourcePromotionOracleReport(report);
  }
  tool::PerfDetail::Timer programAssemblyTimer(
      tool::PerfDetail::programAssemblyNs);
  const auto unitStatus = [&] {
    tool::PerfDetail::Timer unitStatusTimer(
        tool::PerfDetail::programUnitStatusNs);
    return deriveCompilationUnitCheckStatus(contractAnalysis);
  }();
  // N1.5.1 second pass: RETAIN the canonical external contract domain this
  // lineage resolved against. Copied, not borrowed: the authorities' spans
  // may not outlive the analysis. Runtime preparation validates host
  // implementation bindings against these retained contracts; it never
  // treats a binding's own declaration copy as contract authority.
  std::vector<SourceCanonicalCallableDeclaration> externalDeclarations(
      authorities.canonicalCallables.begin(),
      authorities.canonicalCallables.end());
  // Call edges come exclusively from the applied-call evidence recorded by
  // the whole-program result analysis (post Step 236 application). The
  // caller identity is the formation record of the analyzing function,
  // keyed by the shared function span.
  std::vector<SourceProgramCallEdge> callEdges;
  {
    tool::PerfDetail::Timer callGraphTimer(tool::PerfDetail::programCallGraphNs);
    for (const auto &function : contractAnalysis.program.functions) {
      const SourceCallableContractFormationRecord *caller = nullptr;
      for (const auto &record : contractAnalysis.formation.records)
        if (record.span == function.span) {
          caller = &record;
          break;
        }
      if (caller == nullptr)
        continue;
      for (const auto &effect : function.callEffects) {
        if (!effect.callable.has_value())
          continue;
        callEdges.push_back(SourceProgramCallEdge{
            caller->symbol, *effect.callable, effect.span});
      }
    }
  }
  return SourceProgramSemanticAnalysis(
      std::move(contractAnalysis), unitStatus, instanceId,
      std::move(callEdges), std::move(parsed), std::move(constructions),
      std::move(externalDeclarations));
}

// ---------------------------------------------------------------------------
// Reachability
// ---------------------------------------------------------------------------

SourceProgramReachability computeProgramReachability(
    CallableSymbolId entry, std::span<const SourceProgramCallEdge> edges) {
  std::set<std::uint64_t> visited{entry.value()};
  std::set<std::uint64_t> external;
  std::vector<CallableSymbolId> worklist{entry};
  while (!worklist.empty()) {
    const auto current = worklist.back();
    worklist.pop_back();
    for (const auto &edge : edges) {
      if (!(edge.caller == current))
        continue;
      if (edge.callee.kind() == ResolvedCallableKind::External) {
        external.insert(edge.callee.value());
        continue;
      }
      if (visited.insert(edge.callee.value()).second)
        worklist.push_back(CallableSymbolId{edge.callee.value()});
    }
  }
  SourceProgramReachability reachability;
  reachability.reachableInternal.reserve(visited.size());
  for (const auto value : visited)
    reachability.reachableInternal.push_back(CallableSymbolId{value});
  reachability.reachableExternal.reserve(external.size());
  for (const auto value : external)
    reachability.reachableExternal.push_back(ExternalCallableId{value});
  return reachability;
}

// ---------------------------------------------------------------------------
// Entry selection
// ---------------------------------------------------------------------------

SourceEntryResolution resolveProgramEntry(
    const SourceProgramSemanticAnalysis &program,
    const SourceEntrySelectionRequest &request) {
  switch (request.kind) {
  case SourceEntrySelectionRequestKind::None:
    return {SourceEntryResolutionKind::NoSelection, std::nullopt};
  case SourceEntrySelectionRequestKind::ExplicitSymbol:
    if (request.symbol.has_value() &&
        program.findFormationRecord(*request.symbol) != nullptr)
      return {SourceEntryResolutionKind::Selected, request.symbol};
    return {SourceEntryResolutionKind::SelectionNotFound, std::nullopt};
  case SourceEntrySelectionRequestKind::DefaultRootMain:
    break;
  }
  // TOOL DEFAULT POLICY: the only place the spelling "main" participates.
  // It is resolved through ordinary Step 233 declaration evidence: a
  // FunctionSymbol declaration living in the program root scope. Nested or
  // shadowed spellings are different declarations and never candidates.
  for (const auto &declaration : program.analysis().program.lexical.declarations) {
    if (declaration.kind != SourceLexicalDeclarationKind::FunctionSymbol ||
        declaration.name != "main" || !declaration.valid ||
        !declaration.symbol.has_value())
      continue;
    const auto *scope =
        program.analysis().program.lexical.findScope(declaration.scope);
    if (scope == nullptr || scope->kind != SourceLexicalScopeKind::ProgramRoot)
      continue;
    return {SourceEntryResolutionKind::Selected, declaration.symbol};
  }
  return {SourceEntryResolutionKind::SelectionNotFound, std::nullopt};
}

// ---------------------------------------------------------------------------
// Entry eligibility
// ---------------------------------------------------------------------------

SourceEntryEligibility evaluateSourceEntryEligibility(
    const SourceProgramSemanticAnalysis &program, CallableSymbolId entry) {
  SourceEntryEligibility eligibility;
  const auto *record = program.findFormationRecord(entry);
  if (record == nullptr) {
    // A symbol with no formation record carries no certifiable entry facts.
    eligibility.failures.push_back(
        SourceEntryEligibilityFailure::ContractIncomplete);
    return eligibility;
  }

  if (!program.isRootLevelCallable(entry))
    eligibility.failures.push_back(SourceEntryEligibilityFailure::NotRootLevel);

  // Capture evidence: any capture-candidate use owned by this callable. A
  // root-level callable cannot capture under the current Step 233 structure,
  // but the check reads real evidence instead of assuming.
  for (const auto &resolution :
       program.analysis().program.lexical.resolutionRecords()) {
    if (resolution.callableOwner == record->callable &&
        resolution.kind == SourceLexicalResolutionKind::CaptureCandidate) {
      eligibility.failures.push_back(
          SourceEntryEligibilityFailure::CapturedEntry);
      break;
    }
  }

  std::size_t parameterCount = 0;
  for (const auto &declaration : program.analysis().program.lexical.declarations)
    if (declaration.kind == SourceLexicalDeclarationKind::Parameter &&
        declaration.callableOwner == record->callable)
      ++parameterCount;
  if (parameterCount != 0)
    eligibility.failures.push_back(
        SourceEntryEligibilityFailure::HasSourceParameters);

  // Step 223 6D: a real boundary requires explicit return declaration
  // provenance. Inference, however complete, is not a boundary declaration.
  const auto *function = program.findFunctionAnalysis(entry);
  const auto *expectation =
      function == nullptr ? nullptr : &function->expectation;
  if (expectation == nullptr ||
      expectation->kind != semantics::FunctionResultExpectationKind::Explicit) {
    eligibility.failures.push_back(
        SourceEntryEligibilityFailure::ExplicitReturnRequired);
  } else {
    // Sealed runtime termination acceptance: the v0 implemented minimum is
    // Unit. Never is conceptually reserved (Step 223 6H) but has no source
    // representation today; arbitrary MVM scalars are never termination
    // results even though a tool could render them.
    const bool accepted =
        expectation->valueType.has_value() &&
        expectation->valueType->kind ==
            semantics::FunctionResultValueTypeKind::Unit;
    if (!accepted)
      eligibility.failures.push_back(
          SourceEntryEligibilityFailure::UnsupportedTerminationResult);
  }

  if (record->state != SourceContractFormationState::Complete ||
      !record->contract.has_value()) {
    eligibility.failures.push_back(
        SourceEntryEligibilityFailure::ContractIncomplete);
  } else if (record->contract->hasNontrivialResultContract()) {
    eligibility.failures.push_back(
        SourceEntryEligibilityFailure::UnsupportedTerminationResult);
  } else if (semantics::callableCompletionAllowsNormal(
                 record->contract->completion()) &&
             record->contract->result().ownership ==
                 semantics::ResultOwnership::Borrowed) {
    // The program boundary has no caller-retained root to borrow from.
    eligibility.failures.push_back(
        SourceEntryEligibilityFailure::BorrowedEntryResult);
  }
  return eligibility;
}

// ---------------------------------------------------------------------------
// Semantic closure
// ---------------------------------------------------------------------------

SourceSemanticClosure evaluateSourceSemanticClosure(
    const SourceProgramSemanticAnalysis &program, CallableSymbolId entry) {
  SourceSemanticClosure closure;
  closure.reachability =
      computeProgramReachability(entry, program.callEdges());
  for (const auto symbol : closure.reachability.reachableInternal) {
    const auto *record = program.findFormationRecord(symbol);
    if (record == nullptr ||
        record->state != SourceContractFormationState::Complete ||
        !record->contract.has_value())
      closure.blockingCallables.push_back(symbol);
  }
  // Reachable external edges resolved against complete canonical declarations
  // during analysis; the edge itself is the completeness evidence.
  if (!closure.blockingCallables.empty())
    closure.status = SourceSemanticClosureStatus::Incomplete;
  return closure;
}

// ---------------------------------------------------------------------------
// Execution capability
// ---------------------------------------------------------------------------

SourceExecutionAvailabilityAnswer
AbsentExecutionCapabilityAuthority::queryExecutionAvailability(
    ResolvedCallableIdentity) const {
  return {SourceExecutionAvailability::Unavailable,
          "no execution engine is available"};
}

// ---------------------------------------------------------------------------
// Execution readiness
// ---------------------------------------------------------------------------

namespace {

[[nodiscard]] SourceProgramReadinessDiagnosticKind
readinessDiagnosticForEligibilityFailure(
    SourceEntryEligibilityFailure failure) {
  switch (failure) {
  case SourceEntryEligibilityFailure::NotRootLevel:
    return SourceProgramReadinessDiagnosticKind::EntryNotRootLevel;
  case SourceEntryEligibilityFailure::CapturedEntry:
    return SourceProgramReadinessDiagnosticKind::EntryCaptured;
  case SourceEntryEligibilityFailure::HasSourceParameters:
    return SourceProgramReadinessDiagnosticKind::EntryHasSourceParameters;
  case SourceEntryEligibilityFailure::ExplicitReturnRequired:
    return SourceProgramReadinessDiagnosticKind::ExplicitReturnContractRequired;
  case SourceEntryEligibilityFailure::UnsupportedTerminationResult:
    return SourceProgramReadinessDiagnosticKind::UnsupportedTerminationResult;
  case SourceEntryEligibilityFailure::ContractIncomplete:
    return SourceProgramReadinessDiagnosticKind::EntryContractIncomplete;
  case SourceEntryEligibilityFailure::BorrowedEntryResult:
    return SourceProgramReadinessDiagnosticKind::BorrowedEntryResult;
  }
  // TD-02 closure: exhaustive switch, no default — a new
  // SourceEntryEligibilityFailure enumerator trips -Wswitch at compile
  // time; the abort is the fail-closed runtime backstop.
  std::abort();
}

[[nodiscard]] std::string
readinessMessageForEligibilityFailure(SourceEntryEligibilityFailure failure) {
  switch (failure) {
  case SourceEntryEligibilityFailure::NotRootLevel:
    return "selected entry is not a program-root-level callable";
  case SourceEntryEligibilityFailure::CapturedEntry:
    return "selected entry has capture-candidate uses";
  case SourceEntryEligibilityFailure::HasSourceParameters:
    return "selected entry has source parameters";
  case SourceEntryEligibilityFailure::ExplicitReturnRequired:
    return "selected entry lacks an explicit return declaration";
  case SourceEntryEligibilityFailure::UnsupportedTerminationResult:
    return "selected entry result is not accepted by the sealed termination "
           "contract (v0 accepts Unit only)";
  case SourceEntryEligibilityFailure::ContractIncomplete:
    return "selected entry has no complete canonical contract";
  case SourceEntryEligibilityFailure::BorrowedEntryResult:
    return "selected entry result is borrowed";
  }
  // TD-02 closure: exhaustive switch, no default (see above).
  std::abort();
}

} // namespace

SourceProgramExecutionReadiness analyzeProgramExecutionReadiness(
    const SourceProgramSemanticAnalysis &program,
    const SourceEntrySelectionRequest &selection,
    const SourceExecutionCapabilityAuthority &capability) {
  SourceProgramExecutionReadiness readiness;
  const auto fail = [&](SourceProgramReadinessDiagnosticKind kind,
                        std::optional<ResolvedCallableIdentity> related,
                        std::string message) {
    readiness.diagnostics.push_back(
        SourceProgramReadinessDiagnostic{kind, related, std::move(message)});
  };

  // Unit status gates everything, reachability-blind: neither Invalid nor
  // AnalysisUnavailable can be washed out by entry reachability.
  if (program.unitStatus() == CompilationUnitCheckStatus::Invalid) {
    fail(SourceProgramReadinessDiagnosticKind::UnitInvalid, std::nullopt,
         "compilation unit contains a source contradiction");
    return readiness;
  }
  if (program.unitStatus() == CompilationUnitCheckStatus::AnalysisUnavailable) {
    fail(SourceProgramReadinessDiagnosticKind::UnitAnalysisUnavailable,
         std::nullopt,
         "compilation unit contains semantics the compiler cannot currently "
         "certify");
    return readiness;
  }

  readiness.entryResolution = resolveProgramEntry(program, selection);
  switch (readiness.entryResolution.kind) {
  case SourceEntryResolutionKind::NoSelection:
    fail(SourceProgramReadinessDiagnosticKind::NoEntrySelection, std::nullopt,
         "no program entry was selected");
    return readiness;
  case SourceEntryResolutionKind::SelectionNotFound:
    fail(SourceProgramReadinessDiagnosticKind::EntrySelectionNotFound,
         std::nullopt,
         "the entry selection resolved to no callable of this unit");
    return readiness;
  case SourceEntryResolutionKind::Selected:
    break;
  }
  const auto entry = *readiness.entryResolution.symbol;
  const auto entryIdentity = ResolvedCallableIdentity::internal(entry);

  const auto eligibility = evaluateSourceEntryEligibility(program, entry);
  if (!eligibility.eligible()) {
    for (const auto failure : eligibility.failures)
      fail(readinessDiagnosticForEligibilityFailure(failure), entryIdentity,
           readinessMessageForEligibilityFailure(failure));
    return readiness;
  }

  const auto closure = evaluateSourceSemanticClosure(program, entry);
  if (!closure.closed()) {
    for (const auto symbol : closure.blockingCallables)
      fail(SourceProgramReadinessDiagnosticKind::SemanticClosureIncomplete,
           ResolvedCallableIdentity::internal(symbol),
           "reachable callable has no complete canonical contract");
    return readiness;
  }

  // Engine bindings: contract completeness is not implementation evidence.
  // Internal source callables and external runtime bindings are queried
  // through the same resolved identities.
  for (const auto symbol : closure.reachability.reachableInternal) {
    const auto identity = ResolvedCallableIdentity::internal(symbol);
    const auto answer = capability.queryExecutionAvailability(identity);
    if (!answer.supported())
      fail(SourceProgramReadinessDiagnosticKind::ReachableExecutionBindingMissing,
           identity,
           answer.reason.empty()
               ? "reachable callable has no executable implementation under "
                 "the selected engine"
               : answer.reason);
  }
  for (const auto external : closure.reachability.reachableExternal) {
    const auto identity = ResolvedCallableIdentity::external(external);
    const auto answer = capability.queryExecutionAvailability(identity);
    if (!answer.supported())
      fail(SourceProgramReadinessDiagnosticKind::ReachableExecutionBindingMissing,
           identity,
           answer.reason.empty()
               ? "reachable external callable has no runtime binding under "
                 "the selected engine"
               : answer.reason);
  }
  if (!readiness.diagnostics.empty())
    return readiness;

  readiness.certificate = SourceExecutionReadinessCertificate(
      program.instanceId(), entry, closure.reachability.reachableInternal,
      closure.reachability.reachableExternal);
  return readiness;
}

} // namespace dualj::source
