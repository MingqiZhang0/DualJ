// DualJ Struct Production Phase 4 — Aggregate ownership tests.
//
// These tests attack the v0 aggregate ValueInstance graph only:
// formation, whole Copy (fresh identities, recursively), whole Move
// (same identities, carrier transfer only), the cleanup hierarchy
// (discharge exactly once), and the representation firewalls. No
// construction/staging, no field replacement execution, no partial
// move, no escaping field view, no callable plumbing, no layout
// anywhere in this file.

#include "DualJ/Semantics/AggregateValueSemantics.h"
#include "DualJ/Semantics/SemanticState.h"
#include "DualJ/Semantics/SemanticTypes.h"
#include "DualJ/Semantics/TypeUniverse.h"

#include <array>
#include <cstdint>
#include <iostream>
#include <optional>
#include <source_location>
#include <vector>

using namespace dualj::semantics;

// ---------------------------------------------------------------------
// Compile-time representation firewalls: no layout/offset/ABI/storage
// data, and no partial-move state (no availability / moved-child flags)
// anywhere in the aggregate graph or its obligations.
// ---------------------------------------------------------------------
template <typename T>
concept HasOffsetMember = requires(T value) { value.offset; };
template <typename T>
concept HasIndexMember = requires(T value) { value.index; };
template <typename T>
concept HasAddressMember = requires(T value) { value.address; };
template <typename T>
concept HasStorageMember = requires(T value) { value.storage; };
template <typename T>
concept HasAvailableMember = requires(T value) { value.available; };
template <typename T>
concept HasMovedMember = requires(T value) { value.moved; };
template <typename T>
concept HasMovedOutMember = requires(T value) { value.movedOut; };

static_assert(!HasOffsetMember<AggregateValueRecord>);
static_assert(!HasIndexMember<AggregateValueRecord>);
static_assert(!HasAddressMember<AggregateValueRecord>);
static_assert(!HasStorageMember<AggregateValueRecord>);
static_assert(!HasStorageMember<AggregateChildValue>);
static_assert(!HasOffsetMember<AggregateChildValue>);
static_assert(!HasIndexMember<AggregateChildValue>);
static_assert(!HasAvailableMember<AggregateChildValue>);
static_assert(!HasMovedMember<AggregateChildValue>);
static_assert(!HasMovedOutMember<AggregateChildValue>);
static_assert(!HasStorageMember<AggregateChildCleanupObligation>);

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
    std::cerr << "failed phase4 assertion at " << location.line() << "\n";
  }
  return condition;
}

// Universe fixture: E (empty), S (two Copy scalars), M (one Move
// field), N (nested Copy: S + scalar), NM (nested Move: M).
struct Fixture {
  TypeUniverse universe;
  TypeDeclarationId declE = universe.declareNominalType();
  TypeDeclarationId declS = universe.declareNominalType();
  TypeDeclarationId declM = universe.declareNominalType();
  TypeDeclarationId declN = universe.declareNominalType();
  TypeDeclarationId declNM = universe.declareNominalType();
  TypeDeclarationId declDeep = universe.declareNominalType();

  SemanticType typeE =
      SemanticType::nominal(*universe.canonicalInstance(declE));
  SemanticType typeS =
      SemanticType::nominal(*universe.canonicalInstance(declS));
  SemanticType typeM =
      SemanticType::nominal(*universe.canonicalInstance(declM));
  SemanticType typeN =
      SemanticType::nominal(*universe.canonicalInstance(declN));
  SemanticType typeNM =
      SemanticType::nominal(*universe.canonicalInstance(declNM));
  SemanticType typeDeep =
      SemanticType::nominal(*universe.canonicalInstance(declDeep));

  TypeSemantics semE =
      *universe.finalizeNominalType(*typeE.asNominal(), {});
  TypeSemantics semS = *universe.finalizeNominalType(
      *typeS.asNominal(),
      std::array{SemanticType::builtin(BuiltinTypeKind::Float64),
                 SemanticType::builtin(BuiltinTypeKind::Int64)});
  TypeSemantics semM = *universe.finalizeNominalType(
      *typeM.asNominal(),
      std::array{SemanticType::builtin(BuiltinTypeKind::VectorFloat64)});
  TypeSemantics semN = *universe.finalizeNominalType(
      *typeN.asNominal(),
      std::array{typeS, SemanticType::builtin(BuiltinTypeKind::Float64)});
  TypeSemantics semNM =
      *universe.finalizeNominalType(*typeNM.asNominal(),
                                    std::array{typeM});
  TypeSemantics semDeep =
      *universe.finalizeNominalType(*typeDeep.asNominal(),
                                    std::array{typeN});

  [[nodiscard]] std::vector<AggregateFieldSchema> schemaS() const {
    return {{FieldId{declS, FieldOrdinal{0}},
             SemanticType::builtin(BuiltinTypeKind::Float64),
             builtinTypeSemantics(BuiltinTypeKind::Float64)},
            {FieldId{declS, FieldOrdinal{1}},
             SemanticType::builtin(BuiltinTypeKind::Int64),
             builtinTypeSemantics(BuiltinTypeKind::Int64)}};
  }

  [[nodiscard]] std::vector<AggregateFieldSchema> schemaM() const {
    return {{FieldId{declM, FieldOrdinal{0}},
             SemanticType::builtin(BuiltinTypeKind::VectorFloat64),
             builtinTypeSemantics(BuiltinTypeKind::VectorFloat64)}};
  }

  [[nodiscard]] std::vector<AggregateFieldSchema> schemaN() const {
    return {{FieldId{declN, FieldOrdinal{0}}, typeS, semS},
            {FieldId{declN, FieldOrdinal{1}},
             SemanticType::builtin(BuiltinTypeKind::Float64),
             builtinTypeSemantics(BuiltinTypeKind::Float64)}};
  }

  [[nodiscard]] std::vector<AggregateFieldSchema> schemaNM() const {
    return {{FieldId{declNM, FieldOrdinal{0}}, typeM, semM}};
  }

  [[nodiscard]] std::vector<AggregateFieldSchema> schemaDeep() const {
    return {{FieldId{declDeep, FieldOrdinal{0}}, typeN, semN}};
  }

  // The authoritative TypeSemantics resolver for L0 kernels: the
  // universe's own unified query, never a detached value.
  [[nodiscard]] auto semanticsOf() const {
    return [this](SemanticType type) {
      return universe.typeSemantics(type);
    };
  }
};

struct Mint {
  std::uint64_t next;
  ValueInstanceId operator()() { return ValueInstanceId{next++}; }
};

// P4-01: empty nominal: distinct semantic value, zero children, Copy,
// no cleanup.
bool emptyNominal() {
  Fixture f;
  bool ok = expect(f.semE == TypeSemantics{AssignmentMode::Copy, false});

  const std::array<AggregateFieldSchema, 0> schema{};
  const auto first = detail::formAggregateValue(schema, f.typeE,
                                        ValueInstanceId{1}, {});
  if (!expect(first.has_value()))
    return false;
  ok &= expect(first->record.value == ValueInstanceId{1});
  ok &= expect(first->record.type == f.typeE);
  ok &= expect(first->record.children.empty());
  ok &= expect(first->record.type.asNominal().has_value());
  ok &= expect(first->childObligations.empty());

  const auto second = detail::formAggregateValue(schema, f.typeE,
                                         ValueInstanceId{2}, {});
  if (!expect(second.has_value()))
    return false;
  ok &= expect(second->record.value != first->record.value);
  return ok;
}

// P4-02: simple Copy struct: parent + children formed correctly.
bool simpleCopyStructFormation() {
  Fixture f;
  const auto schema = f.schemaS();
  const std::array children{ValueInstanceId{11}, ValueInstanceId{12}};
  const auto formed = detail::formAggregateValue(schema, f.typeS,
                                         ValueInstanceId{10}, children);
  if (!expect(formed.has_value()))
    return false;
  bool ok = true;
  ok &= expect(formed->record.children.size() == 2);
  ok &= expect(formed->record.children[0].field ==
               FieldId{f.declS, FieldOrdinal{0}});
  ok &= expect(formed->record.children[0].value == ValueInstanceId{11});
  ok &= expect(formed->record.children[1].value == ValueInstanceId{12});
  ok &= expect(formed->record.children[0].type ==
               SemanticType::builtin(BuiltinTypeKind::Float64));
  // Copy scalar fields require no cleanup: no child obligations.
  ok &= expect(formed->childObligations.empty());
  return ok;
}

// P4-03 + P4-04: whole Copy mints a fresh parent and fresh child
// identities; the source aggregate remains valid and untouched.
bool wholeCopyFreshIdentities() {
  Fixture f;
  const auto schema = f.schemaS();
  const std::array children{ValueInstanceId{11}, ValueInstanceId{12}};
  const auto formed = detail::formAggregateValue(schema, f.typeS,
                                         ValueInstanceId{10}, children);
  if (!expect(formed.has_value()))
    return false;
  bool ok = true;

  const std::array registry{formed->record};
  const std::array values{
      ValueRecord{ValueInstanceId{10}, f.typeS, std::nullopt},
      ValueRecord{ValueInstanceId{11},
                  SemanticType::builtin(BuiltinTypeKind::Float64),
                  std::nullopt},
      ValueRecord{ValueInstanceId{12},
                  SemanticType::builtin(BuiltinTypeKind::Int64),
                  std::nullopt}};
  Mint mint{21};
  const auto copy = detail::copyAggregateValue(
      values, registry, f.semanticsOf(), ValueInstanceId{10},
      ValueInstanceId{20}, mint);
  if (!expect(copy.has_value()))
    return false;
  ok &= expect(copy->records.size() == 1);
  const auto& copyRecord = copy->records.front();
  ok &= expect(copyRecord.value == ValueInstanceId{20});
  ok &= expect(copyRecord.type == f.typeS);
  ok &= expect(copyRecord.children.size() == 2);
  ok &= expect(copyRecord.children[0].value != ValueInstanceId{11});
  ok &= expect(copyRecord.children[1].value != ValueInstanceId{12});
  ok &= expect(copyRecord.children[0].value !=
               copyRecord.children[1].value);
  ok &= expect(copyRecord.children[0].field ==
               formed->record.children[0].field);
  ok &= expect(copy->childObligations.empty());

  // D13 (L0): one ValueRecord delta per fresh identity, with the
  // authoritative copied types and no storage.
  ok &= expect(copy->createdValues.size() == 3);
  ok &= expect(copy->createdValues[0] ==
               ValueRecord{ValueInstanceId{20}, f.typeS, std::nullopt});
  ok &= expect(copy->createdValues[1].type ==
               SemanticType::builtin(BuiltinTypeKind::Float64));
  ok &= expect(copy->createdValues[2].type ==
               SemanticType::builtin(BuiltinTypeKind::Int64));

  // P4-04: the source graph is untouched and still resolves.
  ok &= expect(findAggregateChild(registry, ValueInstanceId{10},
                                  FieldId{f.declS, FieldOrdinal{0}}) ==
               ValueInstanceId{11});
  ok &= expect(copyRecord.value != formed->record.value);
  return ok;
}

// P4-05: a struct containing a Move field is Move; whole Copy fails
// closed.
bool moveFieldAggregateRejectsCopy() {
  Fixture f;
  bool ok = expect(f.semM == TypeSemantics{AssignmentMode::Move, true});
  ok &= expect(f.semNM.assignmentMode == AssignmentMode::Move);

  const auto schema = f.schemaM();
  const std::array children{ValueInstanceId{31}};
  const auto formed = detail::formAggregateValue(schema, f.typeM,
                                         ValueInstanceId{30}, children);
  if (!expect(formed.has_value()))
    return false;
  ok &= expect(formed->childObligations.size() == 1);

  const std::array registry{formed->record};
  const std::array values{
      ValueRecord{ValueInstanceId{30}, f.typeM, std::nullopt},
      ValueRecord{ValueInstanceId{31},
                  SemanticType::builtin(BuiltinTypeKind::VectorFloat64),
                  std::nullopt}};
  Mint mint{40};
  ok &= expect(!detail::copyAggregateValue(
                    values, registry, f.semanticsOf(),
                    ValueInstanceId{30}, ValueInstanceId{40}, mint)
                    .has_value());
  return ok;
}

// P4-06 + P4-07: whole Move preserves the parent value, the children,
// and the graph; only the external carrier changes; the old binding is
// dead afterwards.
bool wholeMovePreservesGraph() {
  Fixture f;
  const auto schema = f.schemaM();
  const std::array children{ValueInstanceId{31}};
  const auto formed = detail::formAggregateValue(schema, f.typeM,
                                         ValueInstanceId{30}, children);
  if (!expect(formed.has_value()))
    return false;
  bool ok = true;

  const std::array values{
      ValueRecord{ValueInstanceId{30}, f.typeM, std::nullopt},
      ValueRecord{ValueInstanceId{31},
                  SemanticType::builtin(BuiltinTypeKind::VectorFloat64),
                  std::nullopt}};
  const std::array cleanup{
      CleanupObligation{ValueInstanceId{30}, CleanupScopeId{1},
                        BindingId{1}, true}};
  const std::array registry{formed->record};

  const BindingFact source{BindingId{1}, f.typeM, InitState::Initialized,
                           IdentityState::exact(ValueInstanceId{30})};
  const BindingFact destination{BindingId{2}, f.typeM,
                                InitState::Uninitialized,
                                IdentityState::none()};

  const auto moved = detail::moveAggregateValue(values, cleanup, registry,
                                        source, destination, f.semanticsOf());
  if (!expect(moved.has_value()))
    return false;
  // SAME parent value.
  ok &= expect(moved->movedValue == ValueInstanceId{30});
  ok &= expect(moved->destination.identity.exactValue() ==
               ValueInstanceId{30});
  // New external carrier, same value, same scope, still active.
  if (!expect(moved->transferredExternalCleanup.has_value()))
    return false;
  ok &= expect(moved->transferredExternalCleanup->value ==
               ValueInstanceId{30});
  ok &= expect(std::get<BindingId>(
                   moved->transferredExternalCleanup->carrier) ==
               BindingId{2});
  ok &= expect(moved->transferredExternalCleanup->scope ==
               CleanupScopeId{1});
  ok &= expect(moved->transferredExternalCleanup->active);

  // P4-07: the old source binding is unavailable after the Move.
  ok &= expect(moved->source.init == InitState::Uninitialized);
  ok &= expect(moved->source.identity == IdentityState::none());
  ok &= expect(moved->sourceDiagnostic.cause ==
               UninitializedCause::MovedFrom);
  ok &= expect(moved->sourceDiagnostic.binding == BindingId{1});

  // SAME graph: the child lookup through the moved parent is unchanged.
  ok &= expect(findAggregateChild(registry, ValueInstanceId{30},
                                  FieldId{f.declM, FieldOrdinal{0}}) ==
               ValueInstanceId{31});
  return ok;
}

// P4-08: no child MoveOut operation exists: the aggregate Move kernel
// fails closed on a child (non-aggregate) value, even when the value
// registry knows the child record.
bool noChildMoveOut() {
  Fixture f;
  const auto schema = f.schemaM();
  const std::array children{ValueInstanceId{31}};
  const auto formed = detail::formAggregateValue(schema, f.typeM,
                                         ValueInstanceId{30}, children);
  if (!expect(formed.has_value()))
    return false;
  bool ok = true;

  // The child value has a ValueRecord but no aggregate record: it is
  // not an independently movable aggregate unit.
  const std::array values{
      ValueRecord{ValueInstanceId{30}, f.typeM, std::nullopt},
      ValueRecord{ValueInstanceId{31},
                  SemanticType::builtin(BuiltinTypeKind::VectorFloat64),
                  std::nullopt}};
  const std::array<CleanupObligation, 0> cleanup{};
  const std::array registry{formed->record};

  const BindingFact source{
      BindingId{1},
      SemanticType::builtin(BuiltinTypeKind::VectorFloat64),
      InitState::Initialized,
      IdentityState::exact(ValueInstanceId{31})};
  const BindingFact destination{
      BindingId{2},
      SemanticType::builtin(BuiltinTypeKind::VectorFloat64),
      InitState::Uninitialized, IdentityState::none()};

  ok &= expect(!detail::moveAggregateValue(
                    values, cleanup, registry, source, destination,
                    f.semanticsOf())
                    .has_value());
  return ok;
}

// P4-09: nested aggregate graph: the child value of the outer record
// is the parent of the inner record.
bool nestedAggregateGraph() {
  Fixture f;
  const auto schemaN = f.schemaN();
  const auto schemaS = f.schemaS();

  const std::array innerChildren{ValueInstanceId{43},
                                 ValueInstanceId{44}};
  const auto inner = detail::formAggregateValue(schemaS, f.typeS,
                                        ValueInstanceId{41},
                                        innerChildren);
  if (!expect(inner.has_value()))
    return false;

  const std::array outerChildren{ValueInstanceId{41},
                                 ValueInstanceId{42}};
  const auto outer = detail::formAggregateValue(schemaN, f.typeN,
                                        ValueInstanceId{40},
                                        outerChildren);
  if (!expect(outer.has_value()))
    return false;
  bool ok = true;

  const std::array registry{outer->record, inner->record};
  ok &= expect(isAggregateRegistryWellFormed(registry));
  ok &= expect(findAggregateChild(registry, ValueInstanceId{40},
                                  FieldId{f.declN, FieldOrdinal{0}}) ==
               ValueInstanceId{41});
  // The nested child resolves through its own record.
  ok &= expect(findAggregateChild(registry, ValueInstanceId{41},
                                  FieldId{f.declS, FieldOrdinal{0}}) ==
               ValueInstanceId{43});
  return ok;
}

// P4-10: nested aggregate Copy mints a fresh graph recursively.
bool nestedAggregateCopy() {
  Fixture f;
  const std::array innerChildren{ValueInstanceId{43},
                                 ValueInstanceId{44}};
  const auto inner = detail::formAggregateValue(f.schemaS(), f.typeS,
                                        ValueInstanceId{41},
                                        innerChildren);
  const std::array outerChildren{ValueInstanceId{41},
                                 ValueInstanceId{42}};
  const auto outer = detail::formAggregateValue(f.schemaN(), f.typeN,
                                        ValueInstanceId{40},
                                        outerChildren);
  if (!expect(inner.has_value() && outer.has_value()))
    return false;

  const std::array registry{outer->record, inner->record};
  const std::array values{
      ValueRecord{ValueInstanceId{40}, f.typeN, std::nullopt},
      ValueRecord{ValueInstanceId{41}, f.typeS, std::nullopt},
      ValueRecord{ValueInstanceId{42},
                  SemanticType::builtin(BuiltinTypeKind::Float64),
                  std::nullopt},
      ValueRecord{ValueInstanceId{43},
                  SemanticType::builtin(BuiltinTypeKind::Float64),
                  std::nullopt},
      ValueRecord{ValueInstanceId{44},
                  SemanticType::builtin(BuiltinTypeKind::Int64),
                  std::nullopt}};
  Mint mint{51};
  const auto copy = detail::copyAggregateValue(
      values, registry, f.semanticsOf(), ValueInstanceId{40},
      ValueInstanceId{50}, mint);
  if (!expect(copy.has_value()))
    return false;
  bool ok = true;
  ok &= expect(copy->records.size() == 2);
  // Fresh parent first.
  ok &= expect(copy->records[0].value == ValueInstanceId{50});
  const auto freshInner = copy->records[0].children[0].value;
  ok &= expect(freshInner != ValueInstanceId{41});
  ok &= expect(copy->records[0].children[1].value !=
               ValueInstanceId{42});
  // The nested record was copied recursively under the fresh child.
  ok &= expect(copy->records[1].value == freshInner);
  ok &= expect(copy->records[1].children[0].value !=
               ValueInstanceId{43});
  ok &= expect(copy->records[1].children[1].value !=
               ValueInstanceId{44});
  // Source graph untouched.
  ok &= expect(findAggregateChild(registry, ValueInstanceId{40},
                                  FieldId{f.declN, FieldOrdinal{0}}) ==
               ValueInstanceId{41});
  return ok;
}

// P4-11: nested aggregate Move preserves the whole graph recursively.
bool nestedAggregateMove() {
  Fixture f;
  const std::array innerChildren{ValueInstanceId{62}};
  const auto inner = detail::formAggregateValue(f.schemaM(), f.typeM,
                                        ValueInstanceId{61},
                                        innerChildren);
  const std::array outerChildren{ValueInstanceId{61}};
  const auto outer = detail::formAggregateValue(f.schemaNM(), f.typeNM,
                                        ValueInstanceId{60},
                                        outerChildren);
  if (!expect(inner.has_value() && outer.has_value()))
    return false;
  bool ok = true;

  const std::array values{
      ValueRecord{ValueInstanceId{60}, f.typeNM, std::nullopt},
      ValueRecord{ValueInstanceId{61}, f.typeM, std::nullopt},
      ValueRecord{ValueInstanceId{62},
                  SemanticType::builtin(BuiltinTypeKind::VectorFloat64),
                  std::nullopt}};
  const std::array cleanup{
      CleanupObligation{ValueInstanceId{60}, CleanupScopeId{2},
                        BindingId{1}, true}};
  const std::array registry{outer->record, inner->record};

  const BindingFact source{BindingId{1}, f.typeNM,
                           InitState::Initialized,
                           IdentityState::exact(ValueInstanceId{60})};
  const BindingFact destination{BindingId{2}, f.typeNM,
                                InitState::Uninitialized,
                                IdentityState::none()};

  const auto moved = detail::moveAggregateValue(values, cleanup, registry,
                                        source, destination, f.semanticsOf());
  if (!expect(moved.has_value()))
    return false;
  ok &= expect(moved->movedValue == ValueInstanceId{60});
  // Recursive identity preservation: child and grandchild unchanged.
  ok &= expect(findAggregateChild(registry, ValueInstanceId{60},
                                  FieldId{f.declNM, FieldOrdinal{0}}) ==
               ValueInstanceId{61});
  ok &= expect(findAggregateChild(registry, ValueInstanceId{61},
                                  FieldId{f.declM, FieldOrdinal{0}}) ==
               ValueInstanceId{62});
  return ok;
}

// P4-12: cleanup discharges the parent external obligation and every
// child obligation exactly once; a second discharge fails closed.
bool cleanupDischargedExactlyOnce() {
  Fixture f;
  const std::array children{ValueInstanceId{31}};
  const auto formed = detail::formAggregateValue(f.schemaM(), f.typeM,
                                         ValueInstanceId{30}, children);
  if (!expect(formed.has_value()))
    return false;
  bool ok = true;
  ok &= expect(formed->childObligations.size() == 1);
  ok &= expect(formed->childObligations[0].active);
  ok &= expect(formed->childObligations[0].parent ==
               ValueInstanceId{30});

  const std::array cleanup{
      CleanupObligation{ValueInstanceId{30}, CleanupScopeId{1},
                        BindingId{1}, true}};
  const std::array registry{formed->record};
  const std::array values{
      ValueRecord{ValueInstanceId{30}, f.typeM, std::nullopt},
      ValueRecord{ValueInstanceId{31},
                  SemanticType::builtin(BuiltinTypeKind::VectorFloat64),
                  std::nullopt}};

  const auto retired = detail::retireAggregateCleanup(
      values, cleanup, formed->childObligations, registry,
      ValueInstanceId{30}, BindingId{1}, f.semanticsOf());
  if (!expect(retired.has_value()))
    return false;
  if (!expect(retired->retiredExternalCleanup.has_value()))
    return false;
  ok &= expect(!retired->retiredExternalCleanup->active);
  ok &= expect(retired->retiredChildObligations.size() == 1);
  ok &= expect(!retired->retiredChildObligations[0].active);
  ok &= expect(retired->retiredChildObligations[0].child ==
               ValueInstanceId{31});

  // Double cleanup witness: discharging the already-retired state
  // fails closed (external inactive; child inactive).
  const std::array retiredCleanup{*retired->retiredExternalCleanup};
  ok &= expect(!detail::retireAggregateCleanup(
                    values, retiredCleanup,
                    retired->retiredChildObligations, registry,
                    ValueInstanceId{30}, BindingId{1}, f.semanticsOf())
                    .has_value());
  return ok;
}

// P4-13: a no-cleanup aggregate has no fake cleanup obligation, and its
// retirement is a verified no-op; a fake obligation fails closed.
bool noCleanupAggregate() {
  Fixture f;
  const std::array children{ValueInstanceId{11}, ValueInstanceId{12}};
  const auto formed = detail::formAggregateValue(f.schemaS(), f.typeS,
                                         ValueInstanceId{10}, children);
  if (!expect(formed.has_value()))
    return false;
  bool ok = true;
  ok &= expect(formed->childObligations.empty());

  const std::array<CleanupObligation, 0> cleanup{};
  const std::array<AggregateChildCleanupObligation, 0> noChildren{};
  const std::array registry{formed->record};
  const std::array values{
      ValueRecord{ValueInstanceId{10}, f.typeS, std::nullopt},
      ValueRecord{ValueInstanceId{11},
                  SemanticType::builtin(BuiltinTypeKind::Float64),
                  std::nullopt},
      ValueRecord{ValueInstanceId{12},
                  SemanticType::builtin(BuiltinTypeKind::Int64),
                  std::nullopt}};

  const auto retired = detail::retireAggregateCleanup(
      values, cleanup, noChildren, registry, ValueInstanceId{10},
      BindingId{1}, f.semanticsOf());
  if (!expect(retired.has_value()))
    return false;
  ok &= expect(!retired->retiredExternalCleanup.has_value());
  ok &= expect(retired->retiredChildObligations.empty());

  // A fake external obligation on a no-cleanup aggregate fails closed.
  const std::array fakeCleanup{
      CleanupObligation{ValueInstanceId{10}, CleanupScopeId{1},
                        BindingId{1}, true}};
  ok &= expect(!detail::retireAggregateCleanup(
                    values, fakeCleanup, noChildren, registry,
                    ValueInstanceId{10}, BindingId{1}, f.semanticsOf())
                    .has_value());
  return ok;
}

// P4-14: invalid / foreign FieldIds reject everywhere.
bool foreignFieldIdsReject() {
  Fixture f;
  const std::array children{ValueInstanceId{11}, ValueInstanceId{12}};
  const auto formed = detail::formAggregateValue(f.schemaS(), f.typeS,
                                         ValueInstanceId{10}, children);
  if (!expect(formed.has_value()))
    return false;
  bool ok = true;
  const std::array registry{formed->record};

  // Bogus ordinal.
  ok &= expect(!findAggregateChild(registry, ValueInstanceId{10},
                                   FieldId{f.declS, FieldOrdinal{9}})
                    .has_value());
  // Foreign owner.
  ok &= expect(!findAggregateChild(registry, ValueInstanceId{10},
                                   FieldId{f.declM, FieldOrdinal{0}})
                    .has_value());
  // Unknown parent value.
  ok &= expect(!findAggregateChild(registry, ValueInstanceId{999},
                                   FieldId{f.declS, FieldOrdinal{0}})
                    .has_value());

  // Formation rejects a mixed-owner schema and a non-dense ordinal.
  const std::array mixedSchema{
      AggregateFieldSchema{FieldId{f.declS, FieldOrdinal{0}},
                           SemanticType::builtin(BuiltinTypeKind::Float64),
                           builtinTypeSemantics(BuiltinTypeKind::Float64)},
      AggregateFieldSchema{FieldId{f.declM, FieldOrdinal{0}},
                           SemanticType::builtin(BuiltinTypeKind::Int64),
                           builtinTypeSemantics(BuiltinTypeKind::Int64)}};
  ok &= expect(!detail::formAggregateValue(mixedSchema, f.typeS,
                                   ValueInstanceId{70}, children)
                    .has_value());

  const std::array sparseSchema{
      AggregateFieldSchema{FieldId{f.declM, FieldOrdinal{5}},
                           SemanticType::builtin(
                               BuiltinTypeKind::VectorFloat64),
                           builtinTypeSemantics(
                               BuiltinTypeKind::VectorFloat64)}};
  const std::array oneChild{ValueInstanceId{71}};
  ok &= expect(!detail::formAggregateValue(sparseSchema, f.typeM,
                                   ValueInstanceId{70}, oneChild)
                    .has_value());
  return ok;
}

// Registry adversarial: duplicate child ownership, cycles, and
// self-children are all ill-formed.
bool registryAdversarial() {
  Fixture f;
  const auto schemaS = f.schemaS();
  const std::array childrenA{ValueInstanceId{11}, ValueInstanceId{12}};
  const auto a = detail::formAggregateValue(schemaS, f.typeS,
                                    ValueInstanceId{10}, childrenA);
  if (!expect(a.has_value()))
    return false;
  bool ok = true;

  // A second record claiming the same child value: two owners.
  const auto schemaN = f.schemaN();
  const std::array childrenB{ValueInstanceId{11}, ValueInstanceId{13}};
  const auto b = detail::formAggregateValue(schemaN, f.typeN,
                                    ValueInstanceId{14}, childrenB);
  if (!expect(b.has_value()))
    return false;
  const std::array twoOwners{a->record, b->record};
  ok &= expect(!isAggregateRegistryWellFormed(twoOwners));

  // A cycle: R1 parent v20 child v21; R2 parent v21 child v20.
  const std::array childrenC{ValueInstanceId{21}};
  const auto c = detail::formAggregateValue(f.schemaM(), f.typeM,
                                    ValueInstanceId{20}, childrenC);
  const std::array childrenD{ValueInstanceId{20}};
  const auto d = detail::formAggregateValue(f.schemaM(), f.typeM,
                                    ValueInstanceId{21}, childrenD);
  if (!expect(c.has_value() && d.has_value()))
    return false;
  const std::array cyclic{c->record, d->record};
  ok &= expect(!isAggregateRegistryWellFormed(cyclic));

  // Well-formed nested registry passes (two records, single owners).
  const std::array innerChildren{ValueInstanceId{43},
                                 ValueInstanceId{44}};
  const auto inner = detail::formAggregateValue(schemaS, f.typeS,
                                        ValueInstanceId{41},
                                        innerChildren);
  const std::array outerChildren{ValueInstanceId{41},
                                 ValueInstanceId{42}};
  const auto outer = detail::formAggregateValue(schemaN, f.typeN,
                                        ValueInstanceId{40},
                                        outerChildren);
  if (!expect(inner.has_value() && outer.has_value()))
    return false;
  const std::array nested{outer->record, inner->record};
  ok &= expect(isAggregateRegistryWellFormed(nested));
  return ok;
}

// P4-15/P4-16: no layout dependence and storage independence are
// structural (compile-time checks above); at runtime, graph resolution
// is identical no matter how ValueRecord storage is populated.
bool representationFirewall() {
  Fixture f;
  const std::array children{ValueInstanceId{11}, ValueInstanceId{12}};
  const auto formed = detail::formAggregateValue(f.schemaS(), f.typeS,
                                         ValueInstanceId{10}, children);
  if (!expect(formed.has_value()))
    return false;
  bool ok = true;
  const std::array registry{formed->record};

  // The graph kernels never see a ValueRecord at all; the Move kernel
  // consults only value identity and type, never storage.
  const std::array valuesNoStorage{
      ValueRecord{ValueInstanceId{10}, f.typeS, std::nullopt}};
  const std::array valuesWithStorage{
      ValueRecord{ValueInstanceId{10}, f.typeS, StorageObjectId{7}}};
  ok &= expect(valuesNoStorage[0].storage !=
               valuesWithStorage[0].storage);
  ok &= expect(valuesNoStorage[0].value == valuesWithStorage[0].value);
  ok &= expect(findAggregateChild(registry, ValueInstanceId{10},
                                  FieldId{f.declS, FieldOrdinal{1}}) ==
               ValueInstanceId{12});
  return ok;
}

// P4-17: future field replacement compatibility: children are keyed by
// FieldId with no partial-move state (compile-time checks above); a
// future replacement preserves the parent V, retires one child once,
// and installs one child under the same FieldId -- the graph shape
// supports it without any availability vector.
bool replacementCompatibilityShape() {
  Fixture f;
  const std::array children{ValueInstanceId{11}, ValueInstanceId{12}};
  const auto formed = detail::formAggregateValue(f.schemaS(), f.typeS,
                                         ValueInstanceId{10}, children);
  if (!expect(formed.has_value()))
    return false;
  bool ok = true;
  // Children are addressable by FieldId and replaceable as whole
  // entries: same FieldId, new child value is representable.
  AggregateValueRecord future = formed->record;
  future.children[0].value = ValueInstanceId{90};
  bool okShape = expect(future.value == formed->record.value);
  okShape &= expect(future.children[0].field ==
                    formed->record.children[0].field);
  okShape &= expect(future.children[1] == formed->record.children[1]);
  const std::array futureRegistry{future};
  okShape &= expect(isAggregateRegistryWellFormed(futureRegistry));
  ok &= okShape;
  return ok;
}

// P4-C rules at L0: semantic type coherence is a separately named
// validator; identity/topology well-formedness alone must NOT imply
// coherence.
bool typeCoherenceRules() {
  Fixture f;
  const std::array innerChildren{ValueInstanceId{43},
                                 ValueInstanceId{44}};
  const auto inner = detail::formAggregateValue(f.schemaS(), f.typeS,
                                                ValueInstanceId{41},
                                                innerChildren);
  const std::array outerChildren{ValueInstanceId{41},
                                 ValueInstanceId{42}};
  const auto outer = detail::formAggregateValue(f.schemaN(), f.typeN,
                                                ValueInstanceId{40},
                                                outerChildren);
  if (!expect(inner.has_value() && outer.has_value()))
    return false;
  bool ok = true;

  // Baseline: coherent nested registry passes BOTH validators.
  const std::array coherent{outer->record, inner->record};
  ok &= expect(isAggregateRegistryWellFormed(coherent));
  ok &= expect(isAggregateRegistryTypeCoherent(coherent));

  // C01: the outer carrier declares the child as S, but the nested
  // record for the same value claims type M. Topology is fine;
  // coherence fails.
  const std::array wrongInnerChildren{ValueInstanceId{45}};
  const auto wrongInner = detail::formAggregateValue(
      f.schemaM(), f.typeM, ValueInstanceId{41}, wrongInnerChildren);
  if (!expect(wrongInner.has_value()))
    return false;
  const std::array mismatch{outer->record, wrongInner->record};
  ok &= expect(isAggregateRegistryWellFormed(mismatch));
  ok &= expect(!isAggregateRegistryTypeCoherent(mismatch));

  // C02: a nominal-typed child with NO record in the registry.
  const std::array missing{outer->record};
  ok &= expect(isAggregateRegistryWellFormed(missing));
  ok &= expect(!isAggregateRegistryTypeCoherent(missing));

  // C03: a builtin-typed child value that elsewhere appears as an
  // aggregate record parent.
  const std::array masqueradeChildren{ValueInstanceId{46},
                                      ValueInstanceId{47}};
  const auto masquerade = detail::formAggregateValue(
      f.schemaS(), f.typeS, ValueInstanceId{42}, masqueradeChildren);
  if (!expect(masquerade.has_value()))
    return false;
  const std::array masquerading{outer->record, inner->record,
                                masquerade->record};
  ok &= expect(isAggregateRegistryWellFormed(masquerading));
  ok &= expect(!isAggregateRegistryTypeCoherent(masquerading));

  // C04: an aggregate record whose root type is not nominal.
  const std::array nonNominal{
      AggregateValueRecord{ValueInstanceId{50},
                           SemanticType::builtin(BuiltinTypeKind::Float64),
                           {}}};
  ok &= expect(isAggregateRegistryWellFormed(nonNominal));
  ok &= expect(!isAggregateRegistryTypeCoherent(nonNominal));
  return ok;
}

// C05/C06/C07: a semantic-incoherent graph passes NEITHER Copy, NOR
// Move, NOR cleanup retirement -- no operation path accidentally
// accepts it.
bool incoherentGraphFailsAllKernels() {
  Fixture f;
  const std::array outerChildren{ValueInstanceId{41},
                                 ValueInstanceId{42}};
  const auto outer = detail::formAggregateValue(f.schemaN(), f.typeN,
                                                ValueInstanceId{40},
                                                outerChildren);
  if (!expect(outer.has_value()))
    return false;
  bool ok = true;

  // The nominal child V41 (type S) has no record: incoherent.
  const std::array registry{outer->record};
  ok &= expect(isAggregateRegistryWellFormed(registry));
  ok &= expect(!isAggregateRegistryTypeCoherent(registry));

  const std::array values{
      ValueRecord{ValueInstanceId{40}, f.typeN, std::nullopt},
      ValueRecord{ValueInstanceId{41}, f.typeS, std::nullopt},
      ValueRecord{ValueInstanceId{42},
                  SemanticType::builtin(BuiltinTypeKind::Float64),
                  std::nullopt}};

  // C05: Copy rejects.
  Mint mint{61};
  ok &= expect(!detail::copyAggregateValue(values, registry,
                                           f.semanticsOf(),
                                           ValueInstanceId{40},
                                           ValueInstanceId{60}, mint)
                    .has_value());

  // C06: Move rejects.
  const std::array cleanup{
      CleanupObligation{ValueInstanceId{40}, CleanupScopeId{1},
                        BindingId{1}, true}};
  const BindingFact source{BindingId{1}, f.typeN,
                           InitState::Initialized,
                           IdentityState::exact(ValueInstanceId{40})};
  const BindingFact destination{BindingId{2}, f.typeN,
                                InitState::Uninitialized,
                                IdentityState::none()};
  ok &= expect(!detail::moveAggregateValue(values, cleanup, registry,
                                           source, destination,
                                           f.semanticsOf())
                    .has_value());

  // C07: cleanup retirement rejects.
  ok &= expect(!detail::retireAggregateCleanup(
                    values, cleanup, outer->childObligations, registry,
                    ValueInstanceId{40}, BindingId{1}, f.semanticsOf())
                    .has_value());
  return ok;
}

// ---------------------------------------------------------------------
// P4-E adversarial cases: global fresh ValueInstance identity.
// Freshness is judged against the full published ValueRegistry, the
// aggregate graph, AND the this-Copy minted set. The mint callback is
// an untrusted proposal source.
// ---------------------------------------------------------------------

// A scripted mint: proposes caller-chosen identities, including
// hostile ones.
struct ScriptedMint {
  std::span<const std::uint64_t> ids;
  std::size_t next = 0;
  ValueInstanceId operator()() { return ValueInstanceId{ids[next++]}; }
};

// Shared S-graph state: parent V10 (S), children V11 (Float64),
// V12 (Int64), plus the unrelated published V99 (Int64).
struct CopyCollisionState {
  AggregateValueRecord record;
  std::vector<ValueRecord> values;
};

// Fail-safe factory: checks formation BEFORE touching the record.
[[nodiscard]] std::optional<CopyCollisionState>
makeCopyCollisionState(const Fixture& f) {
  const auto formed = detail::formAggregateValue(
      f.schemaS(), f.typeS, ValueInstanceId{10},
      std::array{ValueInstanceId{11}, ValueInstanceId{12}});
  if (!formed.has_value())
    return std::nullopt;
  return CopyCollisionState{
      formed->record,
      {ValueRecord{ValueInstanceId{10}, f.typeS, std::nullopt},
       ValueRecord{ValueInstanceId{11},
                   SemanticType::builtin(BuiltinTypeKind::Float64),
                   std::nullopt},
       ValueRecord{ValueInstanceId{12},
                   SemanticType::builtin(BuiltinTypeKind::Int64),
                   std::nullopt},
       ValueRecord{ValueInstanceId{99},
                   SemanticType::builtin(BuiltinTypeKind::Int64),
                   std::nullopt}}};
}

// E01: freshParent collides with an unrelated published ValueRecord
// (V99 is absent from the aggregate graph).
bool freshParentCollisionRejected() {
  Fixture f;
  const auto state = makeCopyCollisionState(f);
  if (!expect(state.has_value()))
    return false;
  const std::array registry{state->record};
  bool ok = expect(isAggregateValueRegistryCoherent(state->values,
                                                    registry));
  Mint mint{21};
  ok &= expect(!detail::copyAggregateValue(
                    state->values, registry, f.semanticsOf(),
                    ValueInstanceId{10}, ValueInstanceId{99}, mint)
                    .has_value());
  return ok;
}

// E02: the mint callback proposes an unrelated published ValueInstance
// for a copied child.
bool mintedChildCollisionRejected() {
  Fixture f;
  const auto state = makeCopyCollisionState(f);
  if (!expect(state.has_value()))
    return false;
  const std::array registry{state->record};
  const std::array<std::uint64_t, 2> script{99, 22};
  ScriptedMint mint{script};
  bool ok = expect(!detail::copyAggregateValue(
                        state->values, registry, f.semanticsOf(),
                        ValueInstanceId{10}, ValueInstanceId{20}, mint)
                        .has_value());
  return ok;
}

// E03: a nested descendant mint collides; the whole Copy rejects
// atomically.
bool nestedDescendantCollisionRejected() {
  Fixture f;
  const auto inner = detail::formAggregateValue(
      f.schemaS(), f.typeS, ValueInstanceId{41},
      std::array{ValueInstanceId{43}, ValueInstanceId{44}});
  const auto outer = detail::formAggregateValue(
      f.schemaN(), f.typeN, ValueInstanceId{40},
      std::array{ValueInstanceId{41}, ValueInstanceId{42}});
  if (!expect(inner.has_value() && outer.has_value()))
    return false;
  const std::array registry{outer->record, inner->record};
  const std::array values{
      ValueRecord{ValueInstanceId{40}, f.typeN, std::nullopt},
      ValueRecord{ValueInstanceId{41}, f.typeS, std::nullopt},
      ValueRecord{ValueInstanceId{42},
                  SemanticType::builtin(BuiltinTypeKind::Float64),
                  std::nullopt},
      ValueRecord{ValueInstanceId{43},
                  SemanticType::builtin(BuiltinTypeKind::Float64),
                  std::nullopt},
      ValueRecord{ValueInstanceId{44},
                  SemanticType::builtin(BuiltinTypeKind::Int64),
                  std::nullopt},
      ValueRecord{ValueInstanceId{99},
                  SemanticType::builtin(BuiltinTypeKind::Int64),
                  std::nullopt}};

  // Root child mint is fine (51); the first NESTED mint proposes the
  // unrelated published V99.
  const std::array<std::uint64_t, 4> script{51, 99, 53, 54};
  ScriptedMint mint{script};
  bool ok = expect(!detail::copyAggregateValue(
                        values, registry, f.semanticsOf(),
                        ValueInstanceId{40}, ValueInstanceId{50}, mint)
                        .has_value());
  return ok;
}

// E04: the mint callback proposes the same new ID twice.
bool duplicateMintRejected() {
  Fixture f;
  const auto state = makeCopyCollisionState(f);
  if (!expect(state.has_value()))
    return false;
  const std::array registry{state->record};
  const std::array<std::uint64_t, 2> script{21, 21};
  ScriptedMint mint{script};
  bool ok = expect(!detail::copyAggregateValue(
                        state->values, registry, f.semanticsOf(),
                        ValueInstanceId{10}, ValueInstanceId{20}, mint)
                        .has_value());
  return ok;
}

// E05: the mint callback proposes the fresh parent itself.
bool mintEqualsFreshParentRejected() {
  Fixture f;
  const auto state = makeCopyCollisionState(f);
  if (!expect(state.has_value()))
    return false;
  const std::array registry{state->record};
  const std::array<std::uint64_t, 2> script{20, 22};
  ScriptedMint mint{script};
  bool ok = expect(!detail::copyAggregateValue(
                        state->values, registry, f.semanticsOf(),
                        ValueInstanceId{10}, ValueInstanceId{20}, mint)
                        .has_value());
  return ok;
}

// E06: freshParent equals the source parent.
bool freshParentEqualsSourceRejected() {
  Fixture f;
  const auto state = makeCopyCollisionState(f);
  if (!expect(state.has_value()))
    return false;
  const std::array registry{state->record};
  Mint mint{21};
  bool ok = expect(!detail::copyAggregateValue(
                        state->values, registry, f.semanticsOf(),
                        ValueInstanceId{10}, ValueInstanceId{10}, mint)
                        .has_value());
  return ok;
}

// E07: the mint callback proposes an existing aggregate child.
bool mintEqualsExistingChildRejected() {
  Fixture f;
  const auto state = makeCopyCollisionState(f);
  if (!expect(state.has_value()))
    return false;
  const std::array registry{state->record};
  const std::array<std::uint64_t, 2> script{11, 22};
  ScriptedMint mint{script};
  bool ok = expect(!detail::copyAggregateValue(
                        state->values, registry, f.semanticsOf(),
                        ValueInstanceId{10}, ValueInstanceId{20}, mint)
                        .has_value());
  return ok;
}

// E08 + E09 + E10: globally fresh IDs succeed even with an unrelated
// published V99 present; the composed state stays well formed and
// coherent.
bool globallyFreshCopySucceeds() {
  Fixture f;
  const auto state = makeCopyCollisionState(f);
  if (!expect(state.has_value()))
    return false;
  const std::array registry{state->record};
  Mint mint{21};
  const auto copy = detail::copyAggregateValue(
      state->values, registry, f.semanticsOf(), ValueInstanceId{10},
      ValueInstanceId{20}, mint);
  if (!expect(copy.has_value()))
    return false;
  bool ok = expect(copy->createdValues.size() == 3);

  // E09: old ValueRegistry + createdValues is well formed.
  std::vector<ValueRecord> combinedValues = state->values;
  combinedValues.insert(combinedValues.end(),
                        copy->createdValues.begin(),
                        copy->createdValues.end());
  ok &= expect(isValueRegistryWellFormed(combinedValues));

  // E10: combined aggregate/value state stays coherent.
  const std::array combinedRegistry{state->record, copy->records[0]};
  ok &= expect(isAggregateValueRegistryCoherent(combinedValues,
                                                combinedRegistry));
  return ok;
}

// E11: freshness is logical identity — an unrelated V99 blocks reuse
// whether its ValueRecord has storage or not.
bool storageIrrelevantToFreshness() {
  Fixture f;
  auto state = makeCopyCollisionState(f);
  if (!expect(state.has_value()))
    return false;
  const std::array registry{state->record};

  state->values[3].storage = StorageObjectId{7}; // V99 now has storage
  Mint mint{21};
  bool ok = expect(!detail::copyAggregateValue(
                        state->values, registry, f.semanticsOf(),
                        ValueInstanceId{10}, ValueInstanceId{99}, mint)
                        .has_value());
  return ok;
}

// E12: whole Move mints nothing and is unaffected by unrelated
// published values.
bool moveUnaffectedByUnrelatedValues() {
  Fixture f;
  const auto formed = detail::formAggregateValue(
      f.schemaM(), f.typeM, ValueInstanceId{30},
      std::array{ValueInstanceId{31}});
  if (!expect(formed.has_value()))
    return false;
  const std::array registry{formed->record};
  const std::array values{
      ValueRecord{ValueInstanceId{30}, f.typeM, std::nullopt},
      ValueRecord{ValueInstanceId{31},
                  SemanticType::builtin(BuiltinTypeKind::VectorFloat64),
                  std::nullopt},
      ValueRecord{ValueInstanceId{99},
                  SemanticType::builtin(BuiltinTypeKind::Int64),
                  std::nullopt}};
  const std::array cleanup{
      CleanupObligation{ValueInstanceId{30}, CleanupScopeId{1},
                        BindingId{1}, true}};
  const BindingFact source{BindingId{1}, f.typeM,
                           InitState::Initialized,
                           IdentityState::exact(ValueInstanceId{30})};
  const BindingFact destination{BindingId{2}, f.typeM,
                                InitState::Uninitialized,
                                IdentityState::none()};
  const auto moved = detail::moveAggregateValue(
      values, cleanup, registry, source, destination, f.semanticsOf());
  if (!expect(moved.has_value()))
    return false;
  bool ok = expect(moved->movedValue == ValueInstanceId{30});
  ok &= expect(findAggregateChild(registry, ValueInstanceId{30},
                                  FieldId{f.declM, FieldOrdinal{0}}) ==
               ValueInstanceId{31});
  return ok;
}


// P4-NESTED-COPY-DELTA-01: the frozen whole-aggregate Copy law is
// "exactly one ValueRecord delta per fresh identity". For a NESTED
// aggregate a fresh intermediate appears both as a child of its owner
// record and as the parent of its own record — createdValues must emit
// it exactly once, never twice.
bool nestedCopyDeltaUniqueness() {
  Fixture f;
  const std::array innerChildren{ValueInstanceId{42},
                                 ValueInstanceId{43}};
  const auto inner = detail::formAggregateValue(f.schemaS(), f.typeS,
                                        ValueInstanceId{41},
                                        innerChildren);
  const std::array outerChildren{ValueInstanceId{41},
                                 ValueInstanceId{44}};
  const auto outer = detail::formAggregateValue(f.schemaN(), f.typeN,
                                        ValueInstanceId{40},
                                        outerChildren);
  if (!expect(inner.has_value() && outer.has_value()))
    return false;

  const std::array registry{outer->record, inner->record};
  const std::array values{
      ValueRecord{ValueInstanceId{40}, f.typeN, std::nullopt},
      ValueRecord{ValueInstanceId{41}, f.typeS, std::nullopt},
      ValueRecord{ValueInstanceId{42},
                  SemanticType::builtin(BuiltinTypeKind::Float64),
                  std::nullopt},
      ValueRecord{ValueInstanceId{43},
                  SemanticType::builtin(BuiltinTypeKind::Int64),
                  std::nullopt},
      ValueRecord{ValueInstanceId{44},
                  SemanticType::builtin(BuiltinTypeKind::Float64),
                  std::nullopt}};
  Mint mint{51};
  const auto copy = detail::copyAggregateValue(
      values, registry, f.semanticsOf(), ValueInstanceId{40},
      ValueInstanceId{50}, mint);
  if (!expect(copy.has_value()))
    return false;
  bool ok = true;

  // Every identity appearing anywhere in the copied subtree has
  // exactly ONE ValueRecord in createdValues; no duplicates at all.
  std::vector<ValueInstanceId> identities;
  const auto collect = [&identities](ValueInstanceId value) {
    for (const auto existing : identities)
      if (existing == value)
        return;
    identities.push_back(value);
  };
  for (const auto &record : copy->records) {
    collect(record.value);
    for (const auto &child : record.children)
      collect(child.value);
  }
  for (const auto identity : identities) {
    std::size_t occurrences = 0;
    for (const auto &record : copy->createdValues)
      if (record.value == identity)
        ++occurrences;
    ok &= expect(occurrences == 1);
  }
  ok &= expect(copy->createdValues.size() == identities.size());
  // The nested intermediate is NOT emitted once-as-child plus
  // once-as-parent.
  const auto freshInner = copy->records[0].children[0].value;
  std::size_t freshInnerOccurrences = 0;
  for (const auto &record : copy->createdValues)
    if (record.value == freshInner)
      ++freshInnerOccurrences;
  ok &= expect(freshInnerOccurrences == 1);
  // Exactly one AggregateValueRecord per copied parent.
  ok &= expect(copy->records.size() == 2);
  ok &= expect(copy->records[0].value != copy->records[1].value);
  // All destination identities fresh against the source world.
  for (const auto identity : identities) {
    ok &= expect(isFreshValueInstanceId(values, identity));
    ok &= expect(detail::isFreshInAggregateGraph(registry, identity));
  }
  // The combined world is well-formed and coherent.
  std::vector<ValueRecord> combinedValues(values.begin(), values.end());
  combinedValues.insert(combinedValues.end(), copy->createdValues.begin(),
                        copy->createdValues.end());
  std::vector<AggregateValueRecord> combinedGraph(registry.begin(),
                                                  registry.end());
  combinedGraph.insert(combinedGraph.end(), copy->records.begin(),
                       copy->records.end());
  ok &= expect(isValueRegistryWellFormed(combinedValues));
  ok &= expect(isAggregateRegistryWellFormed(combinedGraph));
  ok &= expect(isAggregateRegistryTypeCoherent(combinedGraph));
  ok &= expect(isAggregateValueRegistryCoherent(combinedValues,
                                                combinedGraph));
  // Authoritative types and storage law preserved for every created
  // identity.
  for (const auto &record : copy->createdValues) {
    ok &= expect(record.type.isNominal() || record.type.isBuiltin());
    ok &= expect(!record.storage.has_value());
  }
  ok &= expect(copy->records[0].type == f.typeN);
  ok &= expect(copy->records[1].type == f.typeS);
  // Cleanup-free: no fake obligations.
  ok &= expect(copy->childObligations.empty());
  // Source graph untouched.
  ok &= expect(registry[0].value == ValueInstanceId{40});
  ok &= expect(registry[1].value == ValueInstanceId{41});
  return ok;
}

// P4-NESTED-COPY-DELTA-02: three levels deep (Deep -> N -> S) — the
// uniqueness law holds recursively.
bool nestedCopyDeltaUniquenessThreeLevels() {
  Fixture f;
  const std::array sChildren{ValueInstanceId{72},
                             ValueInstanceId{73}};
  const auto sRecord = detail::formAggregateValue(f.schemaS(), f.typeS,
                                          ValueInstanceId{71},
                                          sChildren);
  const std::array nChildren{ValueInstanceId{71},
                             ValueInstanceId{74}};
  const auto nRecord = detail::formAggregateValue(f.schemaN(), f.typeN,
                                          ValueInstanceId{70},
                                          nChildren);
  const std::array deepChildren{ValueInstanceId{70}};
  const auto deepRecord = detail::formAggregateValue(
      f.schemaDeep(), f.typeDeep, ValueInstanceId{69}, deepChildren);
  if (!expect(sRecord.has_value() && nRecord.has_value() &&
              deepRecord.has_value()))
    return false;

  const std::array registry{deepRecord->record, nRecord->record,
                            sRecord->record};
  const std::array values{
      ValueRecord{ValueInstanceId{69}, f.typeDeep, std::nullopt},
      ValueRecord{ValueInstanceId{70}, f.typeN, std::nullopt},
      ValueRecord{ValueInstanceId{71}, f.typeS, std::nullopt},
      ValueRecord{ValueInstanceId{72},
                  SemanticType::builtin(BuiltinTypeKind::Float64),
                  std::nullopt},
      ValueRecord{ValueInstanceId{73},
                  SemanticType::builtin(BuiltinTypeKind::Int64),
                  std::nullopt},
      ValueRecord{ValueInstanceId{74},
                  SemanticType::builtin(BuiltinTypeKind::Float64),
                  std::nullopt}};
  Mint mint{81};
  const auto copy = detail::copyAggregateValue(
      values, registry, f.semanticsOf(), ValueInstanceId{69},
      ValueInstanceId{80}, mint);
  if (!expect(copy.has_value()))
    return false;
  bool ok = true;

  std::vector<ValueInstanceId> identities;
  const auto collect = [&identities](ValueInstanceId value) {
    for (const auto existing : identities)
      if (existing == value)
        return;
    identities.push_back(value);
  };
  for (const auto &record : copy->records) {
    collect(record.value);
    for (const auto &child : record.children)
      collect(child.value);
  }
  // 3 parents + 3 scalar children = 6 fresh identities.
  ok &= expect(identities.size() == 6);
  ok &= expect(copy->createdValues.size() == identities.size());
  for (const auto identity : identities) {
    std::size_t occurrences = 0;
    for (const auto &record : copy->createdValues)
      if (record.value == identity)
        ++occurrences;
    ok &= expect(occurrences == 1);
    ok &= expect(isFreshValueInstanceId(values, identity));
    ok &= expect(detail::isFreshInAggregateGraph(registry, identity));
  }
  ok &= expect(copy->records.size() == 3);
  // Deepest level: the fresh S parent appears once and its record is
  // type-correct.
  std::vector<ValueRecord> combinedValues(values.begin(), values.end());
  combinedValues.insert(combinedValues.end(), copy->createdValues.begin(),
                        copy->createdValues.end());
  std::vector<AggregateValueRecord> combinedGraph(registry.begin(),
                                                  registry.end());
  combinedGraph.insert(combinedGraph.end(), copy->records.begin(),
                       copy->records.end());
  ok &= expect(isValueRegistryWellFormed(combinedValues));
  ok &= expect(isAggregateRegistryWellFormed(combinedGraph));
  ok &= expect(isAggregateRegistryTypeCoherent(combinedGraph));
  ok &= expect(isAggregateValueRegistryCoherent(combinedValues,
                                                combinedGraph));
  ok &= expect(copy->childObligations.empty());
  return ok;
}

} // namespace

int main() {
  bool ok = true;
  ok &= emptyNominal();
  ok &= simpleCopyStructFormation();
  ok &= wholeCopyFreshIdentities();
  ok &= moveFieldAggregateRejectsCopy();
  ok &= wholeMovePreservesGraph();
  ok &= noChildMoveOut();
  ok &= nestedAggregateGraph();
  ok &= nestedAggregateCopy();
  ok &= nestedAggregateMove();
  ok &= cleanupDischargedExactlyOnce();
  ok &= noCleanupAggregate();
  ok &= foreignFieldIdsReject();
  ok &= registryAdversarial();
  ok &= representationFirewall();
  ok &= replacementCompatibilityShape();
  ok &= typeCoherenceRules();
  ok &= incoherentGraphFailsAllKernels();
  ok &= freshParentCollisionRejected();
  ok &= mintedChildCollisionRejected();
  ok &= nestedDescendantCollisionRejected();
  ok &= duplicateMintRejected();
  ok &= mintEqualsFreshParentRejected();
  ok &= freshParentEqualsSourceRejected();
  ok &= mintEqualsExistingChildRejected();
  ok &= globallyFreshCopySucceeds();
  ok &= storageIrrelevantToFreshness();
  ok &= moveUnaffectedByUnrelatedValues();
  ok &= nestedCopyDeltaUniqueness();
  ok &= nestedCopyDeltaUniquenessThreeLevels();

  if (!ok || failureCount != 0) {
    std::cerr << "PHASE4_AGGREGATE_OWNERSHIP_FAIL assertions="
              << assertionCount << " failures=" << failureCount << "\n";
    return 1;
  }

  std::cout << "PHASE4_AGGREGATE_OWNERSHIP_PASS assertions="
            << assertionCount << "\n";
  return 0;
}
