#include "DualJ/Semantics/MLIRDataflowAdapter.h"

#include "mlir/Analysis/DataFlow/Utils.h"
#include "mlir/Analysis/DataFlowFramework.h"
#include "mlir/Dialect/Arith/IR/Arith.h"
#include "mlir/IR/Builders.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/MLIRContext.h"

using namespace dualj::semantics;
using namespace dualj::semantics::mlir_adapter;

namespace {

class DifferentialJoinAnalysis final
    : public mlir::dataflow::DenseForwardDataFlowAnalysis<
          EnvironmentLattice> {
public:
  DifferentialJoinAnalysis(
      mlir::DataFlowSolver& solver,
      DataflowEnvironment entryEnvironment,
      DataflowEnvironment incomingEnvironment,
      mlir::Operation* targetOperation)
      : DenseForwardDataFlowAnalysis(solver),
        entryEnvironment(entryEnvironment),
        incomingEnvironment(incomingEnvironment),
        targetOperation(targetOperation) {}

  mlir::LogicalResult visitOperation(
      mlir::Operation* op,
      const EnvironmentLattice& before,
      EnvironmentLattice* after) override {
    mlir::ChangeResult result =
        after->join(before);

    if (op == targetOperation) {
      result |=
          after->joinEnvironment(
              incomingEnvironment);
    }

    propagateIfChanged(after, result);
    return mlir::success();
  }

  void setToEntryState(
      EnvironmentLattice* lattice) override {
    propagateIfChanged(
        lattice,
        lattice->joinEnvironment(
            entryEnvironment));
  }

private:
  DataflowEnvironment entryEnvironment;
  DataflowEnvironment incomingEnvironment;
  mlir::Operation* targetOperation;
};

} // namespace

int main() {
  mlir::MLIRContext context;
  context.loadDialect<mlir::arith::ArithDialect>();

  const mlir::Location location =
      mlir::UnknownLoc::get(&context);

  mlir::ModuleOp module =
      mlir::ModuleOp::create(location);

  mlir::OpBuilder builder(&context);
  builder.setInsertionPointToEnd(module.getBody());

  auto marker =
      mlir::arith::ConstantIntOp::create(
          builder,
          location,
          1,
          64);

  const DataflowEnvironment entry{{
      DataflowBindingFact{
          BindingId{3100},
          MvmTypeKind::Float64,
          InitState::Initialized,
          IdentityState::exact(
              ValueInstanceId{8600}),
      },
      DataflowBindingFact{
          BindingId{3101},
          MvmTypeKind::VectorFloat64,
          InitState::Uninitialized,
          IdentityState::none(),
      },
  }};

  const DataflowEnvironment incoming{{
      DataflowBindingFact{
          BindingId{3100},
          MvmTypeKind::Float64,
          InitState::Initialized,
          IdentityState::exact(
              ValueInstanceId{8602}),
      },
      DataflowBindingFact{
          BindingId{3101},
          MvmTypeKind::VectorFloat64,
          InitState::Initialized,
          IdentityState::exact(
              ValueInstanceId{8601}),
      },
  }};

  const auto expectedJoin =
      joinDataflowEnvironments(
          entry,
          incoming);

  if (!expectedJoin.has_value()) {
    module.erase();
    return 10;
  }

  {
    mlir::DataFlowSolver differentialSolver(
        mlir::DataFlowConfig()
            .setInterprocedural(false));

    mlir::dataflow::loadBaselineAnalyses(
        differentialSolver);

    differentialSolver.load<
        DifferentialJoinAnalysis>(
            entry,
            incoming,
            marker.getOperation());

    if (mlir::failed(
            differentialSolver.initializeAndRun(
                module.getOperation()))) {
      module.erase();
      return 11;
    }

    const auto* differentialLattice =
        differentialSolver.lookupState<
            EnvironmentLattice>(
                differentialSolver
                    .getProgramPointAfter(
                        marker.getOperation()));

    if (differentialLattice == nullptr) {
      module.erase();
      return 12;
    }

    if (differentialLattice->isInvalid()) {
      module.erase();
      return 13;
    }

    const DataflowEnvironment*
        differentialEnvironment =
            differentialLattice->getEnvironment();

    if (differentialEnvironment == nullptr) {
      module.erase();
      return 14;
    }

    if (!dataflowEnvironmentsEquivalent(
            *differentialEnvironment,
            *expectedJoin)) {
      module.erase();
      return 15;
    }
  }

  mlir::DataFlowSolver solver(
      mlir::DataFlowConfig()
          .setInterprocedural(false));

  mlir::dataflow::loadBaselineAnalyses(solver);

  solver.load<InitIdentityDenseAnalysis>(entry);

  if (mlir::failed(
          solver.initializeAndRun(
              module.getOperation()))) {
    module.erase();
    return 2;
  }

  const auto* lattice =
      solver.lookupState<EnvironmentLattice>(
          solver.getProgramPointAfter(
              marker.getOperation()));

  if (lattice == nullptr) {
    module.erase();
    return 3;
  }

  if (lattice->isInvalid()) {
    module.erase();
    return 4;
  }

  const DataflowEnvironment* result =
      lattice->getEnvironment();

  if (result == nullptr) {
    module.erase();
    return 5;
  }

  if (!dataflowEnvironmentsEquivalent(
          *result,
          entry)) {
    module.erase();
    return 6;
  }

  module.erase();
  return 0;
}
