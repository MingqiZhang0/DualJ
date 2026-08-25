#ifndef DUALJ_SEMANTICS_DATAFLOWTRANSFER_H
#define DUALJ_SEMANTICS_DATAFLOWTRANSFER_H

#include "DualJ/Semantics/DataflowState.h"

#include <optional>

namespace dualj::semantics {

struct DataflowAssignmentFactTransfer {
  DataflowBindingFact source;
  DataflowBindingFact destination;

  friend constexpr bool operator==(const DataflowAssignmentFactTransfer &,
                                   const DataflowAssignmentFactTransfer &) =
      default;
};

// Gate G: Copy an ordinary value read from a singleton-narrowed persistent
// classification binding into an ordinary exact-class binding. The source's
// declared domain stays intact and its current identity/state are unchanged;
// the destination receives fresh Copy identity abstraction. Q|I and every
// U-bearing state fail closed and continue through unresolved/read rejection.
[[nodiscard]] constexpr std::optional<DataflowAssignmentFactTransfer>
transferNarrowedExactClassReadCopy(const DataflowBindingFact &source,
                                  const DataflowBindingFact &destination,
                                  SemanticType observedType) {
  if (!isDataflowBindingFactWellFormed(source) ||
      !isDataflowBindingFactWellFormed(destination) ||
      source.binding == destination.binding ||
      !source.declaredDomain.has_value() ||
      destination.declaredDomain.has_value() ||
      source.init != InitState::Initialized ||
      destination.type != observedType ||
      !isExactClassDomainMember(observedType) ||
      source.exactClassPossibilities != exactClassPossibility(observedType))
    return std::nullopt;
  auto after = DataflowAssignmentFactTransfer{source, destination};
  after.destination.init = InitState::Initialized;
  after.destination.identity = IdentityState::unknown();
  if (!isDataflowBindingFactWellFormed(after.destination))
    return std::nullopt;
  return after;
}

// The sparse form of the ONE canonical Copy/Move assignment state machine.
// The surrounding environment owns domain/uniqueness validation; this kernel
// validates and transforms exactly the two affected semantic facts. The
// environment overload below remains the fail-closed general API and delegates
// its transition to this function.
[[nodiscard]] constexpr std::optional<DataflowAssignmentFactTransfer>
transferDataflowAssignmentFacts(const DataflowBindingFact &source,
                                const DataflowBindingFact &destination,
                                TypeSemantics sourceSemantics) {
  if (!isDataflowBindingFactWellFormed(source) ||
      !isDataflowBindingFactWellFormed(destination) ||
      source.type != destination.type ||
      source.declaredDomain != destination.declaredDomain ||
      source.init != InitState::Initialized)
    return std::nullopt;

  DataflowAssignmentFactTransfer after{source, destination};
  const AssignmentMode mode = sourceSemantics.assignmentMode;

  // Self-assignment has dedicated I2-A semantics. Both result members carry
  // the same one-fact outcome so callers never need a second transition rule.
  if (source.binding == destination.binding) {
    if (source != destination)
      return std::nullopt;
    if (mode == AssignmentMode::Copy) {
      after.source.init = InitState::Initialized;
      after.source.identity = IdentityState::unknown();
    }
    after.destination = after.source;
  } else if (mode == AssignmentMode::Copy) {
    after.destination.init = InitState::Initialized;
    after.destination.identity = IdentityState::unknown();
    after.destination.exactClassPossibilities =
        after.source.exactClassPossibilities;
  } else {
    const IdentityState movedIdentity = source.identity;
    after.source.init = InitState::Uninitialized;
    after.source.identity = IdentityState::none();
    after.source.exactClassPossibilities = ExactClassPossibilities::None;
    after.destination.init = InitState::Initialized;
    after.destination.identity = movedIdentity;
    after.destination.exactClassPossibilities =
        source.exactClassPossibilities;
  }

  if (!isDataflowBindingFactWellFormed(after.source) ||
      !isDataflowBindingFactWellFormed(after.destination))
    return std::nullopt;
  return after;
}

// The ONE canonical abstract Copy/Move assignment transition. The
// caller supplies ALREADY-AUTHORITATIVE TypeSemantics (intrinsically
// derived for builtins by the legacy convenience overload below, or
// resolved through the authoritative program type context / TypeUniverse
// for nominal types). This kernel owns the whole assignment state
// machine (source/destination InitState and IdentityState transitions,
// self-assignment law, Move identity preservation, Copy freshness
// abstraction); callers route evidence, they never re-implement the
// transition.
[[nodiscard]] constexpr std::optional<DataflowEnvironment>
transferDataflowAssignment(
    const DataflowEnvironment& before,
    BindingId sourceBinding,
    BindingId destinationBinding,
    TypeSemantics sourceSemantics) {
  if (!isDataflowEnvironmentWellFormed(before))
    return std::nullopt;

  const DataflowBindingFact* source =
      findDataflowBindingFact(
          before,
          sourceBinding);

  const DataflowBindingFact* destination =
      findDataflowBindingFact(
          before,
          destinationBinding);

  if (source == nullptr ||
      destination == nullptr)
    return std::nullopt;

  if (source->type != destination->type ||
      source->declaredDomain != destination->declaredDomain)
    return std::nullopt;

  // Reading the assignment source requires it to be definitely
  // initialized on every incoming path.
  if (source->init != InitState::Initialized)
    return std::nullopt;

  const auto transferred =
      transferDataflowAssignmentFacts(*source, *destination, sourceSemantics);
  if (!transferred.has_value())
    return std::nullopt;

  DataflowEnvironment after = before;
  for (auto &fact : after.bindings) {
    if (fact.binding == sourceBinding)
      fact = transferred->source;
    if (fact.binding == destinationBinding)
      fact = transferred->destination;
  }

  if (!isDataflowEnvironmentWellFormed(after))
    return std::nullopt;

  return after;
}

// Legacy convenience overload (builtin-only): derives intrinsic
// TypeSemantics and delegates to the SAME canonical core above. Nominal
// types carry no intrinsic semantics, so this overload fails closed for
// them exactly as before; nominal callers must supply authoritative
// semantics through the parameterized core.
[[nodiscard]] constexpr std::optional<DataflowEnvironment>
transferDataflowAssignment(
    const DataflowEnvironment& before,
    BindingId sourceBinding,
    BindingId destinationBinding) {
  const DataflowBindingFact* source =
      findDataflowBindingFact(before, sourceBinding);
  if (source == nullptr)
    return std::nullopt;
  const auto sourceSemantics =
      intrinsicTypeSemantics(source->type);
  if (!sourceSemantics.has_value())
    return std::nullopt;
  return transferDataflowAssignment(before, sourceBinding,
                                    destinationBinding, *sourceSemantics);
}

} // namespace dualj::semantics

#endif // DUALJ_SEMANTICS_DATAFLOWTRANSFER_H
