#ifndef DUALJ_SEMANTICS_MLIRDATAFLOWADAPTER_H
#define DUALJ_SEMANTICS_MLIRDATAFLOWADAPTER_H

#include "DualJ/Semantics/DataflowState.h"

#include "mlir/Analysis/DataFlow/DenseAnalysis.h"
#include "mlir/IR/Value.h"

#include <optional>
#include <vector>

namespace dualj::semantics::mlir_adapter {

struct BindingHandleMapping {
  mlir::Value handle;
  BindingId binding;
};

class EnvironmentLattice final
    : public mlir::dataflow::AbstractDenseLattice {
public:
  using AbstractDenseLattice::AbstractDenseLattice;

  enum class State : std::uint8_t {
    Bottom,
    Valid,
    Invalid,
  };

  [[nodiscard]] State getState() const {
    return state;
  }

  [[nodiscard]] bool hasEnvironment() const {
    return state == State::Valid;
  }

  [[nodiscard]] bool isInvalid() const {
    return state == State::Invalid;
  }

  [[nodiscard]] const DataflowEnvironment*
  getEnvironment() const {
    return hasEnvironment() ? &environment : nullptr;
  }

  mlir::ChangeResult join(
      const mlir::dataflow::AbstractDenseLattice& rhs) override;

  [[nodiscard]] mlir::ChangeResult
  joinEnvironment(const DataflowEnvironment& incoming);

  void print(llvm::raw_ostream& os) const override;

private:
  [[nodiscard]] mlir::ChangeResult setInvalid();

  State state = State::Bottom;
  DataflowEnvironment environment{};
};

class InitIdentityDenseAnalysis final
    : public mlir::dataflow::DenseForwardDataFlowAnalysis<
          EnvironmentLattice> {
public:
  InitIdentityDenseAnalysis(
      mlir::DataFlowSolver& solver,
      DataflowEnvironment entryEnvironment,
      std::vector<BindingHandleMapping>
          bindingMappings = {});

  mlir::LogicalResult visitOperation(
      mlir::Operation* op,
      const EnvironmentLattice& before,
      EnvironmentLattice* after) override;

  void setToEntryState(
      EnvironmentLattice* lattice) override;

private:
  [[nodiscard]] std::optional<BindingId>
  lookupBindingId(mlir::Value handle) const;

  DataflowEnvironment entryEnvironment;
  std::vector<BindingHandleMapping> bindingMappings;
};

} // namespace dualj::semantics::mlir_adapter

#endif // DUALJ_SEMANTICS_MLIRDATAFLOWADAPTER_H
