#include "DualJ/Semantics/MLIRDataflowAdapter.h"

#include "DualJ/DualJOps.h"
#include "DualJ/Semantics/DataflowTransfer.h"

#include "llvm/Support/raw_ostream.h"

#include <utility>

namespace dualj::semantics::mlir_adapter {

mlir::ChangeResult
EnvironmentLattice::setInvalid() {
  if (state == State::Invalid)
    return mlir::ChangeResult::NoChange;

  state = State::Invalid;
  environment = DataflowEnvironment{};
  return mlir::ChangeResult::Change;
}

mlir::ChangeResult
EnvironmentLattice::joinEnvironment(
    const DataflowEnvironment& incoming) {
  if (!isDataflowEnvironmentWellFormed(incoming))
    return setInvalid();

  if (state == State::Invalid)
    return mlir::ChangeResult::NoChange;

  if (state == State::Bottom) {
    state = State::Valid;
    environment = incoming;
    return mlir::ChangeResult::Change;
  }

  const auto joined =
      joinDataflowEnvironments(
          environment,
          incoming);

  if (!joined.has_value())
    return setInvalid();

  if (dataflowEnvironmentsEquivalent(
          environment,
          *joined))
    return mlir::ChangeResult::NoChange;

  environment = *joined;
  return mlir::ChangeResult::Change;
}

mlir::ChangeResult
EnvironmentLattice::join(
    const mlir::dataflow::AbstractDenseLattice& rhs) {
  const auto& other =
      static_cast<const EnvironmentLattice&>(rhs);

  if (state == State::Invalid)
    return mlir::ChangeResult::NoChange;

  if (other.state == State::Invalid)
    return setInvalid();

  if (other.state == State::Bottom)
    return mlir::ChangeResult::NoChange;

  return joinEnvironment(other.environment);
}

void
EnvironmentLattice::print(
    llvm::raw_ostream& os) const {
  switch (state) {
  case State::Bottom:
    os << "duj.env<bottom>";
    return;

  case State::Invalid:
    os << "duj.env<invalid>";
    return;

  case State::Valid:
    os << "duj.env<bindings="
       << environment.bindings.size()
       << ">";
    return;
  }
}

InitIdentityDenseAnalysis::InitIdentityDenseAnalysis(
    mlir::DataFlowSolver& solver,
    DataflowEnvironment entryEnvironment,
    std::vector<BindingHandleMapping> bindingMappings)
    : DenseForwardDataFlowAnalysis(solver),
      entryEnvironment(std::move(entryEnvironment)),
      bindingMappings(std::move(bindingMappings)) {}

std::optional<BindingId>
InitIdentityDenseAnalysis::lookupBindingId(
    mlir::Value handle) const {
  std::optional<BindingId> result;

  for (const auto& mapping : bindingMappings) {
    if (mapping.handle != handle)
      continue;

    // A handle must have exactly one internal identity.
    if (result.has_value())
      return std::nullopt;

    result = mapping.binding;
  }

  return result;
}

mlir::LogicalResult
InitIdentityDenseAnalysis::visitOperation(
    mlir::Operation* op,
    const EnvironmentLattice& before,
    EnvironmentLattice* after) {
  auto assignment =
      llvm::dyn_cast<mlir::duj::BindingAssignOp>(op);

  if (!assignment) {
    // Non-ownership operations preserve the environment.
    propagateIfChanged(
        after,
        after->join(before));

    return mlir::success();
  }

  // Bottom/unreachable or already-invalid input is propagated as-is.
  // Do not invent a transfer state when there is no valid environment.
  const DataflowEnvironment* beforeEnvironment =
      before.getEnvironment();

  if (beforeEnvironment == nullptr) {
    propagateIfChanged(
        after,
        after->join(before));

    return mlir::success();
  }

  const auto sourceBinding =
      lookupBindingId(
          assignment.getSource());

  const auto destinationBinding =
      lookupBindingId(
          assignment.getDestination());

  if (!sourceBinding.has_value()) {
    return assignment.emitOpError()
           << "has no unique analysis-internal BindingId "
              "for its source handle";
  }

  if (!destinationBinding.has_value()) {
    return assignment.emitOpError()
           << "has no unique analysis-internal BindingId "
              "for its destination handle";
  }

  if (assignment.getSource() !=
          assignment.getDestination() &&
      *sourceBinding == *destinationBinding) {
    return assignment.emitOpError()
           << "maps distinct binding handles to the same "
              "analysis-internal BindingId";
  }

  const DataflowBindingFact* sourceFact =
      findDataflowBindingFact(
          *beforeEnvironment,
          *sourceBinding);

  const DataflowBindingFact* destinationFact =
      findDataflowBindingFact(
          *beforeEnvironment,
          *destinationBinding);

  if (sourceFact == nullptr ||
      destinationFact == nullptr) {
    return assignment.emitOpError()
           << "references a binding that is absent from "
              "the DUJ-0003 dataflow environment";
  }

  const auto bindingType =
      llvm::cast<mlir::duj::BindingType>(
          assignment.getSource().getType());

  // The adapter is a translator only: an IR binding kind string maps onto
  // the corresponding builtin SemanticType. IR types are never the DualJ
  // source type authority, and this mapping can only produce builtin
  // semantic types — it cannot invent a nominal SemanticType.
  const llvm::StringRef kind =
      bindingType.getKind();

  std::optional<SemanticType> irType;

  if (kind == "f64")
    irType = SemanticType::builtin(BuiltinTypeKind::Float64);
  else if (kind == "i64")
    irType = SemanticType::builtin(BuiltinTypeKind::Int64);
  else if (kind == "bool")
    irType = SemanticType::builtin(BuiltinTypeKind::Bool);
  else if (kind == "vector_f64")
    irType = SemanticType::builtin(BuiltinTypeKind::VectorFloat64);

  if (!irType.has_value()) {
    return assignment.emitOpError()
           << "uses an unsupported DUJ-0003 binding kind";
  }

  if (sourceFact->type != *irType ||
      destinationFact->type != *irType) {
    return assignment.emitOpError()
           << "binding handle type disagrees with the "
              "analysis-internal semantic type";
  }

  const auto transferred =
      transferDataflowAssignment(
          *beforeEnvironment,
          *sourceBinding,
          *destinationBinding);

  if (!transferred.has_value()) {
    return assignment.emitOpError()
           << "is invalid under DUJ-0003 "
              "assignment dataflow semantics";
  }

  // Important: this is the transfer result itself. We do NOT join
  // `before` into it. The lattice joins only against the previously
  // discovered state at this same program point, as required by the
  // solver's monotone fixed-point iteration.
  propagateIfChanged(
      after,
      after->joinEnvironment(
          *transferred));

  return mlir::success();
}

void
InitIdentityDenseAnalysis::setToEntryState(
    EnvironmentLattice* lattice) {
  propagateIfChanged(
      lattice,
      lattice->joinEnvironment(entryEnvironment));
}

} // namespace dualj::semantics::mlir_adapter
