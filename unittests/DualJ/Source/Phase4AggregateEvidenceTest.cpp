// DualJ Struct Phase 4A — Aggregate evidence coupling tests (L1).
//
// These tests attack the production authority boundary
// (dualj::source::SourceAggregateSemantics.h): schema and TypeSemantics
// must be DERIVED from the authoritative SourceProgramTypeContext,
// never accepted as caller assertions. The "type B + A's schema",
// "type B + forged field type/semantics", and "type B + detached
// Copy/Move/cleanup mode" injection patterns must be inexpressible or
// rejected. L0 graph semantics themselves are covered by
// Phase4AggregateOwnershipTest.cpp.

#include "DualJ/Semantics/AggregateValueSemantics.h"
#include "DualJ/Semantics/SemanticState.h"
#include "DualJ/Source/SourceAggregateSemantics.h"
#include "DualJ/Source/SourceProgramTypeContext.h"

#include <array>
#include <cstdint>
#include <iostream>
#include <memory>
#include <optional>
#include <source_location>
#include <vector>

using namespace dualj::semantics;
using namespace dualj::source;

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
    std::cerr << "failed phase4a assertion at " << location.line() << "\n";
  }
  return condition;
}

constexpr std::string_view kSource = R"duj(struct A
  a: Float64
end

struct B
  x: Float64
  y: Int64
end

struct M
  v: VectorFloat64
end

struct N
  s: A
  z: Float64
end
)duj";

struct Fixture {
  std::unique_ptr<SourceProgramTypeContext> context =
      std::make_unique<SourceProgramTypeContext>();

  Fixture() { context->formNominalTypes(parseDualJSource(kSource)); }

  [[nodiscard]] const SourceNominalTypeDescriptor*
  desc(std::string_view name) const {
    return context->findNominalType(name);
  }

  [[nodiscard]] SemanticType typeOf(std::string_view name) const {
    return SemanticType::nominal(desc(name)->instance);
  }

  // A hand-built schema from a descriptor, with optional forgery hooks
  // -- the raw material of injection attempts.
  [[nodiscard]] std::vector<AggregateFieldSchema>
  schemaOf(const SourceNominalTypeDescriptor* d) const {
    std::vector<AggregateFieldSchema> schema;
    for (const auto& field : d->fields)
      schema.push_back(AggregateFieldSchema{
          field.id, field.type, *context->typeSemantics(field.type)});
    return schema;
  }
};

struct Mint {
  std::uint64_t next;
  ValueInstanceId operator()() { return ValueInstanceId{next++}; }
};

// A01: empty-schema forgery. The production formation API has NO schema
// parameter; the only way to "form a zero-field B" is zero children for
// a 2-field type, which fails the authoritative count check.
bool emptySchemaForgeryRejected() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const auto schema =
      deriveAuthoritativeAggregateSchema(*f.context, f.typeOf("B"));
  if (!expect(schema.has_value()))
    return false;
  ok &= expect(schema->size() == 2);

  ok &= expect(!formAggregateValue(*f.context, f.typeOf("B"),
                                   ValueInstanceId{1}, {})
                    .has_value());
  return ok;
}

// A02 + AUTHORITY INJECTION: type B paired with A's authoritative
// schema. The L0 helper cannot know this is a forgery (its evidence is
// trusted); the production boundary must reject the resulting record
// everywhere.
bool foreignSchemaForgeryRejected() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const auto schemaA = f.schemaOf(f.desc("A"));
  ok &= expect(schemaA.size() == 1);

  // The injection: L0 formation with A's schema but type B.
  const std::array children{ValueInstanceId{11}};
  const auto forged = detail::formAggregateValue(
      schemaA, f.typeOf("B"), ValueInstanceId{10}, children);
  if (!expect(forged.has_value())) // L0 evidence-trust documented
    return false;

  const std::array registry{forged->record};
  ok &= expect(isAggregateRegistryWellFormed(registry));
  ok &= expect(isAggregateRegistryTypeCoherent(registry));
  ok &= expect(!isAggregateRegistryAuthoritativelyConsistent(*f.context,
                                                             registry));

  // No production operation accepts the forged record.
  const std::array values{
      ValueRecord{ValueInstanceId{10}, f.typeOf("B"), std::nullopt},
      ValueRecord{ValueInstanceId{11},
                  SemanticType::builtin(BuiltinTypeKind::Float64),
                  std::nullopt}};
  Mint mint{20};
  ok &= expect(!copyAggregateValue(*f.context, values, registry,
                                   ValueInstanceId{10},
                                   ValueInstanceId{20}, mint)
                    .has_value());
  const std::array<CleanupObligation, 0> noCleanup{};
  const BindingFact source{BindingId{1}, f.typeOf("B"),
                           InitState::Initialized,
                           IdentityState::exact(ValueInstanceId{10})};
  const BindingFact destination{BindingId{2}, f.typeOf("B"),
                                InitState::Uninitialized,
                                IdentityState::none()};
  ok &= expect(!moveAggregateValue(*f.context, values, noCleanup,
                                   registry, source, destination)
                    .has_value());
  ok &= expect(!retireAggregateCleanup(*f.context, values, noCleanup,
                                       forged->childObligations,
                                       registry, ValueInstanceId{10},
                                       BindingId{1})
                    .has_value());
  return ok;
}

// A03: correct FieldIds, forged field SemanticType (B.x as
// VectorFloat64 instead of Float64).
bool wrongFieldTypeForgeryRejected() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const auto* b = f.desc("B");
  const std::vector<AggregateFieldSchema> forgedSchema{
      {b->fields[0].id,
       SemanticType::builtin(BuiltinTypeKind::VectorFloat64),
       builtinTypeSemantics(BuiltinTypeKind::VectorFloat64)},
      {b->fields[1].id, SemanticType::builtin(BuiltinTypeKind::Int64),
       builtinTypeSemantics(BuiltinTypeKind::Int64)}};

  const std::array children{ValueInstanceId{11}, ValueInstanceId{12}};
  const auto forged = detail::formAggregateValue(
      forgedSchema, f.typeOf("B"), ValueInstanceId{10}, children);
  if (!expect(forged.has_value()))
    return false;

  const std::array registry{forged->record};
  ok &= expect(isAggregateRegistryTypeCoherent(registry));
  ok &= expect(!isAggregateRegistryAuthoritativelyConsistent(*f.context,
                                                             registry));
  const std::array values{
      ValueRecord{ValueInstanceId{10}, f.typeOf("B"), std::nullopt},
      ValueRecord{ValueInstanceId{11},
                  SemanticType::builtin(BuiltinTypeKind::VectorFloat64),
                  std::nullopt},
      ValueRecord{ValueInstanceId{12},
                  SemanticType::builtin(BuiltinTypeKind::Int64),
                  std::nullopt}};
  Mint mint{20};
  ok &= expect(!copyAggregateValue(*f.context, values, registry,
                                   ValueInstanceId{10},
                                   ValueInstanceId{20}, mint)
                    .has_value());
  return ok;
}

// A04: correct field types, forged field TypeSemantics (B.x Float64
// claimed Move+cleanup instead of Copy+none).
bool wrongFieldSemanticsForgeryRejected() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const auto* b = f.desc("B");
  const std::vector<AggregateFieldSchema> forgedSchema{
      {b->fields[0].id, SemanticType::builtin(BuiltinTypeKind::Float64),
       TypeSemantics{AssignmentMode::Move, true}},
      {b->fields[1].id, SemanticType::builtin(BuiltinTypeKind::Int64),
       builtinTypeSemantics(BuiltinTypeKind::Int64)}};

  const std::array children{ValueInstanceId{11}, ValueInstanceId{12}};
  const auto forged = detail::formAggregateValue(
      forgedSchema, f.typeOf("B"), ValueInstanceId{10}, children);
  if (!expect(forged.has_value()))
    return false;
  ok &= expect(forged->childObligations.size() == 1); // forged cleanup

  const std::array registry{forged->record};
  ok &= expect(!isAggregateRegistryAuthoritativelyConsistent(*f.context,
                                                             registry));
  const std::array values{
      ValueRecord{ValueInstanceId{10}, f.typeOf("B"), std::nullopt},
      ValueRecord{ValueInstanceId{11},
                  SemanticType::builtin(BuiltinTypeKind::Float64),
                  std::nullopt},
      ValueRecord{ValueInstanceId{12},
                  SemanticType::builtin(BuiltinTypeKind::Int64),
                  std::nullopt}};
  ok &= expect(!retireAggregateCleanup(*f.context, values,
                                       std::span<const CleanupObligation>{},
                                       forged->childObligations,
                                       registry, ValueInstanceId{10},
                                       BindingId{1})
                    .has_value());
  return ok;
}

// A05: a record missing an authoritative field (1 child for 2-field B).
bool missingFieldForgeryRejected() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  // L1 formation with a short child list fails the authoritative count.
  const std::array shortChildren{ValueInstanceId{11}};
  ok &= expect(!formAggregateValue(*f.context, f.typeOf("B"),
                                   ValueInstanceId{10}, shortChildren)
                    .has_value());

  // A hand-assembled short record is rejected by consistency.
  const auto schemaB = f.schemaOf(f.desc("B"));
  const AggregateValueRecord shortRecord{
      ValueInstanceId{10}, f.typeOf("B"),
      {{schemaB[0].field, ValueInstanceId{11}, schemaB[0].type,
        schemaB[0].semantics}}};
  const std::array registry{shortRecord};
  ok &= expect(isAggregateRegistryWellFormed(registry));
  ok &= expect(!isAggregateRegistryAuthoritativelyConsistent(*f.context,
                                                             registry));
  return ok;
}

// A06: extra field (fabricated third ordinal) and foreign FieldId.
bool extraOrForeignFieldForgeryRejected() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const auto* b = f.desc("B");
  const auto schemaB = f.schemaOf(b);

  // Extra fabricated field: B owner, ordinal 2 (dense for a 3-entry
  // schema, so L0 accepts; authority rejects).
  std::vector<AggregateFieldSchema> extraSchema = schemaB;
  extraSchema.push_back(AggregateFieldSchema{
      FieldId{b->declaration, FieldOrdinal{2}},
      SemanticType::builtin(BuiltinTypeKind::Float64),
      builtinTypeSemantics(BuiltinTypeKind::Float64)});
  const std::array children{ValueInstanceId{11}, ValueInstanceId{12},
                            ValueInstanceId{13}};
  const auto forged = detail::formAggregateValue(
      extraSchema, f.typeOf("B"), ValueInstanceId{10}, children);
  if (!expect(forged.has_value()))
    return false;
  const std::array extraRegistry{forged->record};
  ok &= expect(
      !isAggregateRegistryAuthoritativelyConsistent(*f.context,
                                                    extraRegistry));

  // Foreign FieldId: A's field identity inside a B record.
  const auto* a = f.desc("A");
  const AggregateValueRecord foreignRecord{
      ValueInstanceId{10}, f.typeOf("B"),
      {{a->fields[0].id, ValueInstanceId{11}, schemaB[0].type,
        schemaB[0].semantics},
       {schemaB[1].field, ValueInstanceId{12}, schemaB[1].type,
        schemaB[1].semantics}}};
  const std::array foreignRegistry{foreignRecord};
  ok &= expect(isAggregateRegistryWellFormed(foreignRegistry));
  ok &= expect(
      !isAggregateRegistryAuthoritativelyConsistent(*f.context,
                                                    foreignRegistry));
  return ok;
}

// A07: the correct authoritative schema forms and verifies.
bool correctAuthoritativeSchemaAccepted() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const std::array children{ValueInstanceId{31}, ValueInstanceId{32}};
  const auto formed = formAggregateValue(*f.context, f.typeOf("B"),
                                         ValueInstanceId{30}, children);
  if (!expect(formed.has_value()))
    return false;
  ok &= expect(formed->record.children.size() == 2);
  ok &= expect(formed->childObligations.empty());

  const std::array registry{formed->record};
  ok &= expect(isAggregateRegistryWellFormed(registry));
  ok &= expect(isAggregateRegistryTypeCoherent(registry));
  ok &= expect(isAggregateRegistryAuthoritativelyConsistent(*f.context,
                                                            registry));
  return ok;
}

// B01: a real Move aggregate cannot be copied through the production
// path -- there is no semantics parameter to forge; the derived mode
// is Move.
bool moveAggregateCopyForgeryRejected() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const std::array children{ValueInstanceId{41}};
  const auto formed = formAggregateValue(*f.context, f.typeOf("M"),
                                         ValueInstanceId{40}, children);
  if (!expect(formed.has_value()))
    return false;

  const std::array registry{formed->record};
  const std::array values{
      ValueRecord{ValueInstanceId{40}, f.typeOf("M"), std::nullopt},
      ValueRecord{ValueInstanceId{41},
                  SemanticType::builtin(BuiltinTypeKind::VectorFloat64),
                  std::nullopt}};
  Mint mint{50};
  ok &= expect(!copyAggregateValue(*f.context, values, registry,
                                   ValueInstanceId{40},
                                   ValueInstanceId{50}, mint)
                    .has_value());
  return ok;
}

// B02: a real Copy aggregate cannot be moved through the production
// path.
bool copyAggregateMoveForgeryRejected() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const std::array children{ValueInstanceId{31}, ValueInstanceId{32}};
  const auto formed = formAggregateValue(*f.context, f.typeOf("B"),
                                         ValueInstanceId{30}, children);
  if (!expect(formed.has_value()))
    return false;

  const std::array registry{formed->record};
  const std::array values{
      ValueRecord{ValueInstanceId{30}, f.typeOf("B"), std::nullopt},
      ValueRecord{ValueInstanceId{31},
                  SemanticType::builtin(BuiltinTypeKind::Float64),
                  std::nullopt},
      ValueRecord{ValueInstanceId{32},
                  SemanticType::builtin(BuiltinTypeKind::Int64),
                  std::nullopt}};
  const std::array<CleanupObligation, 0> noCleanup{};
  const BindingFact source{BindingId{1}, f.typeOf("B"),
                           InitState::Initialized,
                           IdentityState::exact(ValueInstanceId{30})};
  const BindingFact destination{BindingId{2}, f.typeOf("B"),
                                InitState::Uninitialized,
                                IdentityState::none()};
  ok &= expect(!moveAggregateValue(*f.context, values, noCleanup,
                                   registry, source, destination)
                    .has_value());
  return ok;
}

// B03: requiresCleanup=true cannot be forged to false: retirement
// without the external obligation fails closed.
bool cleanupTrueForgeryRejected() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const std::array children{ValueInstanceId{41}};
  const auto formed = formAggregateValue(*f.context, f.typeOf("M"),
                                         ValueInstanceId{40}, children);
  if (!expect(formed.has_value()))
    return false;
  ok &= expect(formed->childObligations.size() == 1);

  const std::array registry{formed->record};
  const std::array values{
      ValueRecord{ValueInstanceId{40}, f.typeOf("M"), std::nullopt},
      ValueRecord{ValueInstanceId{41},
                  SemanticType::builtin(BuiltinTypeKind::VectorFloat64),
                  std::nullopt}};
  const std::array<CleanupObligation, 0> noCleanup{};
  ok &= expect(!retireAggregateCleanup(*f.context, values, noCleanup,
                                       formed->childObligations,
                                       registry, ValueInstanceId{40},
                                       BindingId{1})
                    .has_value());
  return ok;
}

// B04: requiresCleanup=false cannot be forged to true: a fake external
// obligation fails closed.
bool cleanupFalseForgeryRejected() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const std::array children{ValueInstanceId{31}, ValueInstanceId{32}};
  const auto formed = formAggregateValue(*f.context, f.typeOf("B"),
                                         ValueInstanceId{30}, children);
  if (!expect(formed.has_value()))
    return false;

  const std::array registry{formed->record};
  const std::array values{
      ValueRecord{ValueInstanceId{30}, f.typeOf("B"), std::nullopt},
      ValueRecord{ValueInstanceId{31},
                  SemanticType::builtin(BuiltinTypeKind::Float64),
                  std::nullopt},
      ValueRecord{ValueInstanceId{32},
                  SemanticType::builtin(BuiltinTypeKind::Int64),
                  std::nullopt}};
  const std::array fakeCleanup{
      CleanupObligation{ValueInstanceId{30}, CleanupScopeId{1},
                        BindingId{1}, true}};
  ok &= expect(!retireAggregateCleanup(*f.context, values, fakeCleanup,
                                       formed->childObligations,
                                       registry, ValueInstanceId{30},
                                       BindingId{1})
                    .has_value());
  return ok;
}

// B05: the normal authoritative Copy path is unchanged.
bool authoritativeCopyPasses() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const std::array children{ValueInstanceId{31}, ValueInstanceId{32}};
  const auto formed = formAggregateValue(*f.context, f.typeOf("B"),
                                         ValueInstanceId{30}, children);
  if (!expect(formed.has_value()))
    return false;

  const std::array registry{formed->record};
  const std::array values{
      ValueRecord{ValueInstanceId{30}, f.typeOf("B"), std::nullopt},
      ValueRecord{ValueInstanceId{31},
                  SemanticType::builtin(BuiltinTypeKind::Float64),
                  std::nullopt},
      ValueRecord{ValueInstanceId{32},
                  SemanticType::builtin(BuiltinTypeKind::Int64),
                  std::nullopt}};
  Mint mint{34};
  const auto copy = copyAggregateValue(*f.context, values, registry,
                                       ValueInstanceId{30},
                                       ValueInstanceId{33}, mint);
  if (!expect(copy.has_value()))
    return false;
  ok &= expect(copy->records.size() == 1);
  ok &= expect(copy->records[0].value == ValueInstanceId{33});
  ok &= expect(copy->records[0].children[0].value !=
               ValueInstanceId{31});
  ok &= expect(copy->records[0].children[1].value !=
               ValueInstanceId{32});
  // D13: one authoritative ValueRecord delta per fresh identity.
  ok &= expect(copy->createdValues.size() == 3);
  ok &= expect(copy->createdValues[0] ==
               ValueRecord{ValueInstanceId{33}, f.typeOf("B"),
                           std::nullopt});
  // Source graph untouched.
  ok &= expect(findAggregateChild(registry, ValueInstanceId{30},
                                  f.desc("B")->fields[0].id) ==
               ValueInstanceId{31});
  return ok;
}

// B06: the normal authoritative Move path is unchanged.
bool authoritativeMovePasses() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const std::array children{ValueInstanceId{41}};
  const auto formed = formAggregateValue(*f.context, f.typeOf("M"),
                                         ValueInstanceId{40}, children);
  if (!expect(formed.has_value()))
    return false;

  const std::array registry{formed->record};
  const std::array values{
      ValueRecord{ValueInstanceId{40}, f.typeOf("M"), std::nullopt},
      ValueRecord{ValueInstanceId{41},
                  SemanticType::builtin(BuiltinTypeKind::VectorFloat64),
                  std::nullopt}};
  const std::array cleanup{
      CleanupObligation{ValueInstanceId{40}, CleanupScopeId{1},
                        BindingId{1}, true}};
  const BindingFact source{BindingId{1}, f.typeOf("M"),
                           InitState::Initialized,
                           IdentityState::exact(ValueInstanceId{40})};
  const BindingFact destination{BindingId{2}, f.typeOf("M"),
                                InitState::Uninitialized,
                                IdentityState::none()};

  const auto moved = moveAggregateValue(*f.context, values, cleanup,
                                        registry, source, destination);
  if (!expect(moved.has_value()))
    return false;
  ok &= expect(moved->movedValue == ValueInstanceId{40});
  if (!expect(moved->transferredExternalCleanup.has_value()))
    return false;
  ok &= expect(std::get<BindingId>(
                   moved->transferredExternalCleanup->carrier) ==
               BindingId{2});
  ok &= expect(findAggregateChild(registry, ValueInstanceId{40},
                                  f.desc("M")->fields[0].id) ==
               ValueInstanceId{41});
  return ok;
}

// C08: a valid nested aggregate formed entirely through the production
// boundary stays fully operational (recursive Copy included).
bool validNestedAggregatePasses() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const std::array innerChildren{ValueInstanceId{61}};
  const auto inner = formAggregateValue(*f.context, f.typeOf("A"),
                                        ValueInstanceId{60},
                                        innerChildren);
  const std::array outerChildren{ValueInstanceId{60},
                                 ValueInstanceId{62}};
  const auto outer = formAggregateValue(*f.context, f.typeOf("N"),
                                        ValueInstanceId{63},
                                        outerChildren);
  if (!expect(inner.has_value() && outer.has_value()))
    return false;

  const std::array registry{outer->record, inner->record};
  ok &= expect(isAggregateRegistryWellFormed(registry));
  ok &= expect(isAggregateRegistryTypeCoherent(registry));
  ok &= expect(isAggregateRegistryAuthoritativelyConsistent(*f.context,
                                                            registry));

  Mint mint{71};
  const std::array values{
      ValueRecord{ValueInstanceId{63}, f.typeOf("N"), std::nullopt},
      ValueRecord{ValueInstanceId{60}, f.typeOf("A"), std::nullopt},
      ValueRecord{ValueInstanceId{61},
                  SemanticType::builtin(BuiltinTypeKind::Float64),
                  std::nullopt},
      ValueRecord{ValueInstanceId{62},
                  SemanticType::builtin(BuiltinTypeKind::Float64),
                  std::nullopt}};
  const auto copy = copyAggregateValue(*f.context, values, registry,
                                       ValueInstanceId{63},
                                       ValueInstanceId{70}, mint);
  if (!expect(copy.has_value()))
    return false;
  ok &= expect(copy->records.size() == 2);
  ok &= expect(copy->records[0].value == ValueInstanceId{70});
  ok &= expect(copy->records[1].value ==
               copy->records[0].children[0].value);
  return ok;
}

// Foreign-domain injection: a nominal type from a DIFFERENT context
// (different identity domain) is no authority here.
bool foreignDomainRejected() {
  Fixture f;
  Fixture foreign;
  bool ok = expect(f.context->nominalFormationSucceeded());
  ok &= expect(foreign.context->nominalFormationSucceeded());
  ok &= expect(f.context->identity() != foreign.context->identity());

  const std::array children{ValueInstanceId{31}, ValueInstanceId{32}};
  ok &= expect(!formAggregateValue(*f.context, foreign.typeOf("B"),
                                   ValueInstanceId{30}, children)
                    .has_value());
  return ok;
}

// ---------------------------------------------------------------------
// P4-D adversarial cases: ValueInstance <-> ValueRecord type coherence.
// ---------------------------------------------------------------------

// D01 + D06 + D08: a child ValueRecord whose type contradicts the
// aggregate graph rejects runtime validity and production Copy.
bool childValueRecordMismatchRejected() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const std::array children{ValueInstanceId{31}, ValueInstanceId{32}};
  const auto formed = formAggregateValue(*f.context, f.typeOf("B"),
                                         ValueInstanceId{30}, children);
  if (!expect(formed.has_value()))
    return false;
  const std::array registry{formed->record};

  // D01: graph says V31 : Float64; ValueRecord says VectorFloat64.
  const std::array wrongValues{
      ValueRecord{ValueInstanceId{30}, f.typeOf("B"), std::nullopt},
      ValueRecord{ValueInstanceId{31},
                  SemanticType::builtin(BuiltinTypeKind::VectorFloat64),
                  std::nullopt},
      ValueRecord{ValueInstanceId{32},
                  SemanticType::builtin(BuiltinTypeKind::Int64),
                  std::nullopt}};
  ok &= expect(!isAggregateValueRegistryCoherent(wrongValues, registry));
  Mint mint{40};
  ok &= expect(!copyAggregateValue(*f.context, wrongValues, registry,
                                   ValueInstanceId{30},
                                   ValueInstanceId{40}, mint)
                    .has_value());

  // D06: a subtler contradictory type fact (Int64 for a Float64
  // child) is equally rejected.
  const std::array foreignValues{
      ValueRecord{ValueInstanceId{30}, f.typeOf("B"), std::nullopt},
      ValueRecord{ValueInstanceId{31},
                  SemanticType::builtin(BuiltinTypeKind::Int64),
                  std::nullopt},
      ValueRecord{ValueInstanceId{32},
                  SemanticType::builtin(BuiltinTypeKind::Int64),
                  std::nullopt}};
  ok &= expect(!isAggregateValueRegistryCoherent(foreignValues,
                                                 registry));
  Mint mintAgain{40};
  ok &= expect(!copyAggregateValue(*f.context, foreignValues, registry,
                                   ValueInstanceId{30},
                                   ValueInstanceId{40}, mintAgain)
                    .has_value());
  return ok;
}

// D02: the parent ValueRecord type contradicts the aggregate record
// type.
bool parentValueRecordMismatchRejected() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const std::array children{ValueInstanceId{31}, ValueInstanceId{32}};
  const auto formed = formAggregateValue(*f.context, f.typeOf("B"),
                                         ValueInstanceId{30}, children);
  if (!expect(formed.has_value()))
    return false;
  const std::array registry{formed->record};

  // Graph says V30 : B; ValueRecord says V30 : A.
  const std::array wrongValues{
      ValueRecord{ValueInstanceId{30}, f.typeOf("A"), std::nullopt},
      ValueRecord{ValueInstanceId{31},
                  SemanticType::builtin(BuiltinTypeKind::Float64),
                  std::nullopt},
      ValueRecord{ValueInstanceId{32},
                  SemanticType::builtin(BuiltinTypeKind::Int64),
                  std::nullopt}};
  ok &= expect(!isAggregateValueRegistryCoherent(wrongValues, registry));
  Mint mint{40};
  ok &= expect(!copyAggregateValue(*f.context, wrongValues, registry,
                                   ValueInstanceId{30},
                                   ValueInstanceId{40}, mint)
                    .has_value());
  return ok;
}

// D03: nested child mismatch at the ValueRecord layer. The aggregate
// graph itself is P4-C coherent (carrier type == nested record type);
// only the ValueRecord disagrees.
bool nestedValueRecordMismatchRejected() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const std::array innerChildren{ValueInstanceId{61}};
  const auto inner = formAggregateValue(*f.context, f.typeOf("A"),
                                        ValueInstanceId{60},
                                        innerChildren);
  const std::array outerChildren{ValueInstanceId{60},
                                 ValueInstanceId{62}};
  const auto outer = formAggregateValue(*f.context, f.typeOf("N"),
                                        ValueInstanceId{63},
                                        outerChildren);
  if (!expect(inner.has_value() && outer.has_value()))
    return false;
  const std::array registry{outer->record, inner->record};
  ok &= expect(isAggregateRegistryTypeCoherent(registry));

  // Carrier and nested record agree (A); the ValueRecord claims M.
  const std::array wrongValues{
      ValueRecord{ValueInstanceId{63}, f.typeOf("N"), std::nullopt},
      ValueRecord{ValueInstanceId{60}, f.typeOf("M"), std::nullopt},
      ValueRecord{ValueInstanceId{61},
                  SemanticType::builtin(BuiltinTypeKind::Float64),
                  std::nullopt},
      ValueRecord{ValueInstanceId{62},
                  SemanticType::builtin(BuiltinTypeKind::Float64),
                  std::nullopt}};
  ok &= expect(!isAggregateValueRegistryCoherent(wrongValues, registry));
  Mint mint{70};
  ok &= expect(!copyAggregateValue(*f.context, wrongValues, registry,
                                   ValueInstanceId{63},
                                   ValueInstanceId{70}, mint)
                    .has_value());
  return ok;
}

// D04 + D05: correct child ValueRecords accept; StorageObject presence
// never changes the type-coherence result.
bool storageIndependentCoherenceAccepted() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const std::array children{ValueInstanceId{31}, ValueInstanceId{32}};
  const auto formed = formAggregateValue(*f.context, f.typeOf("B"),
                                         ValueInstanceId{30}, children);
  if (!expect(formed.has_value()))
    return false;
  const std::array registry{formed->record};

  const std::array noStorage{
      ValueRecord{ValueInstanceId{30}, f.typeOf("B"), std::nullopt},
      ValueRecord{ValueInstanceId{31},
                  SemanticType::builtin(BuiltinTypeKind::Float64),
                  std::nullopt},
      ValueRecord{ValueInstanceId{32},
                  SemanticType::builtin(BuiltinTypeKind::Int64),
                  std::nullopt}};
  const std::array withStorage{
      ValueRecord{ValueInstanceId{30}, f.typeOf("B"),
                  StorageObjectId{7}},
      ValueRecord{ValueInstanceId{31},
                  SemanticType::builtin(BuiltinTypeKind::Float64),
                  std::nullopt},
      ValueRecord{ValueInstanceId{32},
                  SemanticType::builtin(BuiltinTypeKind::Int64),
                  StorageObjectId{9}}};
  ok &= expect(isAggregateValueRegistryCoherent(noStorage, registry));
  ok &= expect(isAggregateValueRegistryCoherent(withStorage, registry));
  return ok;
}

// D07: production Move rejects child ValueRecord incoherence even when
// the root type and external cleanup are correct.
bool moveRejectsChildValueIncoherence() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const std::array children{ValueInstanceId{41}};
  const auto formed = formAggregateValue(*f.context, f.typeOf("M"),
                                         ValueInstanceId{40}, children);
  if (!expect(formed.has_value()))
    return false;
  const std::array registry{formed->record};

  const std::array wrongValues{
      ValueRecord{ValueInstanceId{40}, f.typeOf("M"), std::nullopt},
      ValueRecord{ValueInstanceId{41},
                  SemanticType::builtin(BuiltinTypeKind::Float64),
                  std::nullopt}};
  const std::array cleanup{
      CleanupObligation{ValueInstanceId{40}, CleanupScopeId{1},
                        BindingId{1}, true}};
  const BindingFact source{BindingId{1}, f.typeOf("M"),
                           InitState::Initialized,
                           IdentityState::exact(ValueInstanceId{40})};
  const BindingFact destination{BindingId{2}, f.typeOf("M"),
                                InitState::Uninitialized,
                                IdentityState::none()};
  ok &= expect(!moveAggregateValue(*f.context, wrongValues, cleanup,
                                   registry, source, destination)
                    .has_value());
  return ok;
}

// D09: cleanup retirement rejects child ValueRecord incoherence.
bool retireRejectsChildValueIncoherence() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const std::array children{ValueInstanceId{41}};
  const auto formed = formAggregateValue(*f.context, f.typeOf("M"),
                                         ValueInstanceId{40}, children);
  if (!expect(formed.has_value()))
    return false;
  const std::array registry{formed->record};

  const std::array wrongValues{
      ValueRecord{ValueInstanceId{40}, f.typeOf("M"), std::nullopt},
      ValueRecord{ValueInstanceId{41},
                  SemanticType::builtin(BuiltinTypeKind::Int64),
                  std::nullopt}};
  const std::array cleanup{
      CleanupObligation{ValueInstanceId{40}, CleanupScopeId{1},
                        BindingId{1}, true}};
  ok &= expect(!retireAggregateCleanup(*f.context, wrongValues, cleanup,
                                       formed->childObligations,
                                       registry, ValueInstanceId{40},
                                       BindingId{1})
                    .has_value());
  return ok;
}

// D10: a correct complete aggregate passes retirement (exactly-once
// discharge preserved).
bool correctCompleteAggregateAccepted() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const std::array children{ValueInstanceId{41}};
  const auto formed = formAggregateValue(*f.context, f.typeOf("M"),
                                         ValueInstanceId{40}, children);
  if (!expect(formed.has_value()))
    return false;
  const std::array registry{formed->record};
  const std::array values{
      ValueRecord{ValueInstanceId{40}, f.typeOf("M"), std::nullopt},
      ValueRecord{ValueInstanceId{41},
                  SemanticType::builtin(BuiltinTypeKind::VectorFloat64),
                  std::nullopt}};
  ok &= expect(isAggregateValueRegistryCoherent(values, registry));

  const std::array cleanup{
      CleanupObligation{ValueInstanceId{40}, CleanupScopeId{1},
                        BindingId{1}, true}};
  const auto retired = retireAggregateCleanup(
      *f.context, values, cleanup, formed->childObligations, registry,
      ValueInstanceId{40}, BindingId{1});
  if (!expect(retired.has_value()))
    return false;
  ok &= expect(retired->retiredExternalCleanup.has_value());
  ok &= expect(retired->retiredChildObligations.size() == 1);
  return ok;
}

// D11: a missing parent ValueRecord cannot count as coherent; runtime
// operations reject the fragment.
bool missingParentValueRecordRejected() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const std::array children{ValueInstanceId{31}, ValueInstanceId{32}};
  const auto formed = formAggregateValue(*f.context, f.typeOf("B"),
                                         ValueInstanceId{30}, children);
  if (!expect(formed.has_value()))
    return false;
  const std::array registry{formed->record};

  const std::array childOnlyValues{
      ValueRecord{ValueInstanceId{31},
                  SemanticType::builtin(BuiltinTypeKind::Float64),
                  std::nullopt},
      ValueRecord{ValueInstanceId{32},
                  SemanticType::builtin(BuiltinTypeKind::Int64),
                  std::nullopt}};
  ok &= expect(
      !isAggregateValueRegistryCoherent(childOnlyValues, registry));
  Mint mint{40};
  ok &= expect(!copyAggregateValue(*f.context, childOnlyValues,
                                   registry, ValueInstanceId{30},
                                   ValueInstanceId{40}, mint)
                    .has_value());
  return ok;
}

// D12: a missing child ValueRecord cannot silently count as type
// coherence.
bool missingChildValueRecordRejected() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const std::array children{ValueInstanceId{31}, ValueInstanceId{32}};
  const auto formed = formAggregateValue(*f.context, f.typeOf("B"),
                                         ValueInstanceId{30}, children);
  if (!expect(formed.has_value()))
    return false;
  const std::array registry{formed->record};

  const std::array partialValues{
      ValueRecord{ValueInstanceId{30}, f.typeOf("B"), std::nullopt},
      ValueRecord{ValueInstanceId{31},
                  SemanticType::builtin(BuiltinTypeKind::Float64),
                  std::nullopt}};
  ok &= expect(!isAggregateValueRegistryCoherent(partialValues,
                                                 registry));
  Mint mint{40};
  ok &= expect(!copyAggregateValue(*f.context, partialValues, registry,
                                   ValueInstanceId{30},
                                   ValueInstanceId{40}, mint)
                    .has_value());
  return ok;
}

// D13: fresh Copy output publication law — the result carries one
// authoritative ValueRecord delta per fresh identity, and composing
// source state + deltas yields a fully runtime-valid combined state.
bool freshCopyPublicationLaw() {
  Fixture f;
  bool ok = expect(f.context->nominalFormationSucceeded());
  const std::array children{ValueInstanceId{31}, ValueInstanceId{32}};
  const auto formed = formAggregateValue(*f.context, f.typeOf("B"),
                                         ValueInstanceId{30}, children);
  if (!expect(formed.has_value()))
    return false;
  const std::array registry{formed->record};
  const std::array values{
      ValueRecord{ValueInstanceId{30}, f.typeOf("B"), std::nullopt},
      ValueRecord{ValueInstanceId{31},
                  SemanticType::builtin(BuiltinTypeKind::Float64),
                  std::nullopt},
      ValueRecord{ValueInstanceId{32},
                  SemanticType::builtin(BuiltinTypeKind::Int64),
                  std::nullopt}};

  Mint mint{34};
  const auto copy = copyAggregateValue(*f.context, values, registry,
                                       ValueInstanceId{30},
                                       ValueInstanceId{33}, mint);
  if (!expect(copy.has_value()))
    return false;
  ok &= expect(copy->createdValues.size() == 3);
  ok &= expect(copy->createdValues[0].value == ValueInstanceId{33});
  ok &= expect(copy->createdValues[0].type == f.typeOf("B"));
  ok &= expect(!copy->createdValues[0].storage.has_value());
  ok &= expect(copy->createdValues[1].type ==
               SemanticType::builtin(BuiltinTypeKind::Float64));
  ok &= expect(copy->createdValues[2].type ==
               SemanticType::builtin(BuiltinTypeKind::Int64));

  // Composition: source state + copy deltas = runtime-valid combined
  // state (both source and copy graphs coherent, authority intact).
  std::vector<ValueRecord> combinedValues(values.begin(), values.end());
  combinedValues.insert(combinedValues.end(),
                        copy->createdValues.begin(),
                        copy->createdValues.end());
  std::vector<AggregateValueRecord> combinedRegistry{formed->record,
                                                     copy->records[0]};
  ok &= expect(isAggregateValueRegistryCoherent(combinedValues,
                                                combinedRegistry));
  ok &= expect(isAggregateRegistryAuthoritativelyConsistent(
      *f.context, combinedRegistry));
  return ok;
}

} // namespace

int main() {
  bool ok = true;
  ok &= emptySchemaForgeryRejected();
  ok &= foreignSchemaForgeryRejected();
  ok &= wrongFieldTypeForgeryRejected();
  ok &= wrongFieldSemanticsForgeryRejected();
  ok &= missingFieldForgeryRejected();
  ok &= extraOrForeignFieldForgeryRejected();
  ok &= correctAuthoritativeSchemaAccepted();
  ok &= moveAggregateCopyForgeryRejected();
  ok &= copyAggregateMoveForgeryRejected();
  ok &= cleanupTrueForgeryRejected();
  ok &= cleanupFalseForgeryRejected();
  ok &= authoritativeCopyPasses();
  ok &= authoritativeMovePasses();
  ok &= validNestedAggregatePasses();
  ok &= foreignDomainRejected();
  ok &= childValueRecordMismatchRejected();
  ok &= parentValueRecordMismatchRejected();
  ok &= nestedValueRecordMismatchRejected();
  ok &= storageIndependentCoherenceAccepted();
  ok &= moveRejectsChildValueIncoherence();
  ok &= retireRejectsChildValueIncoherence();
  ok &= correctCompleteAggregateAccepted();
  ok &= missingParentValueRecordRejected();
  ok &= missingChildValueRecordRejected();
  ok &= freshCopyPublicationLaw();

  if (!ok || failureCount != 0) {
    std::cerr << "PHASE4A_AGGREGATE_EVIDENCE_FAIL assertions="
              << assertionCount << " failures=" << failureCount << "\n";
    return 1;
  }

  std::cout << "PHASE4A_AGGREGATE_EVIDENCE_PASS assertions="
            << assertionCount << "\n";
  return 0;
}
