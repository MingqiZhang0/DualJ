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
  const auto first = formAggregateValue(schema, f.typeE,
                                        ValueInstanceId{1}, {});
  ok &= expect(first.has_value());
  ok &= expect(first->record.value == ValueInstanceId{1});
  ok &= expect(first->record.type == f.typeE);
  ok &= expect(first->record.children.empty());
  ok &= expect(first->record.type.asNominal().has_value());
  ok &= expect(first->childObligations.empty());

  const auto second = formAggregateValue(schema, f.typeE,
                                         ValueInstanceId{2}, {});
  ok &= expect(second.has_value());
  ok &= expect(second->record.value != first->record.value);
  return ok;
}

// P4-02: simple Copy struct: parent + children formed correctly.
bool simpleCopyStructFormation() {
  Fixture f;
  const auto schema = f.schemaS();
  const std::array children{ValueInstanceId{11}, ValueInstanceId{12}};
  const auto formed = formAggregateValue(schema, f.typeS,
                                         ValueInstanceId{10}, children);
  bool ok = expect(formed.has_value());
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
  const auto formed = formAggregateValue(schema, f.typeS,
                                         ValueInstanceId{10}, children);
  bool ok = expect(formed.has_value());

  const std::array registry{formed->record};
  Mint mint{21};
  const auto copy = copyAggregateValue(registry, f.semS,
                                       ValueInstanceId{10},
                                       ValueInstanceId{20}, mint);
  ok &= expect(copy.has_value());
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
  const auto formed = formAggregateValue(schema, f.typeM,
                                         ValueInstanceId{30}, children);
  ok &= expect(formed.has_value());
  ok &= expect(formed->childObligations.size() == 1);

  const std::array registry{formed->record};
  Mint mint{40};
  ok &= expect(!copyAggregateValue(registry, f.semM,
                                   ValueInstanceId{30},
                                   ValueInstanceId{40}, mint)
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
  const auto formed = formAggregateValue(schema, f.typeM,
                                         ValueInstanceId{30}, children);
  bool ok = expect(formed.has_value());

  const std::array values{
      ValueRecord{ValueInstanceId{30}, f.typeM, std::nullopt}};
  const std::array cleanup{
      CleanupObligation{ValueInstanceId{30}, CleanupScopeId{1},
                        BindingId{1}, true}};
  const std::array registry{formed->record};

  const BindingFact source{BindingId{1}, f.typeM, InitState::Initialized,
                           IdentityState::exact(ValueInstanceId{30})};
  const BindingFact destination{BindingId{2}, f.typeM,
                                InitState::Uninitialized,
                                IdentityState::none()};

  const auto moved = moveAggregateValue(values, cleanup, registry,
                                        source, destination, f.semM);
  ok &= expect(moved.has_value());
  // SAME parent value.
  ok &= expect(moved->movedValue == ValueInstanceId{30});
  ok &= expect(moved->destination.identity.exactValue() ==
               ValueInstanceId{30});
  // New external carrier, same value, same scope, still active.
  ok &= expect(moved->transferredExternalCleanup.has_value());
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
  const auto formed = formAggregateValue(schema, f.typeM,
                                         ValueInstanceId{30}, children);
  bool ok = expect(formed.has_value());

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

  ok &= expect(!moveAggregateValue(
                    values, cleanup, registry, source, destination,
                    builtinTypeSemantics(BuiltinTypeKind::VectorFloat64))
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
  const auto inner = formAggregateValue(schemaS, f.typeS,
                                        ValueInstanceId{41},
                                        innerChildren);
  bool ok = expect(inner.has_value());

  const std::array outerChildren{ValueInstanceId{41},
                                 ValueInstanceId{42}};
  const auto outer = formAggregateValue(schemaN, f.typeN,
                                        ValueInstanceId{40},
                                        outerChildren);
  ok &= expect(outer.has_value());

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
  const auto inner = formAggregateValue(f.schemaS(), f.typeS,
                                        ValueInstanceId{41},
                                        innerChildren);
  const std::array outerChildren{ValueInstanceId{41},
                                 ValueInstanceId{42}};
  const auto outer = formAggregateValue(f.schemaN(), f.typeN,
                                        ValueInstanceId{40},
                                        outerChildren);
  bool ok = expect(inner.has_value() && outer.has_value());

  const std::array registry{outer->record, inner->record};
  Mint mint{51};
  const auto copy = copyAggregateValue(registry, f.semN,
                                       ValueInstanceId{40},
                                       ValueInstanceId{50}, mint);
  ok &= expect(copy.has_value());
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
  const auto inner = formAggregateValue(f.schemaM(), f.typeM,
                                        ValueInstanceId{61},
                                        innerChildren);
  const std::array outerChildren{ValueInstanceId{61}};
  const auto outer = formAggregateValue(f.schemaNM(), f.typeNM,
                                        ValueInstanceId{60},
                                        outerChildren);
  bool ok = expect(inner.has_value() && outer.has_value());

  const std::array values{
      ValueRecord{ValueInstanceId{60}, f.typeNM, std::nullopt}};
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

  const auto moved = moveAggregateValue(values, cleanup, registry,
                                        source, destination, f.semNM);
  ok &= expect(moved.has_value());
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
  const auto formed = formAggregateValue(f.schemaM(), f.typeM,
                                         ValueInstanceId{30}, children);
  bool ok = expect(formed.has_value());
  ok &= expect(formed->childObligations.size() == 1);
  ok &= expect(formed->childObligations[0].active);
  ok &= expect(formed->childObligations[0].parent ==
               ValueInstanceId{30});

  const std::array cleanup{
      CleanupObligation{ValueInstanceId{30}, CleanupScopeId{1},
                        BindingId{1}, true}};
  const std::array registry{formed->record};

  const auto retired = retireAggregateCleanup(
      cleanup, formed->childObligations, registry, ValueInstanceId{30},
      BindingId{1}, f.semM);
  ok &= expect(retired.has_value());
  ok &= expect(retired->retiredExternalCleanup.has_value());
  ok &= expect(!retired->retiredExternalCleanup->active);
  ok &= expect(retired->retiredChildObligations.size() == 1);
  ok &= expect(!retired->retiredChildObligations[0].active);
  ok &= expect(retired->retiredChildObligations[0].child ==
               ValueInstanceId{31});

  // Double cleanup witness: discharging the already-retired state
  // fails closed (external inactive; child inactive).
  const std::array retiredCleanup{*retired->retiredExternalCleanup};
  ok &= expect(!retireAggregateCleanup(
                    retiredCleanup, retired->retiredChildObligations,
                    registry, ValueInstanceId{30}, BindingId{1}, f.semM)
                    .has_value());
  return ok;
}

// P4-13: a no-cleanup aggregate has no fake cleanup obligation, and its
// retirement is a verified no-op; a fake obligation fails closed.
bool noCleanupAggregate() {
  Fixture f;
  const std::array children{ValueInstanceId{11}, ValueInstanceId{12}};
  const auto formed = formAggregateValue(f.schemaS(), f.typeS,
                                         ValueInstanceId{10}, children);
  bool ok = expect(formed.has_value());
  ok &= expect(formed->childObligations.empty());

  const std::array<CleanupObligation, 0> cleanup{};
  const std::array<AggregateChildCleanupObligation, 0> noChildren{};
  const std::array registry{formed->record};

  const auto retired = retireAggregateCleanup(
      cleanup, noChildren, registry, ValueInstanceId{10}, BindingId{1},
      f.semS);
  ok &= expect(retired.has_value());
  ok &= expect(!retired->retiredExternalCleanup.has_value());
  ok &= expect(retired->retiredChildObligations.empty());

  // A fake external obligation on a no-cleanup aggregate fails closed.
  const std::array fakeCleanup{
      CleanupObligation{ValueInstanceId{10}, CleanupScopeId{1},
                        BindingId{1}, true}};
  ok &= expect(!retireAggregateCleanup(fakeCleanup, noChildren, registry,
                                       ValueInstanceId{10}, BindingId{1},
                                       f.semS)
                    .has_value());
  return ok;
}

// P4-14: invalid / foreign FieldIds reject everywhere.
bool foreignFieldIdsReject() {
  Fixture f;
  const std::array children{ValueInstanceId{11}, ValueInstanceId{12}};
  const auto formed = formAggregateValue(f.schemaS(), f.typeS,
                                         ValueInstanceId{10}, children);
  bool ok = expect(formed.has_value());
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
  ok &= expect(!formAggregateValue(mixedSchema, f.typeS,
                                   ValueInstanceId{70}, children)
                    .has_value());

  const std::array sparseSchema{
      AggregateFieldSchema{FieldId{f.declM, FieldOrdinal{5}},
                           SemanticType::builtin(
                               BuiltinTypeKind::VectorFloat64),
                           builtinTypeSemantics(
                               BuiltinTypeKind::VectorFloat64)}};
  const std::array oneChild{ValueInstanceId{71}};
  ok &= expect(!formAggregateValue(sparseSchema, f.typeM,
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
  const auto a = formAggregateValue(schemaS, f.typeS,
                                    ValueInstanceId{10}, childrenA);
  bool ok = expect(a.has_value());

  // A second record claiming the same child value: two owners.
  const auto schemaN = f.schemaN();
  const std::array childrenB{ValueInstanceId{11}, ValueInstanceId{13}};
  const auto b = formAggregateValue(schemaN, f.typeN,
                                    ValueInstanceId{14}, childrenB);
  ok &= expect(b.has_value());
  const std::array twoOwners{a->record, b->record};
  ok &= expect(!isAggregateRegistryWellFormed(twoOwners));

  // A cycle: R1 parent v20 child v21; R2 parent v21 child v20.
  const std::array childrenC{ValueInstanceId{21}};
  const auto c = formAggregateValue(f.schemaM(), f.typeM,
                                    ValueInstanceId{20}, childrenC);
  const std::array childrenD{ValueInstanceId{20}};
  const auto d = formAggregateValue(f.schemaM(), f.typeM,
                                    ValueInstanceId{21}, childrenD);
  ok &= expect(c.has_value() && d.has_value());
  const std::array cyclic{c->record, d->record};
  ok &= expect(!isAggregateRegistryWellFormed(cyclic));

  // Well-formed nested registry passes (two records, single owners).
  const std::array innerChildren{ValueInstanceId{43},
                                 ValueInstanceId{44}};
  const auto inner = formAggregateValue(schemaS, f.typeS,
                                        ValueInstanceId{41},
                                        innerChildren);
  const std::array outerChildren{ValueInstanceId{41},
                                 ValueInstanceId{42}};
  const auto outer = formAggregateValue(schemaN, f.typeN,
                                        ValueInstanceId{40},
                                        outerChildren);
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
  const auto formed = formAggregateValue(f.schemaS(), f.typeS,
                                         ValueInstanceId{10}, children);
  bool ok = expect(formed.has_value());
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
  const auto formed = formAggregateValue(f.schemaS(), f.typeS,
                                         ValueInstanceId{10}, children);
  bool ok = expect(formed.has_value());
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

  if (!ok || failureCount != 0) {
    std::cerr << "PHASE4_AGGREGATE_OWNERSHIP_FAIL assertions="
              << assertionCount << " failures=" << failureCount << "\n";
    return 1;
  }

  std::cout << "PHASE4_AGGREGATE_OWNERSHIP_PASS assertions="
            << assertionCount << "\n";
  return 0;
}
