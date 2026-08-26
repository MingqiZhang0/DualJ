#include "DualJ/Source/SourceArtifactPromotionOracle.h"

#include "DualJ/Source/SourceProgramTypeContext.h"

#include <algorithm>
#include <charconv>
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string_view>

namespace dualj::source {
namespace {

[[nodiscard]] std::size_t estimateContractHeapBytes(
    const semantics::CanonicalCallableContract &contract) {
  const auto view = contract.publicView();
  // Public spans expose semantic element counts rather than allocator
  // capacity. This is a deliberate structural lower bound; object/vector
  // headers are already included by sizeof(SourceAuthorityObservation).
  return contract.parameterTypes().size() *
             sizeof(semantics::FunctionResultValueType) +
         view.parameters.size() * sizeof(semantics::ParameterContract) +
         view.lifetimeDependencies.size() *
             sizeof(semantics::LifetimeDependency) +
         view.capabilityRetentions.size() *
             sizeof(semantics::CapabilityRetention) +
         view.callableUses.size() * sizeof(semantics::CallableUseContract) +
         contract.resultAlternatives().size() *
             sizeof(semantics::FunctionResultAlternative);
}

[[nodiscard]] bool sameCallableResolution(const CallableResolution &a,
                                          const CallableResolution &b) {
  if (a.status != b.status || a.message != b.message ||
      a.callable.has_value() != b.callable.has_value())
    return false;
  if (!a.callable.has_value())
    return true;
  return a.callable->identity == b.callable->identity &&
         a.callable->contract == b.callable->contract;
}

[[nodiscard]] std::string_view
queryName(SourceAuthorityQueryKind kind) {
  switch (kind) {
  case SourceAuthorityQueryKind::ResolveInternalCallable:
    return "ResolveInternalCallable";
  case SourceAuthorityQueryKind::ResolveExternalCallable:
    return "ResolveExternalCallable";
  case SourceAuthorityQueryKind::ResolveFlowIteration:
    return "ResolveFlowIteration";
  case SourceAuthorityQueryKind::ResolveResultIteration:
    return "ResolveResultIteration";
  case SourceAuthorityQueryKind::QueryDiscardability:
    return "QueryDiscardability";
  case SourceAuthorityQueryKind::OwnParameterBoundaryOwnership:
    return "OwnParameterBoundaryOwnership";
  case SourceAuthorityQueryKind::OwnParameterRetainedAccess:
    return "OwnParameterRetainedAccess";
  }
  return "UnknownAuthorityQuery";
}

[[nodiscard]] std::string_view
originName(SourceFormationObservationOrigin origin) {
  switch (origin) {
  case SourceFormationObservationOrigin::NotApplicable:
    return "NotApplicable";
  case SourceFormationObservationOrigin::Complete:
    return "Complete";
  case SourceFormationObservationOrigin::Provisional:
    return "Provisional";
  case SourceFormationObservationOrigin::CyclicWithoutProvisional:
    return "CyclicWithoutProvisional";
  case SourceFormationObservationOrigin::DemandFormedComplete:
    return "DemandFormedComplete";
  case SourceFormationObservationOrigin::DemandFormationFailed:
    return "DemandFormationFailed";
  case SourceFormationObservationOrigin::AlreadyFailed:
    return "AlreadyFailed";
  case SourceFormationObservationOrigin::Missing:
    return "Missing";
  }
  return "UnknownFormationOrigin";
}

[[nodiscard]] const semantics::CanonicalCallableContract *
finalOwnContract(CallableSymbolId symbol,
                 const SourceSemanticAuthorities &authorities) {
  for (const auto &[candidate, contract] :
       authorities.canonicalInternalCallables)
    if (candidate == symbol)
      return &contract;
  return nullptr;
}

[[nodiscard]] bool validateObservation(
    const SourceAuthorityObservation &observation,
    CallableSymbolId ownFunction,
    const SourceSemanticAuthorities &authorities, std::string &reason) {
  const SourceResultProducerFlowAuthority finalFlow{authorities};
  switch (observation.kind) {
  case SourceAuthorityQueryKind::ResolveInternalCallable: {
    if (!observation.internalSymbol.has_value() ||
        !observation.callableResolution.has_value()) {
      reason = "internal query normalization incomplete";
      return false;
    }
    const auto final = finalFlow.resolveInternal(
        *observation.internalSymbol, observation.argumentTypes,
        observation.querySpan);
    if (observation.formationOrigin !=
        SourceFormationObservationOrigin::Complete) {
      std::ostringstream detail;
      detail << "formation_origin=" << originName(observation.formationOrigin)
             << " final_status=" << static_cast<unsigned>(final.status)
             << " (only Complete-before-query is promotable)";
      reason = detail.str();
      return false;
    }
    if (!sameCallableResolution(*observation.callableResolution, final)) {
      reason = "internal callable final authority mismatch";
      return false;
    }
    return true;
  }
  case SourceAuthorityQueryKind::ResolveExternalCallable: {
    if (!observation.callableResolution.has_value()) {
      reason = "external query normalization incomplete";
      return false;
    }
    const auto final = finalFlow.resolveExternal(
        observation.externalSpelling, observation.argumentTypes,
        observation.querySpan);
    if (!sameCallableResolution(*observation.callableResolution, final)) {
      reason = "external callable final authority mismatch";
      return false;
    }
    return true;
  }
  case SourceAuthorityQueryKind::ResolveFlowIteration: {
    if (!observation.flowIterable.has_value() ||
        !observation.flowIterationResolution.has_value()) {
      reason = "flow iteration normalization incomplete";
      return false;
    }
    const auto final = finalFlow.resolveIteration(*observation.flowIterable,
                                                  observation.querySpan);
    if (final.kind != observation.flowIterationResolution->kind ||
        final.elementType != observation.flowIterationResolution->elementType) {
      reason = "flow iteration final authority mismatch";
      return false;
    }
    return true;
  }
  case SourceAuthorityQueryKind::ResolveResultIteration: {
    if (!observation.resultIterationQuery.has_value() ||
        !observation.resultIterationResolution.has_value()) {
      reason = "result iteration normalization incomplete";
      return false;
    }
    const auto final =
        authorities.iteration.resolve(*observation.resultIterationQuery);
    if (final.kind != observation.resultIterationResolution->kind ||
        final.elementType != observation.resultIterationResolution->elementType) {
      reason = "result iteration final authority mismatch";
      return false;
    }
    return true;
  }
  case SourceAuthorityQueryKind::QueryDiscardability: {
    if (!observation.discardQuery.has_value() ||
        !observation.discardDecision.has_value()) {
      reason = "discardability normalization incomplete";
      return false;
    }
    if (authorities.discardability.query(*observation.discardQuery) !=
        *observation.discardDecision) {
      reason = "discardability final authority mismatch";
      return false;
    }
    return true;
  }
  case SourceAuthorityQueryKind::OwnParameterBoundaryOwnership: {
    if (!observation.parameterIndex.has_value() ||
        !observation.boundaryOwnership.has_value()) {
      reason = "own boundary normalization incomplete";
      return false;
    }
    const auto *contract = finalOwnContract(ownFunction, authorities);
    if (contract == nullptr ||
        *observation.parameterIndex >= contract->parameters().size()) {
      reason = "own complete contract unavailable";
      return false;
    }
    if (contract->parameters()[*observation.parameterIndex].boundaryOwnership !=
        *observation.boundaryOwnership) {
      reason = "own parameter boundary authority mismatch";
      return false;
    }
    return true;
  }
  case SourceAuthorityQueryKind::OwnParameterRetainedAccess: {
    if (!observation.parameterIndex.has_value() ||
        !observation.retainedAccess.has_value()) {
      reason = "own retained-access normalization incomplete";
      return false;
    }
    const auto *contract = finalOwnContract(ownFunction, authorities);
    if (contract == nullptr ||
        *observation.parameterIndex >= contract->parameters().size()) {
      reason = "own complete contract unavailable";
      return false;
    }
    const auto final =
        contract->parameters()[*observation.parameterIndex]
            .retainedAccess.value_or(semantics::AccessPermission::Read);
    if (final != *observation.retainedAccess) {
      reason = "own parameter retained-access authority mismatch";
      return false;
    }
    return true;
  }
  }
  reason = "unknown authority query kind";
  return false;
}

[[nodiscard]] std::string describeObservation(
    const SourceAuthorityObservation &observation, std::string reason) {
  std::ostringstream out;
  out << "query=" << queryName(observation.kind)
      << " call_site=" << observation.querySpan.begin.line << ':'
      << observation.querySpan.begin.column;
  if (observation.internalSymbol.has_value())
    out << " subject=internal:" << observation.internalSymbol->value();
  else if (!observation.externalSpelling.empty())
    out << " subject=external:" << observation.externalSpelling;
  else if (observation.parameterIndex.has_value())
    out << " subject=parameter:" << *observation.parameterIndex;
  out << " mismatch=" << reason;
  return out.str();
}

[[nodiscard]] bool sameDiagnostics(
    std::span<const SourceDiagnostic> a,
    std::span<const SourceDiagnostic> b) {
  if (a.size() != b.size())
    return false;
  for (std::size_t i = 0; i < a.size(); ++i)
    if (a[i].kind != b[i].kind || a[i].span != b[i].span ||
        a[i].message != b[i].message ||
        a[i].resultOrigin != b[i].resultOrigin)
      return false;
  return true;
}

class IdBijection {
public:
  [[nodiscard]] bool bind(std::uint64_t a, std::uint64_t b) {
    const auto ai = aToB_.find(a);
    const auto bi = bToA_.find(b);
    if (ai != aToB_.end() || bi != bToA_.end())
      return ai != aToB_.end() && bi != bToA_.end() && ai->second == b &&
             bi->second == a;
    aToB_[a] = b;
    bToA_[b] = a;
    return true;
  }

private:
  std::map<std::uint64_t, std::uint64_t> aToB_;
  std::map<std::uint64_t, std::uint64_t> bToA_;
};

struct ResultIdentityBijections {
  IdBijection values;
  IdBijection staging;
  IdBijection cleanupScopes;
  IdBijection nonLexicalBindings;
  std::map<std::uint64_t, bool> lexicalBindings;

  [[nodiscard]] bool bindValue(semantics::ValueInstanceId a,
                               semantics::ValueInstanceId b) {
    return values.bind(a.value(), b.value());
  }
  [[nodiscard]] bool bindValue(
      std::optional<semantics::ValueInstanceId> a,
      std::optional<semantics::ValueInstanceId> b) {
    return a.has_value() == b.has_value() &&
           (!a.has_value() || bindValue(*a, *b));
  }
  [[nodiscard]] bool bindStaging(semantics::StagingId a,
                                 semantics::StagingId b) {
    return staging.bind(a.value(), b.value());
  }
  [[nodiscard]] bool bindCleanupScope(semantics::CleanupScopeId a,
                                      semantics::CleanupScopeId b) {
    return cleanupScopes.bind(a.value(), b.value());
  }
  [[nodiscard]] bool bindCarrierBinding(semantics::BindingId a,
                                        semantics::BindingId b) {
    const bool aLexical = lexicalBindings.contains(a.value());
    const bool bLexical = lexicalBindings.contains(b.value());
    if (aLexical || bLexical)
      return aLexical && bLexical && a == b;
    return nonLexicalBindings.bind(a.value(), b.value());
  }
};

[[nodiscard]] bool sameExitObservation(
    const semantics::FunctionResultExitObservation &a,
    const semantics::FunctionResultExitObservation &b,
    ResultIdentityBijections &ids) {
  if (a.completion != b.completion || a.ownership != b.ownership ||
      a.relation.has_value() != b.relation.has_value())
    return false;
  if (a.relation.has_value() &&
      (a.relation->kind != b.relation->kind ||
       !ids.bindValue(a.relation->source, b.relation->source)))
    return false;
  return ids.bindValue(a.lifetimeSource, b.lifetimeSource);
}

[[nodiscard]] bool sameEvidence(
    const std::optional<semantics::FunctionResultEvidence> &a,
    const std::optional<semantics::FunctionResultEvidence> &b,
    ResultIdentityBijections &ids) {
  if (a.has_value() != b.has_value())
    return false;
  if (!a.has_value())
    return true;
  if (a->completion != b->completion || a->ownership != b->ownership ||
      a->relation.coverage != b->relation.coverage ||
      a->relation.evidence != b->relation.evidence ||
      a->relation.witness.has_value() != b->relation.witness.has_value() ||
      a->lifetime.coverage != b->lifetime.coverage ||
      a->lifetime.evidence != b->lifetime.evidence ||
      a->lifetime.nonUniformSources.size() !=
          b->lifetime.nonUniformSources.size())
    return false;
  if (a->relation.witness.has_value() &&
      (a->relation.witness->kind != b->relation.witness->kind ||
       !ids.bindValue(a->relation.witness->source,
                      b->relation.witness->source)))
    return false;
  if (!ids.bindValue(a->lifetime.source, b->lifetime.source))
    return false;
  for (std::size_t i = 0; i < a->lifetime.nonUniformSources.size(); ++i)
    if (!ids.bindValue(a->lifetime.nonUniformSources[i],
                       b->lifetime.nonUniformSources[i]))
      return false;
  return true;
}

[[nodiscard]] bool sameAggregateRecord(
    const semantics::AggregateValueRecord &a,
    const semantics::AggregateValueRecord &b,
    ResultIdentityBijections &ids) {
  if (!ids.bindValue(a.value, b.value) || a.type != b.type ||
      a.children.size() != b.children.size())
    return false;
  for (std::size_t i = 0; i < a.children.size(); ++i)
    if (a.children[i].field != b.children[i].field ||
        a.children[i].type != b.children[i].type ||
        a.children[i].semantics != b.children[i].semantics ||
        !ids.bindValue(a.children[i].value, b.children[i].value))
      return false;
  return true;
}

[[nodiscard]] bool sameConstruction(
    const SourceNominalConstructionExecution &a,
    const SourceNominalConstructionExecution &b,
    ResultIdentityBijections &ids) {
  if ((a.syntax == nullptr) != (b.syntax == nullptr) ||
      (a.target == nullptr) != (b.target == nullptr))
    return false;
  if (a.syntax != nullptr && a.syntax->span != b.syntax->span)
    return false;
  if (a.target != nullptr &&
      (a.target->name != b.target->name ||
       a.target->nameSpan != b.target->nameSpan ||
       a.target->state != b.target->state))
    return false;
  if (!ids.bindStaging(a.staging, b.staging) ||
      a.zeroFieldForm != b.zeroFieldForm || a.supported != b.supported ||
      a.stagedComplete != b.stagedComplete ||
      a.flowBackedComplete != b.flowBackedComplete ||
      a.state.has_value() != b.state.has_value() ||
      a.fields.size() != b.fields.size())
    return false;
  if (a.state.has_value()) {
    if (a.state->phase != b.state->phase ||
        a.state->targetType != b.state->targetType ||
        a.state->failure != b.state->failure ||
        !ids.bindStaging(a.state->staging, b.state->staging) ||
        a.state->activations.size() != b.state->activations.size())
      return false;
    for (std::size_t i = 0; i < a.state->activations.size(); ++i)
      if (a.state->activations[i].field != b.state->activations[i].field ||
          a.state->activations[i].cleanupCarried !=
              b.state->activations[i].cleanupCarried ||
          !ids.bindValue(a.state->activations[i].child,
                         b.state->activations[i].child))
        return false;
  }
  for (std::size_t i = 0; i < a.fields.size(); ++i) {
    const auto &af = a.fields[i];
    const auto &bf = b.fields[i];
    if (af.field != bf.field || af.name != bf.name ||
        af.supported != bf.supported || af.activated != bf.activated ||
        af.flowBacked != bf.flowBacked ||
        af.sourceBinding != bf.sourceBinding || af.mode != bf.mode ||
        af.failure != bf.failure || af.phase != bf.phase ||
        !ids.bindValue(af.sourceValue, bf.sourceValue) ||
        !ids.bindValue(af.child, bf.child))
      return false;
  }
  if (a.finalization.reached != b.finalization.reached ||
      a.finalization.completeUnpublished !=
          b.finalization.completeUnpublished ||
      a.finalization.phase != b.finalization.phase ||
      !ids.bindValue(a.finalization.parentCandidate,
                     b.finalization.parentCandidate) ||
      a.finalization.prospectiveGraph.has_value() !=
          b.finalization.prospectiveGraph.has_value())
    return false;
  if (a.finalization.prospectiveGraph.has_value() &&
      !sameAggregateRecord(*a.finalization.prospectiveGraph,
                           *b.finalization.prospectiveGraph, ids))
    return false;
  return a.publication.published == b.publication.published &&
         ids.bindValue(a.publication.parentValue,
                       b.publication.parentValue) &&
         a.publication.temporaryCarrier.has_value() ==
             b.publication.temporaryCarrier.has_value() &&
         (!a.publication.temporaryCarrier.has_value() ||
          ids.bindCarrierBinding(*a.publication.temporaryCarrier,
                                 *b.publication.temporaryCarrier)) &&
         a.publication.parentCleanupObligationCreated ==
             b.publication.parentCleanupObligationCreated;
}

[[nodiscard]] bool sameCallEffects(
    std::span<const SourceAppliedCallEffect> a,
    std::span<const SourceAppliedCallEffect> b,
    ResultIdentityBijections &ids) {
  if (a.size() != b.size())
    return false;
  for (std::size_t i = 0; i < a.size(); ++i) {
    if (a[i].span != b[i].span || a[i].callable != b[i].callable ||
        a[i].observable != b[i].observable ||
        a[i].parameters.size() != b[i].parameters.size() ||
        a[i].retentions.size() != b[i].retentions.size())
      return false;
    for (std::size_t j = 0; j < a[i].parameters.size(); ++j) {
      const auto &ap = a[i].parameters[j];
      const auto &bp = b[i].parameters[j];
      if (ap.parameter != bp.parameter || ap.ownership != bp.ownership ||
          ap.access != bp.access || ap.shape != bp.shape ||
          ap.storage != bp.storage ||
          ap.argumentOwnership != bp.argumentOwnership ||
          !ids.bindValue(ap.actualRoot, bp.actualRoot))
        return false;
    }
    for (std::size_t j = 0; j < a[i].retentions.size(); ++j) {
      const auto &ar = a[i].retentions[j];
      const auto &br = b[i].retentions[j];
      if (ar.access != br.access || ar.retirement != br.retirement ||
          ar.sourceParameter != br.sourceParameter ||
          ar.sourceArgumentOwnership != br.sourceArgumentOwnership ||
          !ids.bindValue(ar.sourceActualRoot, br.sourceActualRoot))
        return false;
    }
  }
  return true;
}

[[nodiscard]] bool sameNormalizedResult(
    const SourceFunctionResultAnalysis &a,
    const SourceFunctionResultAnalysis &b, bool &diagnosticsEquivalent,
    bool &callEffectsEquivalent, std::string &reason) {
  ResultIdentityBijections ids;
  for (const auto &binding : a.finalBindings)
    ids.lexicalBindings[binding.binding.value()] = true;
  for (const auto &binding : b.finalBindings)
    ids.lexicalBindings[binding.binding.value()] = true;

  diagnosticsEquivalent = sameDiagnostics(a.diagnostics, b.diagnostics);
  if (!diagnosticsEquivalent) {
    reason = "normalized diagnostic mismatch";
    return false;
  }
  if (a.name != b.name || a.span != b.span ||
      a.discipline.usesExplicitReturn != b.discipline.usesExplicitReturn ||
      a.discipline.usesExplicitDiscard != b.discipline.usesExplicitDiscard ||
      a.expectation != b.expectation || a.coverage != b.coverage ||
      a.observations.size() != b.observations.size() ||
      a.expectationCheck != b.expectationCheck ||
      a.finalBindings.size() != b.finalBindings.size() ||
      a.constructions.size() != b.constructions.size() ||
      a.finalAggregateGraph.size() != b.finalAggregateGraph.size() ||
      a.finalAggregateChildCleanup.size() !=
          b.finalAggregateChildCleanup.size() ||
      a.finalCleanupObligations.size() !=
          b.finalCleanupObligations.size() ||
      a.activeCleanupCount != b.activeCleanupCount ||
      a.retiredCleanupCount != b.retiredCleanupCount ||
      a.semanticValueCount != b.semanticValueCount ||
      a.provenance.size() != b.provenance.size()) {
    reason = "normalized function-result top-level shape mismatch";
    return false;
  }
  for (std::size_t i = 0; i < a.observations.size(); ++i) {
    const auto &ao = a.observations[i];
    const auto &bo = b.observations[i];
    if (ao.origin != bo.origin || ao.span != bo.span ||
        ao.carrierKind != bo.carrierKind ||
        ao.carrierTransfer != bo.carrierTransfer ||
        ao.currentBinding != bo.currentBinding || ao.role != bo.role ||
        !ids.bindValue(ao.concreteValue, bo.concreteValue) ||
        !sameExitObservation(ao.exitObservation, bo.exitObservation, ids)) {
      reason = "normalized result observation mismatch";
      return false;
    }
  }
  if (!sameEvidence(a.evidence, b.evidence, ids)) {
    reason = "normalized result evidence mismatch";
    return false;
  }
  for (std::size_t i = 0; i < a.finalBindings.size(); ++i) {
    const auto &ab = a.finalBindings[i];
    const auto &bb = b.finalBindings[i];
    if (ab.name != bb.name || ab.binding != bb.binding ||
        ab.type != bb.type || ab.init != bb.init ||
        ab.uninitializedCause != bb.uninitializedCause ||
        ab.ownsActiveCleanup != bb.ownsActiveCleanup ||
        !ids.bindValue(ab.value, bb.value) ||
        !ids.bindValue(ab.lastMovedValue, bb.lastMovedValue)) {
      reason = "normalized final binding mismatch";
      return false;
    }
  }
  for (std::size_t i = 0; i < a.constructions.size(); ++i)
    if (!sameConstruction(a.constructions[i], b.constructions[i], ids)) {
      reason = "normalized construction summary mismatch";
      return false;
    }
  for (std::size_t i = 0; i < a.finalAggregateGraph.size(); ++i)
    if (!sameAggregateRecord(a.finalAggregateGraph[i],
                             b.finalAggregateGraph[i], ids)) {
      reason = "normalized aggregate graph mismatch";
      return false;
    }
  for (std::size_t i = 0; i < a.finalAggregateChildCleanup.size(); ++i) {
    const auto &ac = a.finalAggregateChildCleanup[i];
    const auto &bc = b.finalAggregateChildCleanup[i];
    if (ac.active != bc.active || !ids.bindValue(ac.child, bc.child) ||
        !ids.bindValue(ac.parent, bc.parent)) {
      reason = "normalized aggregate child cleanup mismatch";
      return false;
    }
  }
  for (std::size_t i = 0; i < a.finalCleanupObligations.size(); ++i) {
    const auto &ac = a.finalCleanupObligations[i];
    const auto &bc = b.finalCleanupObligations[i];
    if (ac.active != bc.active || !ids.bindValue(ac.value, bc.value) ||
        !ids.bindCleanupScope(ac.scope, bc.scope) ||
        ac.carrier.index() != bc.carrier.index()) {
      reason = "normalized cleanup obligation mismatch";
      return false;
    }
    if (std::holds_alternative<semantics::BindingId>(ac.carrier)) {
      if (!ids.bindCarrierBinding(
              std::get<semantics::BindingId>(ac.carrier),
              std::get<semantics::BindingId>(bc.carrier))) {
        reason = "normalized cleanup binding carrier mismatch";
        return false;
      }
    } else if (!ids.bindStaging(std::get<semantics::StagingId>(ac.carrier),
                                std::get<semantics::StagingId>(bc.carrier))) {
      reason = "normalized cleanup staging carrier mismatch";
      return false;
    }
  }
  for (std::size_t i = 0; i < a.provenance.size(); ++i) {
    const auto &ap = a.provenance[i];
    const auto &bp = b.provenance[i];
    if (ap.kind != bp.kind || ap.parameter != bp.parameter ||
        !ids.bindValue(ap.value, bp.value) ||
        !ids.bindValue(ap.source, bp.source)) {
      reason = "normalized lifetime provenance mismatch";
      return false;
    }
  }
  callEffectsEquivalent = sameCallEffects(a.callEffects, b.callEffects, ids);
  if (!callEffectsEquivalent) {
    reason = "normalized call-effect mismatch";
    return false;
  }
  return true;
}

[[nodiscard]] bool sameFlowEnvironment(const SourceFlowEnvironment &a,
                                       const SourceFlowEnvironment &b,
                                       IdBijection &values) {
  const auto ab = a.bindings();
  const auto bb = b.bindings();
  if (ab.size() != bb.size())
    return false;
  const auto sameIdentity = [&](semantics::IdentityState lhs,
                                semantics::IdentityState rhs) {
    if (lhs.kind() != rhs.kind())
      return false;
    const auto lv = lhs.exactValue();
    const auto rv = rhs.exactValue();
    return lv.has_value() == rv.has_value() &&
           (!lv.has_value() || values.bind(lv->value(), rv->value()));
  };
  for (std::size_t i = 0; i < ab.size(); ++i)
    if (ab[i].core.binding != bb[i].core.binding ||
        ab[i].core.type != bb[i].core.type ||
        ab[i].core.init != bb[i].core.init ||
        ab[i].core.declaredDomain != bb[i].core.declaredDomain ||
        ab[i].core.exactClassPossibilities !=
            bb[i].core.exactClassPossibilities ||
        !sameIdentity(ab[i].core.identity, bb[i].core.identity) ||
        ab[i].absentCauses != bb[i].absentCauses ||
        ab[i].declarationSpan != bb[i].declarationSpan ||
        ab[i].ownership != bb[i].ownership ||
        !sameIdentity(ab[i].lifetimeRoot, bb[i].lifetimeRoot) ||
        ab[i].capabilityValidity != bb[i].capabilityValidity)
      return false;
  return true;
}

// These functions compare normalized semantic structure; they never compare
// arena addresses or raw frame IDs.
[[nodiscard]] bool sameNormalizedFlow(
    const SourceControlFlowFunctionResult &a,
    const SourceControlFlowFunctionResult &b,
    const SourceProgramTypeContext *, std::string &reason) {
  if (a.callable != b.callable || a.span != b.span ||
      a.completeness != b.completeness ||
      a.valueInstanceAllocations != b.valueInstanceAllocations ||
      a.flowPoints.size() != b.flowPoints.size() ||
      a.cleanup.size() != b.cleanup.size() || a.loops.size() != b.loops.size() ||
      a.diagnostics.size() != b.diagnostics.size()) {
    reason = "normalized flow top-level shape mismatch";
    return false;
  }
  // Flow is purely abstract (valueInstanceAllocations is certified zero).
  // Environment operator== materializes semantic binding facts and ignores
  // arena/root identity.
  IdBijection values;
  IdBijection loopTargets;
  if (a.normal.reachable() != b.normal.reachable()) {
    reason = "normalized normal-flow reachability mismatch";
    return false;
  }
  if (a.normal.reachable() &&
      !sameFlowEnvironment(*a.normal.environment, *b.normal.environment,
                           values)) {
    reason = "normalized normal-flow environment mismatch";
    return false;
  }
  if (a.abrupt.size() != b.abrupt.size()) {
    reason = "normalized abrupt-flow count mismatch";
    return false;
  }
  for (std::size_t i = 0; i < a.abrupt.size(); ++i)
    if (a.abrupt[i].kind != b.abrupt[i].kind ||
        a.abrupt[i].span != b.abrupt[i].span ||
        a.abrupt[i].resultAlternative != b.abrupt[i].resultAlternative ||
        a.abrupt[i].loopTarget.has_value() !=
            b.abrupt[i].loopTarget.has_value() ||
        (a.abrupt[i].loopTarget.has_value() &&
         !loopTargets.bind(a.abrupt[i].loopTarget->value(),
                           b.abrupt[i].loopTarget->value())) ||
        !sameFlowEnvironment(a.abrupt[i].environment,
                             b.abrupt[i].environment, values)) {
      reason = "normalized abrupt-flow mismatch";
      return false;
    }
  for (std::size_t i = 0; i < a.flowPoints.size(); ++i) {
    const auto &ap = a.flowPoints[i];
    const auto &bp = b.flowPoints[i];
    if (ap.span != bp.span || ap.syntaxKind != bp.syntaxKind ||
        ap.beforeReachable() != bp.beforeReachable() ||
        ap.afterReachable() != bp.afterReachable()) {
      reason = "normalized flow-point coordinate mismatch";
      return false;
    }
    const auto ab = a.beforeEnvironment(ap);
    const auto bb = b.beforeEnvironment(bp);
    const auto aa = a.afterEnvironment(ap);
    const auto ba = b.afterEnvironment(bp);
    if (ab.has_value() != bb.has_value() || aa.has_value() != ba.has_value() ||
        (ab.has_value() && !sameFlowEnvironment(*ab, *bb, values)) ||
        (aa.has_value() && !sameFlowEnvironment(*aa, *ba, values))) {
      reason = "normalized flow-point environment mismatch";
      return false;
    }
  }
  for (std::size_t i = 0; i < a.cleanup.size(); ++i)
    if (a.cleanup[i].action != b.cleanup[i].action ||
        a.cleanup[i].guard != b.cleanup[i].guard ||
        a.cleanup[i].edge != b.cleanup[i].edge ||
        a.cleanup[i].binding != b.cleanup[i].binding ||
        a.cleanup[i].destination != b.cleanup[i].destination ||
        a.cleanup[i].loopTarget.has_value() !=
            b.cleanup[i].loopTarget.has_value() ||
        (a.cleanup[i].loopTarget.has_value() &&
         !loopTargets.bind(a.cleanup[i].loopTarget->value(),
                           b.cleanup[i].loopTarget->value())) ||
        a.cleanup[i].span != b.cleanup[i].span) {
      reason = "normalized cleanup-flow action mismatch";
      return false;
    }
  for (std::size_t i = 0; i < a.loops.size(); ++i)
    if (!loopTargets.bind(a.loops[i].target.value(),
                          b.loops[i].target.value()) ||
        a.loops[i].span != b.loops[i].span ||
        !sameFlowEnvironment(a.loops[i].head, b.loops[i].head, values) ||
        a.loops[i].iterations != b.loops[i].iterations ||
        a.loops[i].iterationBudget != b.loops[i].iterationBudget) {
      reason = "normalized loop fixed-point mismatch";
      return false;
    }
  for (std::size_t i = 0; i < a.diagnostics.size(); ++i)
    if (a.diagnostics[i].kind != b.diagnostics[i].kind ||
        a.diagnostics[i].span != b.diagnostics[i].span ||
        a.diagnostics[i].message != b.diagnostics[i].message ||
        a.diagnostics[i].binding != b.diagnostics[i].binding) {
      reason = "normalized flow diagnostic mismatch";
      return false;
    }
  return true;
}

} // namespace

SourcePromotionResearchMode sourcePromotionResearchMode() {
  const char *raw = std::getenv("DUALJ_F7_R2A");
  if (raw == nullptr)
    return SourcePromotionResearchMode::Disabled;
  const std::string_view value{raw};
  if (value == "witness")
    return SourcePromotionResearchMode::WitnessOnly;
  if (value == "oracle")
    return SourcePromotionResearchMode::DifferentialOracle;
  return SourcePromotionResearchMode::Disabled;
}

SourcePromotionExecutionMode sourcePromotionExecutionMode() {
  // Stable public control. Unset means the qualified default: validated
  // artifact promotion with authoritative replay on any miss.
  if (const char *stable = std::getenv("DUALJ_ARTIFACT_PROMOTION")) {
    const std::string_view value{stable};
    if (value == "reference")
      return SourcePromotionExecutionMode::Reference;
    if (value == "verify")
      return SourcePromotionExecutionMode::Verify;
    // "auto", "promotion" and any unknown value all select the default
    // optimized path; promotion itself stays fail-closed to replay.
    return SourcePromotionExecutionMode::Promotion;
  }
  // Backward-compatible F7 research control. An explicitly set legacy
  // variable keeps its R2B semantics, including the reference fallback for
  // unrecognized values.
  if (const char *raw = std::getenv("DUALJ_F7_R2B")) {
    const std::string_view value{raw};
    if (value == "promotion")
      return SourcePromotionExecutionMode::Promotion;
    if (value == "verify")
      return SourcePromotionExecutionMode::Verify;
    return SourcePromotionExecutionMode::Reference;
  }
  return SourcePromotionExecutionMode::Promotion;
}

std::size_t sourcePromotionRetentionBudgetBytes() {
  constexpr std::size_t defaultBudget = 64U * 1024U * 1024U;
  const char *raw = std::getenv("DUALJ_ARTIFACT_PROMOTION_BUDGET_BYTES");
  if (raw == nullptr || *raw == '\0')
    raw = std::getenv("DUALJ_F7_R2B_BUDGET_BYTES");
  if (raw == nullptr || *raw == '\0')
    return defaultBudget;
  const std::string_view value{raw};
  std::size_t parsed = 0;
  const auto result =
      std::from_chars(value.data(), value.data() + value.size(), parsed);
  if (result.ec != std::errc{} || result.ptr != value.data() + value.size())
    return 0; // An invalid strategy override fails closed to replay.
  return parsed;
}

SourcePromotionCandidate *findSourcePromotionCandidate(
    SourceArtifactPromotionResearchState &state, SourceSpan span) {
  for (auto &candidate : state.candidates)
    if (candidate.span == span)
      return &candidate;
  return nullptr;
}

const SourcePromotionCandidate *findSourcePromotionCandidate(
    const SourceArtifactPromotionResearchState &state, SourceSpan span) {
  for (const auto &candidate : state.candidates)
    if (candidate.span == span)
      return &candidate;
  return nullptr;
}

void validateSourcePromotionCandidates(
    SourceArtifactPromotionResearchState &state,
    const SourceParseResult &parsed,
    const SourceLexicalResolutionResult &lexical,
    const SourceSemanticAuthorities &finalAuthorities,
    const SourceProgramTypeContext *typeContext,
    bool constructionAuthorityPresent) {
  const auto start = std::chrono::steady_clock::now();
  state.witnessMatches = 0;
  state.witnessMisses = 0;
  for (auto &candidate : state.candidates) {
    candidate.fastMissReasons.clear();
    candidate.authoritativeRoot = false;
    bool containsNestedCallable = false;
    for (const auto &root : parsed.roots) {
      if (root->kind != SourceSyntaxKind::Function || root->span != candidate.span)
        continue;
      const auto *callable = lexical.findCallable(root->span);
      candidate.authoritativeRoot =
          callable != nullptr && callable->id == candidate.callable;
      std::vector<const SourceSyntaxNode *> pending;
      for (const auto &child : root->children)
        pending.push_back(child.get());
      while (!pending.empty()) {
        const auto *node = pending.back();
        pending.pop_back();
        if (node->kind == SourceSyntaxKind::Function) {
          containsNestedCallable = true;
          break;
        }
        for (const auto &child : node->children)
          pending.push_back(child.get());
      }
      break;
    }
    candidate.witnessMatch = candidate.witness.unsupportedDependencies.empty();
    if (!candidate.formationComplete) {
      candidate.witnessMatch = false;
      candidate.fastMissReasons.push_back("formation did not reach Complete");
    }
    if (!candidate.retentionAvailable) {
      candidate.witnessMatch = false;
      candidate.fastMissReasons.push_back(
          candidate.droppedByBudget ? "retention accounting budget miss"
                                    : "complete owning artifact unavailable");
    }
    if (!candidate.authoritativeRoot) {
      candidate.witnessMatch = false;
      candidate.fastMissReasons.push_back(
          "function is not an authoritative production root");
    }
    if (containsNestedCallable) {
      candidate.witnessMatch = false;
      candidate.fastMissReasons.push_back(
          "root contains nested callable result entries");
    }
    if (candidate.witness.syntaxComplete != parsed.complete()) {
      candidate.witnessMatch = false;
      candidate.fastMissReasons.push_back("syntax completeness mismatch");
    }
    if (candidate.witness.typeContextPresent != (typeContext != nullptr)) {
      candidate.witnessMatch = false;
      candidate.fastMissReasons.push_back("type-context lineage mode mismatch");
    }
    if (candidate.witness.constructionAuthorityPresent !=
        constructionAuthorityPresent) {
      candidate.witnessMatch = false;
      candidate.fastMissReasons.push_back(
          "construction-authority lineage mode mismatch");
    }
    for (const auto &unsupported : candidate.witness.unsupportedDependencies) {
      candidate.witnessMatch = false;
      candidate.fastMissReasons.push_back(unsupported);
    }
    for (const auto &observation : candidate.witness.observations) {
      std::string reason;
      if (!validateObservation(observation, candidate.function,
                               finalAuthorities, reason)) {
        candidate.witnessMatch = false;
        candidate.fastMissReasons.push_back(
            describeObservation(observation, std::move(reason)));
      }
    }
    candidate.promoteEligible =
        candidate.witnessMatch && candidate.retentionAvailable &&
        candidate.formationFlow.has_value() &&
        candidate.formationResult.has_value();
    if (candidate.witnessMatch)
      ++state.witnessMatches;
    else
      ++state.witnessMisses;
  }
  state.validationNs += static_cast<std::uint64_t>(
      std::chrono::duration_cast<std::chrono::nanoseconds>(
          std::chrono::steady_clock::now() - start)
          .count());
}

bool compareNormalizedSourceProgramResults(
    const SourceProgramResultAnalysis &optimized,
    const SourceProgramResultAnalysis &reference,
    const SourceProgramTypeContext *typeContext,
    std::vector<std::string> &mismatchReasons) {
  const auto sameSyntaxDiagnostics = [&] {
    if (optimized.syntaxDiagnostics.size() !=
        reference.syntaxDiagnostics.size())
      return false;
    for (std::size_t i = 0; i < optimized.syntaxDiagnostics.size(); ++i) {
      const auto &a = optimized.syntaxDiagnostics[i];
      const auto &b = reference.syntaxDiagnostics[i];
      if (a.kind != b.kind || a.span != b.span || a.message != b.message)
        return false;
    }
    return true;
  };
  if (!sameSyntaxDiagnostics())
    mismatchReasons.push_back("program syntax diagnostics mismatch");
  if (!sameDiagnostics(optimized.programDiagnostics,
                       reference.programDiagnostics))
    mismatchReasons.push_back("program diagnostics mismatch");
  if (optimized.lexical.diagnostics.size() !=
      reference.lexical.diagnostics.size()) {
    mismatchReasons.push_back("lexical diagnostic count mismatch");
  } else {
    for (std::size_t i = 0; i < optimized.lexical.diagnostics.size(); ++i) {
      const auto &a = optimized.lexical.diagnostics[i];
      const auto &b = reference.lexical.diagnostics[i];
      if (a.kind != b.kind || a.span != b.span || a.message != b.message ||
          a.callableOwner != b.callableOwner ||
          a.relatedDeclaration != b.relatedDeclaration) {
        mismatchReasons.push_back("lexical diagnostics mismatch");
        break;
      }
    }
  }
  if (optimized.controlFlow.functions.size() !=
      reference.controlFlow.functions.size()) {
    mismatchReasons.push_back("whole-program flow function count mismatch");
  } else {
    for (std::size_t i = 0; i < optimized.controlFlow.functions.size(); ++i) {
      std::string reason;
      if (!sameNormalizedFlow(optimized.controlFlow.functions[i],
                              reference.controlFlow.functions[i], typeContext,
                              reason)) {
        mismatchReasons.push_back("flow[" + std::to_string(i) + "]: " +
                                  reason);
        break;
      }
    }
  }
  if (optimized.functions.size() != reference.functions.size()) {
    mismatchReasons.push_back("program function-result count mismatch");
  } else {
    for (std::size_t i = 0; i < optimized.functions.size(); ++i) {
      bool diagnosticsEquivalent = false;
      bool callEffectsEquivalent = false;
      std::string reason;
      if (!sameNormalizedResult(optimized.functions[i], reference.functions[i],
                                diagnosticsEquivalent,
                                callEffectsEquivalent, reason)) {
        mismatchReasons.push_back("result[" + std::to_string(i) + "]: " +
                                  reason);
        break;
      }
    }
  }
  if (optimized.successful() != reference.successful())
    mismatchReasons.push_back("program success disposition mismatch");
  return mismatchReasons.empty();
}

SourceProgramResultAnalysis produceSourceProgramWithArtifactPromotion(
    const SourceParseResult &parsed,
    SourceLexicalResolutionResult lexical,
    const SourceSemanticAuthorities &authorities,
    const SourceNominalConstructionResolution *constructions,
    const SourceProgramTypeContext *typeContext,
    SourceArtifactPromotionResearchState *state) {
  if (state == nullptr ||
      state->executionMode == SourcePromotionExecutionMode::Reference)
    return detail::analyzeDualJSourceResultsImpl(
        parsed, std::move(lexical), authorities, constructions, typeContext);

  validateSourcePromotionCandidates(*state, parsed, lexical, authorities,
                                    typeContext, constructions != nullptr);
  auto referenceLexical = lexical;
  auto optimized = detail::analyzeDualJSourceResultsWithPromotionImpl(
      parsed, std::move(lexical), authorities, constructions, typeContext,
      *state);
  if (state->executionMode == SourcePromotionExecutionMode::Verify) {
    auto reference = detail::analyzeDualJSourceResultsImpl(
        parsed, std::move(referenceLexical), authorities, constructions,
        typeContext);
    ++state->verifyComparisons;
    std::vector<std::string> reasons;
    if (!compareNormalizedSourceProgramResults(optimized, reference,
                                               typeContext, reasons)) {
      ++state->verifyMismatches;
      state->verifyMismatchReasons = std::move(reasons);
      emitSourcePromotionExecutionReport(*state);
      throw std::logic_error(
          "F7-4R2B VERIFY: optimized program differs from reference");
    }
  }
  emitSourcePromotionExecutionReport(*state);
  return optimized;
}

std::size_t
estimateAuthorityWitnessBytes(const AuthorityObservationWitness &witness) {
  std::size_t bytes = sizeof(witness) + witness.observations.capacity() *
                                           sizeof(SourceAuthorityObservation);
  for (const auto &observation : witness.observations) {
    bytes += observation.externalSpelling.capacity();
    bytes += observation.argumentTypes.capacity() *
             sizeof(semantics::FunctionResultValueType);
    if (observation.callableResolution.has_value())
      bytes += observation.callableResolution->message.capacity();
    if (observation.callableResolution.has_value() &&
        observation.callableResolution->callable.has_value())
      bytes += estimateContractHeapBytes(
          observation.callableResolution->callable->contract);
  }
  for (const auto &reason : witness.unsupportedDependencies)
    bytes += reason.capacity();
  return bytes;
}

std::size_t estimateFlowArtifactBytes(
    const SourceControlFlowFunctionResult &flow) {
  std::size_t bytes = sizeof(flow);
  bytes += flow.abrupt.capacity() * sizeof(SourceAbruptFlow);
  bytes += flow.flowPoints.capacity() * sizeof(SourceFlowPoint);
  bytes += flow.cleanup.capacity() * sizeof(SourceCleanupFlowAction);
  bytes += flow.loops.capacity() * sizeof(SourceLoopFixedPointRecord);
  bytes += flow.diagnostics.capacity() * sizeof(SourceControlFlowDiagnostic);
  for (const auto &diagnostic : flow.diagnostics)
    bytes += diagnostic.message.capacity();
  bytes += flow.estimatedRetainedBytes();
  return bytes;
}

std::size_t estimateResultArtifactBytes(
    const SourceFunctionResultAnalysis &result) {
  std::size_t bytes = sizeof(result) + result.name.capacity();
  bytes += result.observations.capacity() * sizeof(SourceResultObservation);
  bytes += result.diagnostics.capacity() * sizeof(SourceDiagnostic);
  bytes += result.finalBindings.capacity() * sizeof(SourceBindingStateSnapshot);
  bytes += result.constructions.capacity() *
           sizeof(SourceNominalConstructionExecution);
  bytes += result.finalAggregateGraph.capacity() *
           sizeof(semantics::AggregateValueRecord);
  bytes += result.finalAggregateChildCleanup.capacity() *
           sizeof(semantics::AggregateChildCleanupObligation);
  bytes += result.finalCleanupObligations.capacity() *
           sizeof(semantics::CleanupObligation);
  bytes += result.provenance.capacity() *
           sizeof(semantics::ValueLifetimeProvenance);
  bytes += result.callEffects.capacity() * sizeof(SourceAppliedCallEffect);
  for (const auto &diagnostic : result.diagnostics)
    bytes += diagnostic.message.capacity();
  for (const auto &binding : result.finalBindings)
    bytes += binding.name.capacity();
  for (const auto &aggregate : result.finalAggregateGraph)
    bytes += aggregate.children.capacity() *
             sizeof(semantics::AggregateChildValue);
  for (const auto &construction : result.constructions) {
    bytes += construction.fields.capacity() *
             sizeof(SourceConstructionFieldExecution);
    for (const auto &field : construction.fields)
      bytes += field.name.capacity() + field.failure.capacity();
    if (construction.state.has_value())
      bytes += construction.state->activations.capacity() *
               sizeof(semantics::AggregateFieldActivation);
    if (construction.finalization.prospectiveGraph.has_value())
      bytes += construction.finalization.prospectiveGraph->children.capacity() *
               sizeof(semantics::AggregateChildValue);
  }
  for (const auto &effect : result.callEffects) {
    bytes += effect.parameters.capacity() *
             sizeof(SourceAppliedCallParameterEffect);
    bytes += effect.retentions.capacity() *
             sizeof(SourceAppliedCallRetentionEffect);
  }
  return bytes;
}

SourcePromotionOracleReport evaluateSourcePromotionCandidates(
    const SourceArtifactPromotionResearchState &research,
    const SourceProgramResultAnalysis &production,
    const SourceSemanticAuthorities &finalAuthorities,
    const SourceProgramTypeContext *typeContext) {
  SourcePromotionOracleReport report;
  for (const auto &candidate : research.candidates) {
    SourcePromotionFunctionOracleResult item;
    item.function = candidate.function;
    item.callable = candidate.callable;
    item.name = candidate.name;
    item.witnessObservations = candidate.witness.observations.size();
    item.witnessBytes = candidate.witnessBytes;
    item.retainedFlowBytes = candidate.retainedFlowBytes;
    item.retainedResultBytes = candidate.retainedResultBytes;
    item.retainedBytes = candidate.witnessBytes + candidate.retainedFlowBytes +
                         candidate.retainedResultBytes;
    item.formationFlowNs = candidate.formationFlowNs;
    item.formationResultNs = candidate.formationResultNs;
    item.witnessMatch = candidate.witness.unsupportedDependencies.empty();
    if (!candidate.formationComplete) {
      item.witnessMatch = false;
      item.missReasons.push_back("formation did not reach Complete");
    }
    if (candidate.witness.typeContextPresent != (typeContext != nullptr)) {
      item.witnessMatch = false;
      item.missReasons.push_back("type-context lineage mode mismatch");
    }
    for (const auto &unsupported : candidate.witness.unsupportedDependencies)
      item.missReasons.push_back(unsupported);
    for (const auto &observation : candidate.witness.observations) {
      std::string reason;
      if (!validateObservation(observation, candidate.function,
                               finalAuthorities, reason)) {
        item.witnessMatch = false;
        item.missReasons.push_back(
            describeObservation(observation, std::move(reason)));
      }
    }

    if (research.mode == SourcePromotionResearchMode::WitnessOnly) {
      if (item.witnessMatch)
        ++report.witnessMatches;
      report.retainedBytes += item.retainedBytes;
      report.functions.push_back(std::move(item));
      continue;
    }

    const auto *productionFlow =
        production.controlFlow.findFunction(candidate.callable);
    const SourceFunctionResultAnalysis *productionResult = nullptr;
    for (const auto &function : production.functions)
      if (function.span == candidate.span) {
        productionResult = &function;
        break;
      }
    if (candidate.formationFlow.has_value() && productionFlow != nullptr) {
      std::string reason;
      item.flowEquivalent = sameNormalizedFlow(
          *candidate.formationFlow, *productionFlow, typeContext, reason);
      if (!item.flowEquivalent)
        item.missReasons.push_back(std::move(reason));
    } else {
      item.missReasons.push_back("flow artifact missing on one side");
    }

    if (candidate.formationResult.has_value() && productionResult != nullptr) {
      std::string reason;
      item.resultEquivalent = sameNormalizedResult(
          *candidate.formationResult, *productionResult,
          item.diagnosticsEquivalent, item.callEffectsEquivalent, reason);
      if (!item.resultEquivalent)
        item.missReasons.push_back(std::move(reason));
    } else {
      item.missReasons.push_back("result artifact missing on one side");
    }
    item.artifactEquivalent =
        item.flowEquivalent && item.resultEquivalent &&
        item.diagnosticsEquivalent && item.callEffectsEquivalent;
    item.hypotheticallyPromotable = item.witnessMatch && item.artifactEquivalent;
    if (item.witnessMatch)
      ++report.witnessMatches;
    if (item.artifactEquivalent)
      ++report.artifactMatches;
    if (item.witnessMatch && !item.artifactEquivalent)
      ++report.witnessMatchArtifactMismatch;
    if (item.hypotheticallyPromotable)
      ++report.promotableFunctions;
    report.retainedBytes += item.retainedBytes;
    report.functions.push_back(std::move(item));
  }
  if (research.mode == SourcePromotionResearchMode::DifferentialOracle) {
    report.productionFlowFunctions = production.controlFlow.functions.size();
    bool ordered = true;
    std::size_t previousCandidate = 0;
    bool havePrevious = false;
    for (const auto &productionFlow : production.controlFlow.functions) {
      std::size_t candidateIndex = 0;
      for (; candidateIndex < research.candidates.size(); ++candidateIndex)
        if (research.candidates[candidateIndex].callable ==
            productionFlow.callable)
          break;
      if (candidateIndex == research.candidates.size() ||
          !research.candidates[candidateIndex].formationFlow.has_value()) {
        ordered = false;
        continue;
      }
      std::string reason;
      if (!sameNormalizedFlow(
              *research.candidates[candidateIndex].formationFlow,
              productionFlow, typeContext, reason)) {
        ordered = false;
        continue;
      }
      if (havePrevious && candidateIndex <= previousCandidate)
        ordered = false;
      previousCandidate = candidateIndex;
      havePrevious = true;
      ++report.composableFlowFunctions;
    }
    report.wholeProgramFlowComposable =
        ordered && report.composableFlowFunctions ==
                       report.productionFlowFunctions;
  }
  return report;
}

void emitSourcePromotionOracleReport(const SourcePromotionOracleReport &report) {
  const char *destination = std::getenv("DUALJ_F7_R2A_REPORT");
  if (destination == nullptr || *destination == '\0')
    return;
  std::ofstream file;
  std::ostream *output = &std::cerr;
  if (std::string_view{destination} != "stderr") {
    file.open(destination, std::ios::app);
    if (!file)
      return; // Research reporting failure never becomes compilation failure.
    output = &file;
  }
  auto &out = *output;
  for (const auto &function : report.functions) {
    out << "DUALJ_F7_R2A function=" << function.function.value()
        << " callable=" << function.callable.value()
        << " name=" << function.name
        << " observations=" << function.witnessObservations
        << " witness_bytes=" << function.witnessBytes
        << " flow_bytes=" << function.retainedFlowBytes
        << " result_bytes=" << function.retainedResultBytes
        << " witness_match=" << function.witnessMatch
        << " flow_match=" << function.flowEquivalent
        << " result_match=" << function.resultEquivalent
        << " diagnostics_match=" << function.diagnosticsEquivalent
        << " call_effects_match=" << function.callEffectsEquivalent
        << " artifact_match=" << function.artifactEquivalent
        << " promotable=" << function.hypotheticallyPromotable
        << " retained_bytes=" << function.retainedBytes
        << " formation_flow_ns=" << function.formationFlowNs
        << " formation_result_ns=" << function.formationResultNs;
    if (!function.missReasons.empty())
      out << " reason=" << function.missReasons.front();
    out << '\n';
  }
  out << "DUALJ_F7_R2A summary functions=" << report.functions.size()
      << " witness_matches=" << report.witnessMatches
      << " artifact_matches=" << report.artifactMatches
      << " witness_match_artifact_mismatch="
      << report.witnessMatchArtifactMismatch
      << " promotable=" << report.promotableFunctions
      << " retained_bytes=" << report.retainedBytes
      << " production_flow_functions=" << report.productionFlowFunctions
      << " composable_flow_functions=" << report.composableFlowFunctions
      << " whole_program_flow_composable="
      << report.wholeProgramFlowComposable << '\n';
}

void emitSourcePromotionExecutionReport(
    const SourceArtifactPromotionResearchState &state) {
  const char *destination = std::getenv("DUALJ_ARTIFACT_PROMOTION_REPORT");
  if (destination == nullptr || *destination == '\0')
    destination = std::getenv("DUALJ_F7_R2B_REPORT");
  if (destination == nullptr || *destination == '\0')
    return;
  std::ofstream file;
  std::ostream *output = &std::cerr;
  if (std::string_view{destination} != "stderr") {
    file.open(destination, std::ios::app);
    if (!file)
      return;
    output = &file;
  }
  auto &out = *output;
  for (const auto &candidate : state.candidates) {
    out << "DUALJ_F7_R2B function=" << candidate.function.value()
        << " callable=" << candidate.callable.value()
        << " name=" << candidate.name
        << " observations=" << candidate.witnessObservationsRecorded
        << " retained=" << candidate.retentionAvailable
        << " budget_miss=" << candidate.droppedByBudget
        << " witness_match=" << candidate.witnessMatch
        << " eligible=" << candidate.promoteEligible
        << " flow_promoted=" << candidate.flowPromoted
        << " result_promoted=" << candidate.resultPromoted
        << " accounted_retained_bytes="
        << candidate.accountedRetainedBytes;
    if (!candidate.fastMissReasons.empty())
      out << " reason=" << candidate.fastMissReasons.front();
    out << '\n';
  }
  out << "DUALJ_F7_R2B summary retained=" << state.candidatesRetained
      << " budget_dropped=" << state.candidatesDroppedByBudget
      << " witness_matches=" << state.witnessMatches
      << " witness_misses=" << state.witnessMisses
      << " promoted=" << state.promotedFunctions
      << " replayed=" << state.replayedFunctions
      << " production_flow_executions="
      << state.productionFlowFunctionExecutions
      << " production_result_executions="
      << state.productionResultFunctionExecutions
      << " promoted_gross_formation_estimated_saving_ns="
      << state.promotedGrossFormationEstimatedSavingNs
      << " validation_ns=" << state.validationNs
      << " assembly_ns=" << state.assemblyNs
      << " root_only_diagnostics_ns=" << state.rootOnlyDiagnosticsNs
      << " replay_flow_ns=" << state.replayFlowNs
      << " replay_result_ns=" << state.replayResultNs
      << " accounted_retained_bytes=" << state.accountedRetainedBytes
      << " peak_accounted_retained_bytes="
      << state.peakAccountedRetainedBytes
      << " verify_comparisons=" << state.verifyComparisons
      << " verify_mismatches=" << state.verifyMismatches << '\n';
}

} // namespace dualj::source
