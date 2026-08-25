#include "DualJ/Runtime/ReferenceProgramPreparation.h"

#include "DualJ/Source/ApproximationIntrinsics.h"
#include "DualJ/Source/ExactSqrtIntrinsic.h"
#include "DualJ/Source/NumericLiteral.h"
#include "DualJ/Source/OutputIntrinsics.h"
#include "DualJ/Source/SourceFieldRead.h"
#include "DualJ/Source/TypeObservation.h"

#include <algorithm>

#include <cstdlib>
#include <limits>
#include <map>
#include <set>
#include <utility>

namespace dualj::runtime {
using namespace dualj::source;

namespace {

// Internal preparation failure: one callable fails preparation with a
// typed unsupported reason. Caught per callable; never escapes
// prepareReferenceProgram.
struct PreparationFailure {
  ReferenceUnsupportedReasonKind reason;
  std::string detail;
};

[[noreturn]] void
failPreparation(ReferenceUnsupportedReasonKind reason, std::string detail) {
  throw PreparationFailure{reason, std::move(detail)};
}

// N1.5.1 second pass: mechanical validation of one submitted host binding
// into an executable adapter. A binding OBJECT is not a capability; only a
// validated adapter is. Checks, in order: the analysis-lineage retained
// contract exists and semantically EQUALS the binding's declaration copy
// (the binding never redefines semantics); the adapter shape is exactly the
// executable v0 shape (one CallerRetains Int64-or-String parameter, Unit
// normal result, no nontrivial result protocol); and the required
// implementation callback is present. Returns the rejection reason, or
// std::nullopt when the adapter is executable.
[[nodiscard]] std::optional<std::string>
validateHostBindingAdapter(const ReferenceHostCallableBinding &binding,
                           const SourceCanonicalCallableDeclaration *retained) {
  if (retained == nullptr)
    return "no analysis-lineage canonical contract for this external "
           "identity";
  if (!(binding.declaration.contract == retained->contract))
    return "binding contract contradicts the analysis-lineage canonical "
           "contract";
  const auto &contract = retained->contract;
  if (contract.parameterTypes().size() != 1)
    return "adapter arity is not the executable v0 host shape";
  const auto &parameterType = contract.parameterTypes().front();
  if (parameterType.kind != semantics::FunctionResultValueTypeKind::Mvm ||
      !parameterType.mvmType.has_value())
    return "adapter parameter is not a material v0 host type";
  const auto builtin = parameterType.mvmType->asBuiltin();
  if (builtin != semantics::BuiltinTypeKind::Int64 &&
      builtin != semantics::BuiltinTypeKind::String)
    return "adapter parameter type is not executable in v0 (Int64/String "
           "only)";
  if (contract.parameters().front().boundaryOwnership !=
      semantics::BoundaryOwnership::CallerRetains)
    return "host adapters never take ownership in v0";
  if (contract.hasNontrivialResultContract())
    return "host adapters have no nontrivial result protocol in v0";
  const auto result = contract.ordinaryResultType();
  if (!result.has_value() ||
      *result != semantics::FunctionResultValueType::unit())
    return "host adapter result is not Unit";
  if (*builtin == semantics::BuiltinTypeKind::Int64 && !binding.int64ToUnit)
    return "binding lacks the Int64 implementation callback";
  if (*builtin == semantics::BuiltinTypeKind::String && !binding.stringToUnit)
    return "binding lacks the String implementation callback";
  return std::nullopt;
}

// The authoritative runtime-type support projection of one SemanticType.
// Supported: Int64 / Float64 / Bool builtins and runtime-supported
// nominal structs. Unsupported: VectorFloat64 (UnsupportedRuntimeType),
// nominal structs outside the supported table (UnsupportedRuntimeStruct).
class PreparationState {
public:
  explicit PreparationState(
      const SourceProgramSemanticAnalysis &analysis,
      std::span<const ReferenceHostCallableBinding> hostCallables,
      const std::map<std::uint64_t, std::size_t> &validatedHostIndex,
      RuntimeOutputSink *programOutput)
      : analysis_(analysis), hostCallables_(hostCallables),
        validatedHostIndex_(validatedHostIndex),
        programOutput_(programOutput) {
    if (analysis_.analysis().typeContext == nullptr)
      failPreparation(ReferenceUnsupportedReasonKind::UnsupportedControlForm,
                      "semantic analysis carries no program type context");
    buildStructTable();
    collectFunctionNodes();
  }

  [[nodiscard]] const SourceProgramSemanticAnalysis &analysis() const {
    return analysis_;
  }

  // The VALIDATED host adapter for one external callable identity, or
  // nullptr. Rejected bindings are invisible here: call-site preparation
  // through an invalid adapter fails closed as ExternalBindingUnavailable.
  [[nodiscard]] const ReferenceHostCallableBinding *
  findHostCallable(ExternalCallableId identity) const {
    const auto found = validatedHostIndex_.find(identity.value());
    if (found == validatedHostIndex_.end())
      return nullptr;
    return &hostCallables_[found->second];
  }

  // The program-output capability for print/println (N2 Gate B), or
  // nullptr when the embedding installed none. Preparing a Print
  // expression without it fails closed as ExternalBindingUnavailable.
  [[nodiscard]] RuntimeOutputSink *programOutput() const {
    return programOutput_;
  }

  // The analysis-lineage canonical declaration for one external identity,
  // or nullptr. This is the contract authority for host call preparation;
  // the binding's own declaration copy is never consumed for semantics.
  [[nodiscard]] const SourceCanonicalCallableDeclaration *
  findRetainedExternalDeclaration(ExternalCallableId identity) const {
    for (const auto &declaration : analysis_.externalDeclarations())
      if (declaration.identity == identity)
        return &declaration;
    return nullptr;
  }

  [[nodiscard]] const SourceProgramTypeContext &typeContext() const {
    return *analysis_.analysis().typeContext;
  }

  [[nodiscard]] std::size_t structIndexOf(semantics::SemanticType type) const {
    const auto nominal = type.asNominal();
    if (!nominal.has_value())
      failPreparation(ReferenceUnsupportedReasonKind::UnsupportedRuntimeStruct,
                      "expected a nominal struct type");
    const auto found = structIndex_.find(
        {nominal->universe().value(), nominal->local()});
    if (found == structIndex_.end())
      failPreparation(ReferenceUnsupportedReasonKind::UnsupportedRuntimeStruct,
                      "nominal struct is not runtime-supported");
    return found->second;
  }

  [[nodiscard]] bool isRuntimeSupportedType(semantics::SemanticType type) const {
    return supportedSemanticsOf(type).has_value();
  }

  // Typed unsupported-reason projection: nominal types that are not in
  // the supported struct table are UnsupportedRuntimeStruct; unsupported
  // builtins (VectorFloat64) are UnsupportedRuntimeType.
  void requireSupportedRuntimeType(semantics::SemanticType type) const {
    if (isRuntimeSupportedType(type))
      return;
    if (type.isNominal())
      failPreparation(ReferenceUnsupportedReasonKind::UnsupportedRuntimeStruct,
                      "nominal struct type is not runtime-supported");
    failPreparation(ReferenceUnsupportedReasonKind::UnsupportedRuntimeType,
                    "builtin type is not runtime-supported");
  }

  // Authoritative TypeSemantics projection with the runtime support gate:
  // builtin scalars resolve intrinsically; nominal types resolve through
  // the supported struct table. Unsupported builtins (Vector) and
  // unsupported structs fail closed.
  [[nodiscard]] std::optional<semantics::TypeSemantics>
  supportedSemanticsOf(semantics::SemanticType type) const {
    const auto builtin = type.asBuiltin();
    if (builtin.has_value()) {
      switch (*builtin) {
      case semantics::BuiltinTypeKind::Int64:
      case semantics::BuiltinTypeKind::Float64:
      case semantics::BuiltinTypeKind::Float32:
      case semantics::BuiltinTypeKind::Bool:
      case semantics::BuiltinTypeKind::TypeInfo:
        return semantics::builtinTypeSemantics(*builtin);
      case semantics::BuiltinTypeKind::VectorFloat64:
        return std::nullopt;
      // Numeric classification classes (N1/N1.4): exact-real
      // classification classes have NO runtime representation unless the
      // optional exact algebraic backend is compiled in. Float64 can
      // never serve as exact Irrational authority — every finite binary
      // float is rational — so no silent demotion is permitted. With the
      // backend OFF, any callable touching these types becomes
      // UnsupportedRuntimeType at preparation: `dualj check` stays Valid
      // while reachable execution fails closed as NotExecutable.
      //
      // With the backend ON, "supported" means the engine can execute
      // every value these programs can PRODUCE: all exact values in a
      // closed program arise from the compiler-owned algebraic
      // construction island (exact sqrt, closed algebraic + - *), never
      // from external ingress (none exists). It does NOT claim total
      // representation of the mathematical denotation ℝ∖ℚ — see the
      // N1.4/N1.5.1 representation-capability records.
      case semantics::BuiltinTypeKind::Rational:
      case semantics::BuiltinTypeKind::Irrational:
#if defined(DUALJ_EXACT_ALGEBRAIC_BACKEND)
        return semantics::builtinTypeSemantics(*builtin);
#else
        return std::nullopt;
#endif
      // String v0 is runtime-supported: storage-backed Move value in the
      // existing identity/store architecture.
      case semantics::BuiltinTypeKind::String:
        return semantics::builtinTypeSemantics(*builtin);
      }
      return std::nullopt;
    }
    const auto nominal = type.asNominal();
    if (!nominal.has_value())
      return std::nullopt;
    const auto found = structIndex_.find(
        {nominal->universe().value(), nominal->local()});
    if (found == structIndex_.end())
      return std::nullopt;
    return typeContext().typeSemantics(type);
  }

  [[nodiscard]] const SourceSyntaxNode *
  functionNodeFor(const SourceCallableContractFormationRecord &record) const {
    const auto found = functionNodes_.find(record.span.begin.offset);
    return found == functionNodes_.end() ? nullptr : found->second;
  }

  [[nodiscard]] std::size_t nextLoopId() { return ++loopCounter_; }

  // Struct-table projection with recursion guard. A struct is
  // runtime-supported iff every field is a supported scalar or a
  // (recursively) supported struct; the derived TypeSemantics must be
  // Copy with no cleanup requirement.
  void buildStructTable() {
    const auto &context = typeContext();
    std::map<std::pair<std::uint64_t, std::uint64_t>, std::optional<std::size_t>>
        memo;
    std::set<std::pair<std::uint64_t, std::uint64_t>> visiting;
    for (const auto &descriptor : context.nominalTypes()) {
      if (descriptor.state != SourceNominalFormationState::Finalized)
        continue;
      if (!tryPrepareStruct(descriptor, memo, visiting))
        unsupportedStructs_.push_back(
            {descriptor.name, "nominal struct is not runtime-supported"});
    }
  }

  [[nodiscard]] bool
  tryPrepareStruct(
      const SourceNominalTypeDescriptor &descriptor,
      std::map<std::pair<std::uint64_t, std::uint64_t>,
               std::optional<std::size_t>> &memo,
      std::set<std::pair<std::uint64_t, std::uint64_t>> &visiting) {
    const auto key = std::pair<std::uint64_t, std::uint64_t>{
        descriptor.instance.universe().value(), descriptor.instance.local()};
    const auto found = memo.find(key);
    if (found != memo.end())
      return found->second.has_value();
    if (!visiting.insert(key).second)
      return false; // by-value cycle: formation already rejects; fail closed

    bool supported = true;
    for (const auto &field : descriptor.fields) {
      const auto builtin = field.type.asBuiltin();
      if (builtin.has_value()) {
        switch (*builtin) {
        case semantics::BuiltinTypeKind::Int64:
        case semantics::BuiltinTypeKind::Float64:
        case semantics::BuiltinTypeKind::Float32:
        case semantics::BuiltinTypeKind::Bool:
          continue;
        case semantics::BuiltinTypeKind::TypeInfo:
          supported = false;
          break;
        case semantics::BuiltinTypeKind::VectorFloat64:
          supported = false;
          break;
        // Numeric classification classes (N1): an exact runtime
        // representation exists when the exact algebraic backend is
        // compiled in, but struct-field transport of classification
        // classes is DEFERRED (like String fields below): no aggregate
        // construction/projection authority for exact values exists yet.
        // The struct fails closed as runtime-unsupported in BOTH builds
        // (source stays Valid; run reports NotExecutable).
        case semantics::BuiltinTypeKind::Rational:
        case semantics::BuiltinTypeKind::Irrational:
          supported = false;
          break;
        // String v0 struct fields are DEFERRED: the frozen aggregate
        // Copy/Move/cleanup laws have no String-field authority yet, so
        // the struct fails closed as runtime-unsupported (source stays
        // Valid; run reports NotExecutable).
        case semantics::BuiltinTypeKind::String:
          supported = false;
          break;
        }
        break;
      }
      const auto nominal = field.type.asNominal();
      if (!nominal.has_value()) {
        supported = false;
        break;
      }
      // Recursively supported nominal field.
      bool resolved = false;
      for (const auto &candidate : typeContext().nominalTypes()) {
        if (candidate.instance == *nominal &&
            candidate.state == SourceNominalFormationState::Finalized) {
          resolved = tryPrepareStruct(candidate, memo, visiting);
          break;
        }
      }
      if (!resolved) {
        supported = false;
        break;
      }
    }

    if (supported) {
      const auto semantics =
          typeContext().typeSemantics(semantics::SemanticType::nominal(
              descriptor.instance));
      if (!semantics.has_value() ||
          semantics->assignmentMode != semantics::AssignmentMode::Copy ||
          semantics->requiresCleanup)
        supported = false;
    }

    if (supported) {
      std::vector<ReferencePreparedStructField> fields;
      for (std::size_t i = 0; i < descriptor.fields.size(); ++i) {
        const auto &field = descriptor.fields[i];
        const auto fieldSemantics = typeContext().typeSemantics(field.type);
        if (!fieldSemantics.has_value()) {
          supported = false;
          break;
        }
        fields.push_back(ReferencePreparedStructField{
            field.id, field.name, field.type, *fieldSemantics, i});
      }
      if (supported) {
        const std::size_t index = structs_.size();
        structs_.push_back(ReferencePreparedStruct{
            descriptor.instance,
            semantics::SemanticType::nominal(descriptor.instance),
            descriptor.name, std::move(fields)});
        structIndex_.emplace(key, index);
        declarationIndex_.emplace(
            std::pair<std::uint64_t, std::uint64_t>{
                descriptor.declaration.universe().value(),
                descriptor.declaration.local()},
            index);
      }
    }

    visiting.erase(key);
    memo.emplace(key, supported ? std::optional<std::size_t>{1}
                                : std::optional<std::size_t>{});
    return supported;
  }

  // Maps every Function syntax node (root or nested) by its span offset
  // so formation records can find their body without re-parsing.
  void collectFunctionNodes() {
    if (analysis_.parsed() == nullptr)
      failPreparation(ReferenceUnsupportedReasonKind::UnsupportedControlForm,
                      "semantic analysis retained no parse artifact");
    for (const auto &root : analysis_.parsed()->roots)
      collectFunctionNodesFrom(*root);
  }

  void collectFunctionNodesFrom(const SourceSyntaxNode &node) {
    if (node.kind == SourceSyntaxKind::Function)
      functionNodes_.emplace(node.span.begin.offset, &node);
    for (const auto &child : node.children)
      collectFunctionNodesFrom(*child);
  }

  [[nodiscard]] std::size_t
  structIndexOfField(semantics::FieldId field) const {
    const auto found = declarationIndex_.find(
        {field.owner().universe().value(), field.owner().local()});
    if (found == declarationIndex_.end())
      failPreparation(ReferenceUnsupportedReasonKind::UnsupportedRuntimeStruct,
                      "field owner struct is not runtime-supported");
    return found->second;
  }

  std::vector<ReferencePreparedCallable> callables_;
  std::vector<UnsupportedCallable> unsupported_;
  std::vector<ReferencePreparedStruct> structs_;
  std::vector<std::pair<std::string, std::string>> unsupportedStructs_;
  std::map<std::uint64_t, std::size_t> callableIndex_;
  std::map<std::uint64_t, std::size_t> unsupportedIndex_;
  std::map<std::pair<std::uint64_t, std::uint64_t>, std::size_t> structIndex_;
  std::map<std::pair<std::uint64_t, std::uint64_t>, std::size_t>
      declarationIndex_;
  std::map<std::uint32_t, const SourceSyntaxNode *> functionNodes_;
  std::size_t loopCounter_ = 0;

private:
  const SourceProgramSemanticAnalysis &analysis_;
  std::span<const ReferenceHostCallableBinding> hostCallables_;
  const std::map<std::uint64_t, std::size_t> &validatedHostIndex_;
  RuntimeOutputSink *programOutput_ = nullptr;
};

// The per-callable preparation walker. Throws PreparationFailure on the
// first unsupported construct; the callable is then recorded with the
// typed reason and the walker moves on.
class CallablePreparation {
public:
  CallablePreparation(PreparationState &state,
                      const SourceCallableContractFormationRecord &record,
                      const SourceSyntaxNode &functionNode)
      : state_(state), record_(record), functionNode_(functionNode) {}

  [[nodiscard]] ReferencePreparedCallable run() {
    const auto &contract = record_.contract;
    if (record_.state != SourceContractFormationState::Complete ||
        !contract.has_value())
      failPreparation(ReferenceUnsupportedReasonKind::UnsupportedControlForm,
                      "callable has no complete canonical contract");

    buildBindingDomain();
    buildParameterTable(*contract);
    ReferencePreparedCallable prepared;
    prepared.symbol = record_.symbol;
    prepared.name = record_.name;
    prepared.nested = record_.nested;
    prepared.slotCount = domain_.size();
    for (const auto &entry : domain_) {
      prepared.slotTypes.push_back(entry.type);
      prepared.slotSemantics.push_back(entry.semantics);
      prepared.slotNames.push_back(entry.name);
      prepared.slotDeclaredDomains.push_back(entry.declaredDomain);
    }
    prepared.body = prepareStatement(*functionNode_.children.front());

    // Result plan: nontrivial protocols have no singular projection. Their
    // transport plan is parallel to resultAlternatives and keyed by the
    // active semantic payload, never by source order.
    prepared.resultAlternatives.assign(contract->resultAlternatives().begin(),
                                       contract->resultAlternatives().end());
    for (const auto &alternative : prepared.resultAlternatives) {
      if (alternative.payloadType.kind ==
          semantics::FunctionResultValueTypeKind::Unit) {
        prepared.resultAlternativeSemantics.push_back(std::nullopt);
        continue;
      }
      auto semantics =
          state_.supportedSemanticsOf(*alternative.payloadType.mvmType);
      if (!semantics.has_value())
        failPreparation(
            ReferenceUnsupportedReasonKind::UnsupportedRuntimeOwnershipForm,
            "result alternative transport semantics are unavailable");
      prepared.resultAlternativeSemantics.push_back(*semantics);
    }

    if (contract->hasNontrivialResultContract()) {
      prepared.resultType = std::nullopt;
      prepared.resultTransfer = std::nullopt;
      prepared.sameValueParameter = std::nullopt;
    } else {
      const auto resultType = contract->ordinaryResultType();
      if (!resultType.has_value()) {
        if (!semantics::callableCompletionAllowsNormal(
                contract->completion())) {
          prepared.resultType = std::nullopt;
        } else {
          failPreparation(
              ReferenceUnsupportedReasonKind::UnsupportedRuntimeOwnershipForm,
              "normal-completing callable without a result type");
        }
      } else if (resultType->kind ==
                 semantics::FunctionResultValueTypeKind::Unit) {
        prepared.resultType = *resultType;
      } else {
        const auto mvmType = resultType->mvmType;
        if (!mvmType.has_value())
          failPreparation(
              ReferenceUnsupportedReasonKind::UnsupportedControlForm,
              "callable result type payload missing");
        state_.requireSupportedRuntimeType(*mvmType);
        if (contract->result().ownership ==
            semantics::ResultOwnership::Borrowed)
          failPreparation(
              ReferenceUnsupportedReasonKind::UnsupportedRuntimeOwnershipForm,
              "borrowed callable result is not runtime-supported");
        const auto transfer = contract->ordinaryResultTransfer();
        if (!transfer.has_value())
          failPreparation(
              ReferenceUnsupportedReasonKind::UnsupportedRuntimeOwnershipForm,
              "owned material result without a transfer mode");
        switch (contract->result().relation.kind()) {
        case semantics::ResultRelation::Kind::SemanticallyIndependent:
          if (*transfer != semantics::FunctionResultTransferMode::Copy)
            failPreparation(
                ReferenceUnsupportedReasonKind::
                    UnsupportedRuntimeOwnershipForm,
                "independent result requires Copy transfer");
          break;
        case semantics::ResultRelation::Kind::SameValueInstanceAsParameter: {
          if (*transfer != semantics::FunctionResultTransferMode::Move)
            failPreparation(
                ReferenceUnsupportedReasonKind::
                    UnsupportedRuntimeOwnershipForm,
                "SAME-V result requires Move transfer");
          const auto parameter =
              contract->result().relation.parameterIndex();
          if (!parameter.has_value() ||
              parameter->value() >= parameters_.size())
            failPreparation(
                ReferenceUnsupportedReasonKind::
                    UnsupportedRuntimeOwnershipForm,
                "SAME-V result references an invalid parameter");
          prepared.sameValueParameter = parameter->value();
          break;
        }
        case semantics::ResultRelation::Kind::ViewOfParameter:
        case semantics::ResultRelation::Kind::Unspecified:
          failPreparation(
              ReferenceUnsupportedReasonKind::UnsupportedRuntimeOwnershipForm,
              "result relation is not supported");
        }
        prepared.resultType = *resultType;
        prepared.resultTransfer = transfer;
      }
    }
    prepared.parameters = std::move(parameters_);
    return prepared;
  }

private:
  struct DomainEntry {
    semantics::BindingId binding;
    semantics::SemanticType type = semantics::SemanticType::builtin(
        semantics::BuiltinTypeKind::Int64);
    semantics::TypeSemantics semantics{};
    std::string name;
    // Gate D: present IFF this slot belongs to a persistent
    // exact-classification binding. The declared domain is slot
    // metadata; `type`/`semantics` then hold the canonical first
    // domain member (Rational) projection only (Rational and
    // Irrational share {Copy, no-cleanup} semantics).
    std::optional<semantics::DeclaredExactClassDomain> declaredDomain;
  };

  // The complete binding domain of this callable: every parameter /
  // implicit / explicit / loop-binder binding owned by this callable,
  // ordered by binding identity (declaration order by construction of
  // the lexical mint). Loop binders make the callable unsupported
  // (for iteration is excluded from Step 240).
  void buildBindingDomain() {
    const auto &lexical = state_.analysis().analysis().program.lexical;
    std::map<std::uint32_t, const SourceSyntaxNode *> introducers;
    collectIntroducers(functionNode_, introducers);

    std::vector<std::pair<std::uint64_t, const SourceLexicalDeclarationRecord *>>
        candidates;
    for (const auto &declaration : lexical.declarations) {
      if (declaration.callableOwner != record_.callable ||
          !declaration.binding.has_value())
        continue;
      switch (declaration.kind) {
      case SourceLexicalDeclarationKind::Parameter:
      case SourceLexicalDeclarationKind::ImplicitVariable:
      case SourceLexicalDeclarationKind::ExplicitVariable:
      case SourceLexicalDeclarationKind::LoopBinder:
      case SourceLexicalDeclarationKind::ResultCaseBinder:
        candidates.push_back({declaration.binding->value(), &declaration});
        break;
      case SourceLexicalDeclarationKind::FunctionSymbol:
        break;
      }
    }
    std::sort(candidates.begin(), candidates.end(),
              [](const auto &lhs, const auto &rhs) {
                return lhs.first < rhs.first;
              });

    for (const auto &[value, declaration] : candidates) {
      if (declaration->kind == SourceLexicalDeclarationKind::LoopBinder)
        failPreparation(ReferenceUnsupportedReasonKind::UnsupportedIterationProtocol,
                        "for-loop binder: iteration is not runtime-supported");
      semantics::SemanticType type = semantics::SemanticType::builtin(semantics::BuiltinTypeKind::Int64);
      if (declaration->kind == SourceLexicalDeclarationKind::Parameter) {
        type = parameterTypeByName(declaration->name);
      } else if (declaration->kind ==
                 SourceLexicalDeclarationKind::ResultCaseBinder) {
        const SourceSyntaxNode *caseNode = nullptr;
        std::vector<const SourceSyntaxNode *> pending{&functionNode_};
        while (!pending.empty()) {
          const auto *candidate = pending.back();
          pending.pop_back();
          if (candidate->kind == SourceSyntaxKind::ResultCase &&
              candidate->nameSpan == std::optional<SourceSpan>{declaration->span}) {
            caseNode = candidate;
            break;
          }
          for (const auto &child : candidate->children)
            pending.push_back(child.get());
        }
        if (caseNode == nullptr || caseNode->resultAlternatives.size() != 1)
          failPreparation(ReferenceUnsupportedReasonKind::UnsupportedControlForm,
                          "handle case binder type evidence unavailable");
        const auto resolved = resolveSourceSemanticType(
            caseNode->resultAlternatives.front().payloadType,
            &state_.typeContext());
        if (!resolved.has_value() || !resolved->mvmType.has_value())
          failPreparation(ReferenceUnsupportedReasonKind::UnsupportedRuntimeType,
                          "handle case binder has no material runtime type");
        type = *resolved->mvmType;
      } else {
        const auto found = introducers.find(declaration->span.begin.offset);
        if (found == introducers.end())
          failPreparation(
              ReferenceUnsupportedReasonKind::UnsupportedControlForm,
              "binding introduction syntax node unavailable");
        if (declaration->kind ==
            SourceLexicalDeclarationKind::ExplicitVariable) {
          if (!found->second->resultType.has_value())
            failPreparation(
                ReferenceUnsupportedReasonKind::UnsupportedControlForm,
                "explicit variable declaration lacks a type reference");
          const auto resolved = resolveSourceSemanticType(
              *found->second->resultType, &state_.typeContext());
          if (!resolved.has_value())
            failPreparation(ReferenceUnsupportedReasonKind::UnsupportedRuntimeType,
                            "unresolvable explicit declaration type");
          type = *resolved->mvmType;
        } else {
          type = flowTypeOfIntroducer(*found->second, *declaration->binding);
        }
      }
      // Gate D: a declaration introduced by the dedicated
      // `Rational ? Irrational` syntax carries the declared-domain fact
      // as slot metadata. Both members must clear the SAME runtime
      // support gate (backend OFF stays fail-closed NotExecutable);
      // `type` keeps only the canonical first member as the
      // preparation key, never a value-type authority for this slot.
      std::optional<semantics::DeclaredExactClassDomain> declaredDomain;
      const auto introducedBy = introducers.find(declaration->span.begin.offset);
      if (declaration->kind == SourceLexicalDeclarationKind::ExplicitVariable &&
          introducedBy != introducers.end() &&
          introducedBy->second->kind == SourceSyntaxKind::ExactClassDeclaration) {
        if (!introducedBy->second->domainType.has_value())
          failPreparation(
              ReferenceUnsupportedReasonKind::UnsupportedControlForm,
              "exact-classification declaration lacks its domain evidence");
        const auto firstMember = resolveSourceSemanticType(
            *introducedBy->second->resultType, &state_.typeContext());
        const auto secondMember = resolveSourceSemanticType(
            *introducedBy->second->domainType, &state_.typeContext());
        if (!firstMember.has_value() || !firstMember->mvmType.has_value() ||
            !secondMember.has_value() || !secondMember->mvmType.has_value() ||
            !semantics::isExactClassDomainMember(*firstMember->mvmType) ||
            !semantics::isExactClassDomainMember(*secondMember->mvmType) ||
            *firstMember->mvmType == *secondMember->mvmType)
          failPreparation(
              ReferenceUnsupportedReasonKind::UnsupportedRuntimeType,
              "exact-classification declaration domain is not exactly "
              "Rational ? Irrational");
        declaredDomain = semantics::DeclaredExactClassDomain{};
        state_.requireSupportedRuntimeType(*firstMember->mvmType);
        state_.requireSupportedRuntimeType(*secondMember->mvmType);
        // Canonical first member only - independent of source spelling
        // order. Never a value-type authority for this slot.
        type = semantics::SemanticType::builtin(
            semantics::BuiltinTypeKind::Rational);
      }
      state_.requireSupportedRuntimeType(type);
      const auto semantics = state_.supportedSemanticsOf(type);
      if (!semantics.has_value())
        failPreparation(ReferenceUnsupportedReasonKind::UnsupportedRuntimeType,
                        "binding TypeSemantics unavailable");
      domain_.push_back(
          DomainEntry{*declaration->binding, type, *semantics,
                      declaration->name, declaredDomain});
      slotOfBinding_.emplace(declaration->binding->value(), domain_.size() - 1);
    }
  }

  [[nodiscard]] semantics::SemanticType
  parameterTypeByName(const std::string &name) const {
    for (const auto &parameter : functionNode_.parameters)
      if (parameter.name == name) {
        if (!parameter.type.has_value())
          failPreparation(
              ReferenceUnsupportedReasonKind::UnsupportedControlForm,
              "parameter lacks a resolved type reference");
        const auto resolved = resolveSourceSemanticType(
            *parameter.type, &state_.typeContext());
        if (!resolved.has_value() || !resolved->mvmType.has_value())
          failPreparation(ReferenceUnsupportedReasonKind::UnsupportedRuntimeType,
                          "unresolvable parameter type");
        return *resolved->mvmType;
      }
    failPreparation(ReferenceUnsupportedReasonKind::UnsupportedControlForm,
                    "parameter declaration evidence missing");
  }

  [[nodiscard]] semantics::SemanticType
  flowTypeOfIntroducer(const SourceSyntaxNode &introducer,
                       semantics::BindingId binding) const {
    const auto *flow = state_.analysis()
                           .analysis().program.controlFlow.findFunction(
                               record_.callable);
    if (flow == nullptr)
      failPreparation(ReferenceUnsupportedReasonKind::UnsupportedControlForm,
                      "control-flow analysis of this callable unavailable");
    const auto *point =
        flow->findFlowPoint(introducer.span, introducer.kind);
    if (point == nullptr || !point->afterReachable())
      failPreparation(ReferenceUnsupportedReasonKind::UnsupportedControlForm,
                      "introducing flow point unavailable");
    if (const auto fact = flow->findAfter(*point, binding))
      return fact->core.type;
    failPreparation(ReferenceUnsupportedReasonKind::UnsupportedControlForm,
                    "introduced binding absent from the introducing flow point");
  }

  [[nodiscard]] bool
  flowReachableBefore(const SourceSyntaxNode &node) const {
    const auto *flow = state_.analysis()
                           .analysis().program.controlFlow.findFunction(
                               record_.callable);
    if (flow == nullptr)
      return true;
    const auto *point = flow->findFlowPoint(node.span, node.kind);
    return point != nullptr && point->beforeReachable();
  }

  [[nodiscard]] std::optional<SourceBindingFlowFact>
  flowFactBefore(const SourceSyntaxNode &node,
                 semantics::BindingId binding) const {
    const auto *flow = state_.analysis()
                           .analysis().program.controlFlow.findFunction(
                               record_.callable);
    if (flow == nullptr)
      return std::nullopt;
    const auto *point = flow->findFlowPoint(node.span, node.kind);
    if (point == nullptr || !point->beforeReachable())
      return std::nullopt;
    return flow->findBefore(*point, binding);
  }

  void collectIntroducers(
      const SourceSyntaxNode &node,
      std::map<std::uint32_t, const SourceSyntaxNode *> &introducers) {
    if (node.kind == SourceSyntaxKind::Assignment ||
        node.kind == SourceSyntaxKind::For)
      introducers.emplace(node.nameSpan.value_or(node.span).begin.offset,
                          &node);
    // TYPE-FIRST multi-declarator: every declarator is an independent
    // introducer event; each declarator name span maps to the SAME
    // declaration node (its resultType is the one shared TypeExpr).
    // Gate D ExactClassDeclaration follows the SAME mapping (its
    // resultType/domainType carry the two class evidences).
    if (node.kind == SourceSyntaxKind::VariableDeclaration ||
        node.kind == SourceSyntaxKind::ExactClassDeclaration)
      for (const auto &declarator : node.declarators)
        introducers.emplace(declarator.nameSpan.begin.offset, &node);
    // The two-clause while header initializer is a binding introducer in
    // its own right; it lives in a dedicated node field, not in children.
    if (node.whileInitializer)
      collectIntroducers(*node.whileInitializer, introducers);
    for (const auto &child : node.children)
      collectIntroducers(*child, introducers);
  }

  void buildParameterTable(const semantics::CanonicalCallableContract &contract) {
    if (functionNode_.parameters.size() != contract.parameters().size())
      failPreparation(ReferenceUnsupportedReasonKind::UnsupportedControlForm,
                      "parameter count contradicts the canonical contract");
    for (std::size_t i = 0; i < functionNode_.parameters.size(); ++i) {
      const auto &parameter = functionNode_.parameters[i];
      const auto slot = slotOfBindingFor(parameter.name);
      parameters_.push_back(ReferencePreparedParameter{
          slot, domain_[slot].type, domain_[slot].semantics,
          contract.parameters()[i].boundaryOwnership});
    }
  }

  [[nodiscard]] std::size_t slotOfBindingFor(const std::string &name) const {
    for (const auto &declaration :
         state_.analysis().analysis().program.lexical.declarations)
      if (declaration.callableOwner == record_.callable &&
          declaration.kind == SourceLexicalDeclarationKind::Parameter &&
          declaration.name == name && declaration.binding.has_value()) {
        const auto found = slotOfBinding_.find(declaration.binding->value());
        if (found != slotOfBinding_.end())
          return found->second;
      }
    failPreparation(ReferenceUnsupportedReasonKind::UnsupportedControlForm,
                    "parameter binding slot unavailable");
  }

  [[nodiscard]] std::size_t
  slotOfBinding(semantics::BindingId binding) const {
    const auto found = slotOfBinding_.find(binding.value());
    if (found == slotOfBinding_.end())
      failPreparation(ReferenceUnsupportedReasonKind::UnsupportedControlForm,
                      "binding is not in this callable's slot domain");
    return found->second;
  }

  [[nodiscard]] const SourceLexicalResolutionRecord *
  resolution(const SourceSpan &span, SourceLexicalUseKind kind) const {
    return state_.analysis().analysis().program.lexical.findResolution(span,
                                                                     kind);
  }

  [[nodiscard]] const SourceProgramCallEdge *
  callEdgeFor(const SourceSpan &span) const {
    for (const auto &edge : state_.analysis().callEdges())
      if (edge.caller == record_.symbol && edge.span == span)
        return &edge;
    return nullptr;
  }

  // -------------------------------------------------------------------
  // Statement preparation
  // -------------------------------------------------------------------

  [[nodiscard]] ReferencePreparedStatement
  prepareStatement(const SourceSyntaxNode &node) {
    ReferencePreparedStatement statement;
    switch (node.kind) {
    case SourceSyntaxKind::Sequence: {
      statement.kind = ReferencePreparedStatement::Kind::Sequence;
      for (const auto &child : node.children) {
        if (child->kind == SourceSyntaxKind::Function ||
            child->kind == SourceSyntaxKind::StructDeclaration)
          continue; // nested callable / (invalid) root declaration: the
                    // nested callable is prepared as an independent entry
        statement.statements.push_back(prepareStatement(*child));
      }
      return statement;
    }
    case SourceSyntaxKind::Function:
      // Nested callable declaration: independent prepared entry, no
      // runtime statement in this body.
      return statement;
    case SourceSyntaxKind::StructDeclaration:
      failPreparation(ReferenceUnsupportedReasonKind::UnsupportedControlForm,
                      "struct declaration inside a callable body");
    case SourceSyntaxKind::If: {
      statement.kind = ReferencePreparedStatement::Kind::If;
      statement.condition = prepareExpression(*node.children[0]);
      if (!statement.condition->type.has_value() ||
          statement.condition->type->kind !=
              semantics::FunctionResultValueTypeKind::Mvm ||
          !statement.condition->type->mvmType.has_value() ||
          statement.condition->type->mvmType->asBuiltin() !=
              semantics::BuiltinTypeKind::Bool)
        failPreparation(
            ReferenceUnsupportedReasonKind::UnsupportedPrimitiveOperation,
            "if condition is not a Bool value");
      if (flowReachableBefore(*node.children[1]))
        statement.statements = prepareSequenceStatements(*node.children[1]);
      if (node.children.size() == 3 &&
          flowReachableBefore(*node.children[2]))
        statement.elseStatements =
            prepareSequenceStatements(*node.children[2]);
      return statement;
    }
    case SourceSyntaxKind::While: {
      statement.kind = ReferencePreparedStatement::Kind::While;
      statement.loopId = state_.nextLoopId();
      if (node.whileInitializer)
        statement.loopInitializer =
            std::make_unique<ReferencePreparedStatement>(
                prepareStatement(*node.whileInitializer));
      statement.condition = prepareExpression(*node.children[0]);
      if (!statement.condition->type.has_value() ||
          statement.condition->type->kind !=
              semantics::FunctionResultValueTypeKind::Mvm ||
          !statement.condition->type->mvmType.has_value() ||
          statement.condition->type->mvmType->asBuiltin() !=
              semantics::BuiltinTypeKind::Bool)
        failPreparation(
            ReferenceUnsupportedReasonKind::UnsupportedPrimitiveOperation,
            "while condition is not a Bool value");
      loopStack_.push_back(statement.loopId);
      statement.statements = prepareSequenceStatements(*node.children[1]);
      loopStack_.pop_back();
      collectLoopLocals(statement.statements, statement.loopLocals);
      finishLoopLocals(statement.loopLocals);
      return statement;
    }
    case SourceSyntaxKind::Break:
      if (loopStack_.empty())
        failPreparation(ReferenceUnsupportedReasonKind::UnsupportedControlForm,
                        "break outside a loop");
      statement.kind = ReferencePreparedStatement::Kind::Break;
      statement.loopId = loopStack_.back();
      return statement;
    case SourceSyntaxKind::Continue:
      if (loopStack_.empty())
        failPreparation(ReferenceUnsupportedReasonKind::UnsupportedControlForm,
                        "continue outside a loop");
      statement.kind = ReferencePreparedStatement::Kind::Continue;
      statement.loopId = loopStack_.back();
      return statement;
    case SourceSyntaxKind::Return:
      statement.kind = ReferencePreparedStatement::Kind::Return;
      if (!node.children.empty())
        statement.expression = prepareExpression(*node.children[0]);
      return statement;
    case SourceSyntaxKind::Discard:
      if (node.blockForm) {
        statement.kind = ReferencePreparedStatement::Kind::Sequence;
        // C-1: the block form completes as Unit. The inner statements are
        // prepared verbatim, but the sequence DISCARDS its final produced
        // value instead of propagating it (the expression form's Discard
        // wrapper does the same via Kind::Discard). Without this, a
        // tail-position discard block leaks its inner value into the
        // callable result and trips the Unit-staging guard.
        statement.discardTail = true;
        for (const auto &child : node.children.front()->children)
          statement.statements.push_back(prepareStatement(*child));
        return statement;
      }
      statement.kind = ReferencePreparedStatement::Kind::Discard;
      statement.expression = prepareExpression(*node.children[0]);
      return statement;
    case SourceSyntaxKind::ResultHandler: {
      statement.kind = ReferencePreparedStatement::Kind::ResultHandler;
      statement.resultInvocation = prepareExpression(*node.children.front());
      for (std::size_t index = 1; index < node.children.size(); ++index) {
        const auto &branch = *node.children[index];
        if (branch.resultAlternatives.size() != 1)
          failPreparation(ReferenceUnsupportedReasonKind::UnsupportedControlForm,
                          "handle case selector is unavailable");
        const auto &syntax = branch.resultAlternatives.front();
        const auto type = resolveSourceSemanticType(
            syntax.payloadType, &state_.typeContext());
        if (!type.has_value())
          failPreparation(ReferenceUnsupportedReasonKind::UnsupportedRuntimeType,
                          "handle case type is unresolved");
        auto preparedCase = std::make_unique<ReferencePreparedResultCase>();
        preparedCase->alternative = semantics::FunctionResultAlternative{
            *type,
            syntax.role == SourceResultAlternativeRole::Error
                ? semantics::FunctionResultAlternativeRole::Error
                : semantics::FunctionResultAlternativeRole::Normal,
            syntax.sourceOrder};
        if (branch.nameSpan.has_value()) {
          const auto &declarations =
              state_.analysis().analysis().program.lexical.declarations;
          for (const auto &declaration : declarations)
            if (declaration.callableOwner == record_.callable &&
                declaration.kind ==
                    SourceLexicalDeclarationKind::ResultCaseBinder &&
                declaration.span == *branch.nameSpan &&
                declaration.binding.has_value()) {
              preparedCase->binderSlot = slotOfBinding(*declaration.binding);
              preparedCase->binderSemantics =
                  domain_[*preparedCase->binderSlot].semantics;
              break;
            }
          if (!preparedCase->binderSlot.has_value())
            failPreparation(ReferenceUnsupportedReasonKind::UnsupportedControlForm,
                            "handle case binder slot is unavailable");
        }
        preparedCase->statements =
            prepareSequenceStatements(*branch.children.front());
        statement.resultCases.push_back(std::move(preparedCase));
      }
      return statement;
    }
    case SourceSyntaxKind::ResultCase:
      failPreparation(ReferenceUnsupportedReasonKind::UnsupportedControlForm,
                      "standalone handle case reached preparation");
    case SourceSyntaxKind::Assignment: {
      const auto *use = resolution(node.nameSpan.value_or(node.span),
                                   SourceLexicalUseKind::AssignmentTarget);
      if (use == nullptr || !use->binding.has_value())
        failPreparation(ReferenceUnsupportedReasonKind::UnsupportedControlForm,
                        "assignment target resolution unavailable");
      statement.kind = ReferencePreparedStatement::Kind::Assign;
      statement.slot = slotOfBinding(*use->binding);
      statement.introducesBinding = use->introducedImplicitBinding;
      statement.slotSemantics = domain_[statement.slot].semantics;
      statement.slotDeclaredDomain = domain_[statement.slot].declaredDomain;
      statement.expression = prepareExpression(*node.children[0]);
      if (statement.slotDeclaredDomain.has_value()) {
        // Gate D: the declared domain is the assignment-compatibility
        // authority. A resolved value must carry a domain-member class;
        // an unresolved exact classification fork (no ordinary type
        // projection, alternatives projected) is ABSORBED when the
        // domain covers the alternative set (D3) - the runtime commits
        // the actual class and the executor lands it in the slot.
        if (!statement.expression->type.has_value()) {
          bool covered = !statement.expression->resultAlternatives.empty();
          for (const auto &alternative :
               statement.expression->resultAlternatives)
            covered = covered &&
                      alternative.role ==
                          semantics::FunctionResultAlternativeRole::Normal &&
                      alternative.payloadType.kind ==
                          semantics::FunctionResultValueTypeKind::Mvm &&
                      alternative.payloadType.mvmType.has_value() &&
                      semantics::isExactClassDomainMember(
                          *alternative.payloadType.mvmType);
          if (!covered)
            failPreparation(
                ReferenceUnsupportedReasonKind::UnsupportedControlForm,
                "assignment has unresolved result alternatives");
          return statement;
        }
        if (statement.expression->type->kind !=
            semantics::FunctionResultValueTypeKind::Mvm ||
            !statement.expression->type->mvmType.has_value() ||
            !semantics::isExactClassDomainMember(
                *statement.expression->type->mvmType))
          failPreparation(
              ReferenceUnsupportedReasonKind::UnsupportedControlForm,
              "assignment value's class is outside the declared "
              "Rational ? Irrational domain");
        return statement;
      }
      if (!statement.expression->type.has_value())
        failPreparation(ReferenceUnsupportedReasonKind::UnsupportedControlForm,
                        "assignment has unresolved result alternatives");
      if (statement.expression->type->kind ==
          semantics::FunctionResultValueTypeKind::Unit)
        failPreparation(ReferenceUnsupportedReasonKind::UnsupportedRuntimeType,
                        "Unit value assigned to a binding");
      if (!statement.expression->type->mvmType.has_value() ||
          *statement.expression->type->mvmType !=
              domain_[statement.slot].type)
        failPreparation(
            ReferenceUnsupportedReasonKind::UnsupportedControlForm,
            "assignment value type contradicts the binding type");
      return statement;
    }
    case SourceSyntaxKind::ExactClassDeclaration: {
      // Gate D: ONE prepared statement per declarator (a Sequence when
      // several bindings are declared). Each is the frozen
      // introducesBinding declaration shape: the slot begins Empty (U -
      // no RuntimeValueInstance) and an optional resolved-class
      // initializer commits through the SAME domain-assign execution
      // path. The declared domain rides on the slot/statement metadata;
      // no Q/I tag is ever stored beside a value.
      std::vector<ReferencePreparedStatement> prepared;
      const auto &declarations =
          state_.analysis().analysis().program.lexical.declarations;
      for (const auto &declarator : node.declarators) {
        ReferencePreparedStatement statement;
        statement.kind = ReferencePreparedStatement::Kind::Assign;
        statement.introducesBinding = true;
        bool found = false;
        for (const auto &declaration : declarations) {
          if (declaration.callableOwner == record_.callable &&
              declaration.kind ==
                  SourceLexicalDeclarationKind::ExplicitVariable &&
              declaration.span == declarator.nameSpan &&
              declaration.binding.has_value()) {
            statement.slot = slotOfBinding(*declaration.binding);
            found = true;
            break;
          }
        }
        if (!found)
          failPreparation(ReferenceUnsupportedReasonKind::UnsupportedControlForm,
                          "exact-classification declaration binding "
                          "unavailable");
        statement.slotSemantics = domain_[statement.slot].semantics;
        statement.slotType = domain_[statement.slot].type;
        statement.slotDeclaredDomain = domain_[statement.slot].declaredDomain;
        if (!statement.slotDeclaredDomain.has_value())
          failPreparation(
              ReferenceUnsupportedReasonKind::UnsupportedControlForm,
              "exact-classification declaration lost its declared domain");
        if (declarator.initializer) {
          statement.expression = prepareExpression(*declarator.initializer);
          if (!statement.expression->type.has_value()) {
            // Gate D (D3): a fork initializer absorbed by THIS domain.
            bool covered =
                !statement.expression->resultAlternatives.empty();
            for (const auto &alternative :
                 statement.expression->resultAlternatives)
              covered = covered &&
                        alternative.role ==
                            semantics::FunctionResultAlternativeRole::Normal &&
                        alternative.payloadType.kind ==
                            semantics::FunctionResultValueTypeKind::Mvm &&
                        alternative.payloadType.mvmType.has_value() &&
                        semantics::isExactClassDomainMember(
                            *alternative.payloadType.mvmType);
            if (!covered)
              failPreparation(
                  ReferenceUnsupportedReasonKind::UnsupportedControlForm,
                  "declaration initializer has unresolved result "
                  "alternatives");
          } else if (statement.expression->type->kind !=
                         semantics::FunctionResultValueTypeKind::Mvm ||
                     !statement.expression->type->mvmType.has_value() ||
                     !semantics::isExactClassDomainMember(
                         *statement.expression->type->mvmType))
            failPreparation(
                ReferenceUnsupportedReasonKind::UnsupportedControlForm,
                "declaration initializer's class is outside the declared "
                "Rational ? Irrational domain");
        }
        prepared.push_back(std::move(statement));
      }
      if (prepared.size() == 1) {
        statement = std::move(prepared.front());
      } else {
        statement.kind = ReferencePreparedStatement::Kind::Sequence;
        statement.statements = std::move(prepared);
      }
      return statement;
    }
    case SourceSyntaxKind::VariableDeclaration: {
      // TYPE-FIRST 0.0.1 multi-declarator: ONE prepared statement per
      // declarator (a Sequence when the statement declares several
      // bindings). Each declarator reuses the frozen single-declaration
      // preparation: introducesBinding Assign with its own slot, its own
      // lexical declaration evidence, and its own optional initializer.
      std::vector<ReferencePreparedStatement> prepared;
      const auto &declarations =
          state_.analysis().analysis().program.lexical.declarations;
      for (const auto &declarator : node.declarators) {
        ReferencePreparedStatement statement;
        statement.kind = ReferencePreparedStatement::Kind::Assign;
        statement.introducesBinding = true;
        bool found = false;
        for (const auto &declaration : declarations) {
          if (declaration.callableOwner == record_.callable &&
              declaration.kind ==
                  SourceLexicalDeclarationKind::ExplicitVariable &&
              declaration.span == declarator.nameSpan &&
              declaration.binding.has_value()) {
            statement.slot = slotOfBinding(*declaration.binding);
            found = true;
            break;
          }
        }
        if (!found)
          failPreparation(ReferenceUnsupportedReasonKind::UnsupportedControlForm,
                          "explicit declaration binding unavailable");
        statement.slotSemantics = domain_[statement.slot].semantics;
        statement.slotType = domain_[statement.slot].type;
        if (declarator.initializer) {
          statement.expression = prepareExpression(*declarator.initializer);
          if (!statement.expression->type.has_value())
            failPreparation(
                ReferenceUnsupportedReasonKind::UnsupportedControlForm,
                "declaration initializer has unresolved result alternatives");
          if (statement.expression->type->kind ==
              semantics::FunctionResultValueTypeKind::Unit)
            failPreparation(
                ReferenceUnsupportedReasonKind::UnsupportedRuntimeType,
                "Unit value assigned to a binding");
          if (!statement.expression->type->mvmType.has_value() ||
              *statement.expression->type->mvmType !=
                  domain_[statement.slot].type)
            failPreparation(
                ReferenceUnsupportedReasonKind::UnsupportedControlForm,
                "declaration initializer type contradicts the binding type");
        }
        prepared.push_back(std::move(statement));
      }
      if (prepared.size() == 1) {
        statement = std::move(prepared.front());
      } else {
        statement.kind = ReferencePreparedStatement::Kind::Sequence;
        statement.statements = std::move(prepared);
      }
      return statement;
    }
    case SourceSyntaxKind::CompoundAssignment: {
      // One resolved target identity, one underlying frozen operator,
      // one assignment-back. Never a textual `x = x op rhs` rewrite:
      // the target is resolved exactly once here and the executor reads
      // the SAME prepared slot.
      const auto *use = resolution(node.nameSpan.value_or(node.span),
                                   SourceLexicalUseKind::AssignmentTarget);
      if (use == nullptr || !use->binding.has_value())
        failPreparation(ReferenceUnsupportedReasonKind::UnsupportedControlForm,
                        "compound assignment target resolution unavailable");
      statement.kind = ReferencePreparedStatement::Kind::CompoundAssign;
      statement.slot = slotOfBinding(*use->binding);
      statement.slotType = domain_[statement.slot].type;
      statement.slotSemantics = domain_[statement.slot].semantics;
      const auto builtin = domain_[statement.slot].type.asBuiltin();
      if (!builtin.has_value())
        failPreparation(
            ReferenceUnsupportedReasonKind::UnsupportedPrimitiveOperation,
            "compound assignment target is not a builtin scalar");
      statement.compoundOp = binaryOpKind(node.mutationOperator.substr(0, 1));
      switch (*builtin) {
      case semantics::BuiltinTypeKind::Int64:
        if (statement.compoundOp == ReferenceBinaryOpKind::Divide)
          failPreparation(
              ReferenceUnsupportedReasonKind::UnsupportedPrimitiveOperation,
              "Int64 division is not supported");
        break;
      case semantics::BuiltinTypeKind::Float64:
        break;
      case semantics::BuiltinTypeKind::Bool:
      case semantics::BuiltinTypeKind::Float32:
      case semantics::BuiltinTypeKind::VectorFloat64:
      case semantics::BuiltinTypeKind::String:
      case semantics::BuiltinTypeKind::Rational:
      case semantics::BuiltinTypeKind::Irrational:
      case semantics::BuiltinTypeKind::TypeInfo:
        failPreparation(
            ReferenceUnsupportedReasonKind::UnsupportedPrimitiveOperation,
            "compound assignment has no authorized arithmetic for this type");
      }
      statement.expression = prepareExpression(*node.children[0]);
      if (!statement.expression->type.has_value() ||
          !statement.expression->type->mvmType.has_value() ||
          *statement.expression->type->mvmType != domain_[statement.slot].type)
        failPreparation(
            ReferenceUnsupportedReasonKind::UnsupportedPrimitiveOperation,
            "compound assignment operand type contradicts the binding type");
      return statement;
    }
    case SourceSyntaxKind::IncrementStatement: {
      const auto *use = resolution(node.nameSpan.value_or(node.span),
                                   SourceLexicalUseKind::AssignmentTarget);
      if (use == nullptr || !use->binding.has_value())
        failPreparation(ReferenceUnsupportedReasonKind::UnsupportedControlForm,
                        "postfix increment target resolution unavailable");
      statement.kind = ReferencePreparedStatement::Kind::Increment;
      statement.slot = slotOfBinding(*use->binding);
      statement.slotType = domain_[statement.slot].type;
      statement.slotSemantics = domain_[statement.slot].semantics;
      if (domain_[statement.slot].type != semantics::MvmTypeKind::Int64)
        failPreparation(
            ReferenceUnsupportedReasonKind::UnsupportedPrimitiveOperation,
            "postfix increment/decrement requires an Int64 binding");
      statement.incrementDelta = node.mutationOperator == "++" ? 1 : -1;
      return statement;
    }
    case SourceSyntaxKind::For:
      failPreparation(ReferenceUnsupportedReasonKind::UnsupportedIterationProtocol,
                      "for iteration is not supported");
    case SourceSyntaxKind::MathematicalElementReference:
    case SourceSyntaxKind::MathematicalIterationReference:
    case SourceSyntaxKind::Error:
      failPreparation(ReferenceUnsupportedReasonKind::UnsupportedControlForm,
                      "unsupported source statement form");
    default:
      break;
    }
    // Expression statements.
    statement.kind = ReferencePreparedStatement::Kind::Expression;
    statement.expression = prepareExpression(node);
    return statement;
  }

  [[nodiscard]] std::vector<ReferencePreparedStatement>
  prepareSequenceStatements(const SourceSyntaxNode &sequence) {
    std::vector<ReferencePreparedStatement> statements;
    for (const auto &child : sequence.children) {
      if (child->kind == SourceSyntaxKind::Function ||
          child->kind == SourceSyntaxKind::StructDeclaration)
        continue;
      statements.push_back(prepareStatement(*child));
    }
    return statements;
  }

  // Loop-local declaration lifetime projection of one prepared loop
  // body: every introducesBinding Assign that belongs to THIS loop's
  // body. Nested While statements are their own discharge authority
  // (their bodies AND one-time header initializers are not descended
  // into). The loop-local facts come from the prepared declaration
  // statements themselves - projections of the lexical declaration
  // records - never from re-derived source semantics.
  void collectLoopLocals(
      const std::vector<ReferencePreparedStatement> &statements,
      std::vector<ReferencePreparedLoopLocal> &out) {
    for (const auto &statement : statements)
      collectLoopLocals(statement, out);
  }

  void collectLoopLocals(const ReferencePreparedStatement &statement,
                         std::vector<ReferencePreparedLoopLocal> &out) {
    switch (statement.kind) {
    case ReferencePreparedStatement::Kind::Assign:
      if (statement.introducesBinding)
        out.push_back(ReferencePreparedLoopLocal{
            statement.slot, statement.slotSemantics});
      return;
    case ReferencePreparedStatement::Kind::Sequence:
      for (const auto &child : statement.statements)
        collectLoopLocals(child, out);
      return;
    case ReferencePreparedStatement::Kind::If:
      for (const auto &child : statement.statements)
        collectLoopLocals(child, out);
      if (statement.elseStatements.has_value())
        for (const auto &child : *statement.elseStatements)
          collectLoopLocals(child, out);
      return;
    case ReferencePreparedStatement::Kind::While:
      // A nested loop discharges its own locals at its own back-edge
      // and break exit; this loop must not reach into them.
      return;
    case ReferencePreparedStatement::Kind::Expression:
    case ReferencePreparedStatement::Kind::Discard:
    case ReferencePreparedStatement::Kind::Return:
    case ReferencePreparedStatement::Kind::Break:
    case ReferencePreparedStatement::Kind::Continue:
    // TYPE-FIRST mutation sugar never introduces bindings (the target
    // must already exist), so it contributes no loop locals.
    case ReferencePreparedStatement::Kind::CompoundAssign:
    case ReferencePreparedStatement::Kind::Increment:
      return;
    case ReferencePreparedStatement::Kind::ResultHandler:
      // A handle statement's case bodies are executable child regions of
      // THIS loop's body: declarations inside a case body belong to the
      // enclosing loop iteration's lexical lifetime and must be
      // discharged at the loop back-edge / continue / break exit,
      // exactly like If-branch locals. The case BINDER slot is not
      // collected here: the handler itself establishes and retires it
      // on every exit path (normal, return, break, continue), so it is
      // its own discharge authority. Nested While statements inside a
      // case body remain their own authority via the While case above.
      for (const auto &resultCase : statement.resultCases)
        for (const auto &child : resultCase->statements)
          collectLoopLocals(child, out);
      return;
    }
    failPreparation(ReferenceUnsupportedReasonKind::UnsupportedControlForm,
                    "unknown prepared statement kind during loop-local "
                    "collection");
  }

  // Finishes one prepared loop's local table: dense, sorted, unique.
  // The per-slot semantics of one slot is fixed by the binding domain,
  // so deduplication by slot is safe.
  void finishLoopLocals(std::vector<ReferencePreparedLoopLocal> &locals) {
    std::sort(locals.begin(), locals.end(),
              [](const auto &lhs, const auto &rhs) {
                return lhs.slot < rhs.slot;
              });
    locals.erase(
        std::unique(locals.begin(), locals.end(),
                    [](const auto &lhs, const auto &rhs) {
                      return lhs.slot == rhs.slot;
                    }),
        locals.end());
  }

  // -------------------------------------------------------------------
  // Expression preparation
  // -------------------------------------------------------------------

  [[nodiscard]] std::unique_ptr<ReferencePreparedExpression>
  prepareExpression(const SourceSyntaxNode &node) {
    auto expression = std::make_unique<ReferencePreparedExpression>();
    switch (node.kind) {
    case SourceSyntaxKind::IntegerLiteral:
      expression->kind = ReferencePreparedExpression::Kind::Literal;
      expression->type = semantics::FunctionResultValueType::mvm(
          semantics::SemanticType::builtin(semantics::BuiltinTypeKind::Int64));
      if (const auto value = decodeInt64Literal(node.text))
        expression->literalPayload = RuntimeScalarPayload::int64(*value);
      else
        failPreparation(ReferenceUnsupportedReasonKind::UnsupportedRuntimeType,
                        "integer literal outside the Int64 range");
      return finish(std::move(expression), semantics::SemanticType::builtin(
                                    semantics::BuiltinTypeKind::Int64));
    case SourceSyntaxKind::FloatLiteral:
      expression->kind = ReferencePreparedExpression::Kind::Literal;
      expression->type = semantics::FunctionResultValueType::mvm(
          semantics::SemanticType::builtin(
              semantics::BuiltinTypeKind::Float64));
      if (const auto value = decodeFloat64Literal(node.text))
        expression->literalPayload = RuntimeScalarPayload::float64(*value);
      else
        failPreparation(ReferenceUnsupportedReasonKind::UnsupportedRuntimeType,
                        "Float64 literal is not representable");
      return finish(std::move(expression), semantics::SemanticType::builtin(
                                    semantics::BuiltinTypeKind::Float64));
    case SourceSyntaxKind::BoolLiteral:
      expression->kind = ReferencePreparedExpression::Kind::Literal;
      expression->type = semantics::FunctionResultValueType::mvm(
          semantics::SemanticType::builtin(semantics::BuiltinTypeKind::Bool));
      expression->literalPayload =
          RuntimeScalarPayload::boolean(node.text == "true");
      return finish(std::move(expression), semantics::SemanticType::builtin(
                                    semantics::BuiltinTypeKind::Bool));
    case SourceSyntaxKind::UnitLiteral:
      expression->kind = ReferencePreparedExpression::Kind::Unit;
      expression->type = semantics::FunctionResultValueType::unit();
      return expression;
    case SourceSyntaxKind::StringLiteral:
      expression->kind = ReferencePreparedExpression::Kind::StringLiteral;
      expression->type = semantics::FunctionResultValueType::mvm(
          semantics::SemanticType::builtin(
              semantics::BuiltinTypeKind::String));
      expression->stringPayload = node.text; // already decoded + valid
      return finish(std::move(expression), semantics::SemanticType::builtin(
                                    semantics::BuiltinTypeKind::String));
    case SourceSyntaxKind::InterpolatedString: {
      // N2 Gate C: holes were proven printable by the analysis lanes;
      // preparation re-checks defensively and projects the structure.
      // An exact-typed hole under the OFF backend fails inside the
      // hole's own preparation (requireSupportedRuntimeType) — the
      // backend firewall is inherited, never re-decided here.
      expression->kind = ReferencePreparedExpression::Kind::InterpolatedString;
      expression->type = semantics::FunctionResultValueType::mvm(
          semantics::SemanticType::builtin(
              semantics::BuiltinTypeKind::String));
      expression->stringSegments = node.stringSegments;
      for (const auto &child : node.children) {
        auto hole = prepareExpression(*child);
        if (!hole->type.has_value() ||
            hole->type->kind != semantics::FunctionResultValueTypeKind::Mvm ||
            !hole->type->mvmType.has_value() ||
            !isPrintableV0(*hole->type->mvmType))
          failPreparation(
              ReferenceUnsupportedReasonKind::UnsupportedRuntimeType,
              "interpolation hole type is not printable in v0");
        expression->holes.push_back(std::move(hole));
      }
      return finish(std::move(expression), semantics::SemanticType::builtin(
                                    semantics::BuiltinTypeKind::String));
    }
    case SourceSyntaxKind::Identifier:
    case SourceSyntaxKind::MathematicalVariable:
      return prepareRead(node);
    case SourceSyntaxKind::TypeObservation:
    case SourceSyntaxKind::TypePredicate:
      return prepareTypeObservation(node);
    case SourceSyntaxKind::Unary:
      return prepareUnary(node);
    case SourceSyntaxKind::Binary:
      return prepareBinary(node);
    case SourceSyntaxKind::Call:
      return prepareCall(node);
    case SourceSyntaxKind::Try: {
      auto operand = prepareExpression(*node.children.front());
      auto normal = operand->type;
      if (!operand->resultAlternatives.empty()) {
        std::optional<semantics::FunctionResultValueType> unique;
        for (const auto &alternative : operand->resultAlternatives)
          if (alternative.role ==
              semantics::FunctionResultAlternativeRole::Normal) {
            if (unique.has_value())
              failPreparation(
                  ReferenceUnsupportedReasonKind::UnsupportedControlForm,
                  "try operand has multiple NORMAL alternatives");
            unique = alternative.payloadType;
          }
        if (!unique.has_value())
          failPreparation(ReferenceUnsupportedReasonKind::UnsupportedControlForm,
                          "try operand has no NORMAL alternative");
        normal = *unique;
      }
      if (!normal.has_value())
        failPreparation(ReferenceUnsupportedReasonKind::UnsupportedControlForm,
                        "try operand has no ordinary value projection");
      auto expression = std::make_unique<ReferencePreparedExpression>();
      expression->kind = ReferencePreparedExpression::Kind::Try;
      expression->type = *normal;
      expression->tryOperand = std::move(operand);
      if (normal->kind == semantics::FunctionResultValueTypeKind::Mvm)
        return finish(std::move(expression), *normal->mvmType);
      return expression;
    }
    case SourceSyntaxKind::NominalConstruction:
      return prepareConstruct(node);
    case SourceSyntaxKind::FieldAccess:
      return prepareFieldRead(node);
    case SourceSyntaxKind::MathematicalElementReference:
    case SourceSyntaxKind::MathematicalIterationReference:
    case SourceSyntaxKind::Error:
    case SourceSyntaxKind::For:
      failPreparation(ReferenceUnsupportedReasonKind::UnsupportedControlForm,
                      "unsupported source expression form");
    default:
      failPreparation(ReferenceUnsupportedReasonKind::UnsupportedControlForm,
                      "unknown source expression form");
    }
  }

  [[nodiscard]] std::unique_ptr<ReferencePreparedExpression>
  finish(std::unique_ptr<ReferencePreparedExpression> expression,
         semantics::SemanticType type) {
    state_.requireSupportedRuntimeType(type);
    const auto semantics = state_.supportedSemanticsOf(type);
    if (!semantics.has_value())
      failPreparation(ReferenceUnsupportedReasonKind::UnsupportedControlForm,
                      "expression TypeSemantics unavailable");
    expression->semantics = *semantics;
    return expression;
  }

  [[nodiscard]] std::unique_ptr<ReferencePreparedExpression>
  prepareTypeObservation(const SourceSyntaxNode &node) {
    if (node.children.size() != 1)
      failPreparation(ReferenceUnsupportedReasonKind::UnsupportedControlForm,
                      "type observation lacks its stable binding root");
    const auto &root = *node.children.front();
    const auto *use = resolution(root.span, SourceLexicalUseKind::Identifier);
    if (use == nullptr || !use->binding.has_value())
      failPreparation(ReferenceUnsupportedReasonKind::UnsupportedControlForm,
                      "type observation binding resolution is unavailable");
    const auto slot = slotOfBinding(*use->binding);
    if (!domain_[slot].declaredDomain.has_value())
      failPreparation(ReferenceUnsupportedReasonKind::UnsupportedControlForm,
                      "type observation receiver has no declared domain");
    auto expression = std::make_unique<ReferencePreparedExpression>();
    expression->observeSlot = slot;
    expression->observationDomain = domain_[slot].declaredDomain;
    if (node.kind == SourceSyntaxKind::TypePredicate) {
      if (!node.typePattern.has_value())
        failPreparation(ReferenceUnsupportedReasonKind::UnsupportedControlForm,
                        "istype() has no static pattern");
      expression->typePattern =
          resolveTypeObservationPattern(*node.typePattern);
      if (!expression->typePattern.has_value())
        failPreparation(ReferenceUnsupportedReasonKind::UnsupportedControlForm,
                        "istype() static pattern is invalid");
      expression->kind = ReferencePreparedExpression::Kind::TypePredicate;
      expression->type = semantics::FunctionResultValueType::mvm(
          semantics::BuiltinTypeKind::Bool);
      return finish(std::move(expression),
                    semantics::BuiltinTypeKind::Bool);
    }
    expression->kind = ReferencePreparedExpression::Kind::TypeObservation;
    expression->type = semantics::FunctionResultValueType::mvm(
        semantics::BuiltinTypeKind::TypeInfo);
    return finish(std::move(expression),
                  semantics::BuiltinTypeKind::TypeInfo);
  }

  [[nodiscard]] std::unique_ptr<ReferencePreparedExpression>
  prepareRead(const SourceSyntaxNode &node) {
    const auto *use =
        resolution(node.span, SourceLexicalUseKind::Identifier);
    if (use == nullptr || !use->binding.has_value())
      failPreparation(ReferenceUnsupportedReasonKind::UnsupportedControlForm,
                      "binding read resolution unavailable");
    auto expression = std::make_unique<ReferencePreparedExpression>();
    expression->kind = ReferencePreparedExpression::Kind::Read;
    expression->readSlot = slotOfBinding(*use->binding);
    auto type = domain_[expression->readSlot].type;
    if (domain_[expression->readSlot].declaredDomain.has_value()) {
      const auto fact = flowFactBefore(node, *use->binding);
      if (!fact.has_value() ||
          fact->core.init != semantics::InitState::Initialized)
        failPreparation(ReferenceUnsupportedReasonKind::UnsupportedControlForm,
                        "classification read is not definitely initialized");
      if (fact->core.exactClassPossibilities ==
          semantics::ExactClassPossibilities::Rational)
        type = semantics::BuiltinTypeKind::Rational;
      else if (fact->core.exactClassPossibilities ==
               semantics::ExactClassPossibilities::Irrational)
        type = semantics::BuiltinTypeKind::Irrational;
      else if (fact->core.exactClassPossibilities !=
               semantics::ExactClassPossibilities::Both)
        failPreparation(ReferenceUnsupportedReasonKind::UnsupportedControlForm,
                        "classification read has an impossible flow mask");
    }
    expression->type = semantics::FunctionResultValueType::mvm(type);
    return finish(std::move(expression), type);
  }

  [[nodiscard]] ReferenceBinaryOpKind
  binaryOpKind(const std::string &spelling) {
    if (spelling == "+")
      return ReferenceBinaryOpKind::Add;
    if (spelling == "-")
      return ReferenceBinaryOpKind::Subtract;
    if (spelling == "*")
      return ReferenceBinaryOpKind::Multiply;
    if (spelling == "/")
      return ReferenceBinaryOpKind::Divide;
    if (spelling == "<")
      return ReferenceBinaryOpKind::Less;
    if (spelling == "<=")
      return ReferenceBinaryOpKind::LessEqual;
    if (spelling == ">")
      return ReferenceBinaryOpKind::Greater;
    if (spelling == ">=")
      return ReferenceBinaryOpKind::GreaterEqual;
    if (spelling == "==")
      return ReferenceBinaryOpKind::Equal;
    if (spelling == "!=")
      return ReferenceBinaryOpKind::NotEqual;
    failPreparation(ReferenceUnsupportedReasonKind::UnsupportedPrimitiveOperation,
                    "unknown binary operator spelling");
  }

  [[nodiscard]] std::unique_ptr<ReferencePreparedExpression>
  prepareUnary(const SourceSyntaxNode &node) {
    std::unique_ptr<ReferencePreparedExpression> operand;
    if (node.text == "-" &&
        node.children[0]->kind == SourceSyntaxKind::IntegerLiteral) {
      const auto magnitude = decodeUint64Literal(node.children[0]->text);
      if (magnitude.has_value() &&
          *magnitude == (std::uint64_t{1} << 63)) {
        operand = std::make_unique<ReferencePreparedExpression>();
        operand->kind = ReferencePreparedExpression::Kind::Literal;
        operand->type = semantics::FunctionResultValueType::mvm(
            semantics::SemanticType::builtin(
                semantics::BuiltinTypeKind::Int64));
        operand->literalPayload = RuntimeScalarPayload::int64(
            std::numeric_limits<std::int64_t>::min());
        operand = finish(
            std::move(operand),
            semantics::SemanticType::builtin(
                semantics::BuiltinTypeKind::Int64));
      }
    }
    if (!operand)
      operand = prepareExpression(*node.children[0]);
    if (!operand->type.has_value() ||
        operand->type->kind != semantics::FunctionResultValueTypeKind::Mvm ||
        !operand->type->mvmType.has_value() || node.text != "-")
      failPreparation(ReferenceUnsupportedReasonKind::UnsupportedPrimitiveOperation,
                      "unary operand lacks an authorized runtime type");
    const auto builtin = operand->type->mvmType->asBuiltin();
    if (!builtin.has_value() ||
        (*builtin != semantics::BuiltinTypeKind::Int64 &&
         *builtin != semantics::BuiltinTypeKind::Float64))
      failPreparation(ReferenceUnsupportedReasonKind::UnsupportedPrimitiveOperation,
                      "unary negation supports only Int64 and Float64");
    auto expression = std::make_unique<ReferencePreparedExpression>();
    expression->kind = ReferencePreparedExpression::Kind::Unary;
    expression->type = operand->type;
    expression->unaryOperand = std::move(operand);
    const auto resultType = *expression->type->mvmType;
    return finish(std::move(expression), resultType);
  }

  [[nodiscard]] std::unique_ptr<ReferencePreparedExpression>
  prepareBinary(const SourceSyntaxNode &node) {
    auto lhs = prepareExpression(*node.children[0]);
    auto rhs = prepareExpression(*node.children[1]);
    // Exact classification-class arithmetic (N1.4): if either operand is
    // a classification class, the NumericClassificationAuthority alone
    // decides — including the ONLY mixed-type rows it accepts
    // (Rational/Irrational mixes), which the ordinary exact-type law
    // below would reject.
    if (lhs->type.has_value() && rhs->type.has_value() &&
        lhs->type->kind == semantics::FunctionResultValueTypeKind::Mvm &&
        rhs->type->kind == semantics::FunctionResultValueTypeKind::Mvm &&
        lhs->type->mvmType.has_value() && rhs->type->mvmType.has_value() &&
        (semantics::isNumericClassificationClass(*lhs->type->mvmType) ||
         semantics::isNumericClassificationClass(*rhs->type->mvmType))) {
#if defined(DUALJ_EXACT_ALGEBRAIC_BACKEND)
      const auto authorityOp = [&]() {
        if (node.text == "+")
          return std::optional<semantics::NumericBinaryArithmeticOperator>(
              semantics::NumericBinaryArithmeticOperator::Add);
        if (node.text == "-")
          return std::optional<semantics::NumericBinaryArithmeticOperator>(
              semantics::NumericBinaryArithmeticOperator::Subtract);
        if (node.text == "*")
          return std::optional<semantics::NumericBinaryArithmeticOperator>(
              semantics::NumericBinaryArithmeticOperator::Multiply);
        return std::optional<semantics::NumericBinaryArithmeticOperator>();
      }();
      const auto verdict =
          authorityOp.has_value()
              ? semantics::classifyNumericBinaryOperation(
                    *authorityOp, *lhs->type->mvmType, *rhs->type->mvmType)
              : std::nullopt;
      if (!verdict.has_value())
        failPreparation(
            ReferenceUnsupportedReasonKind::UnsupportedPrimitiveOperation,
            "classification-class operation has no classification authority");
      auto expression = std::make_unique<ReferencePreparedExpression>();
      expression->kind = ReferencePreparedExpression::Kind::Binary;
      expression->binaryOp = binaryOpKind(node.text);
      expression->binaryLhs = std::move(lhs);
      expression->binaryRhs = std::move(rhs);
      expression->exactVerdict = *verdict;
      if (verdict->isOrdinary()) {
        expression->type = semantics::FunctionResultValueType::mvm(
            verdict->ordinaryType());
        return finish(std::move(expression), verdict->ordinaryType());
      }
      // Fork row: no ordinary projection — the two NORMAL alternatives
      // are the sole authority (mirroring a nontrivial result call).
      // Both branch types must be runtime-supported.
      state_.requireSupportedRuntimeType(verdict->forkFirst());
      state_.requireSupportedRuntimeType(verdict->forkSecond());
      expression->resultAlternatives = {
          semantics::FunctionResultAlternative{
              semantics::FunctionResultValueType::mvm(verdict->forkFirst()),
              semantics::FunctionResultAlternativeRole::Normal, 0},
          semantics::FunctionResultAlternative{
              semantics::FunctionResultValueType::mvm(verdict->forkSecond()),
              semantics::FunctionResultAlternativeRole::Normal, 1}};
      return expression;
#else
      failPreparation(
          ReferenceUnsupportedReasonKind::UnsupportedPrimitiveOperation,
          "classification-class arithmetic is not executable without the "
          "exact algebraic backend");
#endif
    }
    if (!lhs->type.has_value() || !rhs->type.has_value() ||
        lhs->type != rhs->type ||
        lhs->type->kind != semantics::FunctionResultValueTypeKind::Mvm ||
        !lhs->type->mvmType.has_value())
      failPreparation(ReferenceUnsupportedReasonKind::UnsupportedPrimitiveOperation,
                      "binary operands lack matching runtime-scalar types");
    const auto operand = *lhs->type->mvmType;
    const auto builtin = operand.asBuiltin();
    if (!builtin.has_value())
      failPreparation(ReferenceUnsupportedReasonKind::UnsupportedPrimitiveOperation,
                      "binary operands are not builtin scalars");
    const auto op = binaryOpKind(node.text);
    const bool comparison = op == ReferenceBinaryOpKind::Less ||
                            op == ReferenceBinaryOpKind::LessEqual ||
                            op == ReferenceBinaryOpKind::Greater ||
                            op == ReferenceBinaryOpKind::GreaterEqual ||
                            op == ReferenceBinaryOpKind::Equal ||
                            op == ReferenceBinaryOpKind::NotEqual;
    switch (*builtin) {
    case semantics::BuiltinTypeKind::Int64:
      if (op == ReferenceBinaryOpKind::Divide)
        failPreparation(
            ReferenceUnsupportedReasonKind::UnsupportedPrimitiveOperation,
            "Int64 division is not supported");
      if (op == ReferenceBinaryOpKind::Less ||
          op == ReferenceBinaryOpKind::LessEqual ||
          op == ReferenceBinaryOpKind::Greater ||
          op == ReferenceBinaryOpKind::GreaterEqual) {
        // signed Int64 comparison -- supported
      }
      break;
    case semantics::BuiltinTypeKind::Float64:
      break;
    case semantics::BuiltinTypeKind::Float32:
      // Approximation Gate: Float32 is constructible, storable, and
      // presentable; Float32 arithmetic/comparison is DEFERRED to the
      // base-type expansion gate.
      failPreparation(
          ReferenceUnsupportedReasonKind::UnsupportedPrimitiveOperation,
          "Float32 arithmetic is not supported in v0");
      break;
    case semantics::BuiltinTypeKind::Bool:
      if (!(op == ReferenceBinaryOpKind::Equal ||
            op == ReferenceBinaryOpKind::NotEqual))
        failPreparation(
            ReferenceUnsupportedReasonKind::UnsupportedPrimitiveOperation,
            "Bool ordering is not supported");
      break;
    case semantics::BuiltinTypeKind::VectorFloat64:
      failPreparation(ReferenceUnsupportedReasonKind::UnsupportedPrimitiveOperation,
                      "Vector arithmetic is not supported");
    // Numeric classification classes (N1): defensive fail-closed arm.
    // Classification-class binaries are diverted to the exact-verdict
    // path above before this switch; with the backend ON that path owns
    // all authorized exact + - * rows, and with the backend OFF it
    // rejects them. This arm is reachable only if a classification-class
    // operand ever escapes BOTH gates; keep preparation total if so.
    case semantics::BuiltinTypeKind::Rational:
    case semantics::BuiltinTypeKind::Irrational:
    case semantics::BuiltinTypeKind::TypeInfo:
      failPreparation(ReferenceUnsupportedReasonKind::UnsupportedPrimitiveOperation,
                      "classification-class arithmetic is not executable in v0");
    // Defensive: the flow authority already rejects String operators as
    // source-Invalid; this keeps preparation total if one ever arrives.
    case semantics::BuiltinTypeKind::String:
      failPreparation(ReferenceUnsupportedReasonKind::UnsupportedPrimitiveOperation,
                      "String has no binary operators in v0");
    }
    auto expression = std::make_unique<ReferencePreparedExpression>();
    expression->kind = ReferencePreparedExpression::Kind::Binary;
    expression->binaryOp = op;
    expression->binaryLhs = std::move(lhs);
    expression->binaryRhs = std::move(rhs);
    if (comparison) {
      expression->type = semantics::FunctionResultValueType::mvm(
          semantics::SemanticType::builtin(semantics::BuiltinTypeKind::Bool));
      return finish(std::move(expression), semantics::SemanticType::builtin(
                                    semantics::BuiltinTypeKind::Bool));
    }
    expression->type = semantics::FunctionResultValueType::mvm(operand);
    return finish(std::move(expression), operand);
  }

  [[nodiscard]] std::unique_ptr<ReferencePreparedExpression>
  prepareConstruct(const SourceSyntaxNode &node) {
    if (state_.analysis().constructions() == nullptr)
      failPreparation(ReferenceUnsupportedReasonKind::UnsupportedControlForm,
                      "semantic analysis retained no construction resolution");
    const auto *construction =
        state_.analysis().constructions()->findConstruction(&node);
    if (construction == nullptr || !construction->valid ||
        construction->target == nullptr)
      failPreparation(ReferenceUnsupportedReasonKind::UnsupportedControlForm,
                      "construction resolution unavailable or invalid");
    const std::size_t structIndex =
        state_.structIndexOf(semantics::SemanticType::nominal(
            construction->target->instance));
    auto expression = std::make_unique<ReferencePreparedExpression>();
    expression->kind = ReferencePreparedExpression::Kind::Construct;
    expression->structIndex = structIndex;
    expression->type = semantics::FunctionResultValueType::mvm(
        semantics::SemanticType::nominal(
            construction->target->instance));
    const auto &structDescriptor = state_.structs_[structIndex];
    if (construction->clauses.size() != structDescriptor.fields.size())
      failPreparation(ReferenceUnsupportedReasonKind::UnsupportedControlForm,
                      "construction clause count contradicts the struct");
    for (std::size_t i = 0; i < construction->clauses.size(); ++i) {
      const auto &clause = construction->clauses[i];
      if (clause.field != structDescriptor.fields[i].field)
        failPreparation(ReferenceUnsupportedReasonKind::UnsupportedControlForm,
                        "construction field order contradicts the struct");
      auto field = prepareExpression(
          *node.children[clause.initializerIndex]);
      if (!field->type.has_value() ||
          field->type->kind != semantics::FunctionResultValueTypeKind::Mvm ||
          !field->type->mvmType.has_value() ||
          *field->type->mvmType != structDescriptor.fields[i].type)
        failPreparation(ReferenceUnsupportedReasonKind::UnsupportedControlForm,
                        "construction field type contradicts the struct");
      expression->constructFields.push_back(std::move(field));
    }
    return finish(std::move(expression), semantics::SemanticType::nominal(
                                  construction->target->instance));
  }

  [[nodiscard]] std::unique_ptr<ReferencePreparedExpression>
  prepareZeroClauseConstruction(const SourceSyntaxNode &node) {
    if (state_.analysis().constructions() == nullptr)
      failPreparation(ReferenceUnsupportedReasonKind::UnsupportedControlForm,
                      "semantic analysis retained no construction resolution");
    const auto *construction =
        state_.analysis().constructions()->findConstruction(&node);
    if (construction == nullptr || !construction->valid ||
        construction->target == nullptr)
      failPreparation(ReferenceUnsupportedReasonKind::UnsupportedControlForm,
                      "zero-clause construction resolution unavailable");
    const std::size_t structIndex =
        state_.structIndexOf(semantics::SemanticType::nominal(
            construction->target->instance));
    auto expression = std::make_unique<ReferencePreparedExpression>();
    expression->kind = ReferencePreparedExpression::Kind::Construct;
    expression->structIndex = structIndex;
    expression->type = semantics::FunctionResultValueType::mvm(
        semantics::SemanticType::nominal(
            construction->target->instance));
    return finish(std::move(expression), semantics::SemanticType::nominal(
                                  construction->target->instance));
  }

  // Host-bound external call preparation (pre-publish 0.0.1). The contract
  // authority is the ANALYSIS-LINEAGE retained canonical declaration (N1.5.1
  // second pass): the binding supplied only the validated implementation
  // adapter, never the semantics. Argument count/types are verified against
  // that retained contract, ownership transfer to host callables is rejected
  // in v0, and only the executable Unit shapes are accepted.
  [[nodiscard]] std::unique_ptr<ReferencePreparedExpression>
  prepareHostCall(const SourceSyntaxNode &node, ExternalCallableId identity) {
    const auto *binding = state_.findHostCallable(identity);
    if (binding == nullptr)
      failPreparation(ReferenceUnsupportedReasonKind::ExternalBindingUnavailable,
                      "external callable: no validated runtime binding");
    const auto *retained = state_.findRetainedExternalDeclaration(identity);
    if (retained == nullptr)
      failPreparation(ReferenceUnsupportedReasonKind::ExternalBindingUnavailable,
                      "external callable: no analysis-lineage canonical "
                      "contract");
    const auto &contract = retained->contract;
    if (node.children.size() != contract.parameterTypes().size())
      failPreparation(ReferenceUnsupportedReasonKind::UnsupportedControlForm,
                      "argument count contradicts the canonical contract");
    auto expression = std::make_unique<ReferencePreparedExpression>();
    expression->kind = ReferencePreparedExpression::Kind::Call;
    expression->externalCallee = identity;
    for (std::size_t i = 0; i < node.children.size(); ++i) {
      auto argument = prepareExpression(*node.children[i]);
      const auto parameterType = contract.parameterTypes()[i];
      if (!argument->type.has_value() ||
          parameterType.kind != semantics::FunctionResultValueTypeKind::Mvm ||
          !parameterType.mvmType.has_value() ||
          *argument->type != parameterType)
        failPreparation(ReferenceUnsupportedReasonKind::UnsupportedControlForm,
                        "argument type contradicts the canonical contract");
      if (contract.parameters()[i].boundaryOwnership ==
          semantics::BoundaryOwnership::OwnershipTransferred)
        failPreparation(
            ReferenceUnsupportedReasonKind::UnsupportedRuntimeOwnershipForm,
            "host runtime callables do not transfer ownership in v0");
      expression->callArguments.push_back(
          {std::move(argument), semantics::BoundaryOwnership::CallerRetains});
    }
    const auto resultType = contract.ordinaryResultType();
    if (!resultType.has_value())
      failPreparation(ReferenceUnsupportedReasonKind::UnsupportedControlForm,
                      "host callable has no normal result");
    if (resultType->kind != semantics::FunctionResultValueTypeKind::Unit)
      failPreparation(ReferenceUnsupportedReasonKind::UnsupportedRuntimeType,
                      "only Unit-returning host callables are executable in v0");
    expression->type = *resultType;
    if (contract.hasNontrivialResultContract())
      expression->resultAlternatives.assign(
          contract.resultAlternatives().begin(),
          contract.resultAlternatives().end());
    return expression;
  }

  [[nodiscard]] std::unique_ptr<ReferencePreparedExpression>
  prepareCall(const SourceSyntaxNode &node) {
    // The frozen S() zero-clause classification is consumed here, never
    // re-derived: a Call-shaped node classified as zero-field
    // construction must NOT run ordinary call preparation.
    if (state_.analysis().constructions() != nullptr) {
      const auto classification =
          state_.analysis().constructions()->classifyCallLike(node);
      if (classification ==
          SourceCallLikeClassification::ZeroFieldConstruction)
        return prepareZeroClauseConstruction(node);
      if (classification == SourceCallLikeClassification::Ambiguous)
        failPreparation(ReferenceUnsupportedReasonKind::UnsupportedControlForm,
                        "ambiguous zero-clause call/construction head");
    }

    const auto *edge = callEdgeFor(node.span);
    if (edge == nullptr) {
      // N1.4 exact-sqrt construction intrinsic: the ONE shared
      // predicate (mirroring both analysis lanes). A user-declared
      // function named sqrt always carries applied-call evidence, so it
      // never reaches this branch — the host-callable shadowing law is
      // preserved. Invalid shapes cannot arrive from Valid analysis;
      // they fail closed defensively.
      const auto intrinsic = classifyExactSqrtCall(node);
      if (intrinsic.kind ==
          ExactSqrtCallClassification::Kind::Constructible) {
#if defined(DUALJ_EXACT_ALGEBRAIC_BACKEND)
        auto expression = std::make_unique<ReferencePreparedExpression>();
        expression->kind = ReferencePreparedExpression::Kind::ExactSqrt;
        expression->exactSqrtRadicand = intrinsic.radicand;
        expression->type =
            semantics::FunctionResultValueType::mvm(intrinsic.resultClass);
        return finish(std::move(expression), intrinsic.resultClass);
#else
        failPreparation(
            ReferenceUnsupportedReasonKind::UnsupportedRuntimeType,
            "exact sqrt construction requires the optional exact "
            "algebraic backend");
#endif
      }
      if (intrinsic.kind ==
          ExactSqrtCallClassification::Kind::InvalidArgument)
        failPreparation(ReferenceUnsupportedReasonKind::UnsupportedControlForm,
                        "exact sqrt construction requires one nonnegative "
                        "Int64 literal argument");
      // N2 Gate B output intrinsics: print/println. The analysis lanes
      // already proved the shape (one printable argument); preparation
      // projects it into a Print expression and gates the runtime
      // capabilities honestly: the program-output capability must exist,
      // and exact-value output requires the exact algebraic backend
      // (backend OFF: Valid source, NotExecutable — the firewall).
      const auto outputShape = classifyOutputCall(node, std::nullopt);
      if (outputShape.kind != OutputCallClassification::Kind::NotOutput) {
        if (outputShape.kind ==
            OutputCallClassification::Kind::InvalidArity)
          failPreparation(ReferenceUnsupportedReasonKind::UnsupportedControlForm,
                          "print/println require exactly one argument");
        if (state_.programOutput() == nullptr)
          failPreparation(
              ReferenceUnsupportedReasonKind::ExternalBindingUnavailable,
              "print/println require the program-output capability");
        auto argument = prepareExpression(*node.children.front());
        if (!argument->type.has_value() ||
            argument->type->kind !=
                semantics::FunctionResultValueTypeKind::Mvm ||
            !argument->type->mvmType.has_value() ||
            !isPrintableV0(*argument->type->mvmType))
          failPreparation(ReferenceUnsupportedReasonKind::UnsupportedRuntimeType,
                          "print/println argument type is not printable in "
                          "v0");
        // Print observes; it never consumes. CallerRetains mirrors the
        // analysis lanes: a binding argument stays valid after printing.
        auto expression = std::make_unique<ReferencePreparedExpression>();
        expression->kind = ReferencePreparedExpression::Kind::Print;
        expression->printAppendsNewline = outputShape.newline;
        expression->type = semantics::FunctionResultValueType::unit();
        expression->callArguments.push_back(
            {std::move(argument), semantics::BoundaryOwnership::CallerRetains});
        return expression;
      }
      // Approximation Gate: approx.float32 / approx.float64. The
      // analysis lanes already proved the shape (one exact-domain
      // argument); preparation projects it into an Approx expression.
      // Int64 arguments need no backend (DualJ-owned integer
      // conversion); Rational/Irrational arguments are gated by their
      // own preparation (OFF: UnsupportedRuntimeType — the firewall).
      const auto approx = classifyApproxCall(node, std::nullopt);
      if (approx.kind != ApproxCallClassification::Kind::NotApprox) {
        if (approx.kind == ApproxCallClassification::Kind::InvalidArity)
          failPreparation(ReferenceUnsupportedReasonKind::UnsupportedControlForm,
                          "approx.float32/approx.float64 require exactly one "
                          "argument");
        auto argument = prepareExpression(*node.children.front());
        if (!argument->type.has_value() ||
            argument->type->kind !=
                semantics::FunctionResultValueTypeKind::Mvm ||
            !argument->type->mvmType.has_value() ||
            !isApproximableExactV0(*argument->type->mvmType))
          failPreparation(ReferenceUnsupportedReasonKind::UnsupportedRuntimeType,
                          "approx.* argument type is not in the exact "
                          "source domain");
        // Approximation observes; it never consumes. CallerRetains
        // mirrors the analysis lanes.
        auto expression = std::make_unique<ReferencePreparedExpression>();
        expression->kind = ReferencePreparedExpression::Kind::Approx;
        expression->type =
            semantics::FunctionResultValueType::mvm(approx.target);
        expression->callArguments.push_back(
            {std::move(argument), semantics::BoundaryOwnership::CallerRetains});
        return finish(std::move(expression), approx.target);
      }
      failPreparation(ReferenceUnsupportedReasonKind::UnsupportedControlForm,
                      "applied-call evidence missing for this call site");
    }
    if (edge->callee.kind() == ResolvedCallableKind::External)
      return prepareHostCall(node,
                             ExternalCallableId{edge->callee.value()});
    const CallableSymbolId callee{edge->callee.value()};
    const auto *calleeRecord = state_.analysis().findFormationRecord(callee);
    if (calleeRecord == nullptr || !calleeRecord->contract.has_value())
      failPreparation(ReferenceUnsupportedReasonKind::UnsupportedControlForm,
                      "callee has no complete canonical contract");
    const auto &contract = *calleeRecord->contract;
    if (node.children.size() != contract.parameters().size())
      failPreparation(ReferenceUnsupportedReasonKind::UnsupportedControlForm,
                      "argument count contradicts the canonical contract");

    auto expression = std::make_unique<ReferencePreparedExpression>();
    expression->kind = ReferencePreparedExpression::Kind::Call;
    expression->callee = callee;
    for (std::size_t i = 0; i < node.children.size(); ++i) {
      auto argument = prepareExpression(*node.children[i]);
      const auto parameterType = contract.parameterTypes()[i];
      if (!argument->type.has_value() ||
          parameterType.kind != semantics::FunctionResultValueTypeKind::Mvm ||
          !parameterType.mvmType.has_value() ||
          *argument->type != parameterType)
        failPreparation(ReferenceUnsupportedReasonKind::UnsupportedControlForm,
                        "argument type contradicts the canonical contract");
      expression->callArguments.push_back(
          {std::move(argument), contract.parameters()[i].boundaryOwnership});
    }

    if (contract.hasNontrivialResultContract()) {
      expression->resultAlternatives.assign(
          contract.resultAlternatives().begin(),
          contract.resultAlternatives().end());
      expression->type.reset();
      expression->resultTransfer.reset();
      expression->sameValueParameter.reset();
      return expression;
    }

    const auto resultType = contract.ordinaryResultType();
    if (!resultType.has_value())
      failPreparation(ReferenceUnsupportedReasonKind::UnsupportedControlForm,
                      "call to a diverging callable in value position");
    expression->type = *resultType;
    if (resultType->kind == semantics::FunctionResultValueTypeKind::Unit) {
      if (contract.result().ownership ==
          semantics::ResultOwnership::Borrowed)
        failPreparation(
            ReferenceUnsupportedReasonKind::UnsupportedRuntimeOwnershipForm,
            "borrowed call result is not runtime-supported");
      return expression;
    }
    if (contract.result().ownership == semantics::ResultOwnership::Borrowed)
      failPreparation(
          ReferenceUnsupportedReasonKind::UnsupportedRuntimeOwnershipForm,
          "borrowed call result is not runtime-supported");
    const auto transfer = contract.ordinaryResultTransfer();
    if (!transfer.has_value())
      failPreparation(
          ReferenceUnsupportedReasonKind::UnsupportedRuntimeOwnershipForm,
          "owned material call result without a transfer mode");
    switch (contract.result().relation.kind()) {
    case semantics::ResultRelation::Kind::SemanticallyIndependent:
      if (*transfer != semantics::FunctionResultTransferMode::Copy)
        failPreparation(
            ReferenceUnsupportedReasonKind::UnsupportedRuntimeOwnershipForm,
            "independent call result requires Copy transfer");
      break;
    case semantics::ResultRelation::Kind::SameValueInstanceAsParameter: {
      if (*transfer != semantics::FunctionResultTransferMode::Move)
        failPreparation(
            ReferenceUnsupportedReasonKind::UnsupportedRuntimeOwnershipForm,
            "SAME-V call result requires Move transfer");
      const auto parameter = contract.result().relation.parameterIndex();
      if (!parameter.has_value() ||
          parameter->value() >= expression->callArguments.size())
        failPreparation(
            ReferenceUnsupportedReasonKind::UnsupportedRuntimeOwnershipForm,
            "SAME-V call result references an invalid parameter");
      expression->sameValueParameter = parameter->value();
      break;
    }
    case semantics::ResultRelation::Kind::ViewOfParameter:
    case semantics::ResultRelation::Kind::Unspecified:
      failPreparation(
          ReferenceUnsupportedReasonKind::UnsupportedRuntimeOwnershipForm,
          "call result relation is not supported");
    }
    expression->resultTransfer = transfer;
    state_.requireSupportedRuntimeType(*resultType->mvmType);
    return finish(std::move(expression), *resultType->mvmType);
  }

  [[nodiscard]] std::unique_ptr<ReferencePreparedExpression>
  prepareFieldRead(const SourceSyntaxNode &node) {
    // Collect the frozen S2 chain OUTERMOST-first (the outermost
    // FieldAccess node carries the LAST field name), then reverse into
    // the authoritative outer-to-inner segment order consumed by
    // resolveSourceFieldPath.
    std::vector<const SourceSyntaxNode *> chain;
    const SourceSyntaxNode *cursor = &node;
    while (cursor->kind == SourceSyntaxKind::FieldAccess) {
      chain.push_back(cursor);
      cursor = cursor->children[0].get();
    }
    std::reverse(chain.begin(), chain.end());
    if (cursor->kind != SourceSyntaxKind::Identifier &&
        cursor->kind != SourceSyntaxKind::MathematicalVariable)
      failPreparation(ReferenceUnsupportedReasonKind::UnsupportedControlForm,
                      "field read base is not a binding read");

    auto base = prepareRead(*cursor);
    if (!base->type.has_value() || !base->type->mvmType.has_value())
      failPreparation(ReferenceUnsupportedReasonKind::UnsupportedControlForm,
                      "field base has no ordinary value type");
    const auto path = resolveSourceFieldPath(
        state_.typeContext(), *base->type->mvmType, chain);
    if (!path.has_value())
      failPreparation(ReferenceUnsupportedReasonKind::UnsupportedControlForm,
                      "field projection is unresolvable");
    const auto terminalType = path->terminalType;
    state_.requireSupportedRuntimeType(terminalType);
    const auto terminalSemantics = state_.supportedSemanticsOf(terminalType);
    if (!terminalSemantics.has_value())
      failPreparation(ReferenceUnsupportedReasonKind::UnsupportedRuntimeType,
                      "terminal field TypeSemantics unavailable");
    if (terminalSemantics->assignmentMode == semantics::AssignmentMode::Move)
      failPreparation(
          ReferenceUnsupportedReasonKind::UnsupportedRuntimeOwnershipForm,
          "MOVE-semantic terminal field: field MoveOut is not supported");

    auto expression = std::make_unique<ReferencePreparedExpression>();
    expression->kind = ReferencePreparedExpression::Kind::FieldRead;
    expression->fieldBase = std::move(base);
    for (const auto &segment : path->path.segments()) {
      const std::size_t structIndex = state_.structIndexOfField(segment);
      const auto *field =
          state_.structs_[structIndex].findField(segment);
      if (field == nullptr)
        failPreparation(ReferenceUnsupportedReasonKind::UnsupportedControlForm,
                        "field segment is not in its owner struct");
      expression->fieldSegments.push_back(field->slot);
    }
    expression->type = semantics::FunctionResultValueType::mvm(terminalType);
    return finish(std::move(expression), terminalType);
  }

  PreparationState &state_;
  const SourceCallableContractFormationRecord &record_;
  const SourceSyntaxNode &functionNode_;
  std::vector<DomainEntry> domain_;
  std::map<std::uint64_t, std::size_t> slotOfBinding_;
  std::vector<ReferencePreparedParameter> parameters_;
  std::vector<std::size_t> loopStack_;
};

} // namespace

// ---------------------------------------------------------------------
// Public preparation / capability authority surface
// ---------------------------------------------------------------------

const ReferencePreparedCallable *
ReferenceProgramPreparation::findCallable(CallableSymbolId symbol) const {
  const auto found = callableIndex_.find(symbol.value());
  if (found == callableIndex_.end())
    return nullptr;
  return &callables_[found->second];
}

const UnsupportedCallable *
ReferenceProgramPreparation::findUnsupported(CallableSymbolId symbol) const {
  const auto found = unsupportedIndex_.find(symbol.value());
  if (found == unsupportedIndex_.end())
    return nullptr;
  return &unsupported_[found->second];
}

const ReferenceHostCallableBinding *
ReferenceProgramPreparation::findHostCallable(
    ExternalCallableId identity) const {
  const auto found = hostCallableIndex_.find(identity.value());
  if (found == hostCallableIndex_.end())
    return nullptr;
  return &hostCallables_[found->second];
}

std::optional<std::string_view>
ReferenceProgramPreparation::rejectedHostCallableReason(
    ExternalCallableId identity) const {
  for (const auto &rejected : rejectedHostCallables_)
    if (rejected.identity == identity)
      return rejected.reason;
  return std::nullopt;
}

const ReferencePreparedStruct *
ReferenceProgramPreparation::findStruct(semantics::SemanticType type) const {
  const auto nominal = type.asNominal();
  if (!nominal.has_value())
    return nullptr;
  const auto found = structIndex_.find(
      {nominal->universe().value(), nominal->local()});
  if (found == structIndex_.end())
    return nullptr;
  return &structs_[found->second];
}

const ReferencePreparedStruct *
ReferenceProgramPreparation::findStruct(
    semantics::NominalTypeInstanceId instance) const {
  const auto found = structIndex_.find(
      {instance.universe().value(), instance.local()});
  if (found == structIndex_.end())
    return nullptr;
  return &structs_[found->second];
}

SourceExecutionAvailabilityAnswer
ReferenceEngineCapabilityAuthority::queryExecutionAvailability(
    ResolvedCallableIdentity callable) const {
  if (callable.kind() == ResolvedCallableKind::External) {
    const auto identity = ExternalCallableId{callable.value()};
    if (preparation_.findHostCallable(identity) != nullptr)
      return {SourceExecutionAvailability::Supported, {}};
    // Honest unavailability: distinguish "no binding was installed" from
    // "a binding was installed but is not a validated executable adapter".
    if (const auto rejected =
            preparation_.rejectedHostCallableReason(identity);
        rejected.has_value())
      return {SourceExecutionAvailability::Unavailable,
              "host binding is not an executable adapter: " +
                  std::string{*rejected}};
    return {SourceExecutionAvailability::Unavailable,
            "external runtime bindings are unavailable"};
  }
  const CallableSymbolId symbol{callable.value()};
  if (preparation_.findCallable(symbol) != nullptr)
    return {SourceExecutionAvailability::Supported, {}};
  if (const auto *unsupported = preparation_.findUnsupported(symbol))
    return {SourceExecutionAvailability::Unavailable,
            std::string{UnsupportedCallable::reasonName(unsupported->reason)} +
                ": " + unsupported->detail};
  return {SourceExecutionAvailability::Unavailable,
          "callable is unknown to the reference preparation"};
}

ReferenceProgramPreparation prepareReferenceProgram(
    const SourceProgramSemanticAnalysis &analysis,
    std::span<const ReferenceHostCallableBinding> hostCallables,
    RuntimeOutputSink *programOutput) {
  ReferenceProgramPreparation result;
  result.analysisInstanceId_ = analysis.instanceId();
  result.programOutput_ = programOutput;
  result.hostCallables_.assign(hostCallables.begin(), hostCallables.end());

  // N1.5.1 second pass: join implementations by ExternalCallableId and
  // expose only VALIDATED executable adapters.
  //
  // Retained-contract table from the analysis lineage. One external
  // identity must denote exactly one canonical semantic contract within
  // the domain: duplicate retained identities with EQUAL contracts are
  // interchangeable copies and accepted; with DIFFERING contracts the
  // identity is conflicted and every binding for it fails closed.
  std::map<std::uint64_t, const SourceCanonicalCallableDeclaration *>
      retainedById;
  std::set<std::uint64_t> conflictedIds;
  for (const auto &declaration : analysis.externalDeclarations()) {
    const auto [it, inserted] =
        retainedById.emplace(declaration.identity.value(), &declaration);
    if (!inserted && !(it->second->contract == declaration.contract))
      conflictedIds.insert(declaration.identity.value());
  }
  // Duplicate runtime bindings for one identity are a configuration
  // conflict: callback equality is undecidable, so every binding for a
  // duplicated identity fails closed.
  std::map<std::uint64_t, std::size_t> bindingCounts;
  for (const auto &binding : result.hostCallables_)
    ++bindingCounts[binding.declaration.identity.value()];
  for (std::size_t i = 0; i < result.hostCallables_.size(); ++i) {
    const auto &binding = result.hostCallables_[i];
    const std::uint64_t id = binding.declaration.identity.value();
    std::optional<std::string> rejection;
    if (bindingCounts[id] > 1) {
      rejection = "duplicate host bindings for one external identity";
    } else if (conflictedIds.count(id) != 0) {
      rejection = "conflicting analysis-lineage declarations for this "
                  "external identity";
    } else {
      const auto found = retainedById.find(id);
      rejection = validateHostBindingAdapter(
          binding, found == retainedById.end() ? nullptr : found->second);
    }
    if (rejection.has_value())
      result.rejectedHostCallables_.push_back(
          ReferenceRejectedHostBinding{binding.declaration.identity,
                                       std::move(*rejection)});
    else
      result.hostCallableIndex_.emplace(id, i);
  }

  PreparationState state{analysis, hostCallables, result.hostCallableIndex_,
                         programOutput};

  for (const auto &record : analysis.analysis().formation.records) {
    const auto *functionNode = state.functionNodeFor(record);
    UnsupportedCallable unsupported{record.symbol, record.name};
    if (functionNode == nullptr) {
      unsupported.reason = ReferenceUnsupportedReasonKind::UnsupportedControlForm;
      unsupported.detail = "no function syntax node for this callable";
      state.unsupported_.push_back(std::move(unsupported));
      state.unsupportedIndex_.emplace(record.symbol.value(),
                                      state.unsupported_.size() - 1);
      continue;
    }
    try {
      CallablePreparation preparation{state, record, *functionNode};
      auto prepared = preparation.run();
      const std::size_t index = state.callables_.size();
      state.callables_.push_back(std::move(prepared));
      state.callableIndex_.emplace(record.symbol.value(), index);
    } catch (const PreparationFailure &failure) {
      unsupported.reason = failure.reason;
      unsupported.detail = failure.detail;
      state.unsupported_.push_back(std::move(unsupported));
      state.unsupportedIndex_.emplace(record.symbol.value(),
                                      state.unsupported_.size() - 1);
    }
  }

  // prepareReferenceProgram is the closed construction authority of
  // ReferenceProgramPreparation: commit the projected tables directly.
  result.callables_ = std::move(state.callables_);
  result.unsupported_ = std::move(state.unsupported_);
  result.structs_ = std::move(state.structs_);
  result.callableIndex_ = std::move(state.callableIndex_);
  result.unsupportedIndex_ = std::move(state.unsupportedIndex_);
  result.structIndex_ = std::move(state.structIndex_);
  return result;
}

} // namespace dualj::runtime
