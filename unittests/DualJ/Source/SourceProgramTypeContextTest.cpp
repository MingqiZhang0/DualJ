// SourceProgramTypeContext / nominal type formation adversarial tests.
//
// These tests attack the production nominal type formation chain:
//
//   source spelling -> predeclared nominal identity -> resolved field
//   schema -> validated finite by-value graph -> derived TypeSemantics
//
// No constructor, field access, aggregate runtime, layout, or
// representation exists anywhere in this file.

#include "DualJ/Source/SourceCallableContractFormation.h"
#include "DualJ/Source/SourceProgramReadiness.h"
#include "DualJ/Source/SourceProgramTypeContext.h"

#include <iostream>
#include <optional>
#include <source_location>
#include <string>
#include <string_view>
#include <type_traits>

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
    std::cerr << "failed type-context assertion at " << location.line()
              << "\n";
  }
  return condition;
}

constexpr TypeSemantics copyNoCleanup{AssignmentMode::Copy, false};
constexpr TypeSemantics moveCleanup{AssignmentMode::Move, true};

[[nodiscard]] bool
hasDiagnostic(const SourceProgramTypeContext& context,
              SourceNominalFormationDiagnosticKind kind) {
  for (const auto& diagnostic : context.diagnostics())
    if (diagnostic.kind == kind)
      return true;
  return false;
}

[[nodiscard]] std::string
cycleMessage(const SourceProgramTypeContext& context) {
  for (const auto& diagnostic : context.diagnostics())
    if (diagnostic.kind ==
        SourceNominalFormationDiagnosticKind::RecursiveByValueTypeCycle)
      return diagnostic.message;
  return {};
}

// T01: an empty nominal struct is legal, derives Copy/no-cleanup, and
// two empty nominal types stay distinct even though their schemas (and
// any future storage size) coincide.
bool emptyNominalIsLegalAndDistinct() {
  const auto parsed = parseDualJSource(R"duj(struct EmptyA
end

struct EmptyB
end
)duj");
  SourceProgramTypeContext context;
  context.formNominalTypes(parsed);

  bool ok = expect(context.nominalFormationSucceeded());
  ok &= expect(context.nominalTypes().size() == 2);
  const auto* emptyA = context.findNominalType("EmptyA");
  const auto* emptyB = context.findNominalType("EmptyB");
  ok &= expect(emptyA != nullptr && emptyB != nullptr);
  ok &= expect(emptyA->state == SourceNominalFormationState::Finalized);
  ok &= expect(emptyB->state == SourceNominalFormationState::Finalized);
  ok &= expect(context.typeSemantics(
                   SemanticType::nominal(emptyA->instance)) ==
               copyNoCleanup);
  ok &= expect(emptyA->declaration != emptyB->declaration);
  ok &= expect(SemanticType::nominal(emptyA->instance) !=
               SemanticType::nominal(emptyB->instance));
  return ok;
}

// T02 + T17: nominal typing is not structural. Identical schemas and
// identical derived semantics never merge identity.
bool sameSchemaNominalTypesStayDistinct() {
  const auto parsed = parseDualJSource(R"duj(struct Position
  x: Float64
  y: Float64
end

struct Velocity
  x: Float64
  y: Float64
end
)duj");
  SourceProgramTypeContext context;
  context.formNominalTypes(parsed);

  bool ok = expect(context.nominalFormationSucceeded());
  const auto* position = context.findNominalType("Position");
  const auto* velocity = context.findNominalType("Velocity");
  ok &= expect(position != nullptr && velocity != nullptr);
  ok &= expect(context.typeSemantics(
                   SemanticType::nominal(position->instance)) ==
               copyNoCleanup);
  ok &= expect(context.typeSemantics(
                   SemanticType::nominal(velocity->instance)) ==
               copyNoCleanup);
  ok &= expect(SemanticType::nominal(position->instance) !=
               SemanticType::nominal(velocity->instance));
  ok &= expect(position->declaration != velocity->declaration);

  // Field schemas preserve declaration order and resolved types.
  ok &= expect(position->fields.size() == 2);
  ok &= expect(position->fields[0].name == "x" &&
               position->fields[1].name == "y");
  ok &= expect(position->fields[0].type ==
               SemanticType::builtin(BuiltinTypeKind::Float64));
  return ok;
}

// T03: all fields Copy => aggregate Copy / no-cleanup.
bool allCopyFieldsDeriveCopyAggregate() {
  const auto parsed = parseDualJSource(R"duj(struct Vec
  x: Float64
  y: Float64
end

struct Particle
  p: Vec
  mass: Float64
end
)duj");
  SourceProgramTypeContext context;
  context.formNominalTypes(parsed);

  bool ok = expect(context.nominalFormationSucceeded());
  const auto* particle = context.findNominalType("Particle");
  ok &= expect(particle != nullptr);
  ok &= expect(context.typeSemantics(
                   SemanticType::nominal(particle->instance)) ==
               copyNoCleanup);
  return ok;
}

// T04: one Move/cleanup field => aggregate Move / requiresCleanup.
bool moveFieldDerivesMoveAggregate() {
  const auto parsed = parseDualJSource(R"duj(struct State
  position: Float64
  psi: VectorFloat64
end
)duj");
  SourceProgramTypeContext context;
  context.formNominalTypes(parsed);

  bool ok = expect(context.nominalFormationSucceeded());
  const auto* state = context.findNominalType("State");
  ok &= expect(state != nullptr);
  ok &= expect(context.typeSemantics(
                   SemanticType::nominal(state->instance)) ==
               moveCleanup);
  return ok;
}

// T05: Move/cleanup propagates outward through several nominal levels;
// Copy propagates the same way.
bool deepNestingPropagatesSemantics() {
  const auto parsed = parseDualJSource(R"duj(struct Amplitudes
  values: VectorFloat64
end

struct Wavefunction
  amplitudes: Amplitudes
end

struct System
  wavefunction: Wavefunction
  label: Bool
end

struct Scalar
  x: Float64
end

struct Pair
  first: Scalar
  second: Scalar
end

struct Triple
  pair: Pair
  third: Scalar
end
)duj");
  SourceProgramTypeContext context;
  context.formNominalTypes(parsed);

  bool ok = expect(context.nominalFormationSucceeded());
  const auto* system = context.findNominalType("System");
  const auto* triple = context.findNominalType("Triple");
  ok &= expect(system != nullptr && triple != nullptr);
  ok &= expect(context.typeSemantics(
                   SemanticType::nominal(system->instance)) ==
               moveCleanup);
  ok &= expect(context.typeSemantics(
                   SemanticType::nominal(triple->instance)) ==
               copyNoCleanup);
  return ok;
}

// T06: a declaration may reference a type declared textually later.
bool forwardReferenceIsLegal() {
  const auto parsed = parseDualJSource(R"duj(struct A
  b: B
end

struct B
  x: Float64
end
)duj");
  SourceProgramTypeContext context;
  context.formNominalTypes(parsed);

  bool ok = expect(context.nominalFormationSucceeded());
  const auto* a = context.findNominalType("A");
  const auto* b = context.findNominalType("B");
  ok &= expect(a != nullptr && b != nullptr);
  ok &= expect(a->state == SourceNominalFormationState::Finalized);
  ok &= expect(a->fields.size() == 1);
  ok &= expect(a->fields[0].type ==
               SemanticType::nominal(b->instance));
  ok &= expect(context.typeSemantics(
                   SemanticType::nominal(a->instance)) ==
               copyNoCleanup);
  return ok;
}

// T07: an unresolved field type is an error -- never a phantom nominal,
// never a builtin default, never silent.
bool unknownNominalFieldTypeFails() {
  const auto parsed = parseDualJSource(R"duj(struct A
  b: Missing
end
)duj");
  SourceProgramTypeContext context;
  context.formNominalTypes(parsed);

  bool ok = expect(!context.nominalFormationSucceeded());
  ok &= expect(hasDiagnostic(
      context, SourceNominalFormationDiagnosticKind::UnknownFieldType));
  const auto* a = context.findNominalType("A");
  ok &= expect(a != nullptr);
  ok &= expect(a->state == SourceNominalFormationState::Invalid);
  ok &= expect(!context
                    .typeSemantics(SemanticType::nominal(a->instance))
                    .has_value());
  ok &= expect(context.findNominalType("Missing") == nullptr);
  return ok;
}

// T08: direct by-value recursion is rejected with a source-oriented
// cycle diagnostic.
bool directRecursionIsRejected() {
  const auto parsed = parseDualJSource(R"duj(struct A
  a: A
end
)duj");
  SourceProgramTypeContext context;
  context.formNominalTypes(parsed);

  bool ok = expect(!context.nominalFormationSucceeded());
  ok &= expect(hasDiagnostic(
      context,
      SourceNominalFormationDiagnosticKind::RecursiveByValueTypeCycle));
  ok &= expect(cycleMessage(context) ==
               "recursive by-value type cycle: A -> A");
  const auto* a = context.findNominalType("A");
  ok &= expect(a != nullptr &&
               a->state == SourceNominalFormationState::Invalid);
  ok &= expect(!context
                    .typeSemantics(SemanticType::nominal(a->instance))
                    .has_value());
  return ok;
}

// T09: mutual recursion is rejected.
bool mutualRecursionIsRejected() {
  const auto parsed = parseDualJSource(R"duj(struct A
  b: B
end

struct B
  a: A
end
)duj");
  SourceProgramTypeContext context;
  context.formNominalTypes(parsed);

  bool ok = expect(!context.nominalFormationSucceeded());
  ok &= expect(cycleMessage(context) ==
               "recursive by-value type cycle: A -> B -> A");
  const auto* a = context.findNominalType("A");
  const auto* b = context.findNominalType("B");
  ok &= expect(a != nullptr && b != nullptr);
  ok &= expect(a->state == SourceNominalFormationState::Invalid);
  ok &= expect(b->state == SourceNominalFormationState::Invalid);
  return ok;
}

// T10: a long cycle is rejected, not just direct self-reference.
bool longCycleIsRejected() {
  const auto parsed = parseDualJSource(R"duj(struct A
  b: B
end

struct B
  c: C
end

struct C
  d: D
end

struct D
  a: A
end
)duj");
  SourceProgramTypeContext context;
  context.formNominalTypes(parsed);

  bool ok = expect(!context.nominalFormationSucceeded());
  ok &= expect(cycleMessage(context) ==
               "recursive by-value type cycle: A -> B -> C -> D -> A");
  for (const auto& descriptor : context.nominalTypes())
    ok &= expect(descriptor.state ==
                 SourceNominalFormationState::Invalid);
  return ok;
}

// T11: an acyclic diamond is legal and must not be mistaken for a
// cycle.
bool acyclicDiamondIsLegal() {
  const auto parsed = parseDualJSource(R"duj(struct A
  b: B
  c: C
end

struct B
  d: D
end

struct C
  d: D
end

struct D
  x: Float64
end
)duj");
  SourceProgramTypeContext context;
  context.formNominalTypes(parsed);

  bool ok = expect(context.nominalFormationSucceeded());
  const auto* a = context.findNominalType("A");
  ok &= expect(a != nullptr &&
               a->state == SourceNominalFormationState::Finalized);
  ok &= expect(context.typeSemantics(
                   SemanticType::nominal(a->instance)) ==
               copyNoCleanup);
  return ok;
}

// T12: declaration order does not decide formation legality; both
// orders form the same semantic relations and derived semantics.
bool declarationOrderDoesNotDecideLegality() {
  constexpr std::string_view forwardOrder = R"duj(struct A
  b: B
end

struct B
  x: Float64
end
)duj";
  constexpr std::string_view reverseOrder = R"duj(struct B
  x: Float64
end

struct A
  b: B
end
)duj";

  SourceProgramTypeContext forward;
  const auto parsedForward = parseDualJSource(forwardOrder);
  forward.formNominalTypes(parsedForward);
  SourceProgramTypeContext reverse;
  const auto parsedReverse = parseDualJSource(reverseOrder);
  reverse.formNominalTypes(parsedReverse);

  bool ok = expect(forward.nominalFormationSucceeded());
  ok &= expect(reverse.nominalFormationSucceeded());
  const auto* forwardA = forward.findNominalType("A");
  const auto* reverseA = reverse.findNominalType("A");
  const auto* reverseB = reverse.findNominalType("B");
  ok &= expect(forwardA != nullptr && reverseA != nullptr &&
               reverseB != nullptr);
  ok &= expect(forwardA->fields[0].type.isNominal() &&
               reverseA->fields[0].type ==
                   SemanticType::nominal(reverseB->instance));
  ok &= expect(forward.typeSemantics(
                   SemanticType::nominal(forwardA->instance)) ==
               reverse.typeSemantics(
                   SemanticType::nominal(reverseA->instance)));
  return ok;
}

// T13: duplicate nominal type names in the same program type namespace
// are an error; the first declaration keeps the registration (never a
// silent last-wins overwrite).
bool duplicateNominalNameFails() {
  const auto parsed = parseDualJSource(R"duj(struct State
  x: Float64
end

struct State
  y: Float64
end
)duj");
  SourceProgramTypeContext context;
  context.formNominalTypes(parsed);

  bool ok = expect(!context.nominalFormationSucceeded());
  ok &= expect(hasDiagnostic(
      context,
      SourceNominalFormationDiagnosticKind::DuplicateNominalTypeName));
  const auto* state = context.findNominalType("State");
  ok &= expect(state != nullptr);
  ok &= expect(state->fields.size() == 1 &&
               state->fields[0].name == "x");
  return ok;
}

// T14: duplicate field names are an error and invalidate the type.
bool duplicateFieldNameFails() {
  const auto parsed = parseDualJSource(R"duj(struct Position
  x: Float64
  x: Float64
end
)duj");
  SourceProgramTypeContext context;
  context.formNominalTypes(parsed);

  bool ok = expect(!context.nominalFormationSucceeded());
  ok &= expect(hasDiagnostic(
      context, SourceNominalFormationDiagnosticKind::DuplicateFieldName));
  const auto* position = context.findNominalType("Position");
  ok &= expect(position != nullptr &&
               position->state ==
                   SourceNominalFormationState::Invalid);
  ok &= expect(!context
                    .typeSemantics(
                        SemanticType::nominal(position->instance))
                    .has_value());
  return ok;
}

// T15: builtin identity and semantics through the context match the
// frozen intrinsic table exactly.
bool builtinSemanticsAreUnchanged() {
  SourceProgramTypeContext context;
  bool ok = expect(
      context.typeSemantics(
          SemanticType::builtin(BuiltinTypeKind::Float64)) ==
      copyNoCleanup);
  ok &= expect(context.typeSemantics(
                   SemanticType::builtin(BuiltinTypeKind::Int64)) ==
               copyNoCleanup);
  ok &= expect(context.typeSemantics(
                   SemanticType::builtin(BuiltinTypeKind::Bool)) ==
               copyNoCleanup);
  ok &= expect(
      context.typeSemantics(
          SemanticType::builtin(BuiltinTypeKind::VectorFloat64)) ==
      moveCleanup);
  return ok;
}

// T16: a nominal type is never equal to a builtin, whatever the
// payloads.
bool nominalIsNeverBuiltin() {
  const auto parsed = parseDualJSource("struct A\n  x: Float64\nend\n");
  SourceProgramTypeContext context;
  context.formNominalTypes(parsed);

  const auto* a = context.findNominalType("A");
  bool ok = expect(a != nullptr);
  const auto type = SemanticType::nominal(a->instance);
  ok &= expect(type != SemanticType::builtin(BuiltinTypeKind::Float64));
  ok &= expect(type != SemanticType::builtin(BuiltinTypeKind::Int64));
  ok &= expect(type != SemanticType::builtin(BuiltinTypeKind::Bool));
  ok &= expect(
      type != SemanticType::builtin(BuiltinTypeKind::VectorFloat64));
  return ok;
}

// T18: invalid formation grants no semantics anywhere downstream --
// including types that merely reference an invalid type.
bool invalidFormationGrantsNoSemantics() {
  const auto parsed = parseDualJSource(R"duj(struct Cycle
  self: Cycle
end

struct UsesCycle
  cycle: Cycle
end

struct HasUnknown
  field: Missing
end

struct UsesUnknown
  inner: HasUnknown
end

struct Fine
  x: Float64
end
)duj");
  SourceProgramTypeContext context;
  context.formNominalTypes(parsed);

  bool ok = expect(!context.nominalFormationSucceeded());
  for (const char* name :
       {"Cycle", "UsesCycle", "HasUnknown", "UsesUnknown"}) {
    const auto* descriptor = context.findNominalType(name);
    ok &= expect(descriptor != nullptr);
    ok &= expect(descriptor->state ==
                 SourceNominalFormationState::Invalid);
    ok &= expect(!context
                      .typeSemantics(
                          SemanticType::nominal(descriptor->instance))
                      .has_value());
  }
  // Unaffected valid types still finalize.
  const auto* fine = context.findNominalType("Fine");
  ok &= expect(fine != nullptr &&
               fine->state == SourceNominalFormationState::Finalized);
  ok &= expect(context.typeSemantics(
                   SemanticType::nominal(fine->instance)) ==
               copyNoCleanup);
  return ok;
}

// T19: the Phase 1A identity-scope guarantees hold through the
// production context: same source in two domains yields distinct
// identities, and foreign identities are rejected by every query.
bool crossContextIdentityStaysSafe() {
  constexpr std::string_view source = "struct A\n  x: Float64\nend\n";

  SourceProgramTypeContext contextA;
  const auto parsedA = parseDualJSource(source);
  contextA.formNominalTypes(parsedA);
  SourceProgramTypeContext contextB;
  const auto parsedB = parseDualJSource(source);
  contextB.formNominalTypes(parsedB);

  const auto* a = contextA.findNominalType("A");
  const auto* b = contextB.findNominalType("A");
  bool ok = expect(a != nullptr && b != nullptr);

  // Attack precondition: the local payloads collide.
  ok &= expect(a->instance.local() == b->instance.local());
  ok &= expect(a->declaration.local() == b->declaration.local());
  ok &= expect(a->instance.universe() != b->instance.universe());

  ok &= expect(a->declaration != b->declaration);
  ok &= expect(a->instance != b->instance);
  ok &= expect(SemanticType::nominal(a->instance) !=
               SemanticType::nominal(b->instance));

  // Foreign membership queries reject; no mis-hit, no permission.
  ok &= expect(!contextB.universe().isKnownInstance(a->instance));
  ok &= expect(!contextB.universe().declarationOf(a->instance)
                    .has_value());
  ok &= expect(!contextB.typeSemantics(SemanticType::nominal(a->instance))
                    .has_value());

  // Repeated formation of the same source under a FRESH domain (the
  // canonical repeated-analysis model: one analysis = one domain)
  // replays the deterministic local allocation sequence and the same
  // derived semantics, but the nominal identity is distinct -- raw
  // numeric identity never aliases across independent authorities.
  SourceProgramTypeContext replay;
  const auto parsedReplay = parseDualJSource(source);
  replay.formNominalTypes(parsedReplay);
  const auto* replayed = replay.findNominalType("A");
  ok &= expect(replayed != nullptr);
  ok &= expect(replayed->instance.local() == a->instance.local());
  ok &= expect(replayed->instance != a->instance);
  ok &= expect(SemanticType::nominal(replayed->instance) !=
               SemanticType::nominal(a->instance));
  ok &= expect(replay.typeSemantics(
                   SemanticType::nominal(replayed->instance)) ==
               contextA.typeSemantics(
                   SemanticType::nominal(a->instance)));
  return ok;
}

// T20 (ownership half): the context is the sole production authority --
// it can never be copied or moved, so its universe can never be
// duplicated with divergent counters. The firewall half is structural:
// no formation or query API accepts policy, target, device, layout,
// size, MLIR, or LLVM input, so there is nothing to test at runtime.
bool contextOwnershipIsStructurallyUnique() {
  static_assert(
      !std::is_copy_constructible_v<SourceProgramTypeContext>);
  static_assert(
      !std::is_move_constructible_v<SourceProgramTypeContext>);
  static_assert(
      !std::is_copy_assignable_v<SourceProgramTypeContext>);
  static_assert(
      !std::is_move_assignable_v<SourceProgramTypeContext>);
  return expect(true);
}

// The program type namespace is separate from the lexical value
// namespace: a value binding and a nominal type may share a spelling.
bool typeAndValueNamespacesAreSeparate() {
  const auto parsed = parseDualJSource(R"duj(struct State
  x: Float64
end

function main() -> Float64
  State: Float64 = 1.0
  State
end
)duj");
  bool ok = expect(parsed.complete());

  SourceProgramTypeContext context;
  context.formNominalTypes(parsed);
  ok &= expect(context.nominalFormationSucceeded());
  ok &= expect(context.findNominalType("State") != nullptr);

  // The value binding named State resolves in the lexical namespace
  // without colliding with the nominal type named State.
  const auto lexical = resolveSourceSyntaxLexically(parsed);
  ok &= expect(lexical.diagnostics.empty());
  return ok;
}

// Production pipeline integration: the program driver creates the
// context, formation runs as part of analysis, and nominal formation
// diagnostics turn the compilation unit Invalid.
bool driverIntegrationWorks() {
  ConservativeSourceDiscardabilityAuthority discardability;
  ConservativeSourceIterationAuthority iteration;
  const SourceSemanticAuthorities authorities{{}, discardability,
                                              iteration, {}};

  const auto legal = analyzeDualJSourceProgramSemantics(R"duj(struct Position
  x: Float64
  y: Float64
end

function main() -> Float64
  25.0
end
)duj",
      authorities);
  bool ok = expect(legal.analysis.typeContext != nullptr);
  ok &= expect(
      legal.analysis.typeContext->nominalFormationSucceeded());
  const auto* position =
      legal.analysis.typeContext->findNominalType("Position");
  ok &= expect(position != nullptr);
  ok &= expect(legal.analysis.typeContext
                   ->typeSemantics(
                       SemanticType::nominal(position->instance))
                   .has_value());
  ok &= expect(legal.unitStatus == CompilationUnitCheckStatus::Valid);

  const auto recursive = analyzeDualJSourceProgramSemantics(R"duj(struct Node
  next: Node
end

function main() -> Float64
  25.0
end
)duj",
      authorities);
  ok &= expect(
      !recursive.analysis.typeContext->nominalFormationSucceeded());
  ok &= expect(recursive.unitStatus ==
               CompilationUnitCheckStatus::Invalid);
  return ok;
}

// ---------------------------------------------------------------------
// Phase 2A: persistent semantic identity domain ownership
// ---------------------------------------------------------------------

[[nodiscard]] SourceSemanticAuthorities
minimalAuthorities(const SourceDiscardabilityAuthority& discardability,
                   const SourceIterationAuthority& iteration) {
  return SourceSemanticAuthorities{{}, discardability, iteration, {}};
}

// T2B-01/03/05/06/07 (driver level): every analysis owns a fresh
// process-unique semantic identity domain -- the analysis API has no
// domain or issuer parameter at all. The Phase 2A/2B RED attacks are no
// longer expressible: TypeUniverseId has no public constructor, no
// identity-accepting TypeUniverse or SourceProgramTypeContext
// constructor exists, and local nominal identities cannot be forged
// from an observed (domain, local) pair.
bool sameDomainCannotCreateDivergentAuthorities() {
  static_assert(!std::is_constructible_v<TypeUniverseId, std::uint64_t>);
  static_assert(!std::is_convertible_v<std::uint64_t, TypeUniverseId>);
  // Authority non-reconstruction (T2B-05).
  static_assert(!std::is_constructible_v<TypeUniverse, TypeUniverseId>);
  static_assert(
      !std::is_constructible_v<SourceProgramTypeContext,
                               TypeUniverseId>);
  // Local identity non-forgery (T2B-06/07).
  static_assert(!std::is_constructible_v<TypeDeclarationId,
                                         TypeUniverseId, std::uint64_t>);
  static_assert(!std::is_constructible_v<NominalTypeInstanceId,
                                         TypeUniverseId, std::uint64_t>);

  ConservativeSourceDiscardabilityAuthority discardability;
  ConservativeSourceIterationAuthority iteration;
  const auto authorities =
      minimalAuthorities(discardability, iteration);

  // The original RED reproduction shape: two independent analyses whose
  // first nominal declarations have colliding local payloads.
  const auto analysisA = analyzeDualJSourceProgram(
      "struct Position\n  x: Float64\nend\n", authorities);
  const auto analysisB = analyzeDualJSourceProgram(
      "struct Velocity\n  x: Float64\nend\n", authorities);

  bool ok = expect(analysisA.typeContext != nullptr &&
                   analysisB.typeContext != nullptr);
  ok &= expect(analysisA.typeContext->identity() !=
               analysisB.typeContext->identity());

  const auto* position =
      analysisA.typeContext->findNominalType("Position");
  const auto* velocity =
      analysisB.typeContext->findNominalType("Velocity");
  ok &= expect(position != nullptr && velocity != nullptr);

  // Attack precondition still holds: the local payloads collide.
  ok &= expect(position->declaration.local() ==
               velocity->declaration.local());
  ok &= expect(position->instance.local() == velocity->instance.local());

  // The identities are distinct because the domains are distinct.
  ok &= expect(position->declaration != velocity->declaration);
  ok &= expect(position->instance != velocity->instance);
  ok &= expect(SemanticType::nominal(position->instance) !=
               SemanticType::nominal(velocity->instance));
  return ok;
}

// T2A-03/T2A-04: the canonical repeated-analysis model. Within ONE
// analysis artifact the canonical nominal identity is stable across
// repeated inspection. A repeated analysis of the same source mints a
// FRESH domain: structurally equivalent, identity-distinct. Source text
// equality is never type identity.
bool repeatedAnalysisMintsFreshDomain() {
  ConservativeSourceDiscardabilityAuthority discardability;
  ConservativeSourceIterationAuthority iteration;
  const auto authorities =
      minimalAuthorities(discardability, iteration);
  constexpr std::string_view source =
      "struct State\n  x: Float64\nend\n";

  const auto first =
      analyzeDualJSourceProgram(source, authorities);
  const auto second =
      analyzeDualJSourceProgram(source, authorities);

  const auto* stateFirst = first.typeContext->findNominalType("State");
  const auto* stateSecond =
      second.typeContext->findNominalType("State");
  bool ok = expect(stateFirst != nullptr && stateSecond != nullptr);

  // Same-domain stability within one artifact.
  ok &= expect(first.typeContext->findNominalType("State")->instance ==
               stateFirst->instance);

  // Fresh domain: equivalent structure and semantics, distinct identity.
  ok &= expect(first.typeContext->identity() !=
               second.typeContext->identity());
  ok &= expect(stateFirst->instance.local() ==
               stateSecond->instance.local());
  ok &= expect(stateFirst->instance != stateSecond->instance);
  ok &= expect(stateFirst->fields.size() ==
               stateSecond->fields.size());
  ok &= expect(first.typeContext->typeSemantics(
                   SemanticType::nominal(stateFirst->instance)) ==
               second.typeContext->typeSemantics(
                   SemanticType::nominal(stateSecond->instance)));
  return ok;
}

// T2A-05 + artifact lifetime: a SemanticType copied out of a destroyed
// artifact keeps its domain-qualified identity: it can never alias a
// type from another domain, and foreign queries still reject.
bool extractedSemanticTypeOutlivesArtifactSafely() {
  ConservativeSourceDiscardabilityAuthority discardability;
  ConservativeSourceIterationAuthority iteration;
  const auto authorities =
      minimalAuthorities(discardability, iteration);

  std::optional<SemanticType> extracted;
  {
    const auto analysisA = analyzeDualJSourceProgram("struct Position\n  x: Float64\nend\n", authorities);
    extracted = SemanticType::nominal(
        analysisA.typeContext->findNominalType("Position")->instance);
  }
  // analysisA and its context are destroyed; the value remains.
  const auto analysisB = analyzeDualJSourceProgram("struct Velocity\n  x: Float64\nend\n", authorities);
  const auto* velocity =
      analysisB.typeContext->findNominalType("Velocity");

  bool ok = expect(extracted.has_value() && velocity != nullptr);
  ok &= expect(extracted->isNominal());
  ok &= expect(*extracted !=
               SemanticType::nominal(velocity->instance));
  ok &= expect(
      !analysisB.typeContext->typeSemantics(*extracted).has_value());
  ok &= expect(!analysisB.typeContext->universe()
                    .isKnownInstance(*extracted->asNominal()));
  return ok;
}

// T2A-06 + T2A-07: copying an analysis artifact copies a HANDLE to the
// same single semantic domain authority -- never a second universe.
bool artifactCopiesShareOneAuthority() {
  ConservativeSourceDiscardabilityAuthority discardability;
  ConservativeSourceIterationAuthority iteration;
  const auto authorities =
      minimalAuthorities(discardability, iteration);

  const auto original = analyzeDualJSourceProgram("struct Position\n  x: Float64\nend\n", authorities);
  const auto copied = original;

  // One authority object, shared by both artifacts.
  bool ok = expect(original.typeContext != nullptr &&
                   copied.typeContext != nullptr);
  ok &= expect(original.typeContext == copied.typeContext);
  ok &= expect(original.typeContext->identity() ==
               copied.typeContext->identity());

  const auto* viaOriginal =
      original.typeContext->findNominalType("Position");
  const auto* viaCopied =
      copied.typeContext->findNominalType("Position");
  ok &= expect(viaOriginal != nullptr && viaCopied != nullptr);
  // Same authority => same identity. This is the ONLY way two artifacts
  // may see equal nominal identities: they share the one authority.
  ok &= expect(viaOriginal->instance == viaCopied->instance);
  return ok;
}

// T2A-08: two simultaneously-live artifacts keep domain-distinct
// identities under interleaved queries.
bool simultaneousArtifactsKeepDistinctIdentities() {
  ConservativeSourceDiscardabilityAuthority discardability;
  ConservativeSourceIterationAuthority iteration;
  const auto authorities =
      minimalAuthorities(discardability, iteration);

  const auto analysisA = analyzeDualJSourceProgram("struct State\n  x: Float64\nend\n", authorities);
  const auto analysisB = analyzeDualJSourceProgram("struct State\n  y: Bool\nend\n", authorities);

  // Same spelling, same declaration position, different programs:
  // State_A != State_B, even with colliding local payloads.
  const auto* stateA = analysisA.typeContext->findNominalType("State");
  const auto* stateB = analysisB.typeContext->findNominalType("State");
  bool ok = expect(stateA != nullptr && stateB != nullptr);
  ok &= expect(stateA->instance.local() == stateB->instance.local());
  ok &= expect(stateA->instance != stateB->instance);
  ok &= expect(SemanticType::nominal(stateA->instance) !=
               SemanticType::nominal(stateB->instance));

  // Interleaved queries stay domain-correct.
  ok &= expect(analysisA.typeContext->typeSemantics(
                   SemanticType::nominal(stateA->instance)) ==
               copyNoCleanup);
  ok &= expect(analysisB.typeContext->typeSemantics(
                   SemanticType::nominal(stateA->instance)) ==
               std::nullopt);
  ok &= expect(analysisB.typeContext->typeSemantics(
                   SemanticType::nominal(stateB->instance)) ==
               copyNoCleanup);
  ok &= expect(analysisA.typeContext->typeSemantics(
                   SemanticType::nominal(stateB->instance)) ==
               std::nullopt);
  return ok;
}

// T2A-09 + T2A-11: builtin semantics are domain-independent and the
// derived nominal semantics are exactly the Phase 2 results, through
// the driver-owned context.
bool semanticsResultsAreUnchangedThroughArtifacts() {
  ConservativeSourceDiscardabilityAuthority discardability;
  ConservativeSourceIterationAuthority iteration;
  const auto authorities =
      minimalAuthorities(discardability, iteration);

  const auto analysis = analyzeDualJSourceProgram("struct Vec\n  x: Float64\nend\n"
      "struct State\n  p: Vec\n  psi: VectorFloat64\nend\n",
      authorities);
  const auto& context = *analysis.typeContext;

  bool ok = expect(
      context.typeSemantics(
          SemanticType::builtin(BuiltinTypeKind::Float64)) ==
      copyNoCleanup);
  ok &= expect(context.typeSemantics(
                   SemanticType::builtin(BuiltinTypeKind::Bool)) ==
               copyNoCleanup);
  ok &= expect(
      context.typeSemantics(
          SemanticType::builtin(BuiltinTypeKind::VectorFloat64)) ==
      moveCleanup);

  const auto* vec = context.findNominalType("Vec");
  const auto* state = context.findNominalType("State");
  ok &= expect(vec != nullptr && state != nullptr);
  ok &= expect(context.typeSemantics(
                   SemanticType::nominal(vec->instance)) ==
               copyNoCleanup);
  ok &= expect(context.typeSemantics(
                   SemanticType::nominal(state->instance)) ==
               moveCleanup);
  return ok;
}

} // namespace

int main() {
  bool ok = true;
  ok &= emptyNominalIsLegalAndDistinct();
  ok &= sameSchemaNominalTypesStayDistinct();
  ok &= allCopyFieldsDeriveCopyAggregate();
  ok &= moveFieldDerivesMoveAggregate();
  ok &= deepNestingPropagatesSemantics();
  ok &= forwardReferenceIsLegal();
  ok &= unknownNominalFieldTypeFails();
  ok &= directRecursionIsRejected();
  ok &= mutualRecursionIsRejected();
  ok &= longCycleIsRejected();
  ok &= acyclicDiamondIsLegal();
  ok &= declarationOrderDoesNotDecideLegality();
  ok &= duplicateNominalNameFails();
  ok &= duplicateFieldNameFails();
  ok &= builtinSemanticsAreUnchanged();
  ok &= nominalIsNeverBuiltin();
  ok &= invalidFormationGrantsNoSemantics();
  ok &= crossContextIdentityStaysSafe();
  ok &= contextOwnershipIsStructurallyUnique();
  ok &= typeAndValueNamespacesAreSeparate();
  ok &= driverIntegrationWorks();
  ok &= sameDomainCannotCreateDivergentAuthorities();
  ok &= repeatedAnalysisMintsFreshDomain();
  ok &= extractedSemanticTypeOutlivesArtifactSafely();
  ok &= artifactCopiesShareOneAuthority();
  ok &= simultaneousArtifactsKeepDistinctIdentities();
  ok &= semanticsResultsAreUnchangedThroughArtifacts();

  if (!ok || failureCount != 0) {
    std::cerr << "TYPE_CONTEXT_FAIL assertions=" << assertionCount
              << " failures=" << failureCount << "\n";
    return 1;
  }

  std::cout << "TYPE_CONTEXT_PASS assertions=" << assertionCount
            << "\n";
  return 0;
}
