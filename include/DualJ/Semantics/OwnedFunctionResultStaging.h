#ifndef DUALJ_SEMANTICS_OWNEDFUNCTIONRESULTSTAGING_H
#define DUALJ_SEMANTICS_OWNEDFUNCTIONRESULTSTAGING_H

#include "DualJ/Semantics/SemanticState.h"

#include <cstdint>
#include <optional>
#include <span>
#include <variant>

namespace dualj::semantics {

// Function-result transfer is explicit semantic authority and is not derived
// from ordinary type-semantics assignment mode (builtinTypeSemantics()).
enum class FunctionResultTransferMode : std::uint8_t {
  Move,
  Copy,
};

enum class OwnedResultStagePhase : std::uint8_t {
  Staged,
  CalleeLocalsCleaned,
  BoundaryHandedOff,
  CallerAdopted,
};

enum class ResultCleanupResponsibility : std::uint8_t {
  NotRequired,
  CalleeStaging,
  Boundary,
  Caller,
};

struct OwnedResultStagingState {
  FunctionResultTransferMode transferMode;
  OwnedResultStagePhase phase;

  BindingFact source;
  ValueInstanceId sourceValue;
  ValueInstanceId resultValue;
  ValueRecord resultRecord;

  StagingId staging;
  CleanupScopeId calleeScope;

  ResultCleanupResponsibility cleanupResponsibility;
  std::optional<CleanupObligation> cleanup;

  // These authorities do not exist before caller adoption.
  std::optional<BindingId> callerBinding;
  std::optional<CleanupScopeId> callerScope;

  friend constexpr bool operator==(
      const OwnedResultStagingState&,
      const OwnedResultStagingState&) = default;
};

namespace owned_result_staging_detail {

[[nodiscard]] constexpr bool isKnown(FunctionResultTransferMode mode) {
  switch (mode) {
  case FunctionResultTransferMode::Move:
  case FunctionResultTransferMode::Copy:
    return true;
  }
  return false;
}

[[nodiscard]] constexpr bool isKnown(OwnedResultStagePhase phase) {
  switch (phase) {
  case OwnedResultStagePhase::Staged:
  case OwnedResultStagePhase::CalleeLocalsCleaned:
  case OwnedResultStagePhase::BoundaryHandedOff:
  case OwnedResultStagePhase::CallerAdopted:
    return true;
  }
  return false;
}

[[nodiscard]] constexpr bool
isKnown(ResultCleanupResponsibility responsibility) {
  switch (responsibility) {
  case ResultCleanupResponsibility::NotRequired:
  case ResultCleanupResponsibility::CalleeStaging:
  case ResultCleanupResponsibility::Boundary:
  case ResultCleanupResponsibility::Caller:
    return true;
  }
  return false;
}

[[nodiscard]] constexpr std::optional<ValueRecord>
findValueRecord(
    std::span<const ValueRecord> values,
    ValueInstanceId value) {
  for (const auto& record : values) {
    if (record.value == value)
      return record;
  }
  return std::nullopt;
}

} // namespace owned_result_staging_detail

[[nodiscard]] constexpr bool
isOwnedResultStagingStateWellFormed(
    const OwnedResultStagingState& state) {
  using namespace owned_result_staging_detail;

  if (!isKnown(state.transferMode) ||
      !isKnown(state.phase) ||
      !isKnown(state.cleanupResponsibility) ||
      !isStraightLineBindingFactWellFormed(state.source) ||
      state.resultRecord.value != state.resultValue ||
      state.resultRecord.type != state.source.type)
    return false;

  if (state.transferMode == FunctionResultTransferMode::Move) {
    if (state.sourceValue != state.resultValue ||
        state.source.init != InitState::Uninitialized)
      return false;
  } else {
    if (state.sourceValue == state.resultValue ||
        state.source.init != InitState::Initialized ||
        state.source.identity.exactValue() != state.sourceValue)
      return false;
  }

  const auto resultSemantics =
      intrinsicTypeSemantics(state.resultRecord.type);
  if (!resultSemantics.has_value())
    return false;

  const bool cleanupRequired =
      resultSemantics->requiresCleanup;

  if (!cleanupRequired) {
    if (state.cleanupResponsibility !=
            ResultCleanupResponsibility::NotRequired ||
        state.cleanup.has_value())
      return false;
  } else {
    switch (state.phase) {
    case OwnedResultStagePhase::Staged:
    case OwnedResultStagePhase::CalleeLocalsCleaned:
      if (state.cleanupResponsibility !=
              ResultCleanupResponsibility::CalleeStaging ||
          !state.cleanup.has_value() ||
          state.cleanup->value != state.resultValue ||
          state.cleanup->scope != state.calleeScope ||
          !state.cleanup->active ||
          !std::holds_alternative<StagingId>(
              state.cleanup->carrier) ||
          std::get<StagingId>(state.cleanup->carrier) != state.staging)
        return false;
      break;

    case OwnedResultStagePhase::BoundaryHandedOff:
      if (state.cleanupResponsibility !=
              ResultCleanupResponsibility::Boundary ||
          state.cleanup.has_value())
        return false;
      break;

    case OwnedResultStagePhase::CallerAdopted:
      if (state.cleanupResponsibility !=
              ResultCleanupResponsibility::Caller ||
          !state.cleanup.has_value() ||
          !state.callerBinding.has_value() ||
          !state.callerScope.has_value() ||
          state.cleanup->value != state.resultValue ||
          state.cleanup->scope != *state.callerScope ||
          !state.cleanup->active ||
          !std::holds_alternative<BindingId>(
              state.cleanup->carrier) ||
          std::get<BindingId>(state.cleanup->carrier) !=
              *state.callerBinding)
        return false;
      break;
    }
  }

  if (state.phase == OwnedResultStagePhase::CallerAdopted)
    return state.callerBinding.has_value() &&
           state.callerScope.has_value();

  return !state.callerBinding.has_value() &&
         !state.callerScope.has_value();
}

// Acquire a dedicated function-result staging carrier.
//
// Move preserves ValueInstance and requires existing active cleanup authority.
// Copy creates a fresh ValueInstance and does not assert distinct storage.
[[nodiscard]] constexpr std::optional<OwnedResultStagingState>
stageOwnedFunctionResult(
    std::span<const ValueRecord> values,
    std::span<const CleanupObligation> cleanup,
    const BindingFact& source,
    FunctionResultTransferMode transferMode,
    StagingId staging,
    CleanupScopeId calleeScope,
    std::optional<ValueInstanceId> freshCopyValue) {
  using namespace owned_result_staging_detail;

  if (!isKnown(transferMode) ||
      !isValueRegistryWellFormed(values) ||
      !isCleanupRegistryWellFormed(cleanup) ||
      !isStraightLineBindingFactWellFormed(source) ||
      source.init != InitState::Initialized)
    return std::nullopt;

  for (const auto& obligation : cleanup) {
    if (std::holds_alternative<StagingId>(obligation.carrier) &&
        std::get<StagingId>(obligation.carrier) == staging)
      return std::nullopt;
  }

  const auto sourceValue = source.identity.exactValue();
  if (!sourceValue.has_value())
    return std::nullopt;

  const auto sourceRecord = findValueRecord(values, *sourceValue);
  if (!sourceRecord.has_value() || sourceRecord->type != source.type)
    return std::nullopt;

  BindingFact sourceAfter = source;
  ValueInstanceId resultValue = *sourceValue;
  ValueRecord resultRecord = *sourceRecord;
  std::optional<CleanupObligation> resultCleanup;
  ResultCleanupResponsibility responsibility =
      ResultCleanupResponsibility::NotRequired;

  switch (transferMode) {
  case FunctionResultTransferMode::Move: {
    if (freshCopyValue.has_value())
      return std::nullopt;

    // Frozen Move-return semantics require active cleanup authority. A mere
    // binding/value match is not ownership authority.
    bool authorityFound = false;
    for (const auto& obligation : cleanup) {
      if (obligation.value != *sourceValue)
        continue;
      if (!obligation.active ||
          obligation.scope != calleeScope ||
          !std::holds_alternative<BindingId>(obligation.carrier) ||
          std::get<BindingId>(obligation.carrier) != source.binding)
        return std::nullopt;
      authorityFound = true;
      resultCleanup = CleanupObligation{
          *sourceValue,
          calleeScope,
          staging,
          true,
      };
      responsibility = ResultCleanupResponsibility::CalleeStaging;
      break;
    }
    if (!authorityFound)
      return std::nullopt;

    sourceAfter = BindingFact{
        source.binding,
        source.type,
        InitState::Uninitialized,
        IdentityState::none(),
    };
    break;
  }

  case FunctionResultTransferMode::Copy:
    if (!freshCopyValue.has_value() ||
        !isFreshValueInstanceId(values, *freshCopyValue))
      return std::nullopt;
    for (const auto& obligation : cleanup) {
      if (obligation.value == *freshCopyValue)
        return std::nullopt;
    }
    resultValue = *freshCopyValue;
    resultRecord = ValueRecord{
        resultValue,
        source.type,
        std::nullopt,
    };
    const auto sourceSemantics =
        intrinsicTypeSemantics(source.type);
    if (!sourceSemantics.has_value())
      return std::nullopt;

    if (sourceSemantics->requiresCleanup) {
      resultCleanup = CleanupObligation{
          resultValue,
          calleeScope,
          staging,
          true,
      };
      responsibility = ResultCleanupResponsibility::CalleeStaging;
    }
    break;
  }

  const OwnedResultStagingState staged{
      transferMode,
      OwnedResultStagePhase::Staged,
      sourceAfter,
      *sourceValue,
      resultValue,
      resultRecord,
      staging,
      calleeScope,
      responsibility,
      resultCleanup,
      std::nullopt,
      std::nullopt,
  };

  if (!isOwnedResultStagingStateWellFormed(staged))
    return std::nullopt;
  return staged;
}

[[nodiscard]] constexpr bool
isCleanupObligationProtectedByResultStaging(
    const CleanupObligation& obligation,
    const OwnedResultStagingState& state) {
  return isOwnedResultStagingStateWellFormed(state) &&
         state.phase == OwnedResultStagePhase::Staged &&
         state.cleanup.has_value() &&
         obligation == *state.cleanup;
}

[[nodiscard]] constexpr std::optional<OwnedResultStagingState>
completeCalleeLocalCleanup(
    const OwnedResultStagingState& state,
    std::span<const CleanupObligation> cleanup) {
  if (!isOwnedResultStagingStateWellFormed(state) ||
      state.phase != OwnedResultStagePhase::Staged ||
      !isCleanupRegistryWellFormed(cleanup))
    return std::nullopt;

  if (state.cleanup.has_value()) {
    bool exactProtectedObligationFound = false;
    for (const auto& obligation : cleanup) {
      if (obligation.value == state.resultValue) {
        if (!isCleanupObligationProtectedByResultStaging(
                obligation,
                state))
          return std::nullopt;
        exactProtectedObligationFound = true;
      }
    }
    if (!exactProtectedObligationFound)
      return std::nullopt;
  }

  auto result = state;
  result.phase = OwnedResultStagePhase::CalleeLocalsCleaned;
  return result;
}

[[nodiscard]] constexpr std::optional<OwnedResultStagingState>
handoffOwnedResultAtBoundary(
    const OwnedResultStagingState& state) {
  if (!isOwnedResultStagingStateWellFormed(state) ||
      state.phase != OwnedResultStagePhase::CalleeLocalsCleaned)
    return std::nullopt;

  const auto handoffSemantics =
      intrinsicTypeSemantics(state.resultRecord.type);
  if (!handoffSemantics.has_value())
    return std::nullopt;

  const bool cleanupRequired =
      handoffSemantics->requiresCleanup;

  return OwnedResultStagingState{
      state.transferMode,
      OwnedResultStagePhase::BoundaryHandedOff,
      state.source,
      state.sourceValue,
      state.resultValue,
      state.resultRecord,
      state.staging,
      state.calleeScope,
      cleanupRequired
          ? ResultCleanupResponsibility::Boundary
          : ResultCleanupResponsibility::NotRequired,
      std::nullopt,
      std::nullopt,
      std::nullopt,
  };
}

[[nodiscard]] constexpr std::optional<OwnedResultStagingState>
adoptOwnedResultByCaller(
    const OwnedResultStagingState& state,
    std::span<const CleanupObligation> callerCleanup,
    BindingId callerBinding,
    CleanupScopeId callerScope) {
  if (!isOwnedResultStagingStateWellFormed(state) ||
      state.phase != OwnedResultStagePhase::BoundaryHandedOff ||
      !isCleanupRegistryWellFormed(callerCleanup))
    return std::nullopt;

  for (const auto& obligation : callerCleanup) {
    if (obligation.value == state.resultValue ||
        (obligation.active &&
         std::holds_alternative<BindingId>(obligation.carrier) &&
         std::get<BindingId>(obligation.carrier) == callerBinding))
      return std::nullopt;
  }

  const auto adoptSemantics =
      intrinsicTypeSemantics(state.resultRecord.type);
  if (!adoptSemantics.has_value())
    return std::nullopt;

  const bool cleanupRequired =
      adoptSemantics->requiresCleanup;

  return OwnedResultStagingState{
      state.transferMode,
      OwnedResultStagePhase::CallerAdopted,
      state.source,
      state.sourceValue,
      state.resultValue,
      state.resultRecord,
      state.staging,
      state.calleeScope,
      cleanupRequired
          ? ResultCleanupResponsibility::Caller
          : ResultCleanupResponsibility::NotRequired,
      cleanupRequired
          ? std::optional<CleanupObligation>{
                CleanupObligation{
                    state.resultValue,
                    callerScope,
                    callerBinding,
                    true,
                }}
          : std::nullopt,
      callerBinding,
      callerScope,
  };
}

} // namespace dualj::semantics

#endif // DUALJ_SEMANTICS_OWNEDFUNCTIONRESULTSTAGING_H
