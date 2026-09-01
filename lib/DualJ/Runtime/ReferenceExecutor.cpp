#include "DualJ/Runtime/ReferenceExecutor.h"

#include "DualJ/Runtime/ApproximateScalar.h"
#include "DualJ/Runtime/ReferenceExecutionContext.h"
#include "DualJ/Runtime/ReferencePresentation.h"

#if defined(DUALJ_EXACT_ALGEBRAIC_BACKEND)
#include "DualJ/Runtime/ExactValueConstruction.h"
#endif

#include <bit>
#include <cstdint>
#include <limits>
#include <string_view>
#include <utility>

namespace dualj::runtime {
using namespace dualj::source;

namespace {

// ---------------------------------------------------------------------
// Step 240-B Int64 rule: explicitly UB-free two's-complement wrapping
// for + - * via bit-preserving unsigned arithmetic. Comparisons are
// ordinary signed Int64 comparisons. Int64 division never reaches the
// runtime (preparation rejects it with UnsupportedPrimitiveOperation).
// ---------------------------------------------------------------------

[[nodiscard]] constexpr std::int64_t wrapAdd(std::int64_t lhs,
                                             std::int64_t rhs) {
  return std::bit_cast<std::int64_t>(
      static_cast<std::uint64_t>(lhs) + static_cast<std::uint64_t>(rhs));
}

[[nodiscard]] constexpr std::int64_t wrapSubtract(std::int64_t lhs,
                                                  std::int64_t rhs) {
  return std::bit_cast<std::int64_t>(
      static_cast<std::uint64_t>(lhs) - static_cast<std::uint64_t>(rhs));
}

[[nodiscard]] constexpr std::int64_t wrapMultiply(std::int64_t lhs,
                                                  std::int64_t rhs) {
  return std::bit_cast<std::int64_t>(
      static_cast<std::uint64_t>(lhs) * static_cast<std::uint64_t>(rhs));
}

[[nodiscard]] constexpr std::int64_t wrapNegate(std::int64_t value) {
  return std::bit_cast<std::int64_t>(std::uint64_t{0} -
                                     static_cast<std::uint64_t>(value));
}

// ---------------------------------------------------------------------
// Internal engine control flow. EngineFaultError / BudgetExhaustedError
// are engine-internal exceptions: they never escape the public API and
// are never source diagnostics.
// ---------------------------------------------------------------------

struct EngineFaultError {
  std::string message;
};

struct BudgetExhaustedError {
  bool cancelled = false;
};

struct ExecValue {
  bool isUnit = true;
  RuntimeValueInstanceId id{0};
  std::optional<semantics::FunctionResultAlternative> alternative;
  std::optional<std::size_t> sourceSlot;

  [[nodiscard]] static ExecValue unit() { return ExecValue{}; }
  [[nodiscard]] static ExecValue value(
      RuntimeValueInstanceId id,
      std::optional<std::size_t> sourceSlot = std::nullopt) {
    ExecValue result;
    result.isUnit = false;
    result.id = id;
    result.sourceSlot = sourceSlot;
    return result;
  }
  [[nodiscard]] bool isResultOutcome() const {
    return alternative.has_value();
  }
};

struct StepOutcome {
  enum class Kind : std::uint8_t { Normal, Break, Continue, Return };
  Kind kind = Kind::Normal;
  std::size_t loopId = 0;
  ExecValue value;
};

constexpr std::uint64_t kTemporaryCarrier =
    std::numeric_limits<std::uint64_t>::max();

// RM-R2: map an RM-R1 carrier root kind onto the production store
// ownership state. Unpublished/AggregateChild states have no carrier root
// kind and never pass through this mapping.
[[nodiscard]] constexpr RuntimeValueOwnershipKind
storeOwnership(RuntimeValueOwnerRootKind kind) {
  switch (kind) {
  case RuntimeValueOwnerRootKind::Evaluator:
    return RuntimeValueOwnershipKind::Evaluator;
  case RuntimeValueOwnerRootKind::Slot:
    return RuntimeValueOwnershipKind::Slot;
  case RuntimeValueOwnerRootKind::Staging:
    return RuntimeValueOwnershipKind::Staging;
  }
  return RuntimeValueOwnershipKind::Unpublished; // unreachable
}

class ReferenceExecutionEngine {
public:
  ReferenceExecutionEngine(const ReferenceProgramPreparation &preparation,
                           const ReferenceExecutionControls &controls)
      : preparation_(preparation), controls_(controls) {
    if (controls_.rootAccountingEnabled) {
      rootAccounting_.emplace();
      store_.setResearchObserver(&*rootAccounting_);
    }
  }

  ~ReferenceExecutionEngine() {
    if (!rootAccounting_.has_value() || rootAccountingFinished_)
      return;
    // Exceptional/budget/cancellation exit closes only the SHADOW lifetime
    // domain. RuntimeValueStore remains unchanged and tears down normally.
    rootAccounting_->closeExecutionUnwind();
    if (controls_.rootAccountingObserver) {
      try {
        controls_.rootAccountingObserver(rootAccounting_->snapshot(
            store_.populationSnapshot(), 0, true));
      } catch (...) {
        // A research callback must never escape a destructor or alter the
        // production execution outcome.
      }
    }
  }

  [[noreturn]] void fault(std::string message) const {
    throw EngineFaultError{std::move(message)};
  }

  void checkBudget() {
    if (controls_.cancelled && controls_.cancelled())
      throw BudgetExhaustedError{true};
    if (controls_.maxSteps.has_value()) {
      if (++steps_ > *controls_.maxSteps)
        throw BudgetExhaustedError{false};
    }
  }

  void trace(ReferenceTraceEventKind kind, std::uint64_t value = 0,
             std::uint64_t a = 0, std::uint64_t b = 0,
             std::uint64_t symbol = 0) {
    if (controls_.traceEnabled)
      trace_.push_back(ReferenceTraceEvent{kind, value, a, b, symbol});
  }

  [[nodiscard]] ReferenceExecutionResult
  finish(ReferenceExecutionOutcome outcome) {
    return ReferenceExecutionResult{std::move(outcome), std::move(trace_)};
  }

  [[nodiscard]] ReferenceRuntimeSlot &slot(ReferenceFrame &frame,
                                           std::size_t index) {
    if (index >= frame.slots.size())
      fault("prepared slot index out of range");
    return frame.slots[index];
  }

  [[nodiscard]] const RuntimeScalarPayload &
  asScalar(RuntimeValueInstanceId id) const {
    const auto *payload = store_.scalar(id);
    if (payload == nullptr)
      fault("runtime value is not a scalar");
    return *payload;
  }

  [[nodiscard]] const RuntimeAggregateValue &
  asAggregate(RuntimeValueInstanceId id) const {
    const auto *aggregate = store_.aggregate(id);
    if (aggregate == nullptr)
      fault("runtime value is not an aggregate");
    return *aggregate;
  }

  [[nodiscard]] bool ledgerEmpty() const { return ledger_.empty(); }

  // TEST-ONLY introspection accessors (see ReferenceExecutionControls).
  [[nodiscard]] const RuntimeValueStore &store() const { return store_; }
  [[nodiscard]] const ReferenceCleanupLedger &ledger() const {
    return ledger_;
  }

  void finishRootAccounting() {
    // RM-R2 production invariant: normal completion leaves NO retained
    // live-store entries -- every minted value was either retired through
    // the retirement authority or rolled back. A leak here means a death
    // point was missed; fail closed instead of silently retaining.
    if (store_.size() != 0)
      fault("RM-R2 live store is not empty at normal completion");
    if (!rootAccounting_.has_value())
      return;
    const auto report = rootAccounting_->snapshot(
        store_.populationSnapshot(), ledger_.activeCount(), true);
    if (!report.consistent)
      fault("RM-R1 root accounting invariant failed: " + report.error);
    rootAccountingFinished_ = true;
    notifyRootAccounting(report);
  }

  void observeHostCall() {
    if (controls_.hostCallObserver)
      controls_.hostCallObserver(store_, ledger_);
    if (rootAccounting_) {
      const auto report = rootAccounting_->snapshot(
          store_.populationSnapshot(), ledger_.activeCount(), false);
      if (!report.consistent)
        fault("RM-R1 root accounting invariant failed: " + report.error);
      notifyRootAccounting(report);
    }
  }

  void observeFinalState() {
    if (controls_.finalInspector)
      controls_.finalInspector(store_, ledger_);
  }

  void publishOwner(RuntimeValueInstanceId value,
                    RuntimeValueOwnerRootKind kind) {
    if (rootAccounting_) {
      rootAccounting_->publishOwner(value, kind);
      checkRootAccounting();
    }
    if (!store_.transitionOwnership(value,
                                    RuntimeValueOwnershipKind::Unpublished,
                                    storeOwnership(kind)))
      fault("RM-R2 ownership publication invariant failed");
  }

  void transferOwner(RuntimeValueInstanceId value,
                     RuntimeValueOwnerRootKind from,
                     RuntimeValueOwnerRootKind to) {
    if (rootAccounting_) {
      rootAccounting_->transferOwner(value, from, to);
      checkRootAccounting();
    }
    // A Move is an atomic carrier transfer of the SAME identity: store
    // membership is uninterrupted (no erase + re-mint).
    if (!store_.transitionOwnership(value, storeOwnership(from),
                                    storeOwnership(to)))
      fault("RM-R2 ownership transfer invariant failed");
  }

  void releaseOwner(RuntimeValueInstanceId value,
                    RuntimeValueOwnerRootKind kind) {
    // Shadow verification runs FIRST: it proves there is no active borrow
    // pin or cleanup pin on the value or its descendants before the last
    // strong owner ends. Only then does the production retirement
    // authority erase the live entry (recursively for aggregate trees).
    if (rootAccounting_) {
      rootAccounting_->releaseOwner(value, kind);
      checkRootAccounting();
    }
    if (!store_.retireOwnedTree(value, storeOwnership(kind)))
      fault("RM-R2 retirement invariant failed (unknown value, double "
            "retirement, or wrong carrier)");
  }

  void beginBorrow(RuntimeValueInstanceId value,
                   RuntimeValueBorrowPinKind kind) {
    if (!rootAccounting_)
      return;
    rootAccounting_->beginBorrow(value, kind);
    checkRootAccounting();
  }

  void transferBorrow(RuntimeValueInstanceId value,
                      RuntimeValueBorrowPinKind from,
                      RuntimeValueBorrowPinKind to) {
    if (!rootAccounting_)
      return;
    rootAccounting_->transferBorrow(value, from, to);
    checkRootAccounting();
  }

  void endBorrow(RuntimeValueInstanceId value,
                 RuntimeValueBorrowPinKind kind) {
    if (!rootAccounting_)
      return;
    rootAccounting_->endBorrow(value, kind);
    checkRootAccounting();
  }

  void establishCleanupPin(RuntimeValueInstanceId value) {
    if (!rootAccounting_)
      return;
    rootAccounting_->establishCleanupPin(value);
    checkRootAccounting();
  }

  void transferCleanupPin(RuntimeValueInstanceId value) {
    if (!rootAccounting_)
      return;
    rootAccounting_->transferCleanupPin(value);
    checkRootAccounting();
  }

  void retireCleanupPin(RuntimeValueInstanceId value) {
    if (!rootAccounting_)
      return;
    rootAccounting_->retireCleanupPin(value);
    checkRootAccounting();
  }

  [[nodiscard]] RuntimeValueInstanceId
  publishEvaluator(RuntimeValueInstanceId value) {
    publishOwner(value, RuntimeValueOwnerRootKind::Evaluator);
    return value;
  }

  [[nodiscard]] std::optional<RuntimeValueInstanceId>
  copyUnpublished(RuntimeValueInstanceId source) {
    const auto checkpoint = rootAccounting_
                                ? rootAccounting_->mintCheckpoint()
                                : 0;
    // store_.copyValue is itself transactional: a failed recursive Copy
    // rolls back the partially minted production prefix internally. The
    // shadow model needs its own matching abandon for verification.
    const auto copy = store_.copyValue(source);
    if (!copy.has_value() && rootAccounting_) {
      rootAccounting_->abandonUnpublishedAfter(checkpoint);
      checkRootAccounting();
    }
    return copy;
  }

  void finishEvaluationUse(const ExecValue &value) {
    if (value.isUnit)
      return;
    if (value.sourceSlot.has_value())
      endBorrow(value.id, RuntimeValueBorrowPinKind::SourceRead);
    else
      releaseOwner(value.id, RuntimeValueOwnerRootKind::Evaluator);
  }

  void finishStagedUse(RuntimeValueInstanceId value) {
    releaseOwner(value, RuntimeValueOwnerRootKind::Staging);
  }

  // TEST-ONLY guard probe (see executeOccupiedSlotProbe): certifies
  // the occupied-slot declaration guard fails closed through the REAL
  // executeStatement/executeAssign path and never touches the
  // occupant (no silent overwrite, no auto-retire).
  [[nodiscard]] ReferenceOccupiedSlotProbeResult
  runOccupiedSlotProbe(const ReferenceOccupiedSlotProbe &probe) {
    ReferenceOccupiedSlotProbeResult result;
    ReferenceFrame frame;
    frame.slots.resize(1);
    semantics::TypeSemantics semantics{};
    semantics.assignmentMode = semantics::AssignmentMode::Copy;
    semantics.requiresCleanup = false;
    RuntimeValueInstanceId occupant{0};
    if (probe.requiresCleanup) {
      semantics.assignmentMode = semantics::AssignmentMode::Move;
      semantics.requiresCleanup = true;
      occupant = store_.mintString(
          semantics::SemanticType::builtin(
              semantics::BuiltinTypeKind::String),
          probe.payload);
      const auto error = ledger_.establish(occupant, 0);
      if (error.has_value()) {
        result.outcome = ReferenceExecutionOutcome::engineFault(
            "occupied-slot probe: occupant duty establishment failed");
        return result;
      }
    } else {
      occupant = store_.mintScalar(
          semantics::SemanticType::builtin(
              semantics::BuiltinTypeKind::Int64),
          RuntimeScalarPayload::int64(42));
    }
    frame.slots[0] =
        ReferenceRuntimeSlot{ReferenceRuntimeSlot::State::PresentOwned,
                             occupant};
    publishOwner(occupant, RuntimeValueOwnerRootKind::Slot);

    // The contradictory declaration: introduces a binding into a
    // slot that is already Present with no legitimate discharge in
    // between (unreachable from correct preparation, by design).
    ReferencePreparedStatement declaration;
    declaration.kind = ReferencePreparedStatement::Kind::Assign;
    declaration.introducesBinding = true;
    declaration.slot = 0;
    declaration.slotSemantics = semantics;

    try {
      static_cast<void>(executeStatement(declaration, frame));
      // Fail-open: the guard accepted the contradiction.
      result.outcome = ReferenceExecutionOutcome::engineFault(
          "occupied-slot probe: declaration into an occupied slot was "
          "accepted");
    } catch (const EngineFaultError &error) {
      result.outcome = ReferenceExecutionOutcome::engineFault(error.message);
    }
    result.occupantSurvivedRejection =
        probe.requiresCleanup && store_.contains(occupant) &&
        store_.liveStringPayloadCount() == 1;
    // Frame teardown must still retire the untouched occupant exactly
    // once: no double release, no leaked cleanup responsibility. A
    // teardown fault here (e.g. a fail-open guard that already retired
    // the occupant) is reported as teardownSucceeded == false, never
    // as an uncaught exception out of the TEST-ONLY seam.
    try {
      retireFrameObligations(frame);
      result.teardownSucceeded =
          ledger_.empty() &&
          (!probe.requiresCleanup || store_.liveStringPayloadCount() == 0);
    } catch (const EngineFaultError &) {
      result.teardownSucceeded = false;
    }
    return result;
  }

  // -----------------------------------------------------------------
  // Statements
  // -----------------------------------------------------------------

  [[nodiscard]] StepOutcome
  executeStatements(const std::vector<ReferencePreparedStatement> &statements,
                    ReferenceFrame &frame) {
    StepOutcome result;
    for (std::size_t index = 0; index < statements.size(); ++index) {
      result = executeStatement(statements[index], frame);
      if (result.kind != StepOutcome::Kind::Normal)
        return result;
      if (index + 1 < statements.size())
        consumeEvaluationTemporary(result.value);
    }
    result.kind = StepOutcome::Kind::Normal;
    return result;
  }

  void consumeTemporaryOutcome(const ExecValue &value) {
    if (value.isUnit)
      return;
    const auto *type = store_.typeOf(value.id);
    if (type == nullptr)
      fault("result payload type is unavailable during consumption");
    const auto semantics = semantics::intrinsicTypeSemantics(*type);
    if (!semantics.has_value() || !semantics->requiresCleanup) {
      // Cleanup-free value (scalar, TypeInfo, aggregate, exact real):
      // its temporary lifetime ends HERE; finishEvaluationUse retires
      // the production entry through the retirement authority. For an
      // exact real, erasure drops only THIS identity's shared immutable
      // payload reference.
      finishEvaluationUse(value);
      return;
    }
    if (value.sourceSlot.has_value())
      fault("cleanup-bearing value reached temporary consumption through "
            "a binding read");
    // Frozen cleanup order (RM-R2): the semantic cleanup duty is retired
    // exactly once and the cleanup pin ends BEFORE the owning root ends;
    // the production entry (and its dynamic payload) is then erased by
    // the retirement authority inside finishEvaluationUse. A second
    // consumption of the same identity fails closed: the entry is gone.
    const auto *duty = ledger_.find(value.id);
    if (duty != nullptr && duty->active) {
      const auto error = ledger_.retire(value.id, duty->carrierSlot);
      if (error.has_value())
        fault("result payload cleanup retirement failed: " + *error);
      retireCleanupPin(value.id);
    }
    trace(ReferenceTraceEventKind::Cleanup, value.id.value());
    finishEvaluationUse(value);
  }

  void consumeEvaluationTemporary(const ExecValue &value) {
    if (value.isUnit)
      return;
    if (value.sourceSlot.has_value()) {
      finishEvaluationUse(value);
      return;
    }
    consumeTemporaryOutcome(value);
  }

  [[nodiscard]] StepOutcome
  executeResultHandler(const ReferencePreparedStatement &statement,
                       ReferenceFrame &frame) {
    ExecValue outcome =
        executeExpression(*statement.resultInvocation, frame);
    if (!outcome.alternative.has_value()) {
      semantics::FunctionResultValueType type =
          outcome.isUnit
              ? semantics::FunctionResultValueType::unit()
              : semantics::FunctionResultValueType::mvm(
                    *store_.typeOf(outcome.id));
      outcome.alternative = semantics::FunctionResultAlternative{
          type, semantics::FunctionResultAlternativeRole::Normal, 0};
    }
    const ReferencePreparedResultCase *selected = nullptr;
    for (const auto &candidate : statement.resultCases)
      if (candidate->alternative.payloadType ==
              outcome.alternative->payloadType &&
          candidate->alternative.role == outcome.alternative->role) {
        selected = candidate.get();
        break;
      }
    if (selected == nullptr)
      fault("prepared handle statement is not exhaustive for active alternative");

    if (selected->binderSlot.has_value()) {
      if (outcome.isUnit)
        fault("Unit result alternative reached a binder");
      // Gate D: a binding-READ invocation (`handle x`) yields the source
      // slot's OWN instance. The case binder must own a FRESH Copy
      // instance (frozen exact immutable Copy semantics), never alias
      // the source slot's value.
      if (outcome.sourceSlot.has_value()) {
        if (!selected->binderSemantics.has_value() ||
            selected->binderSemantics->assignmentMode !=
                semantics::AssignmentMode::Copy)
          fault("handle read-invocation binder requires Copy semantics");
        const auto copy = copyUnpublished(outcome.id);
        if (!copy.has_value())
          fault("handle case binder Copy of a binding read failed");
        trace(ReferenceTraceEventKind::Copy, copy->value(),
              outcome.id.value());
        endBorrow(outcome.id, RuntimeValueBorrowPinKind::SourceRead);
        publishOwner(*copy, RuntimeValueOwnerRootKind::Slot);
        outcome.id = *copy;
        outcome.sourceSlot.reset();
      } else {
        transferOwner(outcome.id, RuntimeValueOwnerRootKind::Evaluator,
                      RuntimeValueOwnerRootKind::Slot);
      }
      auto &binder = slot(frame, *selected->binderSlot);
      if (binder.present())
        fault("handle case binder slot is already occupied");
      binder = ReferenceRuntimeSlot{ReferenceRuntimeSlot::State::PresentOwned,
                                    outcome.id};
      const auto *duty = ledger_.find(outcome.id);
      if (duty != nullptr && duty->active &&
          duty->carrierSlot == kTemporaryCarrier) {
        const auto error = ledger_.transfer(
            outcome.id, kTemporaryCarrier, *selected->binderSlot);
        if (error.has_value())
          fault("handle case binder cleanup transfer failed: " + *error);
        transferCleanupPin(outcome.id);
      } else if (selected->binderSemantics.has_value()) {
        maybeEstablishObligation(outcome.id, *selected->binderSlot,
                                 *selected->binderSemantics);
      }
      trace(ReferenceTraceEventKind::BindingEstablished, outcome.id.value(),
            *selected->binderSlot);
    } else {
      // Binderless payload cleanup is complete before the first body step.
      consumeTemporaryOutcome(outcome);
    }

    auto branch = executeStatements(selected->statements, frame);
    if (selected->binderSlot.has_value()) {
      auto &binder = slot(frame, *selected->binderSlot);
      if (branch.kind == StepOutcome::Kind::Return &&
          !branch.value.isUnit && branch.value.sourceSlot ==
                                      selected->binderSlot) {
        // Establish outgoing ownership before case-scope cleanup.
        binder.state = ReferenceRuntimeSlot::State::Empty;
        binder.value = RuntimeValueInstanceId{0};
        endBorrow(branch.value.id, RuntimeValueBorrowPinKind::SourceRead);
        transferOwner(branch.value.id, RuntimeValueOwnerRootKind::Slot,
                      RuntimeValueOwnerRootKind::Evaluator);
        const auto *duty = ledger_.find(branch.value.id);
        if (duty != nullptr && duty->active &&
            duty->carrierSlot == *selected->binderSlot) {
          const auto error = ledger_.transfer(
              branch.value.id, *selected->binderSlot, kTemporaryCarrier);
          if (error.has_value())
            fault("case return cleanup transfer failed: " + *error);
          transferCleanupPin(branch.value.id);
        }
        branch.value.sourceSlot.reset();
      }
      retireSlotIfPresent(binder, *selected->binderSlot,
                          *selected->binderSemantics);
    }
    if (branch.kind == StepOutcome::Kind::Normal) {
      consumeEvaluationTemporary(branch.value);
      branch.value = ExecValue::unit();
    }
    return branch;
  }

  [[nodiscard]] StepOutcome
  executeStatement(const ReferencePreparedStatement &statement,
                   ReferenceFrame &frame) {
    checkBudget();
    StepOutcome result;
    switch (statement.kind) {
    case ReferencePreparedStatement::Kind::Sequence: {
      auto result = executeStatements(statement.statements, frame);
      // C-1: a `discard ... end` block completes as Unit - its final
      // produced value is discarded, never propagated as the enclosing
      // statement/function result. Abrupt control (Return/Break/Continue)
      // from inside the block propagates unchanged.
      if (statement.discardTail &&
          result.kind == StepOutcome::Kind::Normal) {
        consumeEvaluationTemporary(result.value);
        result.value = ExecValue::unit();
      }
      return result;
    }
    case ReferencePreparedStatement::Kind::Expression:
      result.value = executeExpression(*statement.expression, frame);
      if (result.value.isResultOutcome())
        result.kind = StepOutcome::Kind::Return;
      return result;
    case ReferencePreparedStatement::Kind::Discard: {
      const auto discarded = executeExpression(*statement.expression, frame);
      // `discard f()` consumes any active outcome. `discard try f()` is
      // different: Try has already discharged the sole NORMAL role but an
      // ERROR outcome still denotes structured propagation and must escape
      // before the discard can consume a value.
      if (discarded.isResultOutcome() &&
          statement.expression->kind == ReferencePreparedExpression::Kind::Try) {
        result.kind = StepOutcome::Kind::Return;
        result.value = discarded;
        return result;
      }
      consumeTemporaryOutcome(discarded);
      result.value = ExecValue::unit();
      return result;
    }
    case ReferencePreparedStatement::Kind::Assign:
      if (const auto propagation = executeAssign(statement, frame)) {
        result.kind = StepOutcome::Kind::Return;
        result.value = *propagation;
        return result;
      }
      result.value = ExecValue::unit();
      return result;
    case ReferencePreparedStatement::Kind::CompoundAssign:
      if (const auto propagation = executeCompoundAssign(statement, frame)) {
        result.kind = StepOutcome::Kind::Return;
        result.value = *propagation;
        return result;
      }
      result.value = ExecValue::unit();
      return result;
    case ReferencePreparedStatement::Kind::Increment:
      executeIncrement(statement, frame);
      result.value = ExecValue::unit();
      return result;
    case ReferencePreparedStatement::Kind::If: {
      const auto condition = executeExpression(*statement.condition, frame);
      if (condition.isResultOutcome()) {
        result.kind = StepOutcome::Kind::Return;
        result.value = condition;
        return result;
      }
      const auto &payload = asScalar(condition.id);
      if (payload.kind != RuntimeScalarKind::Bool)
        fault("if condition is not a Bool value");
      const bool conditionValue = payload.boolValue;
      finishEvaluationUse(condition);
      if (conditionValue) {
        auto branch = executeStatements(statement.statements, frame);
        if (branch.kind != StepOutcome::Kind::Normal)
          return branch;
        result.value = branch.value;
        return result;
      }
      if (statement.elseStatements.has_value()) {
        auto branch = executeStatements(*statement.elseStatements, frame);
        if (branch.kind != StepOutcome::Kind::Normal)
          return branch;
        result.value = branch.value;
        return result;
      }
      result.value = ExecValue::unit();
      return result;
    }
    case ReferencePreparedStatement::Kind::While: {
      if (statement.loopInitializer) {
        // One-time header initializer: executed ONCE, before the first
        // condition evaluation. It is never on the back-edge, so
        // `continue` reaches the condition only. The prepared form is
        // always an Assign statement, which completes normally.
        const auto initializer =
            executeStatement(*statement.loopInitializer, frame);
        if (initializer.kind != StepOutcome::Kind::Normal)
          return initializer;
      }
      for (;;) {
        checkBudget();
        const auto condition =
            executeExpression(*statement.condition, frame);
        if (condition.isResultOutcome()) {
          result.kind = StepOutcome::Kind::Return;
          result.value = condition;
          return result;
        }
        const auto &payload = asScalar(condition.id);
        if (payload.kind != RuntimeScalarKind::Bool)
          fault("while condition is not a Bool value");
        const bool conditionValue = payload.boolValue;
        finishEvaluationUse(condition);
        if (!conditionValue) {
          result.value = ExecValue::unit();
          return result;
        }
        auto body = executeStatements(statement.statements, frame);
        switch (body.kind) {
        case StepOutcome::Kind::Return:
          return body;
        case StepOutcome::Kind::Break:
          if (body.loopId == statement.loopId) {
            // Break exit: the loop-local declarations end their
            // lifetime HERE (the source flow's Break-edge
            // projection), so a later iteration - e.g. of an
            // enclosing loop re-entering a nested loop - never
            // re-declares into an occupied slot.
            dischargeLoopLocals(statement, frame);
            result.value = ExecValue::unit();
            return result;
          }
          return body;
        case StepOutcome::Kind::Continue:
          if (body.loopId == statement.loopId) {
            // Prepared back-edge: `continue` reaches the condition
            // only, so the loop-local declarations of this pass die
            // here and the next iteration re-declares them fresh.
            dischargeLoopLocals(statement, frame);
            continue;
          }
          return body;
        case StepOutcome::Kind::Normal:
          // The loop statement itself is Unit-valued: a final
          // evaluation-owned body value is not propagated across the
          // back-edge and its temporary lifetime ends here.
          consumeEvaluationTemporary(body.value);
          // Loop back-edge: the loop-local declarations of this
          // pass die before the next condition evaluation.
          dischargeLoopLocals(statement, frame);
          break;
        }
        // A genuinely divergent loop simply continues. Divergence is not
        // an outcome; the optional host budget is the only backstop.
      }
    }
    case ReferencePreparedStatement::Kind::Return:
      result.kind = StepOutcome::Kind::Return;
      if (statement.expression)
        result.value = executeExpression(*statement.expression, frame);
      else
        result.value = ExecValue::unit();
      return result;
    case ReferencePreparedStatement::Kind::Break:
      result.kind = StepOutcome::Kind::Break;
      result.loopId = statement.loopId;
      result.value = ExecValue::unit();
      return result;
    case ReferencePreparedStatement::Kind::Continue:
      result.kind = StepOutcome::Kind::Continue;
      result.loopId = statement.loopId;
      result.value = ExecValue::unit();
      return result;
    case ReferencePreparedStatement::Kind::ResultHandler:
      return executeResultHandler(statement, frame);
    }
    fault("unknown prepared statement kind");
  }

  // -----------------------------------------------------------------
  // Loop-local runtime declaration lifetime. Each prepared loop owns
  // the declaration slots of ITS body; the executor discharges them
  // at the loop back-edge (normal completion / `continue`) and at a
  // break exit. Discharge retires any present value (cleanup ledger
  // retirement + dynamic payload release exactly when the slot
  // semantics require it) and leaves the slot Empty, so the next
  // body execution re-declares into an Empty slot - mirroring the
  // source control-flow back-edge projection. An absent slot is a
  // no-op (conditional declarations may not have run this pass).
  // -----------------------------------------------------------------

  void dischargeLoopLocals(const ReferencePreparedStatement &statement,
                           ReferenceFrame &frame) {
    for (const auto &local : statement.loopLocals)
      retireSlotIfPresent(slot(frame, local.slot), local.slot,
                          local.semantics);
  }

  // -----------------------------------------------------------------
  // TYPE-FIRST 0.0.1 compound assignment: read the SAME prepared slot
  // once, evaluate the RHS, apply the ONE frozen arithmetic authority,
  // then retire + write back exactly like the frozen overwrite schedule.
  // The prepared operator/type facts come from the semantic layer; the
  // executor never re-derives them from source spelling.
  // -----------------------------------------------------------------

  [[nodiscard]] std::optional<ExecValue>
  executeCompoundAssign(const ReferencePreparedStatement &statement,
                        ReferenceFrame &frame) {
    auto &destination = slot(frame, statement.slot);
    if (!destination.present())
      fault("compound assignment of an uninitialized binding");
    const ExecValue rhs = executeExpression(*statement.expression, frame);
    if (rhs.isResultOutcome())
      return rhs;
    const auto &lhsPayload = asScalar(destination.value);
    const auto &rhsPayload = asScalar(rhs.id);
    if (lhsPayload.kind != rhsPayload.kind)
      fault("compound assignment operands have inconsistent scalar kinds");
    const auto computed =
        applyArithmeticOp(statement.compoundOp, lhsPayload, rhsPayload);
    finishEvaluationUse(rhs);
    retireSlotIfPresent(destination, statement.slot, statement.slotSemantics);
    destination.state = ReferenceRuntimeSlot::State::PresentOwned;
    destination.value = store_.mintScalar(statement.slotType, computed);
    publishOwner(destination.value, RuntimeValueOwnerRootKind::Slot);
    trace(ReferenceTraceEventKind::BindingEstablished,
          destination.value.value(), statement.slot);
    return std::nullopt;
  }

  // TYPE-FIRST 0.0.1 postfix increment/decrement: the frozen Int64 + 1 /
  // Int64 - 1 unit-step authority over the prepared slot, Unit outward.
  // Int64-only was already proven by the semantic layer; a non-Int64
  // runtime value here is a preparation-contract violation, never a
  // silent conversion.
  void executeIncrement(const ReferencePreparedStatement &statement,
                        ReferenceFrame &frame) {
    auto &destination = slot(frame, statement.slot);
    if (!destination.present())
      fault("postfix increment of an uninitialized binding");
    const auto &current = asScalar(destination.value);
    if (current.kind != RuntimeScalarKind::Int64)
      fault("postfix increment reached a non-Int64 runtime value");
    RuntimeScalarPayload computed;
    computed.kind = RuntimeScalarKind::Int64;
    computed.int64Value = statement.incrementDelta > 0
                              ? wrapAdd(current.int64Value, 1)
                              : wrapSubtract(current.int64Value, 1);
    retireSlotIfPresent(destination, statement.slot, statement.slotSemantics);
    destination.state = ReferenceRuntimeSlot::State::PresentOwned;
    destination.value = store_.mintScalar(statement.slotType, computed);
    publishOwner(destination.value, RuntimeValueOwnerRootKind::Slot);
    trace(ReferenceTraceEventKind::BindingEstablished,
          destination.value.value(), statement.slot);
  }

  // -----------------------------------------------------------------
  // Assignment: frozen semantics, not host assignment. Copy assignment
  // adopts a fresh independent value (a binding source is deep-copied);
  // Move assignment transfers the carrier (SAME-V). Ordinary overwrite
  // retires the previous owned destination responsibility BEFORE committing
  // the replacement. Direct Move self-assignment is the exception: it is a
  // transactional SAME-V self-transfer and preserves the carrier/duty.
  // Reinitialization after Consume/move works: the destination slot is Empty.
  // -----------------------------------------------------------------

  [[nodiscard]] std::optional<ExecValue>
  executeAssign(const ReferencePreparedStatement &statement,
                ReferenceFrame &frame) {
    auto &destination = slot(frame, statement.slot);
    if (!statement.expression) {
      // Typed declaration without initializer: introduces the binding.
      if (destination.present())
        fault("declaration into an occupied slot");
      destination.state = ReferenceRuntimeSlot::State::Empty;
      destination.value = RuntimeValueInstanceId{0};
      return std::nullopt;
    }
    // 1. Evaluate the RHS fully first (it may read the destination).
    const ExecValue rhs = executeExpression(*statement.expression, frame);
    if (rhs.isResultOutcome()) {
      // Gate D (D3): a declared-domain destination ABSORBS the
      // unresolved exact classification fork. The fork commit already
      // minted the concrete value; its actual class is derivable ONLY
      // from the authoritative store type and must be a NORMAL
      // domain member. Any other outcome (ERROR role, non-member
      // payload) propagates unchanged WITHOUT touching the
      // destination - the old slot state/value is preserved.
      if (!statement.slotDeclaredDomain.has_value())
        return rhs; // no destination retirement/store on propagation
      const auto *committedType = store_.typeOf(rhs.id);
      if (rhs.alternative->role !=
              semantics::FunctionResultAlternativeRole::Normal ||
          committedType == nullptr ||
          !semantics::isExactClassDomainMember(*committedType))
        return rhs; // not absorbable: propagate, destination untouched
      // Absorbable: fall through to the SAME transactional commit as a
      // resolved value (retire old only as the new one commits).
    }
    // Move self-assignment is a transactional SAME-V self-transfer. The
    // direct Read cannot mutate the slot, so validate the owned carrier and
    // commit the semantic assignment without retiring/re-establishing the
    // same cleanup obligation or releasing/recreating its payload.
    if (statement.expression->kind == ReferencePreparedExpression::Kind::Read &&
        statement.slotSemantics.assignmentMode ==
            semantics::AssignmentMode::Move &&
        statement.expression->readSlot == statement.slot) {
      if (destination.state != ReferenceRuntimeSlot::State::PresentOwned ||
          destination.value != rhs.id)
        fault("Move self-assignment contradicts the prepared owned binding read");
      endBorrow(rhs.id, RuntimeValueBorrowPinKind::SourceRead);
      transferOwner(rhs.id, RuntimeValueOwnerRootKind::Slot,
                    RuntimeValueOwnerRootKind::Slot);
      trace(ReferenceTraceEventKind::BindingEstablished, rhs.id.value(),
            statement.slot);
      return std::nullopt;
    }
    // Copy self-assignment (and ordinary read-source Copy) must materialize
    // the fresh value while the source borrow is still valid. The former
    // store-retention-dependent order retired the destination/source first
    // and copied through a historical entry. This reorders no observable
    // host effect and preserves the frozen fresh-identity law.
    std::optional<RuntimeValueInstanceId> preparedReadCopy;
    if (statement.expression->kind ==
            ReferencePreparedExpression::Kind::Read &&
        statement.slotSemantics.assignmentMode ==
            semantics::AssignmentMode::Copy) {
      preparedReadCopy = copyUnpublished(rhs.id);
      if (!preparedReadCopy.has_value())
        fault("Copy assignment failed to copy the source value");
      endBorrow(rhs.id, RuntimeValueBorrowPinKind::SourceRead);
    }
    // 2. Retire the previous owned destination responsibility BEFORE
    //    committing the replacement (frozen overwrite schedule).
    retireSlotIfPresent(destination, statement.slot, statement.slotSemantics);
    // 3. Commit.
    if (statement.expression->kind ==
        ReferencePreparedExpression::Kind::Read) {
      const std::size_t sourceSlot = statement.expression->readSlot;
      if (statement.slotSemantics.assignmentMode ==
          semantics::AssignmentMode::Copy) {
        publishOwner(*preparedReadCopy, RuntimeValueOwnerRootKind::Slot);
        destination.state = ReferenceRuntimeSlot::State::PresentOwned;
        destination.value = *preparedReadCopy;
        trace(ReferenceTraceEventKind::Copy, preparedReadCopy->value(),
              rhs.id.value());
      } else {
        auto &source = slot(frame, sourceSlot);
        if (!source.present() || source.value != rhs.id)
          fault("Move source contradicts the prepared binding read");
        endBorrow(rhs.id, RuntimeValueBorrowPinKind::SourceRead);
        transferOwner(rhs.id, RuntimeValueOwnerRootKind::Slot,
                      RuntimeValueOwnerRootKind::Slot);
        source.state = ReferenceRuntimeSlot::State::Empty;
        source.value = RuntimeValueInstanceId{0};
        destination.state = ReferenceRuntimeSlot::State::PresentOwned;
        destination.value = rhs.id;
        trace(ReferenceTraceEventKind::Consume, rhs.id.value(), sourceSlot,
              statement.slot);
        // SAME-V binding-to-binding Move: the carrier duty travels with
        // the value to the destination slot.
        const auto *duty = ledger_.find(rhs.id);
        if (duty != nullptr && duty->active &&
            duty->carrierSlot == sourceSlot) {
          const auto error =
              ledger_.transfer(rhs.id, sourceSlot, statement.slot);
          if (error.has_value())
            fault("cleanup ledger transfer failed: " + *error);
          transferCleanupPin(rhs.id);
        }
      }
    } else {
      // Evaluation-owned fresh value: adopt as-is (Copy and Move both
      // yield an independent, unaliased destination value).
      destination.state = ReferenceRuntimeSlot::State::PresentOwned;
      destination.value = rhs.id;
      transferOwner(rhs.id, RuntimeValueOwnerRootKind::Evaluator,
                    RuntimeValueOwnerRootKind::Slot);
    }
    trace(ReferenceTraceEventKind::BindingEstablished,
          destination.value.value(), statement.slot);
    // Duty bookkeeping after the commit, by carrier state:
    //  - the duty already travels with the value at THIS slot: nothing
    //    to do (binding-to-binding Move transfer, Move self-assign);
    //  - a staged SAME-V result (kTemporaryCarrier duty) is ADOPTED;
    //  - everything else (fresh literals, Copy values) establishes
    //    normally (no-op for requiresCleanup == false).
    const auto *committedDuty = ledger_.find(destination.value);
    if (committedDuty != nullptr && committedDuty->active &&
        committedDuty->carrierSlot == statement.slot) {
      return std::nullopt;
    }
    if (committedDuty != nullptr && committedDuty->active &&
        committedDuty->carrierSlot == kTemporaryCarrier) {
      const auto error = ledger_.transfer(destination.value,
                                          kTemporaryCarrier, statement.slot);
      if (error.has_value())
        fault("cleanup ledger transfer failed: " + *error);
      transferCleanupPin(destination.value);
      return std::nullopt;
    }
    maybeEstablishObligation(destination.value, statement.slot,
                             statement.slotSemantics);
    return std::nullopt;
  }

  void retireSlotIfPresent(ReferenceRuntimeSlot &slot, std::size_t slotIndex,
                           const semantics::TypeSemantics &semantics) {
    if (!slot.present())
      return;
    if (slot.state == ReferenceRuntimeSlot::State::PresentBorrowed) {
      // Rebinding a borrowed binding (a CallerRetains parameter): this
      // frame never owned the value and never established a cleanup duty
      // for it, so there is nothing to retire -- the BorrowedSlot pin
      // simply ends and the caller keeps its ownership exactly once.
      endBorrow(slot.value, RuntimeValueBorrowPinKind::BorrowedSlot);
      slot.state = ReferenceRuntimeSlot::State::Empty;
      slot.value = RuntimeValueInstanceId{0};
      return;
    }
    if (semantics.requiresCleanup) {
      const auto error = ledger_.retire(slot.value, slotIndex);
      if (error.has_value())
        fault("cleanup ledger retirement failed: " + *error);
      retireCleanupPin(slot.value);
      trace(ReferenceTraceEventKind::Cleanup, slot.value.value(), slotIndex);
    }
    // Final-owner retirement: the cleanup duty (if any) is already
    // retired above; the retirement authority now erases the production
    // entry (and with it the dynamic String bytes / this identity's
    // exact payload reference / the exclusive aggregate child tree)
    // exactly once.
    releaseOwner(slot.value, RuntimeValueOwnerRootKind::Slot);
    slot.state = ReferenceRuntimeSlot::State::Empty;
    slot.value = RuntimeValueInstanceId{0};
  }

  void maybeEstablishObligation(RuntimeValueInstanceId value,
                                std::size_t slotIndex,
                                const semantics::TypeSemantics &semantics) {
    if (!semantics.requiresCleanup)
      return; // authoritative projection: no fake obligations
    const auto error = ledger_.establish(value, slotIndex);
    if (error.has_value())
      fault("cleanup ledger establishment failed: " + *error);
    establishCleanupPin(value);
  }

  void retireFrameObligations(ReferenceFrame &frame) {
    for (std::size_t i = 0; i < frame.slots.size(); ++i) {
      auto &slot = frame.slots[i];
      if (slot.state == ReferenceRuntimeSlot::State::PresentBorrowed) {
        endBorrow(slot.value, RuntimeValueBorrowPinKind::BorrowedSlot);
        continue;
      }
      if (slot.state != ReferenceRuntimeSlot::State::PresentOwned)
        continue;
      // Frame teardown: every slot-resident value is dead — Copy results
      // were staged as FRESH identities and Move results already vacated
      // their source slot. The cleanup duty (if any) retires first; the
      // retirement authority then erases the production entry exactly
      // once (payload reference and exclusive child tree included).
      const auto *obligation = ledger_.find(slot.value);
      if (obligation != nullptr && obligation->active) {
        const auto error = ledger_.retire(slot.value, i);
        if (error.has_value())
          fault("cleanup ledger retirement failed: " + *error);
        retireCleanupPin(slot.value);
        trace(ReferenceTraceEventKind::Cleanup, slot.value.value(), i);
      }
      releaseOwner(slot.value, RuntimeValueOwnerRootKind::Slot);
    }
  }

  // -----------------------------------------------------------------
  // Expressions
  // -----------------------------------------------------------------

  [[nodiscard]] ExecValue
  executeExpression(const ReferencePreparedExpression &expression,
                    ReferenceFrame &frame) {
    checkBudget();
    switch (expression.kind) {
    case ReferencePreparedExpression::Kind::Literal:
      if (!expression.type.has_value() ||
          !expression.type->mvmType.has_value())
        fault("literal has no ordinary value type");
      return ExecValue::value(publishEvaluator(
          store_.mintScalar(*expression.type->mvmType,
                            expression.literalPayload)));
    case ReferencePreparedExpression::Kind::Unit:
      return ExecValue::unit();
    case ReferencePreparedExpression::Kind::StringLiteral:
      // Fresh owned String value per evaluation: no interning. The
      // payload arrived already-decoded and UTF-8-validated.
      if (!expression.type.has_value() ||
          !expression.type->mvmType.has_value())
        fault("String literal has no ordinary value type");
      if (!expression.semantics.has_value() ||
          !expression.semantics->requiresCleanup)
        fault("String literal lacks prepared cleanup semantics");
      {
        const auto value =
            store_.mintString(*expression.type->mvmType,
                              expression.stringPayload);
        publishOwner(value, RuntimeValueOwnerRootKind::Evaluator);
        const auto error = ledger_.establish(value, kTemporaryCarrier);
        if (error.has_value())
          fault("String temporary cleanup establishment failed: " + *error);
        establishCleanupPin(value);
        return ExecValue::value(value);
      }
    case ReferencePreparedExpression::Kind::Read: {
      const auto &source = slot(frame, expression.readSlot);
      if (!source.present())
        fault("prepared binding read of an empty slot");
      beginBorrow(source.value, RuntimeValueBorrowPinKind::SourceRead);
      return ExecValue::value(source.value, expression.readSlot);
    }
    case ReferencePreparedExpression::Kind::Unary: {
      const auto operand = executeExpression(*expression.unaryOperand, frame);
      if (operand.isResultOutcome())
        return operand;
      const auto &payload = asScalar(operand.id);
      RuntimeScalarPayload result;
      result.kind = payload.kind;
      if (payload.kind == RuntimeScalarKind::Int64)
        result.int64Value = wrapNegate(payload.int64Value);
      else if (payload.kind == RuntimeScalarKind::Float64)
        result.float64Value = -payload.float64Value;
      else
        fault("unsupported scalar kind reached unary negation");
      if (!expression.type.has_value() ||
          !expression.type->mvmType.has_value())
        fault("unary expression has no ordinary value type");
      const auto value = publishEvaluator(
          store_.mintScalar(*expression.type->mvmType, result));
      finishEvaluationUse(operand);
      return ExecValue::value(value);
    }
    case ReferencePreparedExpression::Kind::Binary:
      return executeBinary(expression, frame);
    case ReferencePreparedExpression::Kind::ExactSqrt:
      return executeExactSqrt(expression);
    case ReferencePreparedExpression::Kind::Print:
      return executePrint(expression, frame);
    case ReferencePreparedExpression::Kind::InterpolatedString:
      return executeInterpolation(expression, frame);
    case ReferencePreparedExpression::Kind::Approx:
      return executeApprox(expression, frame);
    case ReferencePreparedExpression::Kind::TypeObservation: {
      const auto observed = observeTypeState(expression, frame);
      return ExecValue::value(
          publishEvaluator(store_.mintTypeInfo(observed)));
    }
    case ReferencePreparedExpression::Kind::TypePredicate: {
      const auto observed = observeTypeState(expression, frame);
      if (!expression.typePattern.has_value())
        fault("prepared istype() expression has no static pattern");
      return ExecValue::value(publishEvaluator(store_.mintScalar(
          semantics::BuiltinTypeKind::Bool,
          RuntimeScalarPayload::boolean(semantics::matchesObservedType(
              observed, *expression.typePattern)))));
    }
    case ReferencePreparedExpression::Kind::Call:
      return executeCall(expression, frame);
    case ReferencePreparedExpression::Kind::Try: {
      auto outcome = executeExpression(*expression.tryOperand, frame);
      if (!outcome.alternative.has_value())
        return outcome;
      if (outcome.alternative->role ==
          semantics::FunctionResultAlternativeRole::Error)
        return outcome;
      outcome.alternative.reset();
      return outcome;
    }
    case ReferencePreparedExpression::Kind::Construct:
      return executeConstruct(expression, frame);
    case ReferencePreparedExpression::Kind::FieldRead:
      return executeFieldRead(expression, frame);
    }
    fault("unknown prepared expression kind");
  }

  [[nodiscard]] semantics::ObservedType
  observeTypeState(const ReferencePreparedExpression &expression,
                   ReferenceFrame &frame) {
    if (!expression.observationDomain.has_value())
      fault("prepared type observation has no declared domain");
    const auto &observedSlot = slot(frame, expression.observeSlot);
    if (!observedSlot.present())
      return semantics::ObservedType::unclarified(
          *expression.observationDomain);
    beginBorrow(observedSlot.value,
                RuntimeValueBorrowPinKind::TemporaryAccess);
    const auto *type = store_.typeOf(observedSlot.value);
    if (type == nullptr || !semantics::isExactClassDomainMember(*type))
      fault("type observation slot contradicts its declared domain");
    const auto observed = semantics::ObservedType::concreteType(*type);
    endBorrow(observedSlot.value,
              RuntimeValueBorrowPinKind::TemporaryAccess);
    return observed;
  }

  // The ONE frozen scalar-arithmetic authority shared by Binary
  // evaluation and compound assignment. Int64 division never reaches
  // here (preparation fails closed as UnsupportedPrimitiveOperation);
  // the executor never re-infers operand/result types from spelling.
  [[nodiscard]] RuntimeScalarPayload
  applyArithmeticOp(ReferenceBinaryOpKind op, const RuntimeScalarPayload &lhs,
                    const RuntimeScalarPayload &rhs) {
    RuntimeScalarPayload result;
    result.kind = lhs.kind;
    switch (op) {
    case ReferenceBinaryOpKind::Add:
      if (result.kind == RuntimeScalarKind::Int64)
        result.int64Value = wrapAdd(lhs.int64Value, rhs.int64Value);
      else
        result.float64Value = lhs.float64Value + rhs.float64Value;
      break;
    case ReferenceBinaryOpKind::Subtract:
      if (result.kind == RuntimeScalarKind::Int64)
        result.int64Value = wrapSubtract(lhs.int64Value, rhs.int64Value);
      else
        result.float64Value = lhs.float64Value - rhs.float64Value;
      break;
    case ReferenceBinaryOpKind::Multiply:
      if (result.kind == RuntimeScalarKind::Int64)
        result.int64Value = wrapMultiply(lhs.int64Value, rhs.int64Value);
      else
        result.float64Value = lhs.float64Value * rhs.float64Value;
      break;
    case ReferenceBinaryOpKind::Divide:
      // Float64 only: Int64 division never reaches the runtime.
      if (result.kind != RuntimeScalarKind::Float64)
        fault("Int64 division reached the reference runtime");
      result.float64Value = lhs.float64Value / rhs.float64Value;
      break;
    default:
      fault("non-arithmetic operator reached the arithmetic authority");
    }
    return result;
  }

  [[nodiscard]] ExecValue
  executeExactSqrt(const ReferencePreparedExpression &expression) {
#if defined(DUALJ_EXACT_ALGEBRAIC_BACKEND)
    if (!expression.type.has_value() ||
        !expression.type->mvmType.has_value())
      fault("exact sqrt construction has no statically committed type");
    // The runtime must reproduce the STATIC construction-authority
    // classification exactly; any disagreement is an invariant
    // violation, never a reclassification of source semantics.
    const auto construction = constructExactRealValue(
        store_, ExactAlgebraicValue::sqrtOfUnsigned(static_cast<std::uint64_t>(
                    expression.exactSqrtRadicand)));
    if (construction.status != ExactValueConstructionStatus::Constructed ||
        !construction.instance.has_value() ||
        !construction.semanticClass.has_value() ||
        *construction.semanticClass != *expression.type->mvmType)
      fault("exact sqrt runtime classification contradicts the static "
            "construction authority");
    return ExecValue::value(publishEvaluator(*construction.instance));
#else
    (void)expression;
    fault("exact sqrt construction is not available in this build");
#endif
  }

  // N2 Gate C: interpolated String execution. The COMPLETE String is
  // assembled in memory BEFORE anyone can observe it — interpolation
  // never streams to the output sink. Holes evaluate strictly
  // left-to-right, each rendered through the ONE Presentation Authority
  // (never approximated, never reclassified); a hole's abrupt outcome
  // propagates immediately (later holes never execute, no String is
  // minted, no partial text exists). Hole temporaries are discharged
  // after presentation; named bindings are never consumed. The result
  // is ONE ordinary runtime String with the SAME lifetime/cleanup
  // discipline as a String literal.
  // Approximation Gate: approx.float32 / approx.float64 execution. The
  // argument is an EXACT-domain value (Int64 / Rational / Irrational);
  // the result is a NEW ordinary Float32/Float64 scalar, minted fresh.
  // The source value is observed and never consumed, mutated, or
  // reclassified (CallerRetains; only evaluation temporaries are
  // discharged). Int64 converts through DualJ-owned integer bit
  // arithmetic (backend-independent); exact values convert through the
  // exact backend's DualJ-owned direct rounding (backend ON only —
  // preparation already rejected them in OFF builds).
  [[nodiscard]] ExecValue
  executeApprox(const ReferencePreparedExpression &expression,
                ReferenceFrame &frame) {
    if (expression.callArguments.size() != 1)
      fault("approx.* arity contradicts the prepared program");
    if (!expression.type.has_value() ||
        !expression.type->mvmType.has_value())
      fault("approx.* has no statically committed target type");
    const auto target = expression.type->mvmType->asBuiltin();
    if (!target.has_value() ||
        (*target != semantics::BuiltinTypeKind::Float32 &&
         *target != semantics::BuiltinTypeKind::Float64))
      fault("approx.* target contradicts the prepared program");
    const auto argument =
        executeExpression(*expression.callArguments.front().first, frame);
    if (argument.isResultOutcome())
      return argument;

    const bool toFloat32 = *target == semantics::BuiltinTypeKind::Float32;
    RuntimeScalarPayload result;
    const auto &argumentType = expression.callArguments.front().first->type;
    if (!argumentType.has_value() ||
        !argumentType->mvmType.has_value())
      fault("approx.* argument contradicts the prepared program");
    const auto argumentBuiltin = argumentType->mvmType->asBuiltin();
    if (argumentBuiltin == semantics::BuiltinTypeKind::Int64) {
      const auto &payload = asScalar(argument.id);
      if (payload.kind != RuntimeScalarKind::Int64)
        fault("approx.* Int64 argument contradicts the prepared program");
      result = toFloat32
                   ? RuntimeScalarPayload::float32(std::bit_cast<float>(
                         int64ToBinary32Bits(payload.int64Value)))
                   : RuntimeScalarPayload::float64(std::bit_cast<double>(
                         int64ToBinary64Bits(payload.int64Value)));
    } else {
#if defined(DUALJ_EXACT_ALGEBRAIC_BACKEND)
      const auto *exact = store_.exactReal(argument.id);
      if (exact == nullptr)
        fault("approx.* exact argument contradicts the prepared program");
      result = toFloat32
                   ? RuntimeScalarPayload::float32(
                         exact->exactValue().approximateToBinary32())
                   : RuntimeScalarPayload::float64(
                         exact->exactValue().approximateToBinary64());
#else
      fault("approx.* of an exact value requires the optional exact "
            "algebraic backend");
#endif
    }
    const auto value = publishEvaluator(
        store_.mintScalar(*expression.type->mvmType, result));
    consumeEvaluationTemporary(argument);
    return ExecValue::value(value);
  }

  [[nodiscard]] ExecValue
  executeInterpolation(const ReferencePreparedExpression &expression,
                       ReferenceFrame &frame) {
    if (expression.holes.size() + 1 != expression.stringSegments.size())
      fault("interpolated String segments contradict the prepared program");
    if (!expression.type.has_value() ||
        !expression.type->mvmType.has_value())
      fault("interpolated String has no ordinary value type");
    if (!expression.semantics.has_value() ||
        !expression.semantics->requiresCleanup)
      fault("interpolated String lacks prepared cleanup semantics");
    std::string assembled;
    for (std::size_t i = 0; i < expression.holes.size(); ++i) {
      assembled += expression.stringSegments[i];
      auto hole = executeExpression(*expression.holes[i], frame);
      if (hole.isResultOutcome())
        return hole;
      const auto text = presentRuntimeValue(store_, hole.id);
      if (!text.has_value())
        fault("interpolation hole contradicts the prepared program");
      assembled += *text;
      consumeEvaluationTemporary(hole);
    }
    assembled += expression.stringSegments.back();
    const auto value = store_.mintString(*expression.type->mvmType,
                                         std::move(assembled));
    publishOwner(value, RuntimeValueOwnerRootKind::Evaluator);
    const auto error = ledger_.establish(value, kTemporaryCarrier);
    if (error.has_value())
      fault("interpolated String cleanup establishment failed: " + *error);
    establishCleanupPin(value);
    return ExecValue::value(value);
  }

  // N2 Gate B: print/println execution. The ONE Presentation Authority
  // renders the argument; the program-output sink receives text only.
  // println is print plus exactly one LF — the presentation is identical.
  // Presentation OBSERVES: the argument value is never consumed, never
  // reclassified, never approximated; only evaluation-owned temporaries
  // are discharged afterwards (binding reads are untouched, exactly like
  // the host-call path).
  [[nodiscard]] ExecValue
  executePrint(const ReferencePreparedExpression &expression,
               ReferenceFrame &frame) {
    if (expression.callArguments.size() != 1)
      fault("print/println arity contradicts the prepared program");
    if (!expression.type.has_value() ||
        *expression.type != semantics::FunctionResultValueType::unit())
      fault("print/println result contradicts the prepared program");
    auto *sink = preparation_.programOutput();
    if (sink == nullptr)
      fault("print/println reached execution without the program-output "
            "capability");
    const auto argument =
        executeExpression(*expression.callArguments.front().first, frame);
    if (argument.isResultOutcome())
      return argument;
    const auto text = presentRuntimeValue(store_, argument.id);
    if (!text.has_value())
      fault("printable value contradicts the prepared program");
    sink->writeUtf8(*text);
    if (expression.printAppendsNewline)
      sink->writeUtf8("\n");
    observeHostCall();
    consumeEvaluationTemporary(argument);
    return ExecValue::unit();
  }

#if defined(DUALJ_EXACT_ALGEBRAIC_BACKEND)
  // Exact classification-class binary arithmetic (N1.4-I/J): compute
  // the exact candidate, classify it with exact evidence, and validate
  // the evidence against the prepared STATIC verdict of the
  // NumericClassificationAuthority. An Ordinary verdict commits an
  // ordinary value; a Fork verdict publishes exactly one authorized
  // NORMAL alternative. Any disagreement is an invariant violation —
  // the runtime never widens a static contract.
  [[nodiscard]] ExecValue
  executeExactBinary(const ReferencePreparedExpression &expression,
                     const ExecValue &lhs, const ExecValue &rhs,
                     const RuntimeExactRealPayload *lhsExact,
                     const RuntimeExactRealPayload *rhsExact) {
    if (lhsExact == nullptr || rhsExact == nullptr)
      fault("exact and non-exact operands cannot mix in one binary "
            "operation");
    if (!expression.exactVerdict.has_value())
      fault("exact binary expression carries no classification verdict");
    const auto &verdict = *expression.exactVerdict;
    ExactAlgebraicValue candidate = ExactAlgebraicValue::integer(0);
    switch (expression.binaryOp) {
    case ReferenceBinaryOpKind::Add:
      candidate = lhsExact->exactValue().add(rhsExact->exactValue());
      break;
    case ReferenceBinaryOpKind::Subtract:
      candidate = lhsExact->exactValue().subtract(rhsExact->exactValue());
      break;
    case ReferenceBinaryOpKind::Multiply:
      candidate = lhsExact->exactValue().multiply(rhsExact->exactValue());
      break;
    default:
      fault("exact binary operation has no classification authority");
    }
    if (verdict.isOrdinary()) {
      const auto construction = constructExactRealValue(store_, candidate);
      if (construction.status != ExactValueConstructionStatus::Constructed ||
          !construction.instance.has_value() ||
          !construction.semanticClass.has_value() ||
          *construction.semanticClass != verdict.ordinaryType())
        fault("exact runtime classification contradicts the static "
              "operation authority");
      publishOwner(*construction.instance,
                   RuntimeValueOwnerRootKind::Evaluator);
      // The exact operand temporaries are consumed by the operation;
      // discharge them at this death point (binding reads are untouched
      // by consumeEvaluationTemporary's sourceSlot guard).
      consumeEvaluationTemporary(lhs);
      consumeEvaluationTemporary(rhs);
      return ExecValue::value(*construction.instance);
    }
    const auto commit = commitExactForkOutcome(store_, candidate, verdict);
    if (commit.status != ExactForkCommitStatus::Committed ||
        !commit.instance.has_value() || !commit.branch.has_value())
      fault("exact fork evidence contradicts the static operation "
            "authority");
    publishOwner(*commit.instance, RuntimeValueOwnerRootKind::Evaluator);
    consumeEvaluationTemporary(lhs);
    consumeEvaluationTemporary(rhs);
    auto result = ExecValue::value(*commit.instance);
    result.alternative = semantics::FunctionResultAlternative{
        semantics::FunctionResultValueType::mvm(*commit.branch),
        semantics::FunctionResultAlternativeRole::Normal, 0};
    return result;
  }
#endif

  [[nodiscard]] ExecValue
  executeBinary(const ReferencePreparedExpression &expression,
                ReferenceFrame &frame) {
    const auto lhs = executeExpression(*expression.binaryLhs, frame);
    if (lhs.isResultOutcome())
      return lhs;
    const auto rhs = executeExpression(*expression.binaryRhs, frame);
    if (rhs.isResultOutcome()) {
      finishEvaluationUse(lhs);
      return rhs;
    }
#if defined(DUALJ_EXACT_ALGEBRAIC_BACKEND)
    // Exact classification-class arithmetic (N1.4-I): exact operands
    // take the exact path validated against the prepared static
    // verdict; scalar dispatch below never sees them.
    const auto *lhsExact = store_.exactReal(lhs.id);
    const auto *rhsExact = store_.exactReal(rhs.id);
    if (lhsExact != nullptr || rhsExact != nullptr)
      return executeExactBinary(expression, lhs, rhs, lhsExact, rhsExact);
#endif
    const auto &lhsPayload = asScalar(lhs.id);
    const auto &rhsPayload = asScalar(rhs.id);
    if (lhsPayload.kind != rhsPayload.kind)
      fault("binary operands have inconsistent scalar kinds");
    RuntimeScalarPayload result;
    result.kind = lhsPayload.kind;
    const auto comparison = [&](bool truth) {
      result.kind = RuntimeScalarKind::Bool;
      result.boolValue = truth;
    };
    switch (expression.binaryOp) {
    case ReferenceBinaryOpKind::Add:
    case ReferenceBinaryOpKind::Subtract:
    case ReferenceBinaryOpKind::Multiply:
    case ReferenceBinaryOpKind::Divide:
      result = applyArithmeticOp(expression.binaryOp, lhsPayload, rhsPayload);
      break;
    case ReferenceBinaryOpKind::Less:
      if (result.kind == RuntimeScalarKind::Int64)
        comparison(lhsPayload.int64Value < rhsPayload.int64Value);
      else
        comparison(lhsPayload.float64Value < rhsPayload.float64Value);
      break;
    case ReferenceBinaryOpKind::LessEqual:
      if (result.kind == RuntimeScalarKind::Int64)
        comparison(lhsPayload.int64Value <= rhsPayload.int64Value);
      else
        comparison(lhsPayload.float64Value <= rhsPayload.float64Value);
      break;
    case ReferenceBinaryOpKind::Greater:
      if (result.kind == RuntimeScalarKind::Int64)
        comparison(lhsPayload.int64Value > rhsPayload.int64Value);
      else
        comparison(lhsPayload.float64Value > rhsPayload.float64Value);
      break;
    case ReferenceBinaryOpKind::GreaterEqual:
      if (result.kind == RuntimeScalarKind::Int64)
        comparison(lhsPayload.int64Value >= rhsPayload.int64Value);
      else
        comparison(lhsPayload.float64Value >= rhsPayload.float64Value);
      break;
    case ReferenceBinaryOpKind::Equal:
    case ReferenceBinaryOpKind::NotEqual: {
      bool equal = false;
      switch (result.kind) {
      case RuntimeScalarKind::Int64:
        equal = lhsPayload.int64Value == rhsPayload.int64Value;
        break;
      case RuntimeScalarKind::Float64:
        equal = lhsPayload.float64Value == rhsPayload.float64Value;
        break;
      case RuntimeScalarKind::Float32:
        // Unreachable: preparation rejects Float32 binary operations
        // (Float32 arithmetic/comparison is deferred).
        fault("Float32 comparison reached the reference runtime");
        break;
      case RuntimeScalarKind::Bool:
        equal = lhsPayload.boolValue == rhsPayload.boolValue;
        break;
      }
      comparison(expression.binaryOp == ReferenceBinaryOpKind::Equal
                     ? equal
                     : !equal);
      break;
    }
    }
    if (!expression.type.has_value())
      fault("binary expression has no ordinary result type");
    const auto value = publishEvaluator(store_.mintScalar(
        expression.type->kind ==
                semantics::FunctionResultValueTypeKind::Unit
            ? semantics::SemanticType::builtin(
                  semantics::BuiltinTypeKind::Bool)
            : *expression.type->mvmType,
        result));
    finishEvaluationUse(lhs);
    finishEvaluationUse(rhs);
    return ExecValue::value(value);
  }

  [[nodiscard]] ExecValue
  executeConstruct(const ReferencePreparedExpression &expression,
                   ReferenceFrame &frame) {
    const auto checkpoint = rootAccounting_
                                ? rootAccounting_->mintCheckpoint()
                                : 0;
    const auto storeCheckpoint = store_.totalMintedIdentities();
    std::vector<RuntimeValueInstanceId> children;
    std::vector<ExecValue> adoptedEvaluations;
    children.reserve(expression.constructFields.size());
    for (const auto &field : expression.constructFields) {
      const auto value = executeExpression(*field, frame);
      if (value.isResultOutcome()) {
        // Transactional failure: discharge the adopted evaluation-owned
        // temporaries, roll back every unpublished production prefix
        // entry minted by this construction (deep field Copies), and
        // abandon the matching shadow records. The source trees are
        // unchanged and rolled-back ids are never reused.
        for (const auto &adopted : adoptedEvaluations)
          finishEvaluationUse(adopted);
        if (!store_.rollbackUnpublishedAfter(storeCheckpoint))
          fault("RM-R2 construction rollback reached a published value");
        if (rootAccounting_) {
          rootAccounting_->abandonUnpublishedAfter(checkpoint);
          checkRootAccounting();
        }
        return value;
      }
      if (field->kind == ReferencePreparedExpression::Kind::Read) {
        // Binding-source field of a Copy-semantic struct: deep copy.
        const auto copy = copyUnpublished(value.id);
        if (!copy.has_value())
          fault("construction field copy failed");
        children.push_back(*copy);
        trace(ReferenceTraceEventKind::Copy, copy->value(), value.id.value());
        finishEvaluationUse(value);
      } else {
        children.push_back(value.id);
        adoptedEvaluations.push_back(value);
      }
    }
    if (!expression.type.has_value() ||
        !expression.type->mvmType.has_value())
      fault("construction has no ordinary result type");
    const auto aggregate = store_.mintAggregate(*expression.type->mvmType,
                                                std::move(children));
    if (!aggregate.has_value())
      fault("aggregate construction violated the exclusive tree invariant");
    return ExecValue::value(publishEvaluator(*aggregate));
  }

  [[nodiscard]] ExecValue
  executeFieldRead(const ReferencePreparedExpression &expression,
                   ReferenceFrame &frame) {
    const auto base = executeExpression(*expression.fieldBase, frame);
    if (base.isResultOutcome())
      return base;
    RuntimeValueInstanceId current = base.id;
    for (const auto segment : expression.fieldSegments) {
      const auto &aggregate = asAggregate(current);
      if (segment >= aggregate.children.size())
        fault("prepared field segment out of aggregate bounds");
      current = aggregate.children[segment];
    }
    // Frozen S2: a COPY-terminal field read produces an independent
    // runtime value according to the field type. MOVE-semantic terminal
    // fields never reach the runtime (preparation fails closed).
    const auto copy = copyUnpublished(current);
    if (!copy.has_value())
      fault("terminal field copy failed");
    trace(ReferenceTraceEventKind::Copy, copy->value(), current.value());
    publishOwner(*copy, RuntimeValueOwnerRootKind::Evaluator);
    finishEvaluationUse(base);
    return ExecValue::value(*copy);
  }

  // -----------------------------------------------------------------
  // Calls: evaluate all arguments left-to-right; establish the validated
  // call boundary atomically; create the callee frame; execute; stage
  // the result BEFORE callee cleanup; then hand the staged result to the
  // caller. Dispatch is by CallableSymbolId only. AFRESH is not re-run:
  // a runtime authority state that contradicts the prepared program's
  // proven assumptions is an EngineFault.
  // -----------------------------------------------------------------

  [[nodiscard]] ExecValue
  executeCall(const ReferencePreparedExpression &expression,
              ReferenceFrame &caller) {
    if (expression.externalCallee.has_value()) {
      // Host-bound external call: executable v0 shapes are (Int64) -> Unit
      // and (String) -> Unit. The host effect
      // happens HERE, during execution, so program output precedes tool
      // status. The String payload crosses the host boundary length-aware
      // (pointer + length), never via NUL-terminated assumptions.
      const auto *binding =
          preparation_.findHostCallable(*expression.externalCallee);
      if (binding == nullptr)
        fault("prepared external call has no host runtime binding");
      if (expression.callArguments.size() != 1)
        fault("host callable arity contradicts the prepared program");
      if (!expression.type.has_value() ||
          *expression.type != semantics::FunctionResultValueType::unit())
        fault("host callable result contradicts the prepared program");
      const auto argument =
          executeExpression(*expression.callArguments[0].first, caller);
      if (argument.isResultOutcome())
        return argument;
      const auto &argumentType = expression.callArguments[0].first->type;
      if (!argumentType.has_value() ||
          argumentType->kind !=
              semantics::FunctionResultValueTypeKind::Mvm ||
          !argumentType->mvmType.has_value())
        fault("host callable argument contradicts the prepared program");
      const auto builtin = argumentType->mvmType->asBuiltin();
      // Host implementation trust boundary (N1.5.1 second pass): the
      // adapter shape was mechanically validated at preparation, but the
      // host callback's BEHAVIOR is a trusted-embedding property. An
      // embedding violation (a throwing callback) must not escape this
      // public API as an ordinary C++ exception; it is mapped to a typed
      // EngineFault at the boundary.
      try {
        if (builtin == semantics::BuiltinTypeKind::Int64) {
          const auto &payload = asScalar(argument.id);
          if (payload.kind != RuntimeScalarKind::Int64)
            fault("host callable argument contradicts the prepared program");
          binding->int64ToUnit(payload.int64Value);
          observeHostCall();
          consumeEvaluationTemporary(argument);
          return ExecValue::unit();
        }
        if (builtin == semantics::BuiltinTypeKind::String) {
          const auto *payload = store_.string(argument.id);
          if (payload == nullptr)
            fault("host String argument contradicts the prepared program");
          binding->stringToUnit(std::string_view(payload->bytes));
          observeHostCall();
          consumeEvaluationTemporary(argument);
          return ExecValue::unit();
        }
      } catch (const EngineFaultError &) {
        throw;
      } catch (...) {
        fault("host callable implementation threw an embedding exception");
      }
      fault("host callable argument shape is not runtime-supported");
    }

    const auto *callee = preparation_.findCallable(expression.callee);
    if (callee == nullptr)
      fault("prepared call to a callable this preparation does not support");

    // 1. Evaluate every argument left-to-right.
    std::vector<ExecValue> arguments;
    arguments.reserve(expression.callArguments.size());
    for (const auto &argument : expression.callArguments) {
      auto value = executeExpression(*argument.first, caller);
      if (value.isResultOutcome()) {
        // The call boundary has not committed yet. Evaluation-owned
        // temporaries from earlier arguments therefore still belong to this
        // abandoned call attempt and must be discharged before structured
        // result propagation escapes. Direct binding reads were never
        // consumed and are intentionally left untouched.
        for (const auto &pending : arguments)
          consumeEvaluationTemporary(pending);
        return value;
      }
      arguments.push_back(std::move(value));
    }

    // 2. Atomically apply the prepared parameter transfer.
    ReferenceFrame frame;
    frame.slots.resize(callee->slotCount);
    for (std::size_t i = 0; i < callee->parameters.size(); ++i) {
      const auto &parameter = callee->parameters[i];
      const auto &prepared = expression.callArguments[i];
      const auto &value = arguments[i];
      if (parameter.ownership == semantics::BoundaryOwnership::CallerRetains) {
        if (value.sourceSlot.has_value())
          transferBorrow(value.id, RuntimeValueBorrowPinKind::SourceRead,
                         RuntimeValueBorrowPinKind::BorrowedSlot);
        else
          beginBorrow(value.id, RuntimeValueBorrowPinKind::BorrowedSlot);
        slot(frame, parameter.slot) = ReferenceRuntimeSlot{
            ReferenceRuntimeSlot::State::PresentBorrowed, value.id};
        continue;
      }
      // OwnershipTransferred (Consume).
      if (prepared.first->kind == ReferencePreparedExpression::Kind::Read) {
        auto &source = slot(caller, prepared.first->readSlot);
        if (!source.present() || source.value != value.id)
          fault("AFRESH contradiction: prepared direct-source authority is "
                "invalid at the call boundary");
        endBorrow(value.id, RuntimeValueBorrowPinKind::SourceRead);
        transferOwner(value.id, RuntimeValueOwnerRootKind::Slot,
                      RuntimeValueOwnerRootKind::Slot);
        source.state = ReferenceRuntimeSlot::State::Empty;
        source.value = RuntimeValueInstanceId{0};
        trace(ReferenceTraceEventKind::Consume, value.id.value(),
              prepared.first->readSlot, parameter.slot);
        // Cleanup-bearing Move values (String v0): the carrier duty
        // travels WITH the value across the boundary.
        const auto *duty = ledger_.find(value.id);
        if (duty != nullptr && duty->active &&
            duty->carrierSlot == prepared.first->readSlot) {
          const auto error =
              ledger_.transfer(value.id, prepared.first->readSlot,
                               parameter.slot);
          if (error.has_value())
            fault("cleanup ledger transfer failed: " + *error);
          transferCleanupPin(value.id);
        }
      } else {
        transferOwner(value.id, RuntimeValueOwnerRootKind::Evaluator,
                      RuntimeValueOwnerRootKind::Slot);
        trace(ReferenceTraceEventKind::Consume, value.id.value(),
              kTemporaryCarrier, parameter.slot);
        // A cleanup-bearing evaluation temporary is already owned by the
        // temporary carrier (String literal or staged Move result). A
        // consuming parameter adopts that SAME value, so its cleanup duty
        // must travel to the callee slot before frame retirement.
        const auto *duty = ledger_.find(value.id);
        if (duty != nullptr && duty->active) {
          if (duty->carrierSlot != kTemporaryCarrier)
            fault("consuming evaluation temporary has an unexpected cleanup "
                  "carrier");
          const auto error =
              ledger_.transfer(value.id, kTemporaryCarrier, parameter.slot);
          if (error.has_value())
            fault("cleanup ledger transfer failed: " + *error);
          transferCleanupPin(value.id);
        }
      }
      slot(frame, parameter.slot) = ReferenceRuntimeSlot{
          ReferenceRuntimeSlot::State::PresentOwned, value.id};
    }

    trace(ReferenceTraceEventKind::CallEnter, 0, 0, 0, callee->symbol.value());

    // 3. Execute the body; stage the result BEFORE callee cleanup.
    auto step = executeStatements(callee->body.statements, frame);
    if (step.kind == StepOutcome::Kind::Break ||
        step.kind == StepOutcome::Kind::Continue)
      fault("loop control escaped a callable frame");
    const auto active = activeResultAlternative(*callee, step.value);
    stageResult(*callee, frame, step.value, active);

    // 4. Callee local cleanup, then hand the staged result to the caller.
    retireFrameObligations(frame);
    trace(ReferenceTraceEventKind::CallExit, 0, 0, 0, callee->symbol.value());

    ExecValue returned = frame.stagedUnit
                             ? ExecValue::unit()
                             : ExecValue::value(frame.staging.value);
    if (!returned.isUnit)
      transferOwner(returned.id, RuntimeValueOwnerRootKind::Staging,
                    RuntimeValueOwnerRootKind::Evaluator);
    const bool nontrivial = callee->resultAlternatives.size() != 1 ||
                            callee->resultAlternatives.front().role !=
                                semantics::FunctionResultAlternativeRole::Normal;
    if (nontrivial)
      returned.alternative = active;
    for (std::size_t i = 0; i < callee->parameters.size(); ++i) {
      if (callee->parameters[i].ownership !=
              semantics::BoundaryOwnership::CallerRetains ||
          arguments[i].sourceSlot.has_value())
        continue;
      // A caller-retained evaluation temporary lives through the call
      // and is discharged immediately after the borrow ends.
      if (returned.isUnit || returned.id != arguments[i].id)
        consumeTemporaryOutcome(arguments[i]);
    }
    return returned;
  }

  [[nodiscard]] semantics::FunctionResultAlternative
  activeResultAlternative(const ReferencePreparedCallable &callable,
                          const ExecValue &value) {
    if (value.alternative.has_value()) {
      for (const auto &declared : callable.resultAlternatives)
        if (declared.payloadType == value.alternative->payloadType &&
            declared.role == value.alternative->role)
          return declared;
      fault("propagated result alternative has no exact enclosing target");
    }
    const auto payloadType =
        value.isUnit
            ? semantics::FunctionResultValueType::unit()
            : semantics::FunctionResultValueType::mvm(*store_.typeOf(value.id));
    for (const auto &declared : callable.resultAlternatives)
      if (declared.payloadType == payloadType)
        return declared;
    fault("ordinary function result matches no declared alternative");
  }

  void stageResult(const ReferencePreparedCallable &callable,
                   ReferenceFrame &frame, ExecValue value,
                   const semantics::FunctionResultAlternative &active) {
    if (callable.resultAlternatives.empty())
      fault("callable completed without a declared result alternative");
    if (active.payloadType.kind ==
        semantics::FunctionResultValueTypeKind::Unit) {
      if (!value.isUnit)
        fault("Unit-typed callable staged a non-Unit result");
      frame.stagedUnit = true;
      trace(ReferenceTraceEventKind::ResultStage, 0, 0, 0,
            callable.symbol.value());
      return;
    }
    if (value.isUnit)
      fault("material callable staged a Unit result");
    const auto sourceIdentity = value.id;
    const auto *semanticType = store_.typeOf(value.id);
    if (semanticType == nullptr)
      fault("outgoing result payload type is unavailable");
    std::optional<semantics::TypeSemantics> typeSemantics;
    for (std::size_t index = 0;
         index < callable.resultAlternatives.size(); ++index)
      if (callable.resultAlternatives[index].payloadType == active.payloadType) {
        if (index < callable.resultAlternativeSemantics.size())
          typeSemantics = callable.resultAlternativeSemantics[index];
        break;
      }
    if (!typeSemantics.has_value())
      fault("outgoing result transport semantics are unavailable");
    if (typeSemantics->assignmentMode == semantics::AssignmentMode::Copy) {
      const auto copied = copyUnpublished(value.id);
      if (!copied.has_value())
        fault("outgoing result copy staging failed");
      trace(ReferenceTraceEventKind::Copy, copied->value(), value.id.value());
      finishEvaluationUse(value);
      publishOwner(*copied, RuntimeValueOwnerRootKind::Staging);
      value.id = *copied;
      value.sourceSlot.reset();
    } else {
      if (value.sourceSlot.has_value()) {
        auto &source = slot(frame, *value.sourceSlot);
        if (!source.present() || source.value != value.id)
          fault("outgoing Move payload source is no longer current");
        endBorrow(value.id, RuntimeValueBorrowPinKind::SourceRead);
        transferOwner(value.id, RuntimeValueOwnerRootKind::Slot,
                      RuntimeValueOwnerRootKind::Staging);
        source.state = ReferenceRuntimeSlot::State::Empty;
        source.value = RuntimeValueInstanceId{0};
        const auto *duty = ledger_.find(value.id);
        if (duty != nullptr && duty->active &&
            duty->carrierSlot == *value.sourceSlot) {
          const auto error = ledger_.transfer(
              value.id, *value.sourceSlot, kTemporaryCarrier);
          if (error.has_value())
            fault("outgoing result cleanup transfer failed: " + *error);
          transferCleanupPin(value.id);
        }
      } else {
        transferOwner(value.id, RuntimeValueOwnerRootKind::Evaluator,
                      RuntimeValueOwnerRootKind::Staging);
      }
      const auto *duty = ledger_.find(value.id);
      if (typeSemantics->requiresCleanup &&
          (duty == nullptr || !duty->active)) {
        const auto error = ledger_.establish(value.id, kTemporaryCarrier);
        if (error.has_value())
          fault("outgoing result cleanup establishment failed: " + *error);
        establishCleanupPin(value.id);
      }
    }
    frame.staging = ReferenceRuntimeSlot{
        ReferenceRuntimeSlot::State::PresentOwned, value.id};
    frame.stagedUnit = false;
    trace(ReferenceTraceEventKind::ResultStage, sourceIdentity.value(), 0, 0,
          callable.symbol.value());
  }

  // -----------------------------------------------------------------
  // TEST-ONLY direct invocation support
  // -----------------------------------------------------------------

  [[nodiscard]] ExecValue
  mintValidatedArgument(const ReferenceValidatedArgument &argument,
                        semantics::SemanticType expected,
                        const ReferencePreparedStruct *structure) {
    if (structure != nullptr) {
      if (argument.kind != ReferenceValidatedArgument::Kind::Struct)
        fault("direct invocation argument is not a Struct value");
      if (argument.fields.size() != structure->fields.size())
        fault("direct invocation Struct argument field count mismatch");
      std::vector<RuntimeValueInstanceId> children;
      children.reserve(argument.fields.size());
      for (std::size_t i = 0; i < argument.fields.size(); ++i) {
        const auto &field = structure->fields[i];
        const ReferencePreparedStruct *nested = nullptr;
        if (field.type.isNominal())
          nested = preparation_.findStruct(field.type);
        children.push_back(
            mintValidatedArgument(argument.fields[i], field.type, nested)
                .id);
      }
      const auto aggregate =
          store_.mintAggregate(expected, std::move(children));
      if (!aggregate.has_value())
        fault("direct invocation aggregate violated the exclusive tree "
              "invariant");
      return ExecValue::value(publishEvaluator(*aggregate));
    }
    const auto builtin = expected.asBuiltin();
    if (!builtin.has_value())
      fault("direct invocation argument type is not runtime-supported");
    switch (*builtin) {
    case semantics::BuiltinTypeKind::Int64:
      if (argument.kind != ReferenceValidatedArgument::Kind::Int64)
        fault("direct invocation argument is not an Int64 value");
      return ExecValue::value(publishEvaluator(store_.mintScalar(
          expected, RuntimeScalarPayload::int64(argument.int64Value))));
    case semantics::BuiltinTypeKind::Float64:
      if (argument.kind != ReferenceValidatedArgument::Kind::Float64)
        fault("direct invocation argument is not a Float64 value");
      return ExecValue::value(publishEvaluator(store_.mintScalar(
          expected, RuntimeScalarPayload::float64(argument.float64Value))));
    case semantics::BuiltinTypeKind::Float32:
      if (argument.kind != ReferenceValidatedArgument::Kind::Float32)
        fault("direct invocation argument is not a Float32 value");
      return ExecValue::value(publishEvaluator(store_.mintScalar(
          expected, RuntimeScalarPayload::float32(argument.float32Value))));
    case semantics::BuiltinTypeKind::Bool:
      if (argument.kind != ReferenceValidatedArgument::Kind::Bool)
        fault("direct invocation argument is not a Bool value");
      return ExecValue::value(publishEvaluator(store_.mintScalar(
          expected, RuntimeScalarPayload::boolean(argument.boolValue))));
    // String v0: the TEST-ONLY direct-invocation seam has no validated
    // String argument form in v0; product execution passes Strings only
    // through prepared host bindings (println) and normal Move flows.
    case semantics::BuiltinTypeKind::String:
      fault("direct invocation String arguments are not supported in v0");
    case semantics::BuiltinTypeKind::TypeInfo:
      fault("direct invocation TypeInfo arguments are not supported in v0");
    case semantics::BuiltinTypeKind::VectorFloat64:
      fault("VectorFloat64 arguments are not runtime-supported");
    // Numeric classification classes (N1): an exact runtime
    // representation EXISTS when the exact algebraic backend is compiled
    // in, but this TEST-ONLY direct-invocation seam has no authorized
    // Rational/Irrational argument form. Product execution never needs
    // one: exact values originate only inside the engine from the
    // compiler-owned construction island (exact sqrt, closed algebraic
    // + - *); no external argument ingress mints them.
    case semantics::BuiltinTypeKind::Rational:
    case semantics::BuiltinTypeKind::Irrational:
      fault("classification-class arguments are not runtime-supported");
    }
    fault("unreachable argument validation state");
  }

  [[nodiscard]] std::optional<ReferenceValidatedArgument>
  snapshotValue(RuntimeValueInstanceId id) {
    if (const auto *scalar = store_.scalar(id)) {
      switch (scalar->kind) {
      case RuntimeScalarKind::Int64:
        return ReferenceValidatedArgument::int64(scalar->int64Value);
      case RuntimeScalarKind::Float64:
        return ReferenceValidatedArgument::float64(scalar->float64Value);
      case RuntimeScalarKind::Float32:
        return ReferenceValidatedArgument::float32(scalar->float32Value);
      case RuntimeScalarKind::Bool:
        return ReferenceValidatedArgument::boolean(scalar->boolValue);
      }
      fault("unknown scalar payload kind");
    }
    if (const auto *aggregate = store_.aggregate(id)) {
      std::vector<ReferenceValidatedArgument> fields;
      fields.reserve(aggregate->children.size());
      for (const auto child : aggregate->children) {
        auto snapshot = snapshotValue(child);
        if (!snapshot.has_value())
          fault("aggregate child snapshot failed");
        fields.push_back(std::move(*snapshot));
      }
      return ReferenceValidatedArgument::structure(std::move(fields));
    }
    fault("unknown runtime value identity during snapshot");
  }

  [[nodiscard]] std::optional<ReferenceValidatedArgument>
  snapshotResult(const ReferenceFrame &frame,
                 const ReferencePreparedCallable &callable) {
    if (frame.stagedUnit)
      return ReferenceValidatedArgument::unit();
    return snapshotValue(frame.staging.value);
  }

private:
  void notifyRootAccounting(
      const RuntimeValueRootAccountingSnapshot &snapshot) const {
    if (!controls_.rootAccountingObserver)
      return;
    try {
      controls_.rootAccountingObserver(snapshot);
    } catch (...) {
      // Research observation is deliberately non-authoritative and cannot
      // change the source execution outcome.
    }
  }

  void checkRootAccounting() const {
    if (rootAccounting_ && !rootAccounting_->consistent())
      fault("RM-R1 root accounting invariant failed: " +
            rootAccounting_->error());
  }

  const ReferenceProgramPreparation &preparation_;
  const ReferenceExecutionControls &controls_;
  RuntimeValueStore store_;
  ReferenceCleanupLedger ledger_;
  std::optional<RuntimeValueRootAccounting> rootAccounting_;
  bool rootAccountingFinished_ = false;
  std::vector<ReferenceTraceEvent> trace_;
  std::uint64_t steps_ = 0;
};

} // namespace

// ---------------------------------------------------------------------
// Public entry execution
// ---------------------------------------------------------------------

ReferenceExecutionResult executeReferenceProgram(
    const ReferenceProgramPreparation &preparation,
    const SourceExecutionReadinessCertificate &certificate,
    const ReferenceExecutionControls &controls) {
  try {
    // Provenance guard (Step 238-B / 238-B1, frozen): a preparation from
    // one analysis lineage and a readiness certificate from another are
    // EngineFault / API misuse, never a user source diagnostic.
    if (!isProgramAnalysisProvenanceMatch(preparation.analysisInstanceId(),
                                          certificate.instanceId()))
      return ReferenceExecutionResult{
          ReferenceExecutionOutcome::engineFault(
              "cross-analysis provenance mismatch: the prepared program and "
              "the readiness certificate come from different semantic "
              "analysis lineages"),
          {}};

    // N1.5.1 execution-capability claims validation. Analysis provenance
    // does NOT carry the certificate's engine condition: Ready was proven
    // against ONE execution-capability authority, and two preparations of
    // the SAME analysis can differ in capability (host runtime bindings
    // are preparation inputs). The certificate's own reachability record
    // is the complete statement of what Ready certified, so validate it
    // against THIS preparation before any execution step. The validation
    // queries the ONE canonical capability authority over the preparation —
    // there is exactly one definition of Supported, consumed by both
    // readiness issuance and this revalidation (N1.5.1 second pass: no
    // separate executor-side reimplementation that could drift). A
    // mismatch is EngineFault / API misuse, never a source diagnostic,
    // and can never occur in the honest
    // prepare -> capability -> readiness -> execute chain. Capability
    // EQUIVALENT preparations of one analysis remain interchangeable;
    // only the claims must hold, not the artifact identity.
    const ReferenceEngineCapabilityAuthority actual{preparation};
    for (const auto reachable : certificate.reachableInternal())
      if (!actual.queryExecutionAvailability(
               ResolvedCallableIdentity::internal(reachable))
               .supported())
        return ReferenceExecutionResult{
            ReferenceExecutionOutcome::engineFault(
                "readiness certificate capability mismatch: a reachable "
                "internal callable is not supported by this preparation"),
            {}};
    for (const auto reachable : certificate.reachableExternal())
      if (!actual.queryExecutionAvailability(
               ResolvedCallableIdentity::external(reachable))
               .supported())
        return ReferenceExecutionResult{
            ReferenceExecutionOutcome::engineFault(
                "readiness certificate capability mismatch: a reachable "
                "external callable has no host runtime binding in this "
                "preparation"),
            {}};

    const auto *entry = preparation.findCallable(certificate.entry());
    if (entry == nullptr)
      return ReferenceExecutionResult{
          ReferenceExecutionOutcome::engineFault(
              "the readiness certificate entry is not a prepared callable"),
          {}};
    if (!entry->parameters.empty())
      return ReferenceExecutionResult{
          ReferenceExecutionOutcome::engineFault(
              "the entry callable has source parameters"),
          {}};
    // Entry result: Unit (the v0 termination contract), or a diverging
    // entry (no result type) that simply runs until the host budget.
    // A material (Mvm) entry result is never a legal termination result.
    if (!entry->resultAlternatives.empty() &&
        (entry->resultAlternatives.size() != 1 ||
         entry->resultAlternatives.front().role !=
             semantics::FunctionResultAlternativeRole::Normal))
      return ReferenceExecutionResult{
          ReferenceExecutionOutcome::engineFault(
              "the entry callable has a nontrivial result contract"),
          {}};
    if (entry->resultType.has_value() &&
        entry->resultType->kind !=
            semantics::FunctionResultValueTypeKind::Unit)
      return ReferenceExecutionResult{
          ReferenceExecutionOutcome::engineFault(
              "the entry callable result is not Unit"),
          {}};

    ReferenceExecutionEngine engine{preparation, controls};
    ReferenceFrame frame;
    frame.slots.resize(entry->slotCount);
    engine.trace(ReferenceTraceEventKind::CallEnter, 0, 0, 0,
                 entry->symbol.value());
    auto step = engine.executeStatements(entry->body.statements, frame);
    if (step.kind == StepOutcome::Kind::Break ||
        step.kind == StepOutcome::Kind::Continue)
      return ReferenceExecutionResult{
          ReferenceExecutionOutcome::engineFault(
              "loop control escaped the entry frame"),
          {}};
    const auto active = engine.activeResultAlternative(*entry, step.value);
    engine.stageResult(*entry, frame, step.value, active);
    engine.retireFrameObligations(frame);
    engine.trace(ReferenceTraceEventKind::CallExit, 0, 0, 0,
                 entry->symbol.value());
    if (!engine.ledgerEmpty())
      return ReferenceExecutionResult{
          ReferenceExecutionOutcome::engineFault(
              "cleanup ledger non-empty at program termination"),
          {}};
    // TEST-ONLY final introspection: the engine is still alive here, so
    // the observer sees the true post-cleanup live state.
    engine.observeFinalState();
    engine.finishRootAccounting();
    return engine.finish(ReferenceExecutionOutcome::normal());
  } catch (const EngineFaultError &error) {
    return ReferenceExecutionResult{
        ReferenceExecutionOutcome::engineFault(error.message), {}};
  } catch (const BudgetExhaustedError &error) {
    return ReferenceExecutionResult{
        error.cancelled
            ? ReferenceExecutionOutcome::hostCancellation(
                  "host cancellation requested")
            : ReferenceExecutionOutcome::resourceExhaustion(
                  "execution step budget exceeded"),
        {}};
  }
}

// ---------------------------------------------------------------------
// TEST-ONLY direct invocation
// ---------------------------------------------------------------------

ReferenceInvocationResult invokeValidatedCallable(
    const ReferenceProgramPreparation &preparation, CallableSymbolId symbol,
    std::span<const ReferenceValidatedArgument> arguments,
    const ReferenceExecutionControls &controls) {
  try {
    const auto *callable = preparation.findCallable(symbol);
    if (callable == nullptr)
      return ReferenceInvocationResult{
          ReferenceExecutionOutcome::engineFault(
              "callable is not runtime-supported by this preparation"),
          std::nullopt, {}};
    if (callable->parameters.size() != arguments.size())
      return ReferenceInvocationResult{
          ReferenceExecutionOutcome::engineFault(
              "direct invocation argument count mismatch"),
          std::nullopt, {}};

    ReferenceExecutionEngine engine{preparation, controls};
    ReferenceFrame frame;
    frame.slots.resize(callable->slotCount);
    std::vector<RuntimeValueInstanceId> retainedBoundaryArguments;
    for (std::size_t i = 0; i < callable->parameters.size(); ++i) {
      const auto &parameter = callable->parameters[i];
      const ReferencePreparedStruct *structure = nullptr;
      if (parameter.type.isNominal())
        structure = preparation.findStruct(parameter.type);
      const auto value =
          engine.mintValidatedArgument(arguments[i], parameter.type,
                                       structure);
      if (parameter.ownership ==
          semantics::BoundaryOwnership::OwnershipTransferred) {
        engine.transferOwner(value.id, RuntimeValueOwnerRootKind::Evaluator,
                             RuntimeValueOwnerRootKind::Slot);
      } else {
        engine.beginBorrow(value.id,
                           RuntimeValueBorrowPinKind::BorrowedSlot);
        retainedBoundaryArguments.push_back(value.id);
      }
      frame.slots[parameter.slot] =
          ReferenceRuntimeSlot{parameter.ownership ==
                                       semantics::BoundaryOwnership::
                                           OwnershipTransferred
                                   ? ReferenceRuntimeSlot::State::PresentOwned
                                   : ReferenceRuntimeSlot::State::
                                         PresentBorrowed,
                               value.id};
    }

    engine.trace(ReferenceTraceEventKind::CallEnter, 0, 0, 0,
                 callable->symbol.value());
    auto step = engine.executeStatements(callable->body.statements, frame);
    if (step.kind == StepOutcome::Kind::Break ||
        step.kind == StepOutcome::Kind::Continue)
      return ReferenceInvocationResult{
          ReferenceExecutionOutcome::engineFault(
              "loop control escaped the invoked callable frame"),
          std::nullopt, {}};
    const auto active = engine.activeResultAlternative(*callable, step.value);
    engine.stageResult(*callable, frame, step.value, active);
    engine.retireFrameObligations(frame);
    engine.trace(ReferenceTraceEventKind::CallExit, 0, 0, 0,
                 callable->symbol.value());
    auto value = engine.snapshotResult(frame, *callable);
    if (!frame.stagedUnit) {
      engine.transferOwner(frame.staging.value,
                           RuntimeValueOwnerRootKind::Staging,
                           RuntimeValueOwnerRootKind::Evaluator);
      engine.consumeTemporaryOutcome(
          ExecValue::value(frame.staging.value));
    }
    for (const auto retained : retainedBoundaryArguments)
      engine.releaseOwner(retained, RuntimeValueOwnerRootKind::Evaluator);
    if (!engine.ledgerEmpty())
      return ReferenceInvocationResult{
          ReferenceExecutionOutcome::engineFault(
              "cleanup ledger non-empty after invocation"),
          std::nullopt, {}};
    engine.finishRootAccounting();
    const bool nontrivial = callable->resultAlternatives.size() != 1 ||
                            callable->resultAlternatives.front().role !=
                                semantics::FunctionResultAlternativeRole::Normal;
    return ReferenceInvocationResult{
        ReferenceExecutionOutcome::normal(), std::move(value),
        engine.finish(ReferenceExecutionOutcome::normal()).trace,
        nontrivial
            ? std::optional<semantics::FunctionResultAlternative>{active}
            : std::nullopt};
  } catch (const EngineFaultError &error) {
    return ReferenceInvocationResult{
        ReferenceExecutionOutcome::engineFault(error.message), std::nullopt,
        {}};
  } catch (const BudgetExhaustedError &error) {
    return ReferenceInvocationResult{
        error.cancelled
            ? ReferenceExecutionOutcome::hostCancellation(
                  "host cancellation requested")
            : ReferenceExecutionOutcome::resourceExhaustion(
                  "execution step budget exceeded"),
        std::nullopt, {}};
  }
}

ReferenceInvocationResult invokeValidatedCallable(
    const ReferenceProgramPreparation &preparation, CallableSymbolId symbol,
    std::initializer_list<ReferenceValidatedArgument> arguments,
    const ReferenceExecutionControls &controls) {
  return invokeValidatedCallable(
      preparation, symbol,
      std::span<const ReferenceValidatedArgument>{arguments.begin(),
                                                  arguments.end()},
      controls);
}

// ---------------------------------------------------------------------
// TEST-ONLY occupied-slot guard probe.
// ---------------------------------------------------------------------

ReferenceOccupiedSlotProbeResult executeOccupiedSlotProbe(
    const ReferenceProgramPreparation &preparation,
    const ReferenceOccupiedSlotProbe &probe) {
  ReferenceExecutionEngine engine{preparation, ReferenceExecutionControls{}};
  return engine.runOccupiedSlotProbe(probe);
}

} // namespace dualj::runtime
