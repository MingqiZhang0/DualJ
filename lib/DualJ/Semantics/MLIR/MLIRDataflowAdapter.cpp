#include "DualJ/Semantics/MLIRDataflowAdapter.h"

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
    DataflowEnvironment entryEnvironment)
    : DenseForwardDataFlowAnalysis(solver),
      entryEnvironment(std::move(entryEnvironment)) {}

mlir::LogicalResult
InitIdentityDenseAnalysis::visitOperation(
    mlir::Operation*,
    const EnvironmentLattice& before,
    EnvironmentLattice* after) {
  // I2-B2 currently has no ownership-bearing DualJ IR operations.
  // Propagate the authoritative I2-B environment unchanged.
  propagateIfChanged(
      after,
      after->join(before));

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
