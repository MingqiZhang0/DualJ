// DualJ Struct Production Phase 3C — Field Read semantics tests.
//
// These tests attack the Phase 3C field-read substrate only: the pure
// classification (read authority gate, Copy vs Move realization) and
// the source adapter (authority derivation, frozen path validation,
// fail-closed terminal type semantics). No mutation, no replacement,
// no MoveOut of a field, no aggregate construction or ownership graph,
// no callable field plumbing, no escaping view, and no runtime layout
// exists anywhere in this file.

#include "DualJ/Semantics/FieldReadSemantics.h"
#include "DualJ/Semantics/PlaceAuthority.h"
#include "DualJ/Source/SourceFieldRead.h"
#include "DualJ/Source/SourcePlaceAuthority.h"
#include "DualJ/Source/SourceProgramTypeContext.h"

#include <iostream>
#include <memory>
#include <optional>
#include <source_location>
#include <string_view>
#include <type_traits>

using namespace dualj::semantics;
using namespace dualj::source;

// ---------------------------------------------------------------------
// Compile-time representation firewalls: the classification carries no
// MoveOut capability, no mutation/replacement execution, and no
// layout/offset/ABI/storage data. (Member absence is checked through
// dependent requires-expressions.)
// ---------------------------------------------------------------------
template <typename T>
concept HasMoveOutMember = requires(T value) { value.moveOut; };
template <typename T>
concept HasMutateMember = requires(T value) { value.mutate; };
template <typename T>
concept HasReplaceMember = requires(T value) { value.replace; };
template <typename T>
concept HasOffsetMember = requires(T value) { value.offset; };
template <typename T>
concept HasIndexMember = requires(T value) { value.index; };
template <typename T>
concept HasAddressMember = requires(T value) { value.address; };
template <typename T>
concept HasStorageMember = requires(T value) { value.storage; };

static_assert(!HasMoveOutMember<FieldReadSemantics>);
static_assert(!HasMutateMember<FieldReadSemantics>);
static_assert(!HasReplaceMember<FieldReadSemantics>);
static_assert(!HasOffsetMember<FieldReadSemantics>);
static_assert(!HasIndexMember<FieldReadSemantics>);
static_assert(!HasAddressMember<FieldReadSemantics>);
static_assert(!HasStorageMember<FieldReadSemantics>);
// Exactly the two frozen realizations exist; both are nameable.
static_assert(FieldReadRealization::OwnedCopyExtraction !=
              FieldReadRealization::BorrowedObservation);

namespace {

int assertionCount = 0;
int failureCount = 0;

[[nodiscard]] bool
expect(bool condition,
       std::source_location location =
           std::source_location::current()) {
  ++assertionCount;
  if (!condition) {
    ++failureCount;
    std::cerr << "failed phase3c assertion at " << location.line() << "\n";
  }
  return condition;
}

// Minimal formed schema: Copy structs (A, B, P), a nested-Copy struct
// (Outer), a Move struct (M), and a nested-Move struct (OuterM).
[[nodiscard]] std::unique_ptr<SourceProgramTypeContext> formedContext() {
  const auto parsed = parseDualJSource(R"duj(struct A
  x: Float64
  y: Int64
end

struct B
  x: Float64
end

struct Outer
  a: A
end

struct M
  v: VectorFloat64
end

struct P
  u: Float64
  v: Float64
end

struct OuterM
  m: M
end
)duj");
  auto context = std::make_unique<SourceProgramTypeContext>();
  context->formNominalTypes(parsed);
  return context;
}

[[nodiscard]] const SourceNominalTypeDescriptor*
decl(const SourceProgramTypeContext& context, std::string_view name) {
  return context.findNominalType(name);
}

[[nodiscard]] SourceBindingFlowFact
flowFact(BindingId binding, SemanticType type,
         SourceOwnershipFlowState ownership) {
  return SourceBindingFlowFact{
      DataflowBindingFact{binding, type, InitState::Initialized,
                          IdentityState::unknown()},
      SourceAbsentCauseSummary{},
      SourceSpan{},
      ownership,
      IdentityState::unknown(),
      CallCapabilityValidity::Valid};
}

// C3C-01: a Read-authorized local field read succeeds semantically.
bool localReadAuthorizedCopyField() {
  const auto context = formedContext();
  bool ok = expect(context->nominalFormationSucceeded());
  const auto* a = decl(*context, "A");
  ok &= expect(a != nullptr);

  const BindingId b{1};
  const SemanticType typeA = SemanticType::nominal(a->instance);
  const Place field = Place::bindingRoot(b).extended(a->fields[0].id);

  const auto result =
      deriveFieldReadSemantics(field,
                               flowFact(b, typeA,
                                        SourceOwnershipFlowState::Owned),
                               SourceLocalRootProvenance{}, *context);
  ok &= expect(result.has_value());
  ok &= expect(result->authority ==
               PlaceAuthority{true, true, true, false});
  ok &= expect(!result->authority.moveOut);
  ok &= expect(result->fieldType ==
               SemanticType::builtin(BuiltinTypeKind::Float64));
  ok &= expect(result->read.realization ==
               FieldReadRealization::OwnedCopyExtraction);
  ok &= expect(result->read.ownedExtractionAvailable());
  return ok;
}

// C3C-02: a caller-retained field read succeeds under both access
// ceilings; the authority ceiling differs, the read classification of
// the same Copy field does not.
bool callerRetainedReadField() {
  const auto context = formedContext();
  bool ok = expect(context->nominalFormationSucceeded());
  const auto* a = decl(*context, "A");
  ok &= expect(a != nullptr);

  const BindingId b{1};
  const SemanticType typeA = SemanticType::nominal(a->instance);
  const Place field = Place::bindingRoot(b).extended(a->fields[0].id);
  const auto facts = flowFact(b, typeA,
                              SourceOwnershipFlowState::Borrowed);

  const auto read = deriveFieldReadSemantics(
      field, facts,
      SourceRootProvenance{
          SourceCallerRetainedProvenance{AccessPermission::Read}},
      *context);
  ok &= expect(read.has_value());
  ok &= expect(read->authority ==
               PlaceAuthority{true, false, false, false});
  ok &= expect(read->read.realization ==
               FieldReadRealization::OwnedCopyExtraction);

  const auto mutate = deriveFieldReadSemantics(
      field, facts,
      SourceRootProvenance{
          SourceCallerRetainedProvenance{AccessPermission::Mutate}},
      *context);
  ok &= expect(mutate.has_value());
  ok &= expect(mutate->authority ==
               PlaceAuthority{true, true, true, false});
  return ok;
}

// C3C-03: a non-readable field rejects. No root role in the frozen
// table lacks Read, so the pure gate is attacked directly, plus the
// adapter with unresolved provenance.
bool nonReadableRejects() {
  const auto context = formedContext();
  bool ok = expect(context->nominalFormationSucceeded());
  const auto* a = decl(*context, "A");
  ok &= expect(a != nullptr);

  constexpr TypeSemantics copySemantics{AssignmentMode::Copy, false};

  // Pure gate: read == false fails closed.
  ok &= expect(!classifyFieldRead(PlaceAuthority{false, false, false,
                                                 false},
                                  copySemantics)
                    .has_value());
  ok &= expect(!classifyFieldRead(PlaceAuthority{false, true, true,
                                                 false},
                                  copySemantics)
                    .has_value());

  // Pure gate: a field authority with moveOut == true cannot arise
  // from the frozen projection; it is rejected as impossible.
  ok &= expect(!classifyFieldRead(PlaceAuthority{true, true, true,
                                                 true},
                                  copySemantics)
                    .has_value());

  // Adapter: unresolved (missing) provenance grants no field read.
  const BindingId b{1};
  const SemanticType typeA = SemanticType::nominal(a->instance);
  const Place field = Place::bindingRoot(b).extended(a->fields[0].id);
  ok &= expect(!deriveFieldReadSemantics(
                    field,
                    flowFact(b, typeA, SourceOwnershipFlowState::Owned),
                    SourceRootProvenance{}, *context)
                    .has_value());
  return ok;
}

// C3C-04: invalid FieldPaths reject: the empty path (a root read is
// not a field read) and a builtin continuation.
bool invalidPathRejects() {
  const auto context = formedContext();
  bool ok = expect(context->nominalFormationSucceeded());
  const auto* a = decl(*context, "A");
  ok &= expect(a != nullptr);

  const BindingId b{1};
  const SemanticType typeA = SemanticType::nominal(a->instance);
  const auto facts = flowFact(b, typeA, SourceOwnershipFlowState::Owned);

  // Empty path: root reads belong to the whole-binding kernels.
  ok &= expect(!deriveFieldReadSemantics(Place::bindingRoot(b), facts,
                                         SourceLocalRootProvenance{},
                                         *context)
                    .has_value());

  // Builtin continuation: A.x is Float64; a second segment fails.
  const FieldPath overProjected =
      FieldPath::of({a->fields[0].id, a->fields[1].id});
  ok &= expect(!deriveFieldReadSemantics(
                    Place{PlaceRoot::binding(b), overProjected}, facts,
                    SourceLocalRootProvenance{}, *context)
                    .has_value());
  return ok;
}

// C3C-05: a wrong-owner field rejects (B.x on a binding typed A).
bool wrongOwnerRejects() {
  const auto context = formedContext();
  bool ok = expect(context->nominalFormationSucceeded());
  const auto* a = decl(*context, "A");
  const auto* b = decl(*context, "B");
  ok &= expect(a != nullptr && b != nullptr);

  const BindingId binding{1};
  const SemanticType typeA = SemanticType::nominal(a->instance);
  ok &= expect(!deriveFieldReadSemantics(
                    Place::bindingRoot(binding).extended(b->fields[0].id),
                    flowFact(binding, typeA,
                             SourceOwnershipFlowState::Owned),
                    SourceLocalRootProvenance{}, *context)
                    .has_value());
  return ok;
}

// C3C-06: a bogus ordinal rejects.
bool bogusOrdinalRejects() {
  const auto context = formedContext();
  bool ok = expect(context->nominalFormationSucceeded());
  const auto* a = decl(*context, "A");
  ok &= expect(a != nullptr);

  const BindingId binding{1};
  const SemanticType typeA = SemanticType::nominal(a->instance);
  const FieldId bogus{a->declaration, FieldOrdinal{999}};
  ok &= expect(!deriveFieldReadSemantics(
                    Place::bindingRoot(binding).extended(bogus),
                    flowFact(binding, typeA,
                             SourceOwnershipFlowState::Owned),
                    SourceLocalRootProvenance{}, *context)
                    .has_value());
  return ok;
}

// C3C-07: a nested field read works through the semantic path,
// including a nominal-typed intermediate segment and a nominal
// terminal (Outer.a is Copy because every field of A is Copy).
bool nestedFieldRead() {
  const auto context = formedContext();
  bool ok = expect(context->nominalFormationSucceeded());
  const auto* outer = decl(*context, "Outer");
  const auto* a = decl(*context, "A");
  ok &= expect(outer != nullptr && a != nullptr);

  const BindingId b{1};
  const SemanticType typeOuter = SemanticType::nominal(outer->instance);
  const auto facts =
      flowFact(b, typeOuter, SourceOwnershipFlowState::Owned);

  const Place nested = Place::bindingRoot(b)
                           .extended(outer->fields[0].id)
                           .extended(a->fields[0].id);
  const auto deep = deriveFieldReadSemantics(
      nested, facts, SourceLocalRootProvenance{}, *context);
  ok &= expect(deep.has_value());
  ok &= expect(deep->authority ==
               PlaceAuthority{true, true, true, false});
  ok &= expect(deep->fieldType ==
               SemanticType::builtin(BuiltinTypeKind::Float64));
  ok &= expect(deep->read.realization ==
               FieldReadRealization::OwnedCopyExtraction);

  // Nominal terminal: reading the whole sub-aggregate field Outer.a.
  const Place subAggregate =
      Place::bindingRoot(b).extended(outer->fields[0].id);
  const auto shallow = deriveFieldReadSemantics(
      subAggregate, facts, SourceLocalRootProvenance{}, *context);
  ok &= expect(shallow.has_value());
  ok &= expect(shallow->fieldType == SemanticType::nominal(a->instance));
  ok &= expect(shallow->read.realization ==
               FieldReadRealization::OwnedCopyExtraction);
  return ok;
}

// C3C-08: a field read never gives MoveOut — across every successful
// classification the authority has moveOut == false, and the result
// type has no MoveOut form at all (compile-time checks above).
bool fieldReadNeverMovesOut() {
  const auto context = formedContext();
  bool ok = expect(context->nominalFormationSucceeded());
  const auto* a = decl(*context, "A");
  const auto* m = decl(*context, "M");
  ok &= expect(a != nullptr && m != nullptr);

  const BindingId b{1};
  const Place copyField =
      Place::bindingRoot(b).extended(a->fields[0].id);
  const auto copyResult = deriveFieldReadSemantics(
      copyField,
      flowFact(b, SemanticType::nominal(a->instance),
               SourceOwnershipFlowState::Owned),
      SourceLocalRootProvenance{}, *context);
  ok &= expect(copyResult.has_value());
  ok &= expect(!copyResult->authority.moveOut);

  // Even a local-owned Move-typed aggregate's field: no MoveOut.
  const Place moveField =
      Place::bindingRoot(b).extended(m->fields[0].id);
  const auto moveResult = deriveFieldReadSemantics(
      moveField,
      flowFact(b, SemanticType::nominal(m->instance),
               SourceOwnershipFlowState::Owned),
      SourceLocalRootProvenance{}, *context);
  ok &= expect(moveResult.has_value());
  ok &= expect(!moveResult->authority.moveOut);
  ok &= expect(!moveResult->read.ownedExtractionAvailable());
  return ok;
}

// C3C-09: a Move-semantic terminal field cannot be turned into owned
// extraction merely by Read — builtin Move terminal and nominal Move
// terminal alike.
bool moveTerminalFieldNoOwnedExtraction() {
  const auto context = formedContext();
  bool ok = expect(context->nominalFormationSucceeded());
  const auto* m = decl(*context, "M");
  const auto* outerM = decl(*context, "OuterM");
  ok &= expect(m != nullptr && outerM != nullptr);

  const BindingId b{1};

  // Builtin Move terminal (VectorFloat64).
  const Place builtinMove =
      Place::bindingRoot(b).extended(m->fields[0].id);
  const auto builtinResult = deriveFieldReadSemantics(
      builtinMove,
      flowFact(b, SemanticType::nominal(m->instance),
               SourceOwnershipFlowState::Owned),
      SourceLocalRootProvenance{}, *context);
  ok &= expect(builtinResult.has_value());
  ok &= expect(builtinResult->read.realization ==
               FieldReadRealization::BorrowedObservation);
  ok &= expect(!builtinResult->read.ownedExtractionAvailable());
  ok &= expect(builtinResult->read.fieldType.assignmentMode ==
               AssignmentMode::Move);

  // Nominal Move terminal (M is Move because v is Move).
  const Place nominalMove =
      Place::bindingRoot(b).extended(outerM->fields[0].id);
  const auto nominalResult = deriveFieldReadSemantics(
      nominalMove,
      flowFact(b, SemanticType::nominal(outerM->instance),
               SourceOwnershipFlowState::Owned),
      SourceLocalRootProvenance{}, *context);
  ok &= expect(nominalResult.has_value());
  ok &= expect(nominalResult->fieldType ==
               SemanticType::nominal(m->instance));
  ok &= expect(nominalResult->read.realization ==
               FieldReadRealization::BorrowedObservation);
  ok &= expect(!nominalResult->read.ownedExtractionAvailable());
  return ok;
}

// C3C-10: Copy field behavior follows existing Copy semantics exactly:
// the classified field TypeSemantics are exactly what the existing
// Copy kernel consumes (intrinsic builtin semantics), and the
// realization is the fresh-ValueInstance Copy form.
bool copyFieldFollowsCopySemantics() {
  const auto context = formedContext();
  bool ok = expect(context->nominalFormationSucceeded());
  const auto* a = decl(*context, "A");
  ok &= expect(a != nullptr);

  const BindingId b{1};
  const SemanticType typeA = SemanticType::nominal(a->instance);
  const auto facts = flowFact(b, typeA, SourceOwnershipFlowState::Owned);

  for (std::size_t i = 0; i < a->fields.size(); ++i) {
    const Place field = Place::bindingRoot(b).extended(a->fields[i].id);
    const auto result = deriveFieldReadSemantics(
        field, facts, SourceLocalRootProvenance{}, *context);
    ok &= expect(result.has_value());
    ok &= expect(result->read.realization ==
                 FieldReadRealization::OwnedCopyExtraction);
    // Exactly the intrinsic semantics of the field's builtin type —
    // the same table the Copy kernel consults.
    const auto intrinsic = intrinsicTypeSemantics(result->fieldType);
    ok &= expect(intrinsic.has_value());
    ok &= expect(result->read.fieldType == *intrinsic);
    ok &= expect(result->read.fieldType.assignmentMode ==
                 AssignmentMode::Copy);
  }
  return ok;
}

// C3C-11: no physical layout dependency. Two fields of the same type
// at different declaration positions classify identically; only the
// FieldId validation distinguishes them.
bool noLayoutDependency() {
  const auto context = formedContext();
  bool ok = expect(context->nominalFormationSucceeded());
  const auto* p = decl(*context, "P");
  ok &= expect(p != nullptr);

  const BindingId b{1};
  const SemanticType typeP = SemanticType::nominal(p->instance);
  const auto facts = flowFact(b, typeP, SourceOwnershipFlowState::Owned);

  const auto first = deriveFieldReadSemantics(
      Place::bindingRoot(b).extended(p->fields[0].id), facts,
      SourceLocalRootProvenance{}, *context);
  const auto second = deriveFieldReadSemantics(
      Place::bindingRoot(b).extended(p->fields[1].id), facts,
      SourceLocalRootProvenance{}, *context);
  ok &= expect(first.has_value() && second.has_value());
  // Identical classification: declaration position contributes nothing
  // beyond FieldId validation.
  ok &= expect(*first == *second);
  ok &= expect(first->fieldType == second->fieldType);
  return ok;
}

// C3C-12: no field mutation/replacement execution leaked into the
// substrate: Mutate authority changes the authority ceiling but never
// the read classification of the same field.
bool noMutationLeak() {
  const auto context = formedContext();
  bool ok = expect(context->nominalFormationSucceeded());
  const auto* a = decl(*context, "A");
  ok &= expect(a != nullptr);

  const BindingId b{1};
  const SemanticType typeA = SemanticType::nominal(a->instance);
  const Place field = Place::bindingRoot(b).extended(a->fields[0].id);
  const auto facts = flowFact(b, typeA,
                              SourceOwnershipFlowState::Borrowed);

  const auto readOnly = deriveFieldReadSemantics(
      field, facts,
      SourceRootProvenance{
          SourceCallerRetainedProvenance{AccessPermission::Read}},
      *context);
  const auto mutate = deriveFieldReadSemantics(
      field, facts,
      SourceRootProvenance{
          SourceCallerRetainedProvenance{AccessPermission::Mutate}},
      *context);
  ok &= expect(readOnly.has_value() && mutate.has_value());
  // The read classifications are identical; only the authority
  // ceilings differ.
  ok &= expect(readOnly->read == mutate->read);
  ok &= expect(readOnly->fieldType == mutate->fieldType);
  ok &= expect(readOnly->authority != mutate->authority);
  return ok;
}

} // namespace

int main() {
  bool ok = true;
  ok &= localReadAuthorizedCopyField();
  ok &= callerRetainedReadField();
  ok &= nonReadableRejects();
  ok &= invalidPathRejects();
  ok &= wrongOwnerRejects();
  ok &= bogusOrdinalRejects();
  ok &= nestedFieldRead();
  ok &= fieldReadNeverMovesOut();
  ok &= moveTerminalFieldNoOwnedExtraction();
  ok &= copyFieldFollowsCopySemantics();
  ok &= noLayoutDependency();
  ok &= noMutationLeak();

  if (!ok || failureCount != 0) {
    std::cerr << "PHASE3C_FIELD_READ_FAIL assertions=" << assertionCount
              << " failures=" << failureCount << "\n";
    return 1;
  }

  std::cout << "PHASE3C_FIELD_READ_PASS assertions=" << assertionCount
            << "\n";
  return 0;
}
