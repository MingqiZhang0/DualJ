#ifndef DUALJ_SEMANTICS_DATAFLOWTRANSFER_H
#define DUALJ_SEMANTICS_DATAFLOWTRANSFER_H

#include "DualJ/Semantics/DataflowState.h"

#include <optional>

namespace dualj::semantics {

[[nodiscard]] constexpr std::optional<DataflowEnvironment>
transferDataflowAssignment(
    const DataflowEnvironment& before,
    BindingId sourceBinding,
    BindingId destinationBinding) {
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

  if (source->type != destination->type)
    return std::nullopt;

  // Reading the assignment source requires it to be definitely
  // initialized on every incoming path.
  if (source->init != InitState::Initialized)
    return std::nullopt;

  // Nominal types carry no intrinsic semantics; without a TypeUniverse
  // their assignment mode is unavailable and the transfer cannot be
  // decided. Unavailable is never guessed as Copy or Move.
  const auto sourceSemantics =
      intrinsicTypeSemantics(source->type);

  if (!sourceSemantics.has_value())
    return std::nullopt;

  const AssignmentMode mode =
      sourceSemantics->assignmentMode;

  DataflowEnvironment after = before;

  DataflowBindingFact* mutableSource = nullptr;
  DataflowBindingFact* mutableDestination = nullptr;

  for (auto& fact : after.bindings) {
    if (fact.binding == sourceBinding)
      mutableSource = &fact;

    if (fact.binding == destinationBinding)
      mutableDestination = &fact;
  }

  if (mutableSource == nullptr ||
      mutableDestination == nullptr)
    return std::nullopt;

  // Self-assignment has dedicated I2-A semantics.
  if (sourceBinding == destinationBinding) {
    if (mode == AssignmentMode::Copy) {
      // A scalar Copy self-assignment creates a fresh semantic
      // ValueInstance. The CFG lattice intentionally does not invent
      // a concrete ValueInstanceId for a dynamically fresh value.
      mutableDestination->init =
          InitState::Initialized;
      mutableDestination->identity =
          IdentityState::unknown();
    } else {
      // Move self-assignment stages and reinstalls the same
      // ValueInstance, so Init/Identity are unchanged.
    }

    if (!isDataflowEnvironmentWellFormed(after))
      return std::nullopt;

    return after;
  }

  if (mode == AssignmentMode::Copy) {
    // Copy creates a fresh dynamic ValueInstance. Because this abstract
    // domain has no generative/site-sensitive identity, the sound result
    // is Unknown rather than fabricating a stable Exact identity.
    mutableDestination->init =
        InitState::Initialized;
    mutableDestination->identity =
        IdentityState::unknown();
  } else {
    // Move preserves the source ValueInstance identity.
    const IdentityState movedIdentity =
        source->identity;

    mutableSource->init =
        InitState::Uninitialized;
    mutableSource->identity =
        IdentityState::none();

    mutableDestination->init =
        InitState::Initialized;
    mutableDestination->identity =
        movedIdentity;
  }

  if (!isDataflowEnvironmentWellFormed(after))
    return std::nullopt;

  return after;
}

} // namespace dualj::semantics

#endif // DUALJ_SEMANTICS_DATAFLOWTRANSFER_H
