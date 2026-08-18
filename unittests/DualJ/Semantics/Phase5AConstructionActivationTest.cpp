// DualJ Struct Production Phase 5A — Construction state / field
// activation / failure cleanup tests (L0).
//
// These tests attack the v0 construction domain only: state creation,
// authoritative-order activation of already-published prepared child
// values, cleanup-carrier ownership by the construction StagingId, and
// reverse exactly-once failure cleanup. There is NO parent identity of
// any kind in this phase: no parent ValueInstanceId, no parent
// candidate, no formAggregateValue for the current construction, no
// parent ValueRecord, no destination Binding (all Phase 5B). No
// constructor syntax, no field replacement, no callable field work, no
// layout anywhere in this file.
//
// Phase 5A.1: the L0 kernels exercised here are PREVALIDATED detail
// machinery (schema and child id are trusted evidence). The production
// ownership-evidence boundary is tested in
// Phase5AConstructionAuthorityTest.cpp. Fixtures are fail-safe:
// createFixture() returns std::optional and every optional/pointer use
// is guarded by control flow.

#include "DualJ/Semantics/AggregateConstructionSemantics.h"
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
// Compile-time firewalls: the construction state carries NO parent
// identity (CF-R1 deferred parent identity) and no layout/storage data.
// ---------------------------------------------------------------------
template <typename T>
concept HasParentMember = requires(T value) { value.parent; };
template <typename T>
concept HasParentIdMember = requires(T value) { value.parentId; };
template <typename T>
concept HasParentValueMember = requires(T value) { value.parentValue; };
template <typename T>
concept HasParentCandidateMember = requires(T value) {
  value.parentCandidate;
};
template <typename T>
concept HasReservedParentMember = requires(T value) {
  value.reservedParent;
};
template <typename T>
concept HasStorageMember = requires(T value) { value.storage; };
template <typename T>
concept HasOffsetMember = requires(T value) { value.offset; };
template <typename T>
concept HasBindingMember = requires(T value) { value.binding; };

// 5A-S02 (structural): no parent identity of any kind.
static_assert(!HasParentMember<AggregateConstructionState>);
static_assert(!HasParentIdMember<AggregateConstructionState>);
static_assert(!HasParentValueMember<AggregateConstructionState>);
static_assert(!HasParentCandidateMember<AggregateConstructionState>);
static_assert(!HasReservedParentMember<AggregateConstructionState>);
static_assert(!HasParentMember<AggregateFieldActivation>);
// No layout/storage on construction state or activation.
static_assert(!HasStorageMember<AggregateConstructionState>);
static_assert(!HasOffsetMember<AggregateConstructionState>);
static_assert(!HasStorageMember<AggregateFieldActivation>);
// 5A-F11 (structural): failure cleanup emits no parent artifacts (no
// aggregate record, no created ValueRecords, no binding delta).
static_assert(!HasParentMember<detail::AggregateConstructionFailureCleanup>);
static_assert(!HasBindingMember<detail::AggregateConstructionFailureCleanup>);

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
    std::cerr << "failed phase5a assertion at " << location.line()
              << "\n";
  }
  return condition;
}

const SemanticType kF64 = SemanticType::builtin(BuiltinTypeKind::Float64);
const SemanticType kI64 = SemanticType::builtin(BuiltinTypeKind::Int64);
const SemanticType kVec =
    SemanticType::builtin(BuiltinTypeKind::VectorFloat64);

// Universe fixture (plain value members; the TypeUniverse itself is
// local to the factory — the id types are pure values):
//   E    empty                    Copy, no cleanup
//   S    [F64, I64]               Copy, no cleanup
//   D    [F64, F64]               Copy, no cleanup
//   M    [Vec]                    Move, cleanup
//   M3   [Vec, Vec, Vec]          Move, cleanup
//   MIX  [Vec, F64, Vec]          Move, cleanup
//   N    [S, F64]                 Copy, no cleanup
//   NM   [M]                      Move, cleanup
//   W    [NM]                     Move, cleanup
//   HM   [M]                      Move, cleanup
struct Fixture {
  TypeDeclarationId declE;
  SemanticType typeE;
  TypeSemantics semE;
  TypeDeclarationId declS;
  SemanticType typeS;
  TypeSemantics semS;
  TypeDeclarationId declD;
  SemanticType typeD;
  TypeSemantics semD;
  TypeDeclarationId declM;
  SemanticType typeM;
  TypeSemantics semM;
  TypeDeclarationId declM3;
  SemanticType typeM3;
  TypeSemantics semM3;
  TypeDeclarationId declMIX;
  SemanticType typeMIX;
  TypeSemantics semMIX;
  TypeDeclarationId declN;
  SemanticType typeN;
  TypeSemantics semN;
  TypeDeclarationId declNM;
  SemanticType typeNM;
  TypeSemantics semNM;
  TypeDeclarationId declW;
  SemanticType typeW;
  TypeSemantics semW;
  TypeDeclarationId declHM;
  SemanticType typeHM;
  TypeSemantics semHM;

  [[nodiscard]] std::vector<AggregateFieldSchema> schemaS() const {
    return {{FieldId{declS, FieldOrdinal{0}}, kF64,
             builtinTypeSemantics(BuiltinTypeKind::Float64)},
            {FieldId{declS, FieldOrdinal{1}}, kI64,
             builtinTypeSemantics(BuiltinTypeKind::Int64)}};
  }

  [[nodiscard]] std::vector<AggregateFieldSchema> schemaD() const {
    return {{FieldId{declD, FieldOrdinal{0}}, kF64,
             builtinTypeSemantics(BuiltinTypeKind::Float64)},
            {FieldId{declD, FieldOrdinal{1}}, kF64,
             builtinTypeSemantics(BuiltinTypeKind::Float64)}};
  }

  [[nodiscard]] std::vector<AggregateFieldSchema> schemaM() const {
    return {{FieldId{declM, FieldOrdinal{0}}, kVec,
             builtinTypeSemantics(BuiltinTypeKind::VectorFloat64)}};
  }

  [[nodiscard]] std::vector<AggregateFieldSchema> schemaM3() const {
    return {{FieldId{declM3, FieldOrdinal{0}}, kVec,
             builtinTypeSemantics(BuiltinTypeKind::VectorFloat64)},
            {FieldId{declM3, FieldOrdinal{1}}, kVec,
             builtinTypeSemantics(BuiltinTypeKind::VectorFloat64)},
            {FieldId{declM3, FieldOrdinal{2}}, kVec,
             builtinTypeSemantics(BuiltinTypeKind::VectorFloat64)}};
  }

  [[nodiscard]] std::vector<AggregateFieldSchema> schemaMIX() const {
    return {{FieldId{declMIX, FieldOrdinal{0}}, kVec,
             builtinTypeSemantics(BuiltinTypeKind::VectorFloat64)},
            {FieldId{declMIX, FieldOrdinal{1}}, kF64,
             builtinTypeSemantics(BuiltinTypeKind::Float64)},
            {FieldId{declMIX, FieldOrdinal{2}}, kVec,
             builtinTypeSemantics(BuiltinTypeKind::VectorFloat64)}};
  }

  [[nodiscard]] std::vector<AggregateFieldSchema> schemaNM() const {
    return {{FieldId{declNM, FieldOrdinal{0}}, typeM, semM}};
  }

  [[nodiscard]] std::vector<AggregateFieldSchema> schemaW() const {
    return {{FieldId{declW, FieldOrdinal{0}}, typeNM, semNM}};
  }

  [[nodiscard]] std::vector<AggregateFieldSchema> schemaHM() const {
    return {{FieldId{declHM, FieldOrdinal{0}}, typeM, semM}};
  }
};

// Fail-safe factory (P5A-T1): every optional-producing step is checked;
// a failure yields std::nullopt, never an unchecked dereference.
[[nodiscard]] std::optional<Fixture> createFixture() {
  TypeUniverse universe;

  const auto declE = universe.declareNominalType();
  const auto declS = universe.declareNominalType();
  const auto declD = universe.declareNominalType();
  const auto declM = universe.declareNominalType();
  const auto declM3 = universe.declareNominalType();
  const auto declMIX = universe.declareNominalType();
  const auto declN = universe.declareNominalType();
  const auto declNM = universe.declareNominalType();
  const auto declW = universe.declareNominalType();
  const auto declHM = universe.declareNominalType();

  const auto instE = universe.canonicalInstance(declE);
  const auto instS = universe.canonicalInstance(declS);
  const auto instD = universe.canonicalInstance(declD);
  const auto instM = universe.canonicalInstance(declM);
  const auto instM3 = universe.canonicalInstance(declM3);
  const auto instMIX = universe.canonicalInstance(declMIX);
  const auto instN = universe.canonicalInstance(declN);
  const auto instNM = universe.canonicalInstance(declNM);
  const auto instW = universe.canonicalInstance(declW);
  const auto instHM = universe.canonicalInstance(declHM);
  if (!instE || !instS || !instD || !instM || !instM3 || !instMIX ||
      !instN || !instNM || !instW || !instHM)
    return std::nullopt;

  const auto semE = universe.finalizeNominalType(*instE, {});
  const auto semS =
      universe.finalizeNominalType(*instS, std::array{kF64, kI64});
  const auto semD =
      universe.finalizeNominalType(*instD, std::array{kF64, kF64});
  const auto semM = universe.finalizeNominalType(*instM, std::array{kVec});
  const auto semM3 = universe.finalizeNominalType(
      *instM3, std::array{kVec, kVec, kVec});
  const auto semMIX = universe.finalizeNominalType(
      *instMIX, std::array{kVec, kF64, kVec});
  const SemanticType typeS = SemanticType::nominal(*instS);
  const SemanticType typeM = SemanticType::nominal(*instM);
  const SemanticType typeNM = SemanticType::nominal(*instNM);
  const auto semN = universe.finalizeNominalType(
      *instN, std::array{typeS, kF64});
  const auto semNM =
      universe.finalizeNominalType(*instNM, std::array{typeM});
  const auto semW =
      universe.finalizeNominalType(*instW, std::array{typeNM});
  const auto semHM =
      universe.finalizeNominalType(*instHM, std::array{typeM});
  if (!semE || !semS || !semD || !semM || !semM3 || !semMIX || !semN ||
      !semNM || !semW || !semHM)
    return std::nullopt;

  return Fixture{
      declE,  SemanticType::nominal(*instE),  *semE,
      declS,  typeS,                          *semS,
      declD,  SemanticType::nominal(*instD),  *semD,
      declM,  typeM,                          *semM,
      declM3, SemanticType::nominal(*instM3), *semM3,
      declMIX, SemanticType::nominal(*instMIX), *semMIX,
      declN,  SemanticType::nominal(*instN),  *semN,
      declNM, typeNM,                         *semNM,
      declW,  SemanticType::nominal(*instW),  *semW,
      declHM, SemanticType::nominal(*instHM), *semHM,
  };
}

const StagingId kStaging{7};
const CleanupScopeId kScope{3};

[[nodiscard]] ValueRecord recordOf(ValueInstanceId value,
                                   SemanticType type) {
  return ValueRecord{value, type, std::nullopt};
}

[[nodiscard]] CleanupObligation obligationOf(ValueInstanceId value,
                                             BindingId carrier) {
  return CleanupObligation{value, kScope, carrier, true};
}

// A fully published M aggregate: parent V60, child V61 (Vec, cleanup).
struct PublishedM {
  std::vector<ValueRecord> values;
  std::vector<AggregateValueRecord> graph;
  std::vector<AggregateChildCleanupObligation> childObligations;
};

[[nodiscard]] std::optional<PublishedM> publishM(const Fixture& f) {
  const std::array children{ValueInstanceId{61}};
  const auto formed = detail::formAggregateValue(
      f.schemaM(), f.typeM, ValueInstanceId{60}, children);
  if (!formed.has_value())
    return std::nullopt;
  return PublishedM{
      {recordOf(ValueInstanceId{61}, kVec),
       recordOf(ValueInstanceId{60}, f.typeM)},
      {formed->record},
      formed->childObligations,
  };
}

// A fully published NM aggregate (parent V70) over the published M.
struct PublishedNM {
  std::vector<ValueRecord> values;
  std::vector<AggregateValueRecord> graph;
  std::vector<AggregateChildCleanupObligation> childObligations;
};

[[nodiscard]] std::optional<PublishedNM> publishNM(const Fixture& f) {
  const auto inner = publishM(f);
  if (!inner.has_value())
    return std::nullopt;
  const std::array children{ValueInstanceId{60}};
  const auto formed = detail::formAggregateValue(
      f.schemaNM(), f.typeNM, ValueInstanceId{70}, children);
  if (!formed.has_value())
    return std::nullopt;
  // The graph must contain BOTH records: inner M and outer NM.
  PublishedNM out{inner->values, inner->graph,
                  inner->childObligations};
  out.graph.push_back(formed->record);
  for (const auto& obligation : formed->childObligations)
    out.childObligations.push_back(obligation);
  out.values.push_back(recordOf(ValueInstanceId{70}, f.typeNM));
  return out;
}

// ---------------------------------------------------------------------
// 5A-S05 / S06 / S07: state creation.
// ---------------------------------------------------------------------
bool beginStateShape() {
  const auto fixture = createFixture();
  if (!expect(fixture.has_value()))
    return false;
  const Fixture& f = *fixture;

  const std::vector<ValueRecord> values{recordOf(ValueInstanceId{1}, kF64)};
  const std::vector<CleanupObligation> cleanup{
      obligationOf(ValueInstanceId{1}, BindingId{2})};
  const std::vector<AggregateValueRecord> graph{};

  const auto state =
      detail::beginAggregateConstruction(f.typeS, kStaging);
  if (!expect(state.has_value()))
    return false;

  // 5A-S06: initial phase and minimal contents.
  bool ok = expect(state->phase == AggregateConstructionPhase::Constructing);
  ok &= expect(state->targetType == f.typeS);
  ok &= expect(state->staging == kStaging);
  ok &= expect(!state->failure.has_value());
  ok &= expect(state->activations.empty());

  // 5A-S07: begin creates no ValueRecord / AggregateRecord; the API
  // takes no registries and the caller's registries are untouched.
  ok &= expect(values.size() == 1);
  ok &= expect(values[0] == recordOf(ValueInstanceId{1}, kF64));
  ok &= expect(cleanup.size() == 1);
  ok &= expect(graph.empty());

  // L0 builtin target rejected (nominal-only evidence rule).
  ok &= expect(!detail::beginAggregateConstruction(kF64, kStaging)
                    .has_value());
  return ok;
}

// 5A-S05: zero-field nominal state valid; activation list empty; any
// activation attempt is beyond the (empty) schema.
bool zeroFieldState() {
  const auto fixture = createFixture();
  if (!expect(fixture.has_value()))
    return false;
  const Fixture& f = *fixture;

  const auto state =
      detail::beginAggregateConstruction(f.typeE, kStaging);
  if (!expect(state.has_value()))
    return false;
  bool ok = expect(state->phase == AggregateConstructionPhase::Constructing);
  ok &= expect(state->activations.empty());

  const std::vector<ValueRecord> values{
      recordOf(ValueInstanceId{10}, kF64)};
  const std::vector<CleanupObligation> cleanup{};
  const std::vector<AggregateValueRecord> graph{};
  const std::vector<AggregateFieldSchema> emptySchema{};
  ok &= expect(!detail::activateNextAggregateField(
                    *state, emptySchema, values, cleanup, graph,
                    ValueInstanceId{10})
                    .has_value());
  // The failed attempt changed nothing.
  ok &= expect(state->activations.empty());
  return ok;
}

// ---------------------------------------------------------------------
// Activation tests.
// ---------------------------------------------------------------------

// 5A-A01 / 5A-C01 / 5A-C03: first authoritative field with a matching
// published cleanup-free child activates; no carrier created.
bool activateFirstCleanupFreeField() {
  const auto fixture = createFixture();
  if (!expect(fixture.has_value()))
    return false;
  const Fixture& f = *fixture;

  const auto state =
      detail::beginAggregateConstruction(f.typeS, kStaging);
  if (!expect(state.has_value()))
    return false;

  const std::vector<ValueRecord> values{
      recordOf(ValueInstanceId{10}, kF64)};
  const std::vector<CleanupObligation> cleanup{};
  const std::vector<AggregateValueRecord> graph{};

  const auto result = detail::activateNextAggregateField(
      *state, f.schemaS(), values, cleanup, graph,
      ValueInstanceId{10});
  if (!expect(result.has_value()))
    return false;
  bool ok = expect(result->state.activations.size() == 1);
  ok &= expect(result->state.activations[0] ==
               AggregateFieldActivation{FieldId{f.declS, FieldOrdinal{0}},
                                        ValueInstanceId{10}, false});
  ok &= expect(!result->rehomedCleanup.has_value());
  ok &= expect(result->state.phase ==
               AggregateConstructionPhase::Constructing);
  // The caller's original state is unchanged (delta style).
  ok &= expect(state->activations.empty());
  return ok;
}

// 5A-A02: the next activation uses the next declaration-order field.
bool activationFollowsDeclarationOrder() {
  const auto fixture = createFixture();
  if (!expect(fixture.has_value()))
    return false;
  const Fixture& f = *fixture;

  const auto state =
      detail::beginAggregateConstruction(f.typeS, kStaging);
  if (!expect(state.has_value()))
    return false;

  const std::vector<ValueRecord> values{
      recordOf(ValueInstanceId{10}, kF64),
      recordOf(ValueInstanceId{11}, kI64)};
  const std::vector<CleanupObligation> cleanup{};
  const std::vector<AggregateValueRecord> graph{};

  const auto first = detail::activateNextAggregateField(
      *state, f.schemaS(), values, cleanup, graph,
      ValueInstanceId{10});
  if (!expect(first.has_value()))
    return false;
  const auto second = detail::activateNextAggregateField(
      first->state, f.schemaS(), values, cleanup, graph,
      ValueInstanceId{11});
  if (!expect(second.has_value()))
    return false;
  bool ok = expect(second->state.activations.size() == 2);
  ok &= expect(second->state.activations[1].field ==
               FieldId{f.declS, FieldOrdinal{1}});
  ok &= expect(second->state.activations[1].child ==
               ValueInstanceId{11});
  return ok;
}

// 5A-A04 / 5A-A11 / 5A-A12: missing child ValueRecord rejects; state
// and cleanup registry unchanged.
bool missingChildValueRecordRejected() {
  const auto fixture = createFixture();
  if (!expect(fixture.has_value()))
    return false;
  const Fixture& f = *fixture;

  const auto state =
      detail::beginAggregateConstruction(f.typeS, kStaging);
  if (!expect(state.has_value()))
    return false;

  const std::vector<ValueRecord> values{
      recordOf(ValueInstanceId{10}, kF64)};
  const std::vector<CleanupObligation> cleanup{};
  const std::vector<AggregateValueRecord> graph{};

  const auto result = detail::activateNextAggregateField(
      *state, f.schemaS(), values, cleanup, graph,
      ValueInstanceId{99});
  bool ok = expect(!result.has_value());
  ok &= expect(state->activations.empty());
  ok &= expect(state->phase == AggregateConstructionPhase::Constructing);
  ok &= expect(cleanup.empty());
  return ok;
}

// 5A-A05: wrong child ValueRecord.type rejects.
bool childTypeMismatchRejected() {
  const auto fixture = createFixture();
  if (!expect(fixture.has_value()))
    return false;
  const Fixture& f = *fixture;

  const auto state =
      detail::beginAggregateConstruction(f.typeS, kStaging);
  if (!expect(state.has_value()))
    return false;

  const std::vector<ValueRecord> values{
      recordOf(ValueInstanceId{10}, kI64)}; // field 0 is Float64
  const std::vector<CleanupObligation> cleanup{};
  const std::vector<AggregateValueRecord> graph{};

  bool ok = expect(!detail::activateNextAggregateField(
                        *state, f.schemaS(), values, cleanup, graph,
                        ValueInstanceId{10})
                        .has_value());
  ok &= expect(state->activations.empty());
  return ok;
}

// 5A-A06: nominal child without a published aggregate record rejects.
bool unpublishedNominalChildRejected() {
  const auto fixture = createFixture();
  if (!expect(fixture.has_value()))
    return false;
  const Fixture& f = *fixture;

  const auto state =
      detail::beginAggregateConstruction(f.typeHM, kStaging);
  if (!expect(state.has_value()))
    return false;

  // ValueRecord exists and matches, but no AggregateValueRecord: the
  // child is NOT a published aggregate.
  const std::vector<ValueRecord> values{
      recordOf(ValueInstanceId{60}, f.typeM)};
  const std::vector<CleanupObligation> cleanup{
      obligationOf(ValueInstanceId{60}, BindingId{9})};
  const std::vector<AggregateValueRecord> graph{};

  bool ok = expect(!detail::activateNextAggregateField(
                        *state, f.schemaHM(), values, cleanup, graph,
                        ValueInstanceId{60})
                        .has_value());
  ok &= expect(state->activations.empty());
  return ok;
}

// 5A-A07: nominal child whose own graph is internally incoherent
// rejects (child aggregate record references a child with no
// ValueRecord).
bool incoherentNominalChildRejected() {
  const auto fixture = createFixture();
  if (!expect(fixture.has_value()))
    return false;
  const Fixture& f = *fixture;

  const auto state =
      detail::beginAggregateConstruction(f.typeHM, kStaging);
  if (!expect(state.has_value()))
    return false;

  const std::array children{ValueInstanceId{61}};
  const auto formed = detail::formAggregateValue(
      f.schemaM(), f.typeM, ValueInstanceId{60}, children);
  if (!expect(formed.has_value()))
    return false;

  // Incoherent: V61 has no ValueRecord.
  const std::vector<ValueRecord> values{
      recordOf(ValueInstanceId{60}, f.typeM)};
  const std::vector<CleanupObligation> cleanup{
      obligationOf(ValueInstanceId{60}, BindingId{9})};
  const std::vector<AggregateValueRecord> graph{formed->record};

  bool ok = expect(!detail::activateNextAggregateField(
                        *state, f.schemaHM(), values, cleanup, graph,
                        ValueInstanceId{60})
                        .has_value());
  ok &= expect(state->activations.empty());
  return ok;
}

// 5A-A08 / 5A-C12: duplicate child identity rejects even when the
// duplicate would otherwise be a valid next field.
bool duplicateChildRejected() {
  const auto fixture = createFixture();
  if (!expect(fixture.has_value()))
    return false;
  const Fixture& f = *fixture;

  const auto state =
      detail::beginAggregateConstruction(f.typeD, kStaging);
  if (!expect(state.has_value()))
    return false;

  const std::vector<ValueRecord> values{
      recordOf(ValueInstanceId{10}, kF64)};
  const std::vector<CleanupObligation> cleanup{};
  const std::vector<AggregateValueRecord> graph{};

  const auto first = detail::activateNextAggregateField(
      *state, f.schemaD(), values, cleanup, graph,
      ValueInstanceId{10});
  if (!expect(first.has_value()))
    return false;
  // Same value again: D's second field is also Float64, so only the
  // duplicate firewall rejects this.
  bool ok = expect(!detail::activateNextAggregateField(
                        first->state, f.schemaD(), values, cleanup,
                        graph, ValueInstanceId{10})
                        .has_value());
  ok &= expect(first->state.activations.size() == 1);
  return ok;
}

// 5A-A09: activation beyond the schema field count rejects.
bool activationBeyondSchemaRejected() {
  const auto fixture = createFixture();
  if (!expect(fixture.has_value()))
    return false;
  const Fixture& f = *fixture;

  const auto state =
      detail::beginAggregateConstruction(f.typeS, kStaging);
  if (!expect(state.has_value()))
    return false;

  const std::vector<ValueRecord> values{
      recordOf(ValueInstanceId{10}, kF64),
      recordOf(ValueInstanceId{11}, kI64),
      recordOf(ValueInstanceId{12}, kF64)};
  const std::vector<CleanupObligation> cleanup{};
  const std::vector<AggregateValueRecord> graph{};

  const auto first = detail::activateNextAggregateField(
      *state, f.schemaS(), values, cleanup, graph,
      ValueInstanceId{10});
  if (!expect(first.has_value()))
    return false;
  const auto second = detail::activateNextAggregateField(
      first->state, f.schemaS(), values, cleanup, graph,
      ValueInstanceId{11});
  if (!expect(second.has_value()))
    return false;
  bool ok = expect(!detail::activateNextAggregateField(
                        second->state, f.schemaS(), values, cleanup,
                        graph, ValueInstanceId{12})
                        .has_value());
  ok &= expect(second->state.activations.size() == 2);
  return ok;
}

// 5A-C02: a cleanup-free child carrying a contradictory active cleanup
// obligation rejects (no silent ignore of contradictory state).
bool contradictoryCleanupStateRejected() {
  const auto fixture = createFixture();
  if (!expect(fixture.has_value()))
    return false;
  const Fixture& f = *fixture;

  const auto state =
      detail::beginAggregateConstruction(f.typeS, kStaging);
  if (!expect(state.has_value()))
    return false;

  const std::vector<ValueRecord> values{
      recordOf(ValueInstanceId{10}, kF64)};
  const std::vector<CleanupObligation> cleanup{
      obligationOf(ValueInstanceId{10}, BindingId{5})};
  const std::vector<AggregateValueRecord> graph{};

  bool ok = expect(!detail::activateNextAggregateField(
                        *state, f.schemaS(), values, cleanup, graph,
                        ValueInstanceId{10})
                        .has_value());
  ok &= expect(state->activations.empty());
  return ok;
}

// 5A-C04 / 5A-C08 / 5A-C10: cleanup-requiring field with a valid active
// obligation re-carries it to the construction StagingId; same value,
// same scope, still active; the source carrier no longer owns it.
bool cleanupRequiringActivationRehomes() {
  const auto fixture = createFixture();
  if (!expect(fixture.has_value()))
    return false;
  const Fixture& f = *fixture;

  const auto state =
      detail::beginAggregateConstruction(f.typeM, kStaging);
  if (!expect(state.has_value()))
    return false;

  const std::vector<ValueRecord> values{
      recordOf(ValueInstanceId{20}, kVec)};
  const std::vector<CleanupObligation> cleanup{
      obligationOf(ValueInstanceId{20}, BindingId{5})};
  const std::vector<AggregateValueRecord> graph{};

  const auto result = detail::activateNextAggregateField(
      *state, f.schemaM(), values, cleanup, graph,
      ValueInstanceId{20});
  if (!expect(result.has_value()))
    return false;
  if (!expect(result->rehomedCleanup.has_value()))
    return false;

  const auto& rehomed = *result->rehomedCleanup;
  bool ok = expect(rehomed.value == ValueInstanceId{20});
  ok &= expect(rehomed.scope == kScope);
  ok &= expect(rehomed.active);
  ok &= expect(std::holds_alternative<StagingId>(rehomed.carrier));
  if (std::holds_alternative<StagingId>(rehomed.carrier))
    ok &= expect(std::get<StagingId>(rehomed.carrier) == kStaging);
  ok &= expect(!std::holds_alternative<BindingId>(rehomed.carrier) ||
               std::get<BindingId>(rehomed.carrier) != BindingId{5});

  ok &= expect(result->state.activations.size() == 1);
  ok &= expect(result->state.activations[0].cleanupCarried);
  return ok;
}

// 5A-C09: a successful rehome creates no second obligation — applying
// the delta (replace the obligation for this value) keeps the registry
// well-formed with exactly one entry.
bool rehomeCreatesNoSecondObligation() {
  const auto fixture = createFixture();
  if (!expect(fixture.has_value()))
    return false;
  const Fixture& f = *fixture;

  const auto state =
      detail::beginAggregateConstruction(f.typeM, kStaging);
  if (!expect(state.has_value()))
    return false;

  std::vector<CleanupObligation> cleanup{
      obligationOf(ValueInstanceId{20}, BindingId{5})};
  const std::vector<ValueRecord> values{
      recordOf(ValueInstanceId{20}, kVec)};
  const std::vector<AggregateValueRecord> graph{};

  const auto result = detail::activateNextAggregateField(
      *state, f.schemaM(), values, cleanup, graph,
      ValueInstanceId{20});
  if (!expect(result.has_value()) ||
      !expect(result->rehomedCleanup.has_value()))
    return false;

  // Apply the delta: replace, not append.
  for (auto& obligation : cleanup)
    if (obligation.value == result->rehomedCleanup->value)
      obligation = *result->rehomedCleanup;

  bool ok = expect(cleanup.size() == 1);
  ok &= expect(isCleanupRegistryWellFormed(cleanup));
  ok &= expect(std::holds_alternative<StagingId>(cleanup[0].carrier));
  return ok;
}

// 5A-C05 / 5A-C11: missing required obligation rejects; the activation
// record is NOT appended (append happens only after ownership is
// secured); the cleanup registry is unchanged.
bool missingRequiredCleanupRejected() {
  const auto fixture = createFixture();
  if (!expect(fixture.has_value()))
    return false;
  const Fixture& f = *fixture;

  const auto state =
      detail::beginAggregateConstruction(f.typeM, kStaging);
  if (!expect(state.has_value()))
    return false;

  const std::vector<ValueRecord> values{
      recordOf(ValueInstanceId{20}, kVec)};
  const std::vector<CleanupObligation> cleanup{};
  const std::vector<AggregateValueRecord> graph{};

  bool ok = expect(!detail::activateNextAggregateField(
                        *state, f.schemaM(), values, cleanup, graph,
                        ValueInstanceId{20})
                        .has_value());
  ok &= expect(state->activations.empty());
  ok &= expect(cleanup.empty());
  return ok;
}

// 5A-C06: an inactive obligation cannot satisfy activation.
bool inactiveCleanupRejected() {
  const auto fixture = createFixture();
  if (!expect(fixture.has_value()))
    return false;
  const Fixture& f = *fixture;

  const auto state =
      detail::beginAggregateConstruction(f.typeM, kStaging);
  if (!expect(state.has_value()))
    return false;

  const std::vector<ValueRecord> values{
      recordOf(ValueInstanceId{20}, kVec)};
  const std::vector<CleanupObligation> cleanup{CleanupObligation{
      ValueInstanceId{20}, kScope, BindingId{5}, false}};
  const std::vector<AggregateValueRecord> graph{};

  bool ok = expect(!detail::activateNextAggregateField(
                        *state, f.schemaM(), values, cleanup, graph,
                        ValueInstanceId{20})
                        .has_value());
  ok &= expect(state->activations.empty());
  return ok;
}

// 5A-C07: a malformed registry (duplicate obligations for one value)
// fails closed.
bool malformedCleanupRejected() {
  const auto fixture = createFixture();
  if (!expect(fixture.has_value()))
    return false;
  const Fixture& f = *fixture;

  const auto state =
      detail::beginAggregateConstruction(f.typeM, kStaging);
  if (!expect(state.has_value()))
    return false;

  const std::vector<ValueRecord> values{
      recordOf(ValueInstanceId{20}, kVec)};
  const std::vector<CleanupObligation> cleanup{
      obligationOf(ValueInstanceId{20}, BindingId{5}),
      obligationOf(ValueInstanceId{20}, BindingId{6})};
  const std::vector<AggregateValueRecord> graph{};

  bool ok = expect(!detail::activateNextAggregateField(
                        *state, f.schemaM(), values, cleanup, graph,
                        ValueInstanceId{20})
                        .has_value());
  ok &= expect(state->activations.empty());
  return ok;
}

// Phase 5A.1 ensure semantics (prevalidated detail): a value whose
// obligation is ALREADY carried by this domain's staging id — e.g. a
// fresh Copy root created directly into this construction's ownership
// by the production lane — is accepted unchanged by the prevalidated
// kernel. Double activation of the same value remains rejected by the
// duplicate firewall.
bool stagingPreownedValueAcceptedAtDetail() {
  const auto fixture = createFixture();
  if (!expect(fixture.has_value()))
    return false;
  const Fixture& f = *fixture;

  const auto state =
      detail::beginAggregateConstruction(f.typeM3, kStaging);
  if (!expect(state.has_value()))
    return false;

  const std::vector<ValueRecord> values{
      recordOf(ValueInstanceId{30}, kVec)};
  const std::vector<CleanupObligation> cleanup{CleanupObligation{
      ValueInstanceId{30}, kScope, kStaging, true}};
  const std::vector<AggregateValueRecord> graph{};

  const auto result = detail::activateNextAggregateField(
      *state, f.schemaM3(), values, cleanup, graph,
      ValueInstanceId{30});
  if (!expect(result.has_value()))
    return false;
  if (!expect(result->rehomedCleanup.has_value()))
    return false;
  bool ok = expect(*result->rehomedCleanup ==
                   CleanupObligation{ValueInstanceId{30}, kScope,
                                     kStaging, true});
  ok &= expect(result->state.activations.size() == 1);

  // The duplicate firewall still rejects re-activation of the value.
  ok &= expect(!detail::activateNextAggregateField(
                    result->state, f.schemaM3(), values, cleanup, graph,
                    ValueInstanceId{30})
                    .has_value());
  return ok;
}

// ---------------------------------------------------------------------
// Failure cleanup tests.
// ---------------------------------------------------------------------

// 5A-F01: zero activations — Failing -> CleanedFailed, no cleanup.
bool emptyFailureCleanup() {
  const auto fixture = createFixture();
  if (!expect(fixture.has_value()))
    return false;
  const Fixture& f = *fixture;

  const auto state =
      detail::beginAggregateConstruction(f.typeS, kStaging);
  if (!expect(state.has_value()))
    return false;

  const auto failing = detail::enterAggregateConstructionFailure(
      *state, AggregateConstructionFailureKind::InvalidConstructionState);
  if (!expect(failing.has_value()))
    return false;
  bool ok = expect(failing->phase == AggregateConstructionPhase::Failing);
  ok &= expect(failing->failure ==
               AggregateConstructionFailureKind::InvalidConstructionState);

  const std::vector<ValueRecord> values{};
  const std::vector<CleanupObligation> cleanup{};
  const std::vector<AggregateChildCleanupObligation> childObligations{};
  const std::vector<AggregateValueRecord> graph{};

  const auto cleaned = detail::cleanupFailedAggregateConstruction(
      values, cleanup, childObligations, graph, *failing);
  if (!expect(cleaned.has_value()))
    return false;
  ok &= expect(cleaned->state.phase ==
               AggregateConstructionPhase::CleanedFailed);
  ok &= expect(cleaned->retiredExternalCleanup.empty());
  ok &= expect(cleaned->retiredChildObligations.empty());
  ok &= expect(cleaned->cleanupTrace.empty());
  return ok;
}

// 5A-F02: one cleanup child retired exactly once.
bool singleChildFailureCleanup() {
  const auto fixture = createFixture();
  if (!expect(fixture.has_value()))
    return false;
  const Fixture& f = *fixture;

  const auto state =
      detail::beginAggregateConstruction(f.typeM, kStaging);
  if (!expect(state.has_value()))
    return false;

  std::vector<CleanupObligation> cleanup{
      obligationOf(ValueInstanceId{20}, BindingId{5})};
  const std::vector<ValueRecord> values{
      recordOf(ValueInstanceId{20}, kVec)};
  const std::vector<AggregateValueRecord> graph{};

  const auto activated = detail::activateNextAggregateField(
      *state, f.schemaM(), values, cleanup, graph,
      ValueInstanceId{20});
  if (!expect(activated.has_value()) ||
      !expect(activated->rehomedCleanup.has_value()))
    return false;
  for (auto& obligation : cleanup)
    if (obligation.value == ValueInstanceId{20})
      obligation = *activated->rehomedCleanup;

  const auto failing = detail::enterAggregateConstructionFailure(
      activated->state,
      AggregateConstructionFailureKind::CleanupOwnershipUnavailable);
  if (!expect(failing.has_value()))
    return false;

  const std::vector<AggregateChildCleanupObligation> childObligations{};
  const auto cleaned = detail::cleanupFailedAggregateConstruction(
      values, cleanup, childObligations, graph, *failing);
  if (!expect(cleaned.has_value()))
    return false;

  bool ok = expect(cleaned->state.phase ==
                   AggregateConstructionPhase::CleanedFailed);
  ok &= expect(cleaned->retiredExternalCleanup.size() == 1);
  ok &= expect(cleaned->retiredExternalCleanup[0] ==
               CleanupObligation{ValueInstanceId{20}, kScope, kStaging,
                                 false});
  ok &= expect(cleaned->cleanupTrace ==
               std::vector<ValueInstanceId>{ValueInstanceId{20}});
  return ok;
}

// 5A-F03: [a, b, c] cleanup runs in reverse order c, b, a — observed
// directly through the bounded cleanup trace, not just final states.
bool reverseOrderFailureCleanup() {
  const auto fixture = createFixture();
  if (!expect(fixture.has_value()))
    return false;
  const Fixture& f = *fixture;

  const auto initial =
      detail::beginAggregateConstruction(f.typeM3, kStaging);
  if (!expect(initial.has_value()))
    return false;
  AggregateConstructionState state = *initial;

  std::vector<CleanupObligation> cleanup{
      obligationOf(ValueInstanceId{30}, BindingId{5}),
      obligationOf(ValueInstanceId{31}, BindingId{5}),
      obligationOf(ValueInstanceId{32}, BindingId{5})};
  const std::vector<ValueRecord> values{
      recordOf(ValueInstanceId{30}, kVec),
      recordOf(ValueInstanceId{31}, kVec),
      recordOf(ValueInstanceId{32}, kVec)};
  const std::vector<AggregateValueRecord> graph{};

  for (std::uint64_t child = 30; child <= 32; ++child) {
    const auto activated = detail::activateNextAggregateField(
        state, f.schemaM3(), values, cleanup, graph,
        ValueInstanceId{child});
    if (!expect(activated.has_value()) ||
        !expect(activated->rehomedCleanup.has_value()))
      return false;
    for (auto& obligation : cleanup)
      if (obligation.value == ValueInstanceId{child})
        obligation = *activated->rehomedCleanup;
    state = activated->state;
  }

  const auto failing = detail::enterAggregateConstructionFailure(
      state, AggregateConstructionFailureKind::NoRemainingField);
  if (!expect(failing.has_value()))
    return false;

  const std::vector<AggregateChildCleanupObligation> childObligations{};
  const auto cleaned = detail::cleanupFailedAggregateConstruction(
      values, cleanup, childObligations, graph, *failing);
  if (!expect(cleaned.has_value()))
    return false;

  // The order witness: c, b, a.
  bool ok = expect(cleaned->cleanupTrace ==
                   std::vector<ValueInstanceId>{ValueInstanceId{32},
                                                ValueInstanceId{31},
                                                ValueInstanceId{30}});
  ok &= expect(cleaned->retiredExternalCleanup.size() == 3);
  ok &= expect(cleaned->retiredExternalCleanup[0].value ==
               ValueInstanceId{32});
  ok &= expect(cleaned->retiredExternalCleanup[1].value ==
               ValueInstanceId{31});
  ok &= expect(cleaned->retiredExternalCleanup[2].value ==
               ValueInstanceId{30});
  for (const auto& retired : cleaned->retiredExternalCleanup)
    ok &= expect(!retired.active);
  return ok;
}

// 5A-F04: mixed cleanup / no-cleanup / cleanup — the walk respects
// reverse activation order and retires only the cleanup obligations.
bool mixedCleanupWalk() {
  const auto fixture = createFixture();
  if (!expect(fixture.has_value()))
    return false;
  const Fixture& f = *fixture;

  const auto initial =
      detail::beginAggregateConstruction(f.typeMIX, kStaging);
  if (!expect(initial.has_value()))
    return false;
  AggregateConstructionState state = *initial;

  std::vector<CleanupObligation> cleanup{
      obligationOf(ValueInstanceId{40}, BindingId{5}),
      obligationOf(ValueInstanceId{42}, BindingId{5})};
  const std::vector<ValueRecord> values{
      recordOf(ValueInstanceId{40}, kVec),
      recordOf(ValueInstanceId{41}, kF64),
      recordOf(ValueInstanceId{42}, kVec)};
  const std::vector<AggregateValueRecord> graph{};

  for (std::uint64_t child = 40; child <= 42; ++child) {
    const auto activated = detail::activateNextAggregateField(
        state, f.schemaMIX(), values, cleanup, graph,
        ValueInstanceId{child});
    if (!expect(activated.has_value()))
      return false;
    if (activated->rehomedCleanup.has_value())
      for (auto& obligation : cleanup)
        if (obligation.value == ValueInstanceId{child})
          obligation = *activated->rehomedCleanup;
    state = activated->state;
  }

  const auto failing = detail::enterAggregateConstructionFailure(
      state, AggregateConstructionFailureKind::ChildTypeMismatch);
  if (!expect(failing.has_value()))
    return false;

  const std::vector<AggregateChildCleanupObligation> childObligations{};
  const auto cleaned = detail::cleanupFailedAggregateConstruction(
      values, cleanup, childObligations, graph, *failing);
  if (!expect(cleaned.has_value()))
    return false;

  // Reverse walk visits all three; only the two cleanup children are
  // retired.
  bool ok = expect(cleaned->cleanupTrace ==
                   std::vector<ValueInstanceId>{ValueInstanceId{42},
                                                ValueInstanceId{41},
                                                ValueInstanceId{40}});
  ok &= expect(cleaned->retiredExternalCleanup.size() == 2);
  ok &= expect(cleaned->retiredExternalCleanup[0].value ==
               ValueInstanceId{42});
  ok &= expect(cleaned->retiredExternalCleanup[1].value ==
               ValueInstanceId{40});
  ok &= expect(cleaned->retiredChildObligations.empty());
  return ok;
}

// 5A-F05: a published nested Struct child (M inside HM) is retired via
// the frozen subtree kernel, exactly once.
bool nestedChildFailureCleanup() {
  const auto fixture = createFixture();
  if (!expect(fixture.has_value()))
    return false;
  const Fixture& f = *fixture;

  const auto published = publishM(f);
  if (!expect(published.has_value()))
    return false;

  const auto state =
      detail::beginAggregateConstruction(f.typeHM, kStaging);
  if (!expect(state.has_value()))
    return false;

  std::vector<CleanupObligation> cleanup{
      obligationOf(ValueInstanceId{60}, BindingId{9})};

  const auto activated = detail::activateNextAggregateField(
      *state, f.schemaHM(), published->values, cleanup,
      published->graph, ValueInstanceId{60});
  if (!expect(activated.has_value()) ||
      !expect(activated->rehomedCleanup.has_value()))
    return false;
  for (auto& obligation : cleanup)
    if (obligation.value == ValueInstanceId{60})
      obligation = *activated->rehomedCleanup;

  const auto failing = detail::enterAggregateConstructionFailure(
      activated->state,
      AggregateConstructionFailureKind::ChildAggregateIncoherent);
  if (!expect(failing.has_value()))
    return false;

  const auto cleaned = detail::cleanupFailedAggregateConstruction(
      published->values, cleanup, published->childObligations,
      published->graph, *failing);
  if (!expect(cleaned.has_value()))
    return false;

  bool ok = expect(cleaned->retiredExternalCleanup.size() == 1);
  ok &= expect(cleaned->retiredExternalCleanup[0].value ==
               ValueInstanceId{60});
  ok &= expect(!cleaned->retiredExternalCleanup[0].active);
  // The nested child obligation {V61, V60} retired exactly once.
  ok &= expect(cleaned->retiredChildObligations.size() == 1);
  ok &= expect(cleaned->retiredChildObligations[0] ==
               AggregateChildCleanupObligation{ValueInstanceId{61},
                                               ValueInstanceId{60},
                                               false});
  return ok;
}

// 5A-F06: two-level nesting (NM over M) retired recursively, exactly
// once at every level.
bool twoLevelNestedFailureCleanup() {
  const auto fixture = createFixture();
  if (!expect(fixture.has_value()))
    return false;
  const Fixture& f = *fixture;

  const auto published = publishNM(f);
  if (!expect(published.has_value()))
    return false;

  const auto state =
      detail::beginAggregateConstruction(f.typeW, kStaging);
  if (!expect(state.has_value()))
    return false;

  std::vector<CleanupObligation> cleanup{
      obligationOf(ValueInstanceId{70}, BindingId{9})};

  const auto activated = detail::activateNextAggregateField(
      *state, f.schemaW(), published->values, cleanup,
      published->graph, ValueInstanceId{70});
  if (!expect(activated.has_value()) ||
      !expect(activated->rehomedCleanup.has_value()))
    return false;
  for (auto& obligation : cleanup)
    if (obligation.value == ValueInstanceId{70})
      obligation = *activated->rehomedCleanup;

  const auto failing = detail::enterAggregateConstructionFailure(
      activated->state,
      AggregateConstructionFailureKind::MissingChildValueRecord);
  if (!expect(failing.has_value()))
    return false;

  const auto cleaned = detail::cleanupFailedAggregateConstruction(
      published->values, cleanup, published->childObligations,
      published->graph, *failing);
  if (!expect(cleaned.has_value()))
    return false;

  bool ok = expect(cleaned->retiredExternalCleanup.size() == 1);
  ok &= expect(cleaned->retiredExternalCleanup[0].value ==
               ValueInstanceId{70});
  // Both levels retired exactly once: {V60, V70} and {V61, V60}.
  ok &= expect(cleaned->retiredChildObligations.size() == 2);
  ok &= expect(cleaned->retiredChildObligations[0] ==
               AggregateChildCleanupObligation{ValueInstanceId{60},
                                               ValueInstanceId{70},
                                               false});
  ok &= expect(cleaned->retiredChildObligations[1] ==
               AggregateChildCleanupObligation{ValueInstanceId{61},
                                               ValueInstanceId{60},
                                               false});
  return ok;
}

// 5A-F07: at failure cleanup, a cleanup-requiring activated child whose
// obligation is NOT carried by this domain's StagingId is an internal
// inconsistency and fails closed.
bool foreignCarrierFailureCleanupRejected() {
  const auto fixture = createFixture();
  if (!expect(fixture.has_value()))
    return false;
  const Fixture& f = *fixture;

  const auto state =
      detail::beginAggregateConstruction(f.typeM, kStaging);
  if (!expect(state.has_value()))
    return false;

  std::vector<CleanupObligation> cleanup{
      obligationOf(ValueInstanceId{20}, BindingId{5})};
  const std::vector<ValueRecord> values{
      recordOf(ValueInstanceId{20}, kVec)};
  const std::vector<AggregateValueRecord> graph{};

  const auto activated = detail::activateNextAggregateField(
      *state, f.schemaM(), values, cleanup, graph,
      ValueInstanceId{20});
  if (!expect(activated.has_value()))
    return false;

  const auto failing = detail::enterAggregateConstructionFailure(
      activated->state,
      AggregateConstructionFailureKind::CleanupStateMalformed);
  if (!expect(failing.has_value()))
    return false;

  // Tamper: the obligation is still carried by the old BindingId (the
  // ownership delta was never applied), i.e. the domain does NOT own
  // it.
  const std::vector<AggregateChildCleanupObligation> childObligations{};
  bool ok = expect(!detail::cleanupFailedAggregateConstruction(
                        values, cleanup, childObligations, graph,
                        *failing)
                        .has_value());

  // Tamper variant: obligation inactive.
  const std::vector<CleanupObligation> inactiveCleanup{CleanupObligation{
      ValueInstanceId{20}, kScope, kStaging, false}};
  ok &= expect(!detail::cleanupFailedAggregateConstruction(
                    values, inactiveCleanup, childObligations, graph,
                    *failing)
                    .has_value());
  return ok;
}

// 5A-F08: double failure cleanup rejects (CleanedFailed is terminal).
bool doubleFailureCleanupRejected() {
  const auto fixture = createFixture();
  if (!expect(fixture.has_value()))
    return false;
  const Fixture& f = *fixture;

  const auto state =
      detail::beginAggregateConstruction(f.typeS, kStaging);
  if (!expect(state.has_value()))
    return false;
  const auto failing = detail::enterAggregateConstructionFailure(
      *state, AggregateConstructionFailureKind::InvalidConstructionState);
  if (!expect(failing.has_value()))
    return false;

  const std::vector<ValueRecord> values{};
  const std::vector<CleanupObligation> cleanup{};
  const std::vector<AggregateChildCleanupObligation> childObligations{};
  const std::vector<AggregateValueRecord> graph{};

  const auto cleaned = detail::cleanupFailedAggregateConstruction(
      values, cleanup, childObligations, graph, *failing);
  if (!expect(cleaned.has_value()))
    return false;

  bool ok = expect(!detail::cleanupFailedAggregateConstruction(
                        values, cleanup, childObligations, graph,
                        cleaned->state)
                        .has_value());
  // Failure entry is also single-shot.
  ok &= expect(!detail::enterAggregateConstructionFailure(
                    *failing,
                    AggregateConstructionFailureKind::NoRemainingField)
                    .has_value());
  ok &= expect(!detail::enterAggregateConstructionFailure(
                    cleaned->state,
                    AggregateConstructionFailureKind::NoRemainingField)
                    .has_value());
  return ok;
}

// 5A-F09 / 5A-F10 / 5A-A10: activation after Failing or CleanedFailed
// rejects.
bool activationAfterFailureRejected() {
  const auto fixture = createFixture();
  if (!expect(fixture.has_value()))
    return false;
  const Fixture& f = *fixture;

  const auto state =
      detail::beginAggregateConstruction(f.typeS, kStaging);
  if (!expect(state.has_value()))
    return false;

  const std::vector<ValueRecord> values{
      recordOf(ValueInstanceId{10}, kF64)};
  const std::vector<CleanupObligation> cleanup{};
  const std::vector<AggregateValueRecord> graph{};

  const auto failing = detail::enterAggregateConstructionFailure(
      *state, AggregateConstructionFailureKind::ChildTypeMismatch);
  if (!expect(failing.has_value()))
    return false;
  bool ok = expect(!detail::activateNextAggregateField(
                        *failing, f.schemaS(), values, cleanup, graph,
                        ValueInstanceId{10})
                        .has_value());

  const std::vector<AggregateChildCleanupObligation> childObligations{};
  const auto cleaned = detail::cleanupFailedAggregateConstruction(
      values, cleanup, childObligations, graph, *failing);
  if (!expect(cleaned.has_value()))
    return false;
  ok &= expect(!detail::activateNextAggregateField(
                    cleaned->state, f.schemaS(), values, cleanup, graph,
                    ValueInstanceId{10})
                    .has_value());
  return ok;
}

// 5A-F11: failure cleanup creates no parent artifacts — the aggregate
// registry and value registry are input-only here and remain
// byte-identical after cleanup (structural proof is the static_assert
// set at the top of this file: the cleanup result has no record /
// created-values / binding members).
bool failureCleanupCreatesNoParentArtifacts() {
  const auto fixture = createFixture();
  if (!expect(fixture.has_value()))
    return false;
  const Fixture& f = *fixture;

  const auto published = publishM(f);
  if (!expect(published.has_value()))
    return false;

  const auto state =
      detail::beginAggregateConstruction(f.typeHM, kStaging);
  if (!expect(state.has_value()))
    return false;

  std::vector<CleanupObligation> cleanup{
      obligationOf(ValueInstanceId{60}, BindingId{9})};
  const auto activated = detail::activateNextAggregateField(
      *state, f.schemaHM(), published->values, cleanup,
      published->graph, ValueInstanceId{60});
  if (!expect(activated.has_value()))
    return false;
  for (auto& obligation : cleanup)
    if (obligation.value == ValueInstanceId{60})
      obligation = *activated->rehomedCleanup;

  const auto failing = detail::enterAggregateConstructionFailure(
      activated->state, AggregateConstructionFailureKind::NoRemainingField);
  if (!expect(failing.has_value()))
    return false;

  const auto valuesBefore = published->values;
  const auto graphBefore = published->graph;
  const auto cleaned = detail::cleanupFailedAggregateConstruction(
      published->values, cleanup, published->childObligations,
      published->graph, *failing);
  if (!expect(cleaned.has_value()))
    return false;

  bool ok = expect(published->values == valuesBefore);
  ok &= expect(published->graph == graphBefore);
  return ok;
}

// 5A-F12: failure cleanup does not resurrect a moved-from source. The
// cleanup API takes no binding facts at all; a moved-from source
// binding in the caller's state is untouched and unrestored.
bool failureCleanupDoesNotResurrectSource() {
  const auto fixture = createFixture();
  if (!expect(fixture.has_value()))
    return false;
  const Fixture& f = *fixture;

  const auto state =
      detail::beginAggregateConstruction(f.typeM, kStaging);
  if (!expect(state.has_value()))
    return false;

  // The prepared child V20 arrived by Move/Consume: the source binding
  // b5 is already moved-from (frozen history).
  BindingFact source{BindingId{5}, kVec, InitState::Uninitialized,
                     IdentityState::none()};
  std::vector<CleanupObligation> cleanup{
      obligationOf(ValueInstanceId{20}, BindingId{5})};
  const std::vector<ValueRecord> values{
      recordOf(ValueInstanceId{20}, kVec)};
  const std::vector<AggregateValueRecord> graph{};

  const auto activated = detail::activateNextAggregateField(
      *state, f.schemaM(), values, cleanup, graph,
      ValueInstanceId{20});
  if (!expect(activated.has_value()))
    return false;
  for (auto& obligation : cleanup)
    if (obligation.value == ValueInstanceId{20})
      obligation = *activated->rehomedCleanup;

  const auto failing = detail::enterAggregateConstructionFailure(
      activated->state,
      AggregateConstructionFailureKind::CleanupOwnershipUnavailable);
  if (!expect(failing.has_value()))
    return false;

  const std::vector<AggregateChildCleanupObligation> childObligations{};
  const auto cleaned = detail::cleanupFailedAggregateConstruction(
      values, cleanup, childObligations, graph, *failing);
  if (!expect(cleaned.has_value()))
    return false;

  // The value was retired exactly once; the moved-from source binding
  // is unchanged: not re-initialized, identity not restored.
  bool ok = expect(cleaned->retiredExternalCleanup.size() == 1);
  ok &= expect(source.init == InitState::Uninitialized);
  ok &= expect(source.identity == IdentityState::none());
  ok &= expect(source == BindingFact{BindingId{5}, kVec,
                                     InitState::Uninitialized,
                                     IdentityState::none()});
  return ok;
}

} // namespace

int main() {
  bool ok = true;
  ok &= beginStateShape();
  ok &= zeroFieldState();
  ok &= activateFirstCleanupFreeField();
  ok &= activationFollowsDeclarationOrder();
  ok &= missingChildValueRecordRejected();
  ok &= childTypeMismatchRejected();
  ok &= unpublishedNominalChildRejected();
  ok &= incoherentNominalChildRejected();
  ok &= duplicateChildRejected();
  ok &= activationBeyondSchemaRejected();
  ok &= contradictoryCleanupStateRejected();
  ok &= cleanupRequiringActivationRehomes();
  ok &= rehomeCreatesNoSecondObligation();
  ok &= missingRequiredCleanupRejected();
  ok &= inactiveCleanupRejected();
  ok &= malformedCleanupRejected();
  ok &= stagingPreownedValueAcceptedAtDetail();
  ok &= emptyFailureCleanup();
  ok &= singleChildFailureCleanup();
  ok &= reverseOrderFailureCleanup();
  ok &= mixedCleanupWalk();
  ok &= nestedChildFailureCleanup();
  ok &= twoLevelNestedFailureCleanup();
  ok &= foreignCarrierFailureCleanupRejected();
  ok &= doubleFailureCleanupRejected();
  ok &= activationAfterFailureRejected();
  ok &= failureCleanupCreatesNoParentArtifacts();
  ok &= failureCleanupDoesNotResurrectSource();

  if (!ok || failureCount != 0) {
    std::cerr << "PHASE5A_CONSTRUCTION_ACTIVATION_FAIL assertions="
              << assertionCount << " failures=" << failureCount << "\n";
    return 1;
  }

  std::cout << "PHASE5A_CONSTRUCTION_ACTIVATION_PASS assertions="
            << assertionCount << "\n";
  return 0;
}
