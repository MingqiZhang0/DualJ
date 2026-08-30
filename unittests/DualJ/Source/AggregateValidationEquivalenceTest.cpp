// DualJ F7-3I0 — differential aggregate-validator oracle harness.
//
// This suite pins the EXACT current behavior of the six whole-world
// QV-010 validators (see docs/DUALJ_F7_3_QV010_PREDICATE_AND_COMPLEXITY_RESEARCH.md):
//
//   QV3-01  isValueRegistryWellFormed
//   QV3-02  isAggregateRegistryWellFormed
//   QV3-03  isAggregateRegistryTypeCoherent
//   QV3-04  isAggregateValueRegistryCoherent
//   QV3-05  isAggregateChildCleanupRegistryWellFormed
//   QV3-06  isAggregateRegistryAuthoritativelyConsistent
//
// against TEST-LOCAL frozen reference implementations. The references are
// literal, deliberately slow copies of the v0.0.2 algorithm bodies. They
// exist so a future fast-full validator (F7-3 Candidate A) can be
// differentially tested: reference(world) == production(world) on every
// world, including arbitrary/adversarial spans, because the span
// validators are the fail-closed authority for unproven input.
//
// F7-3I1 replaced the production bodies with exact-equivalent fast
// algorithms; this harness pinned them against the references. F7-3I3
// added the THIRD path: the scratch-aware detail overloads sharing one
// ephemeral AggregateValidationScratch (the actual QV-010 hot path), plus
// a whole-chain comparison that pins both the final boolean and the
// first-failing-validator index of the short-circuit chain.
//
// The references must remain algorithmically independent from the future
// fast path: they never call production helpers, and production never
// calls them. Do NOT "improve" them.

#include "DualJ/Source/SourceAggregateSemantics.h"

#include <algorithm>
#include <cstdint>
#include <iostream>
#include <optional>
#include <source_location>
#include <string>
#include <string_view>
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
    std::cerr << "failed oracle assertion at line " << location.line()
              << "\n";
  }
  return condition;
}

[[nodiscard]] bool expectNamed(bool condition, const std::string &name) {
  ++assertionCount;
  if (!condition) {
    ++failureCount;
    std::cerr << "failed oracle case: " << name << "\n";
  }
  return condition;
}

// =====================================================================
// REFERENCE ORACLE FOR F7-3
// copied/frozen from v0.0.2 / F7-3R0
// must remain algorithmically independent from the future fast path
//
// Each reference* function below is a LITERAL copy of the current
// production body (only renamed). Intentionally slow. Do not optimize.
// =====================================================================

// Frozen from include/DualJ/Semantics/SemanticState.h
// isValueRegistryWellFormed (span overload).
[[nodiscard]] bool referenceIsValueRegistryWellFormed(
    std::span<const ValueRecord> valueRegistry) {
  for (std::size_t i = 0; i < valueRegistry.size(); ++i) {
    for (std::size_t j = i + 1; j < valueRegistry.size(); ++j) {
      if (valueRegistry[i].value == valueRegistry[j].value)
        return false;
    }
  }

  return true;
}

// Frozen from include/DualJ/Semantics/AggregateValueSemantics.h
// findAggregateRecord.
[[nodiscard]] const AggregateValueRecord *referenceFindAggregateRecord(
    std::span<const AggregateValueRecord> aggregateRegistry,
    ValueInstanceId parent) {
  for (const auto &record : aggregateRegistry)
    if (record.value == parent)
      return &record;
  return nullptr;
}

// Frozen from include/DualJ/Semantics/AggregateValueSemantics.h
// isAggregateRegistryWellFormed.
[[nodiscard]] bool referenceIsAggregateRegistryWellFormed(
    std::span<const AggregateValueRecord> aggregateRegistry) {
  for (std::size_t i = 0; i < aggregateRegistry.size(); ++i) {
    const auto &record = aggregateRegistry[i];
    for (std::size_t j = i + 1; j < aggregateRegistry.size(); ++j)
      if (record.value == aggregateRegistry[j].value)
        return false;
    for (std::size_t c = 0; c < record.children.size(); ++c) {
      if (record.children[c].value == record.value)
        return false;
      for (std::size_t d = c + 1; d < record.children.size(); ++d)
        if (record.children[c].field == record.children[d].field ||
            record.children[c].value == record.children[d].value)
          return false;
      for (std::size_t j = 0; j < aggregateRegistry.size(); ++j) {
        if (j == i)
          continue;
        for (const auto &other : aggregateRegistry[j].children)
          if (other.value == record.children[c].value)
            return false; // a child value has exactly one owner
      }
    }
  }

  // Acyclicity: follow owner links (record -> the record that owns its
  // parent value as a child) at most size() steps.
  for (std::size_t start = 0; start < aggregateRegistry.size(); ++start) {
    ValueInstanceId current = aggregateRegistry[start].value;
    for (std::size_t step = 0; step <= aggregateRegistry.size(); ++step) {
      std::optional<ValueInstanceId> next;
      for (const auto &record : aggregateRegistry)
        for (const auto &child : record.children)
          if (child.value == current)
            next = record.value;
      if (!next.has_value())
        break; // reached a root: acyclic from this start
      current = *next;
      if (step == aggregateRegistry.size())
        return false; // chain longer than the registry: cycle
    }
  }
  return true;
}

// Frozen from include/DualJ/Semantics/AggregateValueSemantics.h
// isAggregateRegistryTypeCoherent.
[[nodiscard]] bool referenceIsAggregateRegistryTypeCoherent(
    std::span<const AggregateValueRecord> aggregateRegistry) {
  for (const auto &record : aggregateRegistry) {
    if (!record.type.asNominal().has_value())
      return false; // aggregate record root type must be nominal
    for (const auto &child : record.children) {
      const auto *childRecord =
          referenceFindAggregateRecord(aggregateRegistry, child.value);
      if (child.type.asNominal().has_value()) {
        if (childRecord == nullptr)
          return false; // nominal child missing its aggregate record
        if (childRecord->type != child.type)
          return false; // nested declared type != nested record type
      } else if (childRecord != nullptr) {
        return false; // builtin child masquerading as aggregate parent
      }
    }
  }
  return true;
}

// Frozen from include/DualJ/Semantics/AggregateValueSemantics.h
// isAggregateChildCleanupRegistryWellFormed.
[[nodiscard]] bool referenceIsAggregateChildCleanupRegistryWellFormed(
    std::span<const AggregateChildCleanupObligation> obligations) {
  for (std::size_t i = 0; i < obligations.size(); ++i)
    for (std::size_t j = i + 1; j < obligations.size(); ++j)
      if (obligations[i].child == obligations[j].child)
        return false;
  return true;
}

// Frozen from include/DualJ/Semantics/AggregateValueSemantics.h
// isAggregateValueRegistryCoherent (calls the frozen reference QV3-01,
// never the production helper).
[[nodiscard]] bool referenceIsAggregateValueRegistryCoherent(
    std::span<const ValueRecord> valueRegistry,
    std::span<const AggregateValueRecord> aggregateRegistry) {
  if (!referenceIsValueRegistryWellFormed(valueRegistry))
    return false;
  const auto typeOf = [&valueRegistry](ValueInstanceId value)
      -> std::optional<SemanticType> {
    for (const auto &record : valueRegistry)
      if (record.value == value)
        return record.type;
    return std::nullopt;
  };
  for (const auto &record : aggregateRegistry) {
    const auto parentType = typeOf(record.value);
    if (!parentType.has_value() || *parentType != record.type)
      return false;
    for (const auto &child : record.children) {
      const auto childType = typeOf(child.value);
      if (!childType.has_value() || *childType != child.type)
        return false;
    }
  }
  return true;
}

// Frozen from include/DualJ/Source/SourceAggregateSemantics.h
// findAuthoritativeNominalDescriptor.
[[nodiscard]] const SourceNominalTypeDescriptor *
referenceFindAuthoritativeNominalDescriptor(
    const SourceProgramTypeContext &context, SemanticType type) {
  const auto nominal = type.asNominal();
  if (!nominal.has_value())
    return nullptr;
  for (const auto &descriptor : context.nominalTypes())
    if (descriptor.state == SourceNominalFormationState::Finalized &&
        descriptor.instance == *nominal)
      return &descriptor;
  return nullptr;
}

// Frozen from include/DualJ/Source/SourceAggregateSemantics.h
// deriveAuthoritativeAggregateSchema.
[[nodiscard]] std::optional<std::vector<AggregateFieldSchema>>
referenceDeriveAuthoritativeAggregateSchema(
    const SourceProgramTypeContext &context, SemanticType type) {
  const auto *descriptor =
      referenceFindAuthoritativeNominalDescriptor(context, type);
  if (descriptor == nullptr)
    return std::nullopt;

  std::vector<AggregateFieldSchema> schema;
  schema.reserve(descriptor->fields.size());
  for (const auto &field : descriptor->fields) {
    const auto fieldSemantics = context.typeSemantics(field.type);
    if (!fieldSemantics.has_value())
      return std::nullopt;
    schema.push_back(AggregateFieldSchema{field.id, field.type,
                                          *fieldSemantics});
  }
  return schema;
}

// Frozen from include/DualJ/Source/SourceAggregateSemantics.h
// isAggregateRegistryAuthoritativelyConsistent (uses the frozen reference
// schema derivation, never the production helper).
[[nodiscard]] bool referenceIsAggregateRegistryAuthoritativelyConsistent(
    const SourceProgramTypeContext &context,
    std::span<const AggregateValueRecord> aggregateRegistry) {
  for (const auto &record : aggregateRegistry) {
    const auto schema =
        referenceDeriveAuthoritativeAggregateSchema(context, record.type);
    if (!schema.has_value())
      return false;
    if (schema->size() != record.children.size())
      return false;
    for (std::size_t i = 0; i < schema->size(); ++i) {
      const auto &expected = (*schema)[i];
      const auto &actual = record.children[i];
      if (actual.field != expected.field ||
          actual.type != expected.type ||
          actual.semantics != expected.semantics)
        return false;
    }
  }
  return true;
}

// =====================================================================
// World model + six-bit predicate vectors
// =====================================================================

struct OracleWorld {
  std::vector<ValueRecord> values;
  std::vector<AggregateValueRecord> graph;
  std::vector<AggregateChildCleanupObligation> cleanup;
};

struct PredicateBits {
  bool qv01;
  bool qv02;
  bool qv03;
  bool qv04;
  bool qv05;
  bool qv06;

  friend bool operator==(const PredicateBits &,
                         const PredicateBits &) = default;
};

[[nodiscard]] PredicateBits
evaluateProduction(const SourceProgramTypeContext &context,
                   const OracleWorld &world) {
  return PredicateBits{
      isValueRegistryWellFormed(world.values),
      isAggregateRegistryWellFormed(world.graph),
      isAggregateRegistryTypeCoherent(world.graph),
      isAggregateValueRegistryCoherent(world.values, world.graph),
      isAggregateChildCleanupRegistryWellFormed(world.cleanup),
      isAggregateRegistryAuthoritativelyConsistent(context, world.graph)};
}

[[nodiscard]] PredicateBits
evaluateReference(const SourceProgramTypeContext &context,
                  const OracleWorld &world) {
  return PredicateBits{
      referenceIsValueRegistryWellFormed(world.values),
      referenceIsAggregateRegistryWellFormed(world.graph),
      referenceIsAggregateRegistryTypeCoherent(world.graph),
      referenceIsAggregateValueRegistryCoherent(world.values, world.graph),
      referenceIsAggregateChildCleanupRegistryWellFormed(world.cleanup),
      referenceIsAggregateRegistryAuthoritativelyConsistent(context,
                                                            world.graph)};
}

// F7-3I3 THIRD PATH: the scratch-aware production overloads (the ones the
// QV-010 hot path actually runs), sharing one ephemeral
// AggregateValidationScratch built from the world. The scratch is derived
// lookup data only; validity is still decided by the validators. QV3-05
// and QV3-06 are intentionally the ordinary standalone calls, exactly as
// wired in instantiateAggregateResultValue.
[[nodiscard]] PredicateBits
evaluateScratch(const SourceProgramTypeContext &context,
                const OracleWorld &world) {
  const auto scratch =
      dualj::semantics::detail::buildAggregateValidationScratch(
          world.values, world.graph);
  return PredicateBits{
      dualj::semantics::detail::isValueRegistryWellFormed(scratch),
      dualj::semantics::detail::isAggregateRegistryWellFormed(world.graph,
                                                              scratch),
      dualj::semantics::detail::isAggregateRegistryTypeCoherent(world.graph,
                                                                scratch),
      dualj::semantics::detail::isAggregateValueRegistryCoherent(world.graph,
                                                                 scratch),
      isAggregateChildCleanupRegistryWellFormed(world.cleanup),
      isAggregateRegistryAuthoritativelyConsistent(context, world.graph)};
}

// Whole-chain comparison with the first-failing-validator index (test-only
// bookkeeping; production emits a single generic diagnostic regardless).
// firstFailure is 0..5 for QV3-01..QV3-06, or 6 when every validator
// accepts.
struct ChainResult {
  bool accepted;
  int firstFailure;

  friend bool operator==(const ChainResult &, const ChainResult &) = default;
};

[[nodiscard]] ChainResult
referenceChain(const SourceProgramTypeContext &context,
               const OracleWorld &world) {
  if (!referenceIsValueRegistryWellFormed(world.values))
    return {false, 0};
  if (!referenceIsAggregateRegistryWellFormed(world.graph))
    return {false, 1};
  if (!referenceIsAggregateRegistryTypeCoherent(world.graph))
    return {false, 2};
  if (!referenceIsAggregateValueRegistryCoherent(world.values, world.graph))
    return {false, 3};
  if (!referenceIsAggregateChildCleanupRegistryWellFormed(world.cleanup))
    return {false, 4};
  if (!referenceIsAggregateRegistryAuthoritativelyConsistent(context,
                                                             world.graph))
    return {false, 5};
  return {true, 6};
}

// The exact hot-path chain shape: one shared scratch build, then
// scratch-aware QV3-01..QV3-04, ordinary QV3-05, ordinary QV3-06, same
// short-circuit order.
[[nodiscard]] ChainResult
scratchChain(const SourceProgramTypeContext &context,
             const OracleWorld &world) {
  const auto scratch =
      dualj::semantics::detail::buildAggregateValidationScratch(
          world.values, world.graph);
  if (!dualj::semantics::detail::isValueRegistryWellFormed(scratch))
    return {false, 0};
  if (!dualj::semantics::detail::isAggregateRegistryWellFormed(world.graph,
                                                               scratch))
    return {false, 1};
  if (!dualj::semantics::detail::isAggregateRegistryTypeCoherent(world.graph,
                                                                 scratch))
    return {false, 2};
  if (!dualj::semantics::detail::isAggregateValueRegistryCoherent(world.graph,
                                                                  scratch))
    return {false, 3};
  if (!isAggregateChildCleanupRegistryWellFormed(world.cleanup))
    return {false, 4};
  if (!isAggregateRegistryAuthoritativelyConsistent(context, world.graph))
    return {false, 5};
  return {true, 6};
}

[[nodiscard]] std::string bitsString(const PredicateBits &bits) {
  std::string result;
  result += bits.qv01 ? '1' : '0';
  result += bits.qv02 ? '1' : '0';
  result += bits.qv03 ? '1' : '0';
  result += bits.qv04 ? '1' : '0';
  result += bits.qv05 ? '1' : '0';
  result += bits.qv06 ? '1' : '0';
  return result;
}

// =====================================================================
// Fixture: the actual current type authority (no mocks).
// =====================================================================

constexpr std::string_view kHeader = R"duj(struct Position
  Float64 x
  Float64 y
end

struct State
  VectorFloat64 psi
end

struct Inner
  Float64 x
end

struct Outer
  Inner inner
  Float64 x
end

struct Empty
end
)duj";

struct Fixture {
  SourceProgramTypeContext context;

  Fixture() { context.formNominalTypes(parseDualJSource(kHeader)); }

  [[nodiscard]] const SourceNominalTypeDescriptor *
  desc(std::string_view name) const {
    return context.findNominalType(name);
  }

  [[nodiscard]] SemanticType
  type(const SourceNominalTypeDescriptor *descriptor) const {
    return SemanticType::nominal(descriptor->instance);
  }

  [[nodiscard]] TypeSemantics semanticsOf(SemanticType semanticType) const {
    const auto semantics = context.typeSemantics(semanticType);
    return semantics.value(); // fixture types are always resolvable
  }

  [[nodiscard]] AggregateChildValue
  child(const SourceNominalTypeDescriptor *owner, std::size_t fieldIndex,
        ValueInstanceId value) const {
    const auto &field = owner->fields[fieldIndex];
    return AggregateChildValue{field.id, value, field.type,
                               semanticsOf(field.type)};
  }

  // One schema-valid Position record: parent p, children (cx, cy).
  [[nodiscard]] AggregateValueRecord
  positionRecord(ValueInstanceId parent, ValueInstanceId cx,
                 ValueInstanceId cy) const {
    const auto *position = desc("Position");
    return AggregateValueRecord{
        parent, type(position), {child(position, 0, cx), child(position, 1, cy)}};
  }

  // One schema-valid State record (cleanup-bearing VectorFloat64 field).
  [[nodiscard]] AggregateValueRecord
  stateRecord(ValueInstanceId parent, ValueInstanceId psi) const {
    const auto *state = desc("State");
    return AggregateValueRecord{parent, type(state),
                                {child(state, 0, psi)}};
  }

  // One schema-valid nested Outer record: Outer o -> (Inner i, Float64 x),
  // plus the nested Inner record i -> Float64 ix.
  [[nodiscard]] std::vector<AggregateValueRecord>
  outerRecords(ValueInstanceId outer, ValueInstanceId inner,
               ValueInstanceId innerX, ValueInstanceId outerX) const {
    const auto *outerDesc = desc("Outer");
    const auto *innerDesc = desc("Inner");
    return {
        AggregateValueRecord{outer, type(outerDesc),
                             {child(outerDesc, 0, inner),
                              child(outerDesc, 1, outerX)}},
        AggregateValueRecord{inner, type(innerDesc),
                             {child(innerDesc, 0, innerX)}},
    };
  }

  // The valid flat world: one Position aggregate (ids 100/101/102).
  [[nodiscard]] OracleWorld flatWorld() const {
    const auto *position = desc("Position");
    return OracleWorld{
        {ValueRecord{ValueInstanceId{100}, type(position), std::nullopt},
         ValueRecord{ValueInstanceId{101},
                     SemanticType::builtin(BuiltinTypeKind::Float64),
                     std::nullopt},
         ValueRecord{ValueInstanceId{102},
                     SemanticType::builtin(BuiltinTypeKind::Float64),
                     std::nullopt}},
        {positionRecord(ValueInstanceId{100}, ValueInstanceId{101},
                        ValueInstanceId{102})},
        {}};
  }
};

[[nodiscard]] ValueRecord floatValue(std::uint64_t id) {
  return ValueRecord{ValueInstanceId{id},
                     SemanticType::builtin(BuiltinTypeKind::Float64),
                     std::nullopt};
}

[[nodiscard]] ValueRecord typedValue(std::uint64_t id, SemanticType type) {
  return ValueRecord{ValueInstanceId{id}, type, std::nullopt};
}

// =====================================================================
// Handwritten cases: exact six-bit expectations pinned per validator.
// Each validator is called INDIVIDUALLY, so an earlier failing validator
// can never mask a later one.
// =====================================================================

struct PinnedCase {
  std::string name;
  OracleWorld world;
  PredicateBits expected;
};

constexpr PredicateBits kAllTrue{true, true, true, true, true, true};

[[nodiscard]] std::vector<PinnedCase>
buildPinnedCases(const Fixture &f) {
  std::vector<PinnedCase> cases;
  const auto add = [&cases](std::string name, OracleWorld world,
                            PredicateBits expected) {
    cases.push_back(PinnedCase{std::move(name), std::move(world), expected});
  };
  const auto *position = f.desc("Position");
  const auto *state = f.desc("State");
  const auto *inner = f.desc("Inner");
  const auto *outer = f.desc("Outer");
  const auto *emptyStruct = f.desc("Empty");
  const auto positionType = f.type(position);
  const auto stateType = f.type(state);
  const auto innerType = f.type(inner);
  const auto outerType = f.type(outer);
  const auto emptyType = f.type(emptyStruct);
  const auto floatType = SemanticType::builtin(BuiltinTypeKind::Float64);
  const auto intType = SemanticType::builtin(BuiltinTypeKind::Int64);
  const auto semFloat = f.semanticsOf(floatType);
  const auto semInt = f.semanticsOf(intType);
  const auto semPosition = f.semanticsOf(positionType);
  const auto semOuter = f.semanticsOf(outerType);

  // ------------------------- valid worlds -------------------------
  add("valid/empty", OracleWorld{{}, {}, {}}, kAllTrue);

  add("valid/scalar-only",
      OracleWorld{{floatValue(1), floatValue(2), floatValue(3)}, {}, {}},
      kAllTrue);

  add("valid/flat-position", f.flatWorld(), kAllTrue);

  add("valid/empty-struct",
      OracleWorld{{typedValue(300, emptyType)},
                  {AggregateValueRecord{ValueInstanceId{300}, emptyType, {}}},
                  {}},
      kAllTrue);

  {
    // Several disjoint aggregates: Position + State (cleanup-bearing).
    auto world = f.flatWorld();
    world.values.push_back(typedValue(110, stateType));
    world.values.push_back(
        typedValue(111, SemanticType::builtin(BuiltinTypeKind::VectorFloat64)));
    world.graph.push_back(
        f.stateRecord(ValueInstanceId{110}, ValueInstanceId{111}));
    world.cleanup.push_back(AggregateChildCleanupObligation{
        ValueInstanceId{111}, ValueInstanceId{110}, true});
    add("valid/disjoint-aggregates+cleanup", std::move(world), kAllTrue);
  }

  {
    // Nested aggregate tree: Outer -> Inner -> Float64.
    OracleWorld world{
        {typedValue(200, outerType), typedValue(201, innerType),
         floatValue(202), floatValue(203)},
        f.outerRecords(ValueInstanceId{200}, ValueInstanceId{201},
                       ValueInstanceId{202}, ValueInstanceId{203}),
        {}};
    add("valid/nested-tree", std::move(world), kAllTrue);
  }

  {
    // Deeper owner chain (p1 -> p2 -> p3), acyclic. The nominal carriers
    // deliberately violate the Position schema, so QV3-06 must reject
    // while QV3-02's acyclicity walk must ACCEPT the deep chain.
    const auto field0 = position->fields[0].id;
    OracleWorld world{
        {typedValue(140, positionType), typedValue(141, positionType),
         typedValue(142, positionType), floatValue(143), floatValue(144)},
        {AggregateValueRecord{
             ValueInstanceId{140}, positionType,
             {AggregateChildValue{field0, ValueInstanceId{141},
                                  positionType, semPosition}}},
         AggregateValueRecord{
             ValueInstanceId{141}, positionType,
             {AggregateChildValue{field0, ValueInstanceId{142},
                                  positionType, semPosition}}},
         f.positionRecord(ValueInstanceId{142}, ValueInstanceId{143},
                          ValueInstanceId{144})},
        {}};
    add("valid/deep-owner-chain(qv06-rejects)",
        std::move(world),
        PredicateBits{true, true, true, true, true, false});
  }

  {
    // Cleanup-bearing aggregate (State with active psi obligation).
    OracleWorld world{
        {typedValue(110, stateType),
         typedValue(111,
                    SemanticType::builtin(BuiltinTypeKind::VectorFloat64))},
        {f.stateRecord(ValueInstanceId{110}, ValueInstanceId{111})},
        {AggregateChildCleanupObligation{ValueInstanceId{111},
                                         ValueInstanceId{110}, true}}};
    add("valid/cleanup-bearing", std::move(world), kAllTrue);
  }

  // ------------------------- QV3-01 -------------------------
  add("qv01/duplicate-value-identity",
      OracleWorld{{floatValue(1), floatValue(1)}, {}, {}},
      PredicateBits{false, true, true, false, true, true});

  // F7-3I1 sort-based algorithm: unique identities in deliberately
  // scrambled (neither sorted nor publication) order must be accepted.
  add("qv01/valid-unique-scrambled-order",
      OracleWorld{{floatValue(7), floatValue(3), floatValue(9),
                   floatValue(1), floatValue(5)},
                  {},
                  {}},
      kAllTrue);

  // Duplicate identities separated by many records (adjacency only
  // appears after the sort).
  add("qv01/duplicate-separated-by-many",
      OracleWorld{{floatValue(10), floatValue(20), floatValue(30),
                   floatValue(40), floatValue(50), floatValue(60),
                   floatValue(70), floatValue(30)},
                  {},
                  {}},
      PredicateBits{false, true, true, false, true, true});

  // Duplicate identities at the two span ends.
  add("qv01/duplicate-first-and-last",
      OracleWorld{{floatValue(5), floatValue(1), floatValue(2),
                   floatValue(3), floatValue(5)},
                  {},
                  {}},
      PredicateBits{false, true, true, false, true, true});

  // ------------------------- QV3-02 -------------------------
  {
    auto world = f.flatWorld();
    world.graph.push_back(f.positionRecord(
        ValueInstanceId{100}, ValueInstanceId{101}, ValueInstanceId{102}));
    add("qv02/duplicate-aggregate-parent", std::move(world),
        PredicateBits{true, false, true, true, true, true});
  }

  {
    // Child == own parent: also a builtin-masquerade (QV3-03) and a
    // child type mismatch (QV3-04). Six-bit vector proves independence.
    OracleWorld world{
        {typedValue(100, positionType), floatValue(102)},
        {AggregateValueRecord{
            ValueInstanceId{100}, positionType,
            {f.child(position, 0, ValueInstanceId{100}),
             f.child(position, 1, ValueInstanceId{102})}}},
        {}};
    add("qv02/child-equals-own-parent", std::move(world),
        PredicateBits{true, false, false, false, true, true});
  }

  {
    // Duplicate FieldId inside one record.
    OracleWorld world{
        {typedValue(100, positionType), floatValue(101), floatValue(102)},
        {AggregateValueRecord{
            ValueInstanceId{100}, positionType,
            {f.child(position, 0, ValueInstanceId{101}),
             f.child(position, 0, ValueInstanceId{102})}}},
        {}};
    add("qv02/duplicate-field-id", std::move(world),
        PredicateBits{true, false, true, true, true, false});
  }

  {
    // Duplicate child value inside one record.
    OracleWorld world{
        {typedValue(100, positionType), floatValue(101)},
        {AggregateValueRecord{
            ValueInstanceId{100}, positionType,
            {f.child(position, 0, ValueInstanceId{101}),
             f.child(position, 1, ValueInstanceId{101})}}},
        {}};
    add("qv02/duplicate-child-inside-record", std::move(world),
        PredicateBits{true, false, true, true, true, true});
  }

  {
    // Shared child across two parents (single-owner violation).
    auto world = f.flatWorld();
    world.values.push_back(typedValue(103, positionType));
    world.values.push_back(floatValue(104));
    world.graph.push_back(
        f.positionRecord(ValueInstanceId{103}, ValueInstanceId{101},
                         ValueInstanceId{104}));
    add("qv02/shared-child-across-parents", std::move(world),
        PredicateBits{true, false, true, true, true, true});
  }

  {
    // Two-node owner cycle (nominal carriers keep QV3-03/QV3-04 green;
    // the schema mismatch is confined to QV3-06).
    const auto outerInnerField = outer->fields[0].id;
    OracleWorld world{
        {typedValue(120, outerType), typedValue(121, outerType)},
        {AggregateValueRecord{
             ValueInstanceId{120}, outerType,
             {AggregateChildValue{outerInnerField, ValueInstanceId{121},
                                  outerType, semOuter}}},
         AggregateValueRecord{
             ValueInstanceId{121}, outerType,
             {AggregateChildValue{outerInnerField, ValueInstanceId{120},
                                  outerType, semOuter}}}},
        {}};
    add("qv02/two-node-owner-cycle", std::move(world),
        PredicateBits{true, false, true, true, true, false});
  }

  {
    // Owner cycle of length 3.
    const auto outerInnerField = outer->fields[0].id;
    const auto link = [&outerInnerField, &outerType,
                       &semOuter](std::uint64_t from, std::uint64_t to) {
      return AggregateValueRecord{
          ValueInstanceId{from}, outerType,
          {AggregateChildValue{outerInnerField, ValueInstanceId{to},
                               outerType, semOuter}}};
    };
    OracleWorld world{
        {typedValue(130, outerType), typedValue(131, outerType),
         typedValue(132, outerType)},
        {link(130, 131), link(131, 132), link(132, 130)},
        {}};
    add("qv02/three-node-owner-cycle", std::move(world),
        PredicateBits{true, false, true, true, true, false});
  }

  {
    // Duplicate parent identities separated by several valid records
    // (adjacency only appears after the parent sort).
    OracleWorld world{
        {typedValue(100, positionType), floatValue(101), floatValue(102),
         typedValue(110, stateType),
         typedValue(111,
                    SemanticType::builtin(BuiltinTypeKind::VectorFloat64)),
         typedValue(120, innerType), floatValue(121), floatValue(131),
         floatValue(132)},
        {f.positionRecord(ValueInstanceId{100}, ValueInstanceId{101},
                          ValueInstanceId{102}),
         f.stateRecord(ValueInstanceId{110}, ValueInstanceId{111}),
         AggregateValueRecord{ValueInstanceId{120}, innerType,
                              {f.child(inner, 0, ValueInstanceId{121})}},
         f.positionRecord(ValueInstanceId{100}, ValueInstanceId{131},
                          ValueInstanceId{132})},
        {}};
    add("qv02/duplicate-parent-far-apart", std::move(world),
        PredicateBits{true, false, true, true, true, true});
  }

  {
    // Shared child (101) owned by two records at opposite span ends.
    OracleWorld world{
        {typedValue(100, positionType), floatValue(101), floatValue(102),
         typedValue(110, stateType),
         typedValue(111,
                    SemanticType::builtin(BuiltinTypeKind::VectorFloat64)),
         typedValue(120, innerType), floatValue(121),
         typedValue(103, positionType), floatValue(104)},
        {f.positionRecord(ValueInstanceId{100}, ValueInstanceId{101},
                          ValueInstanceId{102}),
         f.stateRecord(ValueInstanceId{110}, ValueInstanceId{111}),
         AggregateValueRecord{ValueInstanceId{120}, innerType,
                              {f.child(inner, 0, ValueInstanceId{121})}},
         f.positionRecord(ValueInstanceId{103}, ValueInstanceId{101},
                          ValueInstanceId{104})},
        {}};
    add("qv02/shared-child-far-apart", std::move(world),
        PredicateBits{true, false, true, true, true, true});
  }

  {
    // Long acyclic owner chain (8 links + terminal record). Nominal
    // carriers keep QV3-03/QV3-04 green; the schema mismatch is confined
    // to QV3-06. The coloring walk must accept the depth.
    const auto outerInnerField = outer->fields[0].id;
    const auto link = [&outerInnerField, &outerType,
                       &semOuter](std::uint64_t from, std::uint64_t to) {
      return AggregateValueRecord{
          ValueInstanceId{from}, outerType,
          {AggregateChildValue{outerInnerField, ValueInstanceId{to},
                               outerType, semOuter}}};
    };
    OracleWorld world{{}, {}, {}};
    for (std::uint64_t id = 400; id <= 408; ++id)
      world.values.push_back(typedValue(id, outerType));
    for (std::uint64_t id = 400; id <= 407; ++id)
      world.graph.push_back(link(id, id + 1));
    world.graph.push_back(
        AggregateValueRecord{ValueInstanceId{408}, outerType, {}});
    add("qv02/long-acyclic-owner-chain(qv06-rejects)", std::move(world),
        PredicateBits{true, true, true, true, true, false});
  }

  {
    // Several disjoint acyclic chains in one world (Outer-linked and
    // Inner-linked); schema mismatches confined to QV3-06.
    const auto outerInnerField = outer->fields[0].id;
    const auto semInner = f.semanticsOf(innerType);
    const auto innerField = inner->fields[0].id;
    const auto linkOuter = [&outerInnerField, &outerType,
                            &semOuter](std::uint64_t from,
                                       std::uint64_t to) {
      return AggregateValueRecord{
          ValueInstanceId{from}, outerType,
          {AggregateChildValue{outerInnerField, ValueInstanceId{to},
                               outerType, semOuter}}};
    };
    const auto linkInner = [&innerField, &innerType,
                            &semInner](std::uint64_t from,
                                       std::uint64_t to) {
      return AggregateValueRecord{
          ValueInstanceId{from}, innerType,
          {AggregateChildValue{innerField, ValueInstanceId{to}, innerType,
                               semInner}}};
    };
    OracleWorld world{
        {typedValue(500, outerType), typedValue(501, outerType),
         typedValue(502, outerType), typedValue(510, innerType),
         typedValue(511, innerType), typedValue(512, innerType)},
        {linkOuter(500, 501), linkOuter(501, 502),
         AggregateValueRecord{ValueInstanceId{502}, outerType, {}},
         linkInner(510, 511), linkInner(511, 512),
         AggregateValueRecord{ValueInstanceId{512}, innerType, {}}},
        {}};
    add("qv02/disjoint-acyclic-chains(qv06-rejects)", std::move(world),
        PredicateBits{true, true, true, true, true, false});
  }

  {
    // Owner cycle of length 5.
    const auto outerInnerField = outer->fields[0].id;
    const auto link = [&outerInnerField, &outerType,
                       &semOuter](std::uint64_t from, std::uint64_t to) {
      return AggregateValueRecord{
          ValueInstanceId{from}, outerType,
          {AggregateChildValue{outerInnerField, ValueInstanceId{to},
                               outerType, semOuter}}};
    };
    OracleWorld world{
        {typedValue(160, outerType), typedValue(161, outerType),
         typedValue(162, outerType), typedValue(163, outerType),
         typedValue(164, outerType)},
        {link(160, 161), link(161, 162), link(162, 163), link(163, 164),
         link(164, 160)},
        {}};
    add("qv02/five-node-owner-cycle", std::move(world),
        PredicateBits{true, false, true, true, true, false});
  }

  {
    // A 2-cycle alongside an unrelated fully valid nested tree: the
    // cycle must be detected without the tree being misjudged.
    const auto outerInnerField = outer->fields[0].id;
    const auto link = [&outerInnerField, &outerType,
                       &semOuter](std::uint64_t from, std::uint64_t to) {
      return AggregateValueRecord{
          ValueInstanceId{from}, outerType,
          {AggregateChildValue{outerInnerField, ValueInstanceId{to},
                               outerType, semOuter}}};
    };
    OracleWorld world{
        {typedValue(160, outerType), typedValue(161, outerType),
         typedValue(200, outerType), typedValue(201, innerType),
         floatValue(202), floatValue(203)},
        {link(160, 161), link(161, 160)},
        {}};
    const auto tree = f.outerRecords(ValueInstanceId{200},
                                     ValueInstanceId{201},
                                     ValueInstanceId{202},
                                     ValueInstanceId{203});
    world.graph.insert(world.graph.end(), tree.begin(), tree.end());
    add("qv02/cycle-plus-unrelated-tree", std::move(world),
        PredicateBits{true, false, true, true, true, false});
  }

  {
    // The valid nested tree with registry order scrambled (inner record
    // before its owner, values neither sorted nor publication order):
    // every validator must still accept.
    OracleWorld world{
        {floatValue(202), typedValue(200, outerType), floatValue(203),
         typedValue(201, innerType)},
        f.outerRecords(ValueInstanceId{200}, ValueInstanceId{201},
                       ValueInstanceId{202}, ValueInstanceId{203}),
        {}};
    std::swap(world.graph[0], world.graph[1]);
    add("qv02/permuted-registry-order", std::move(world), kAllTrue);
  }

  // ------------------------- QV3-03 -------------------------
  add("qv03/non-nominal-root",
      OracleWorld{{floatValue(150)},
                  {AggregateValueRecord{ValueInstanceId{150}, floatType, {}}},
                  {}},
      PredicateBits{true, true, false, true, true, false});

  {
    // Nominal child missing its nested aggregate record.
    OracleWorld world{
        {typedValue(200, outerType), typedValue(250, innerType),
         floatValue(251)},
        {AggregateValueRecord{
            ValueInstanceId{200}, outerType,
            {f.child(outer, 0, ValueInstanceId{250}),
             f.child(outer, 1, ValueInstanceId{251})}}},
        {}};
    add("qv03/nominal-child-missing-record", std::move(world),
        PredicateBits{true, true, false, true, true, true});
  }

  {
    // Nested record exists but with the wrong type (Position for an Inner
    // carrier); the ValueRecord agrees with the record, so the child
    // carrier type mismatch lands in QV3-04 as well.
    OracleWorld world{
        {typedValue(200, outerType), typedValue(260, positionType),
         floatValue(261), floatValue(262), floatValue(263)},
        {AggregateValueRecord{
             ValueInstanceId{200}, outerType,
             {f.child(outer, 0, ValueInstanceId{260}),
              f.child(outer, 1, ValueInstanceId{263})}},
         f.positionRecord(ValueInstanceId{260}, ValueInstanceId{261},
                          ValueInstanceId{262})},
        {}};
    add("qv03/nested-record-wrong-type", std::move(world),
        PredicateBits{true, true, false, false, true, true});
  }

  {
    // Builtin-typed child whose value is the parent of another record.
    OracleWorld world{
        {typedValue(100, positionType), typedValue(130, positionType),
         floatValue(131), floatValue(132), floatValue(102)},
        {AggregateValueRecord{
             ValueInstanceId{100}, positionType,
             {f.child(position, 0, ValueInstanceId{130}),
              f.child(position, 1, ValueInstanceId{102})}},
         f.positionRecord(ValueInstanceId{130}, ValueInstanceId{131},
                          ValueInstanceId{132})},
        {}};
    add("qv03/builtin-child-masquerading-as-parent", std::move(world),
        PredicateBits{true, true, false, false, true, true});
  }

  // ---------------- QV3-03 first-match hard regressions ----------------
  // Malformed duplicate-parent worlds whose duplicate records carry
  // DIFFERENT types. The reference linear scan sees the FIRST record in
  // input order; the F7-3I1 sorted index must reproduce that choice in
  // BOTH input orders. The duplicate parent itself trips QV3-02, and the
  // type disagreement with the single ValueRecord trips QV3-04 the same
  // way in both orders -- only the QV3-03 bit is order-sensitive.
  const auto duplicateParentWorld =
      [&f, outer, inner, outerType, innerType](bool matchingFirst) {
        // A: Outer 200 -> (Inner 250, Float64 251); B1: Inner 250 ->
        // Float64 252; B2: Position 250 -> (Float64 253, Float64 254).
        AggregateValueRecord recordA{
            ValueInstanceId{200}, outerType,
            {f.child(outer, 0, ValueInstanceId{250}),
             f.child(outer, 1, ValueInstanceId{251})}};
        AggregateValueRecord recordB1{
            ValueInstanceId{250}, innerType,
            {f.child(inner, 0, ValueInstanceId{252})}};
        AggregateValueRecord recordB2 =
            f.positionRecord(ValueInstanceId{250}, ValueInstanceId{253},
                             ValueInstanceId{254});
        OracleWorld world{
            {typedValue(200, outerType), typedValue(250, innerType),
             floatValue(251), floatValue(252), floatValue(253),
             floatValue(254)},
            {},
            {}};
        if (matchingFirst) {
          world.graph = {std::move(recordA), std::move(recordB1),
                         std::move(recordB2)};
        } else {
          world.graph = {std::move(recordA), std::move(recordB2),
                         std::move(recordB1)};
        }
        return world;
      };

  // First duplicate (Inner) matches the declared child carrier type:
  // reference QV3-03 accepts; the fast index must not see the second.
  add("qv03/duplicate-parent-first-match-accepts",
      duplicateParentWorld(true),
      PredicateBits{true, false, true, false, true, true});

  // First duplicate (Position) does NOT match the declared child carrier
  // type: reference QV3-03 rejects even though the second record matches.
  add("qv03/duplicate-parent-first-match-rejects",
      duplicateParentWorld(false),
      PredicateBits{true, false, false, false, true, true});

  // ------------------------- QV3-04 -------------------------
  {
    auto world = f.flatWorld();
    world.values.push_back(floatValue(101)); // duplicate child ValueRecord
    // QV3-02 judges the graph only; the duplicated ValueRecord is
    // invisible to it. QV3-01 and QV3-04 (which re-runs QV3-01) reject.
    add("qv04/duplicate-value-record", std::move(world),
        PredicateBits{false, true, true, false, true, true});
  }

  {
    auto world = f.flatWorld();
    world.values.erase(world.values.begin()); // drop parent ValueRecord
    add("qv04/missing-parent-value-record", std::move(world),
        PredicateBits{true, true, true, false, true, true});
  }

  {
    auto world = f.flatWorld();
    world.values.erase(world.values.begin() + 1); // drop child cx record
    add("qv04/missing-child-value-record", std::move(world),
        PredicateBits{true, true, true, false, true, true});
  }

  {
    auto world = f.flatWorld();
    world.values[0].type = stateType; // parent ValueRecord wrong type
    add("qv04/parent-value-record-wrong-type", std::move(world),
        PredicateBits{true, true, true, false, true, true});
  }

  {
    auto world = f.flatWorld();
    world.values[1].type = intType; // child ValueRecord wrong type
    add("qv04/child-value-record-wrong-type", std::move(world),
        PredicateBits{true, true, true, false, true, true});
  }

  // F7-3I1 binary-search lookups: coherent flat world with the
  // ValueRecords in neither sorted nor publication order.
  add("qv04/unsorted-value-records",
      OracleWorld{{floatValue(102), floatValue(101),
                   typedValue(100, positionType)},
                  {f.positionRecord(ValueInstanceId{100},
                                    ValueInstanceId{101},
                                    ValueInstanceId{102})},
                  {}},
      kAllTrue);

  {
    // Duplicate ValueRecord at the far end of a larger registry: the
    // internal uniqueness gate must still reject before any lookup.
    OracleWorld world{
        {typedValue(100, positionType), floatValue(101), floatValue(102),
         typedValue(110, stateType),
         typedValue(111,
                    SemanticType::builtin(BuiltinTypeKind::VectorFloat64))},
        {f.positionRecord(ValueInstanceId{100}, ValueInstanceId{101},
                          ValueInstanceId{102}),
         f.stateRecord(ValueInstanceId{110}, ValueInstanceId{111})},
        {AggregateChildCleanupObligation{ValueInstanceId{111},
                                         ValueInstanceId{110}, true}}};
    world.values.push_back(floatValue(101)); // duplicate at the far end
    add("qv04/duplicate-value-record-far-apart", std::move(world),
        PredicateBits{false, true, true, false, true, true});
  }

  {
    // Missing ValueRecord for the parent of the LAST record.
    OracleWorld world{
        {typedValue(100, positionType), floatValue(101), floatValue(102),
         floatValue(111)},
        {f.positionRecord(ValueInstanceId{100}, ValueInstanceId{101},
                          ValueInstanceId{102}),
         AggregateValueRecord{ValueInstanceId{110}, innerType,
                              {f.child(inner, 0, ValueInstanceId{111})}}},
        {}};
    add("qv04/missing-parent-at-end", std::move(world),
        PredicateBits{true, true, true, false, true, true});
  }

  {
    // Missing ValueRecord for the child of the LAST record.
    OracleWorld world{
        {typedValue(100, positionType), floatValue(101), floatValue(102),
         typedValue(110, stateType)},
        {f.positionRecord(ValueInstanceId{100}, ValueInstanceId{101},
                          ValueInstanceId{102}),
         f.stateRecord(ValueInstanceId{110}, ValueInstanceId{111})},
        {AggregateChildCleanupObligation{ValueInstanceId{111},
                                         ValueInstanceId{110}, true}}};
    add("qv04/missing-child-of-last-record", std::move(world),
        PredicateBits{true, true, true, false, true, true});
  }

  {
    // Wrong ValueRecord type under an arbitrary registry ordering.
    OracleWorld world{
        {floatValue(102), typedValue(101, intType),
         typedValue(100, positionType)},
        {f.positionRecord(ValueInstanceId{100}, ValueInstanceId{101},
                          ValueInstanceId{102})},
        {}};
    add("qv04/wrong-type-under-scrambled-order", std::move(world),
        PredicateBits{true, true, true, false, true, true});
  }

  // ------------------------- QV3-05 -------------------------
  {
    OracleWorld world{
        {typedValue(110, stateType),
         typedValue(111,
                    SemanticType::builtin(BuiltinTypeKind::VectorFloat64))},
        {f.stateRecord(ValueInstanceId{110}, ValueInstanceId{111})},
        {AggregateChildCleanupObligation{ValueInstanceId{111},
                                         ValueInstanceId{110}, true},
         AggregateChildCleanupObligation{ValueInstanceId{111},
                                         ValueInstanceId{110}, true}}};
    add("qv05/duplicate-child-cleanup-obligation", std::move(world),
        PredicateBits{true, true, true, true, false, true});
  }

  {
    // Three cleanup-bearing aggregates; duplicate obligation for child
    // 111 separated by two other obligations (adjacent only after the
    // sort).
    const auto vectorType =
        SemanticType::builtin(BuiltinTypeKind::VectorFloat64);
    OracleWorld world{
        {typedValue(110, stateType), typedValue(111, vectorType),
         typedValue(120, stateType), typedValue(121, vectorType),
         typedValue(130, stateType), typedValue(131, vectorType)},
        {f.stateRecord(ValueInstanceId{110}, ValueInstanceId{111}),
         f.stateRecord(ValueInstanceId{120}, ValueInstanceId{121}),
         f.stateRecord(ValueInstanceId{130}, ValueInstanceId{131})},
        {AggregateChildCleanupObligation{ValueInstanceId{111},
                                         ValueInstanceId{110}, true},
         AggregateChildCleanupObligation{ValueInstanceId{121},
                                         ValueInstanceId{120}, true},
         AggregateChildCleanupObligation{ValueInstanceId{131},
                                         ValueInstanceId{130}, true},
         AggregateChildCleanupObligation{ValueInstanceId{111},
                                         ValueInstanceId{110}, true}}};
    add("qv05/duplicate-cleanup-far-apart", std::move(world),
        PredicateBits{true, true, true, true, false, true});
  }

  {
    // The same three-aggregate world with a valid ledger in scrambled
    // (non-publication) order.
    const auto vectorType =
        SemanticType::builtin(BuiltinTypeKind::VectorFloat64);
    OracleWorld world{
        {typedValue(110, stateType), typedValue(111, vectorType),
         typedValue(120, stateType), typedValue(121, vectorType),
         typedValue(130, stateType), typedValue(131, vectorType)},
        {f.stateRecord(ValueInstanceId{110}, ValueInstanceId{111}),
         f.stateRecord(ValueInstanceId{120}, ValueInstanceId{121}),
         f.stateRecord(ValueInstanceId{130}, ValueInstanceId{131})},
        {AggregateChildCleanupObligation{ValueInstanceId{131},
                                         ValueInstanceId{130}, true},
         AggregateChildCleanupObligation{ValueInstanceId{111},
                                         ValueInstanceId{110}, true},
         AggregateChildCleanupObligation{ValueInstanceId{121},
                                         ValueInstanceId{120}, true}}};
    add("qv05/scrambled-valid-ledger", std::move(world), kAllTrue);
  }

  // ------------------------- QV3-06 -------------------------
  {
    // Wrong field count (one child instead of two).
    OracleWorld world{
        {typedValue(100, positionType), floatValue(101)},
        {AggregateValueRecord{ValueInstanceId{100}, positionType,
                              {f.child(position, 0, ValueInstanceId{101})}}},
        {}};
    add("qv06/wrong-field-count", std::move(world),
        PredicateBits{true, true, true, true, true, false});
  }

  {
    // Wrong field order (children swapped against declaration order).
    OracleWorld world{
        {typedValue(100, positionType), floatValue(101), floatValue(102)},
        {AggregateValueRecord{
            ValueInstanceId{100}, positionType,
            {f.child(position, 1, ValueInstanceId{102}),
             f.child(position, 0, ValueInstanceId{101})}}},
        {}};
    add("qv06/wrong-field-order", std::move(world),
        PredicateBits{true, true, true, true, true, false});
  }

  {
    // Wrong FieldId at a position (State's field used inside Position).
    OracleWorld world{
        {typedValue(100, positionType), floatValue(101), floatValue(102)},
        {AggregateValueRecord{
            ValueInstanceId{100}, positionType,
            {f.child(position, 0, ValueInstanceId{101}),
             AggregateChildValue{state->fields[0].id, ValueInstanceId{102},
                                 floatType, semFloat}}}},
        {}};
    add("qv06/wrong-field-id", std::move(world),
        PredicateBits{true, true, true, true, true, false});
  }

  {
    // Wrong child type (Int64 carrier for a Float64 field); the matching
    // ValueRecord keeps QV3-04 green to isolate QV3-06.
    OracleWorld world{
        {typedValue(100, positionType), typedValue(101, intType),
         floatValue(102)},
        {AggregateValueRecord{
            ValueInstanceId{100}, positionType,
            {AggregateChildValue{position->fields[0].id,
                                 ValueInstanceId{101}, intType, semInt},
             f.child(position, 1, ValueInstanceId{102})}}},
        {}};
    add("qv06/wrong-child-type", std::move(world),
        PredicateBits{true, true, true, true, true, false});
  }

  {
    // Wrong child TypeSemantics (Move+cleanup forged onto a Float64
    // carrier).
    OracleWorld world{
        {typedValue(100, positionType), floatValue(101), floatValue(102)},
        {AggregateValueRecord{
            ValueInstanceId{100}, positionType,
            {AggregateChildValue{position->fields[0].id,
                                 ValueInstanceId{101}, floatType,
                                 TypeSemantics{AssignmentMode::Move, true}},
             f.child(position, 1, ValueInstanceId{102})}}},
        {}};
    add("qv06/wrong-child-semantics", std::move(world),
        PredicateBits{true, true, true, true, true, false});
  }

  return cases;
}

// QV3-06 cases that need a second (foreign / invalid) type authority.
[[nodiscard]] bool foreignAndInvalidDescriptorCases(const Fixture &fixture) {
  bool ok = true;
  const auto expectCase = [&ok](const std::string &name,
                                const SourceProgramTypeContext &context,
                                const OracleWorld &world,
                                const PredicateBits &expected) {
    const auto production = evaluateProduction(context, world);
    const auto reference = evaluateReference(context, world);
    const auto scratch = evaluateScratch(context, world);
    ok &= expectNamed(production == expected,
                      name + " production=" + bitsString(production) +
                          " expected=" + bitsString(expected));
    ok &= expectNamed(reference == expected,
                      name + " reference=" + bitsString(reference) +
                          " expected=" + bitsString(expected));
    ok &= expectNamed(scratch == expected,
                      name + " scratch=" + bitsString(scratch) +
                          " expected=" + bitsString(expected));
  };

  // Foreign-domain descriptor: a schema-valid Position aggregate built
  // under a DIFFERENT context is validated against the main context. The
  // instance identity is domain-scoped, so the validating context finds
  // no authoritative descriptor -> no schema -> QV3-06 rejects (and only
  // QV3-06: the world is otherwise fully coherent).
  {
    Fixture foreign;
    const auto foreignType = foreign.type(foreign.desc("Position"));
    const OracleWorld world{
        {typedValue(400, foreignType), floatValue(401), floatValue(402)},
        {foreign.positionRecord(ValueInstanceId{400}, ValueInstanceId{401},
                                ValueInstanceId{402})},
        {}};
    expectCase("qv06/foreign-domain-descriptor", fixture.context, world,
               PredicateBits{true, true, true, true, true, false});
  }

  // Unfinalized (Invalid) descriptor: duplicate field name turns the
  // declaration Invalid, so no authoritative schema exists.
  {
    SourceProgramTypeContext context;
    context.formNominalTypes(parseDualJSource(
        "struct Bad\n  Float64 x\n  Float64 x\nend\n"));
    const auto *bad = context.findNominalType("Bad");
    ok &= expect(bad != nullptr);
    if (bad == nullptr)
      return false;
    ok &= expect(bad->state == SourceNominalFormationState::Invalid);
    const auto badType = SemanticType::nominal(bad->instance);
    const OracleWorld world{
        {typedValue(410, badType)},
        {AggregateValueRecord{ValueInstanceId{410}, badType, {}}},
        {}};
    expectCase("qv06/invalid-descriptor", context, world,
               PredicateBits{true, true, true, true, true, false});
  }
  return ok;
}

// F7-8R1 opt-in research-shadow boundary cases. The shadow is deliberately
// absent for every arbitrary/malformed span below, so each call remains an
// authoritative fallback. Only the exact canonical valid snapshot receives a
// SourceResultProducer-shaped witness; its prediction is four true bits and
// the production Copy still executes the frozen validator chain afterwards.
[[nodiscard]] bool qv011ResearchShadowCases(const Fixture &fixture) {
  if (!dualj::tool::PerfDetail::qv011ResearchEnabled())
    return true;

  bool ok = true;
  const auto attempt = [](const SourceProgramTypeContext &context,
                          const OracleWorld &world,
                          ValueInstanceId sourceParent,
                          ValueInstanceId freshParent) {
    std::uint64_t next = freshParent.value() + 1;
    return copyAggregateValue(context, world.values, world.graph,
                              sourceParent, freshParent, [&] {
                                return ValueInstanceId{next++};
                              });
  };

  const auto eligibleBefore =
      dualj::tool::PerfDetail::qv011ShadowEligibleCalls;
  const auto fallbackBefore =
      dualj::tool::PerfDetail::qv011ShadowFallbackCalls;
  const auto comparisonsBefore =
      dualj::tool::PerfDetail::qv011ShadowPredicateComparisons;
  const auto mismatchesBefore =
      dualj::tool::PerfDetail::qv011ShadowMismatches;

  {
    const auto world = fixture.flatWorld();
    dualj::tool::PerfDetail::Qv011OriginScope origin(
        dualj::tool::PerfDetail::Qv011Origin::fieldExtraction);
    dualj::tool::PerfDetail::Qv011ResearchEligibilityScope witness(
        &fixture.context, world.values.data(), world.values.size(),
        world.graph.data(), world.graph.size());
    ok &= expect(attempt(fixture.context, world, ValueInstanceId{100},
                         ValueInstanceId{9000})
                     .has_value());
  }

  // Authority-only: schema-valid foreign-domain world under this context.
  {
    Fixture foreign;
    const auto world = foreign.flatWorld();
    ok &= expect(!attempt(fixture.context, world, ValueInstanceId{100},
                          ValueInstanceId{9100})
                      .has_value());
  }

  // Topology-only: two individually authoritative Position records share one
  // child; type and ValueRecord coherence remain true.
  {
    auto world = fixture.flatWorld();
    const auto positionType = fixture.type(fixture.desc("Position"));
    world.values.push_back(typedValue(103, positionType));
    world.values.push_back(floatValue(104));
    world.graph.push_back(fixture.positionRecord(
        ValueInstanceId{103}, ValueInstanceId{101}, ValueInstanceId{104}));
    ok &= expect(!attempt(fixture.context, world, ValueInstanceId{100},
                          ValueInstanceId{9200})
                      .has_value());
  }

  // Type-only: an authoritative Outer carrier names an Inner child, but the
  // nested aggregate record is missing. The child's ValueRecord is present.
  {
    const auto *outer = fixture.desc("Outer");
    const auto *inner = fixture.desc("Inner");
    const auto outerType = fixture.type(outer);
    const auto innerType = fixture.type(inner);
    OracleWorld world{
        {typedValue(200, outerType), typedValue(201, innerType),
         floatValue(203)},
        {AggregateValueRecord{
            ValueInstanceId{200}, outerType,
            {fixture.child(outer, 0, ValueInstanceId{201}),
             fixture.child(outer, 1, ValueInstanceId{203})}}},
        {}};
    ok &= expect(!attempt(fixture.context, world, ValueInstanceId{200},
                          ValueInstanceId{9300})
                      .has_value());
  }

  // Value-only: the graph is authoritative/topological/type-coherent but its
  // parent ValueRecord is absent.
  {
    auto world = fixture.flatWorld();
    world.values.erase(world.values.begin());
    ok &= expect(!attempt(fixture.context, world, ValueInstanceId{100},
                          ValueInstanceId{9400})
                      .has_value());
  }

  // Registry-copy firewall: a witness for one exact snapshot cannot follow
  // an otherwise byte-equivalent copy into different containers.
  {
    const auto original = fixture.flatWorld();
    const auto copied = original;
    dualj::tool::PerfDetail::Qv011OriginScope origin(
        dualj::tool::PerfDetail::Qv011Origin::fieldExtraction);
    dualj::tool::PerfDetail::Qv011ResearchEligibilityScope witness(
        &fixture.context, original.values.data(), original.values.size(),
        original.graph.data(), original.graph.size());
    ok &= expect(attempt(fixture.context, copied, ValueInstanceId{100},
                         ValueInstanceId{9500})
                     .has_value());
  }

  // Stale-snapshot firewall: even a validity-preserving append changes the
  // exact span coordinate, so the older witness is ineligible.
  {
    auto world = fixture.flatWorld();
    dualj::tool::PerfDetail::Qv011OriginScope origin(
        dualj::tool::PerfDetail::Qv011Origin::fieldExtraction);
    dualj::tool::PerfDetail::Qv011ResearchEligibilityScope witness(
        &fixture.context, world.values.data(), world.values.size(),
        world.graph.data(), world.graph.size());
    world.values.push_back(floatValue(999));
    ok &= expect(attempt(fixture.context, world, ValueInstanceId{100},
                         ValueInstanceId{9600})
                     .has_value());
  }

  ok &= expect(dualj::tool::PerfDetail::qv011ShadowEligibleCalls ==
               eligibleBefore + 1);
  ok &= expect(dualj::tool::PerfDetail::qv011ShadowFallbackCalls ==
               fallbackBefore + 6);
  ok &= expect(dualj::tool::PerfDetail::qv011ShadowPredicateComparisons ==
               comparisonsBefore + 4);
  ok &= expect(dualj::tool::PerfDetail::qv011ShadowMismatches ==
               mismatchesBefore);
  return ok;
}

// =====================================================================
// Deterministic random differential testing.
//
// Fixed-seed xorshift64 (no <random> implementation dependence), bounded
// sizes, duplicate-heavy id pools, arbitrary permutations: generated
// worlds deliberately violate sorting/publication-order/monotonicity
// assumptions because the span validators are fail-closed authorities
// for arbitrary input.
// =====================================================================

class XorShift64 {
public:
  explicit XorShift64(std::uint64_t state) : state_(state) {}

  std::uint64_t next() {
    state_ ^= state_ << 13;
    state_ ^= state_ >> 7;
    state_ ^= state_ << 17;
    return state_;
  }

  std::uint64_t below(std::uint64_t bound) { return next() % bound; }

private:
  std::uint64_t state_;
};

template <typename T>
void permute(std::vector<T> &values, XorShift64 &random) {
  for (std::size_t i = values.size(); i > 1; --i)
    std::swap(values[i - 1], values[random.below(i)]);
}

struct RandomEnvironment {
  const Fixture &fixture;
  std::vector<SemanticType> types;
  std::vector<FieldId> fields;
  std::vector<TypeSemantics> semantics;

  explicit RandomEnvironment(const Fixture &f) : fixture(f) {
    types = {SemanticType::builtin(BuiltinTypeKind::Float64),
             SemanticType::builtin(BuiltinTypeKind::Int64),
             SemanticType::builtin(BuiltinTypeKind::VectorFloat64),
             f.type(f.desc("Position")), f.type(f.desc("State")),
             f.type(f.desc("Inner")), f.type(f.desc("Outer")),
             f.type(f.desc("Empty"))};
    for (const auto *descriptor :
         {f.desc("Position"), f.desc("State"), f.desc("Inner"),
          f.desc("Outer"), f.desc("Empty")})
      for (const auto &field : descriptor->fields)
        fields.push_back(field.id);
    // Fabricated out-of-schema FieldIds (real owner, bogus ordinal).
    fields.push_back(
        FieldId(f.desc("Position")->declaration, FieldOrdinal{7}));
    fields.push_back(FieldId(f.desc("Inner")->declaration, FieldOrdinal{3}));
    semantics = {TypeSemantics{AssignmentMode::Copy, false},
                 TypeSemantics{AssignmentMode::Move, true},
                 TypeSemantics{AssignmentMode::Copy, true},
                 TypeSemantics{AssignmentMode::Move, false}};
  }

  SemanticType randomType(XorShift64 &random) const {
    return types[random.below(types.size())];
  }
  TypeSemantics randomSemantics(XorShift64 &random) const {
    return semantics[random.below(semantics.size())];
  }
  FieldId randomField(XorShift64 &random) const {
    return fields[random.below(fields.size())];
  }
  ValueInstanceId randomId(XorShift64 &random) const {
    // Small duplicate-heavy pool.
    return ValueInstanceId{1 + random.below(14)};
  }
};

// Build one valid aggregate of a random schema type, appending values,
// records, and cleanup obligations. Returns nothing for Empty.
void appendValidAggregate(const RandomEnvironment &env,
                          XorShift64 &random, OracleWorld &world,
                          std::uint64_t &nextId) {
  const auto &f = env.fixture;
  const auto mint = [&nextId]() { return ValueInstanceId{nextId++}; };
  const auto kind = random.below(5);
  switch (kind) {
  case 0: { // Position
    const auto parent = mint();
    const auto cx = mint();
    const auto cy = mint();
    world.values.push_back(typedValue(parent.value(), f.type(f.desc("Position"))));
    world.values.push_back(floatValue(cx.value()));
    world.values.push_back(floatValue(cy.value()));
    world.graph.push_back(f.positionRecord(parent, cx, cy));
    return;
  }
  case 1: { // State (cleanup-bearing)
    const auto parent = mint();
    const auto psi = mint();
    world.values.push_back(typedValue(parent.value(), f.type(f.desc("State"))));
    world.values.push_back(
        typedValue(psi.value(),
                   SemanticType::builtin(BuiltinTypeKind::VectorFloat64)));
    world.graph.push_back(f.stateRecord(parent, psi));
    world.cleanup.push_back(
        AggregateChildCleanupObligation{psi, parent, true});
    return;
  }
  case 2: { // Inner
    const auto *inner = f.desc("Inner");
    const auto parent = mint();
    const auto x = mint();
    world.values.push_back(typedValue(parent.value(), f.type(inner)));
    world.values.push_back(floatValue(x.value()));
    world.graph.push_back(AggregateValueRecord{
        parent, f.type(inner), {f.child(inner, 0, x)}});
    return;
  }
  case 3: { // Outer (nested)
    const auto parent = mint();
    const auto inner = mint();
    const auto innerX = mint();
    const auto outerX = mint();
    world.values.push_back(typedValue(parent.value(), f.type(f.desc("Outer"))));
    world.values.push_back(typedValue(inner.value(), f.type(f.desc("Inner"))));
    world.values.push_back(floatValue(innerX.value()));
    world.values.push_back(floatValue(outerX.value()));
    const auto records = f.outerRecords(parent, inner, innerX, outerX);
    world.graph.insert(world.graph.end(), records.begin(), records.end());
    return;
  }
  default: { // Empty
    const auto parent = mint();
    world.values.push_back(typedValue(parent.value(), f.type(f.desc("Empty"))));
    world.graph.push_back(AggregateValueRecord{parent,
                                               f.type(f.desc("Empty")), {}});
    return;
  }
  }
}

// Apply one random mutation likely (not guaranteed) to corrupt a world.
void mutateWorld(const RandomEnvironment &env, XorShift64 &random,
                 OracleWorld &world) {
  const auto choice = random.below(13);
  switch (choice) {
  case 0:
    if (!world.values.empty())
      world.values.push_back(world.values[random.below(world.values.size())]);
    return;
  case 1:
    if (!world.values.empty())
      world.values.erase(world.values.begin() +
                         random.below(world.values.size()));
    return;
  case 2:
    if (!world.values.empty())
      world.values[random.below(world.values.size())].type =
          env.randomType(random);
    return;
  case 3:
    if (!world.graph.empty())
      world.graph.push_back(world.graph[random.below(world.graph.size())]);
    return;
  case 4:
    if (!world.graph.empty())
      world.graph[random.below(world.graph.size())].value =
          env.randomId(random);
    return;
  case 5: {
    if (!world.graph.empty()) {
      auto &record = world.graph[random.below(world.graph.size())];
      if (!record.children.empty())
        record.children[random.below(record.children.size())].value =
            env.randomId(random);
    }
    return;
  }
  case 6: {
    if (!world.graph.empty()) {
      auto &record = world.graph[random.below(world.graph.size())];
      if (record.children.size() > 1)
        std::swap(record.children[0],
                  record.children[random.below(record.children.size())]);
    }
    return;
  }
  case 7: {
    if (!world.graph.empty()) {
      auto &record = world.graph[random.below(world.graph.size())];
      if (!record.children.empty())
        record.children[random.below(record.children.size())].type =
            env.randomType(random);
    }
    return;
  }
  case 8: {
    if (!world.graph.empty()) {
      auto &record = world.graph[random.below(world.graph.size())];
      if (!record.children.empty())
        record.children[random.below(record.children.size())].semantics =
            env.randomSemantics(random);
    }
    return;
  }
  case 9: {
    if (!world.graph.empty()) {
      auto &record = world.graph[random.below(world.graph.size())];
      if (!record.children.empty())
        record.children[random.below(record.children.size())].field =
            env.randomField(random);
    }
    return;
  }
  case 10:
    if (!world.cleanup.empty())
      world.cleanup.push_back(
          world.cleanup[random.below(world.cleanup.size())]);
    return;
  case 11:
    world.cleanup.push_back(AggregateChildCleanupObligation{
        env.randomId(random), env.randomId(random),
        random.below(2) == 0});
    return;
  default:
    if (!world.graph.empty())
      world.graph[random.below(world.graph.size())].type =
          env.randomType(random);
    return;
  }
}

[[nodiscard]] OracleWorld generateWorld(const RandomEnvironment &env,
                                        XorShift64 &random) {
  OracleWorld world;
  if (random.below(100) < 45) {
    // Structured: 1-4 valid aggregates, then 0-2 random mutations.
    std::uint64_t nextId = 1000 + random.below(500);
    const auto count = 1 + random.below(4);
    for (std::uint64_t i = 0; i < count; ++i)
      appendValidAggregate(env, random, world, nextId);
    const auto mutations = random.below(3);
    for (std::uint64_t i = 0; i < mutations; ++i)
      mutateWorld(env, random, world);
  } else {
    // Chaos: fully random registries over the duplicate-heavy id pool.
    const auto valueCount = random.below(9);
    for (std::uint64_t i = 0; i < valueCount; ++i)
      world.values.push_back(
          typedValue(env.randomId(random).value(), env.randomType(random)));
    const auto recordCount = random.below(7);
    for (std::uint64_t i = 0; i < recordCount; ++i) {
      AggregateValueRecord record{env.randomId(random),
                                  env.randomType(random), {}};
      const auto childCount = random.below(4);
      for (std::uint64_t c = 0; c < childCount; ++c)
        record.children.push_back(AggregateChildValue{
            env.randomField(random), env.randomId(random),
            env.randomType(random), env.randomSemantics(random)});
      world.graph.push_back(std::move(record));
    }
    const auto cleanupCount = random.below(7);
    for (std::uint64_t i = 0; i < cleanupCount; ++i)
      world.cleanup.push_back(AggregateChildCleanupObligation{
          env.randomId(random), env.randomId(random),
          random.below(2) == 0});
  }
  // Arbitrary spans: never sorted, never publication order.
  permute(world.values, random);
  permute(world.graph, random);
  permute(world.cleanup, random);
  return world;
}

[[nodiscard]] bool randomDifferential(const Fixture &fixture,
                                      std::uint64_t seed,
                                      std::uint64_t worldCount,
                                      std::uint64_t &comparisons) {
  bool ok = true;
  XorShift64 random(seed);
  const RandomEnvironment env(fixture);
  for (std::uint64_t index = 0; index < worldCount; ++index) {
    const auto world = generateWorld(env, random);
    const auto production = evaluateProduction(fixture.context, world);
    const auto reference = evaluateReference(fixture.context, world);
    const auto scratch = evaluateScratch(fixture.context, world);
    const auto refChain = referenceChain(fixture.context, world);
    const auto scratchChainResult = scratchChain(fixture.context, world);
    comparisons += 14; // 6 standalone-vs-reference + 6 scratch-vs-reference
                       // + 2 chain-level (result, first-failure index)
    if (!(production == reference) || !(scratch == reference) ||
        !(refChain == scratchChainResult)) {
      ok &= expectNamed(false, "random differential mismatch seed=" +
                                   std::to_string(seed) + " case=" +
                                   std::to_string(index) + " production=" +
                                   bitsString(production) + " reference=" +
                                   bitsString(reference) + " scratch=" +
                                   bitsString(scratch));
      break;
    }
  }
  return ok;
}

} // namespace

int main() {
  bool ok = true;

  Fixture fixture;
  ok &= expect(fixture.context.nominalFormationSucceeded());

  // Handwritten pinned cases: every world is evaluated per-validator by
  // ALL THREE implementations (standalone production, frozen reference,
  // scratch-aware production) and pinned against the exact expected
  // six-bit vector; the reference chain and the scratch-aware hot-path
  // chain must also agree on both the final boolean and the
  // first-failing-validator index.
  std::uint64_t pinnedComparisons = 0;
  for (const auto &pinned : buildPinnedCases(fixture)) {
    const auto production = evaluateProduction(fixture.context, pinned.world);
    const auto reference = evaluateReference(fixture.context, pinned.world);
    const auto scratch = evaluateScratch(fixture.context, pinned.world);
    pinnedComparisons += 8; // 6 predicate bits + 2 chain-level
    ok &= expectNamed(production == pinned.expected,
                      pinned.name + " production=" +
                          bitsString(production) + " expected=" +
                          bitsString(pinned.expected));
    ok &= expectNamed(reference == pinned.expected,
                      pinned.name + " reference=" + bitsString(reference) +
                          " expected=" + bitsString(pinned.expected));
    ok &= expectNamed(scratch == pinned.expected,
                      pinned.name + " scratch=" + bitsString(scratch) +
                          " expected=" + bitsString(pinned.expected));
    const auto refChain = referenceChain(fixture.context, pinned.world);
    const auto scratchChainResult =
        scratchChain(fixture.context, pinned.world);
    ok &= expectNamed(refChain == scratchChainResult,
                      pinned.name + " chain reference={accepted=" +
                          std::to_string(refChain.accepted) + ",firstFailure=" +
                          std::to_string(refChain.firstFailure) +
                          "} scratch={accepted=" +
                          std::to_string(scratchChainResult.accepted) +
                          ",firstFailure=" +
                          std::to_string(scratchChainResult.firstFailure) +
                          "}");
  }

  ok &= foreignAndInvalidDescriptorCases(fixture);
  ok &= qv011ResearchShadowCases(fixture);

  // Deterministic random differential runs (fixed seeds; several
  // independent streams). F7-3I1 raised the coverage from 3 x 1200 to
  // 5 x 2400; F7-3I3 raises it to 5 x 4000 = 20000 generated worlds,
  // each compared three ways per validator plus chain-level (14
  // comparisons per world); the focused suite remains below one second
  // in Debug.
  std::uint64_t randomComparisons = 0;
  ok &= randomDifferential(fixture, 0xF73001ULL, 4000,
                           randomComparisons);
  ok &= randomDifferential(fixture, 0xF73002ULL, 4000,
                           randomComparisons);
  ok &= randomDifferential(fixture, 0xF73003ULL, 4000,
                           randomComparisons);
  ok &= randomDifferential(fixture, 0xF73011ULL, 4000,
                           randomComparisons);
  ok &= randomDifferential(fixture, 0xF73012ULL, 4000,
                           randomComparisons);

  if (!ok || failureCount != 0) {
    std::cerr << "AGGREGATE_VALIDATION_EQUIVALENCE_FAIL assertions="
              << assertionCount << " failures=" << failureCount << "\n";
    return 1;
  }
  std::cout << "AGGREGATE_VALIDATION_EQUIVALENCE_PASS assertions="
            << assertionCount << " pinned-comparisons="
            << pinnedComparisons << " random-comparisons="
            << randomComparisons << "\n";
  return 0;
}
