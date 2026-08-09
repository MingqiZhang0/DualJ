#include "DualJ/Semantics/MLIRDataflowAdapter.h"
#include "DualJ/Semantics/DataflowTransfer.h"
#include "DualJ/DualJDialect.h"
#include "DualJ/DualJOps.h"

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

  // ----------------------------------------------------------
  // Real DUJ-0003 ownership-IR integration:
  //
  // binding.assign must execute the authoritative pure-C++
  // transfer rather than merely passing the environment through.
  // ----------------------------------------------------------

  {
    context.loadDialect<mlir::duj::DualJDialect>();

    mlir::ModuleOp assignmentModule =
        mlir::ModuleOp::create(location);

    mlir::OpBuilder assignmentBuilder(&context);
    assignmentBuilder.setInsertionPointToEnd(
        assignmentModule.getBody());

    const auto bindingType =
        mlir::duj::BindingType::get(
            &context,
            "f64");

    auto sourceDeclaration =
        mlir::duj::BindingDeclareOp::create(
            assignmentBuilder,
            location,
            bindingType);

    auto destinationDeclaration =
        mlir::duj::BindingDeclareOp::create(
            assignmentBuilder,
            location,
            bindingType);

    mlir::duj::BindingAssignOp::create(
        assignmentBuilder,
        location,
        sourceDeclaration.getBinding(),
        destinationDeclaration.getBinding());

    // A harmless operation after the assignment also verifies that
    // ordinary operations continue to pass the transferred state through.
    auto assignmentMarker =
        mlir::arith::ConstantIntOp::create(
            assignmentBuilder,
            location,
            2,
            64);

    const BindingId sourceBinding{3400};
    const BindingId destinationBinding{3401};

    const DataflowEnvironment assignmentEntry{{
        DataflowBindingFact{
            sourceBinding,
            MvmTypeKind::Float64,
            InitState::Initialized,
            IdentityState::exact(
                ValueInstanceId{8900}),
        },
        DataflowBindingFact{
            destinationBinding,
            MvmTypeKind::Float64,
            InitState::Uninitialized,
            IdentityState::none(),
        },
    }};

    const auto expectedAssignment =
        transferDataflowAssignment(
            assignmentEntry,
            sourceBinding,
            destinationBinding);

    if (!expectedAssignment.has_value()) {
      assignmentModule.erase();
      module.erase();
      return 20;
    }

    const std::vector<BindingHandleMapping>
        bindingMappings{
            BindingHandleMapping{
                sourceDeclaration.getBinding(),
                sourceBinding,
            },
            BindingHandleMapping{
                destinationDeclaration.getBinding(),
                destinationBinding,
            },
        };

    mlir::DataFlowSolver assignmentSolver(
        mlir::DataFlowConfig()
            .setInterprocedural(false));

    mlir::dataflow::loadBaselineAnalyses(
        assignmentSolver);

    assignmentSolver.load<
        InitIdentityDenseAnalysis>(
            assignmentEntry,
            bindingMappings);

    if (mlir::failed(
            assignmentSolver.initializeAndRun(
                assignmentModule.getOperation()))) {
      assignmentModule.erase();
      module.erase();
      return 21;
    }

    const auto* assignmentLattice =
        assignmentSolver.lookupState<
            EnvironmentLattice>(
                assignmentSolver
                    .getProgramPointAfter(
                        assignmentMarker.getOperation()));

    if (assignmentLattice == nullptr ||
        assignmentLattice->isInvalid()) {
      assignmentModule.erase();
      module.erase();
      return 22;
    }

    const DataflowEnvironment*
        assignmentResult =
            assignmentLattice->getEnvironment();

    if (assignmentResult == nullptr) {
      assignmentModule.erase();
      module.erase();
      return 23;
    }

    if (!dataflowEnvironmentsEquivalent(
            *assignmentResult,
            *expectedAssignment)) {
      assignmentModule.erase();
      module.erase();
      return 24;
    }

    const DataflowBindingFact*
        destinationResult =
            findDataflowBindingFact(
                *assignmentResult,
                destinationBinding);

    if (destinationResult == nullptr ||
        destinationResult->init !=
            InitState::Initialized ||
        destinationResult->identity !=
            IdentityState::unknown()) {
      assignmentModule.erase();
      module.erase();
      return 25;
    }

    assignmentModule.erase();
  }

  // ----------------------------------------------------------
  // The exact same IR operation must select Move for vector_f64
  // purely through authoritative type semantics.
  // ----------------------------------------------------------

  {
    mlir::ModuleOp moveModule =
        mlir::ModuleOp::create(location);

    mlir::OpBuilder moveBuilder(&context);
    moveBuilder.setInsertionPointToEnd(
        moveModule.getBody());

    const auto vectorBindingType =
        mlir::duj::BindingType::get(
            &context,
            "vector_f64");

    auto moveSourceDeclaration =
        mlir::duj::BindingDeclareOp::create(
            moveBuilder,
            location,
            vectorBindingType);

    auto moveDestinationDeclaration =
        mlir::duj::BindingDeclareOp::create(
            moveBuilder,
            location,
            vectorBindingType);

    mlir::duj::BindingAssignOp::create(
        moveBuilder,
        location,
        moveSourceDeclaration.getBinding(),
        moveDestinationDeclaration.getBinding());

    auto moveMarker =
        mlir::arith::ConstantIntOp::create(
            moveBuilder,
            location,
            3,
            64);

    const BindingId moveSourceBinding{3410};
    const BindingId moveDestinationBinding{3411};

    const DataflowEnvironment moveEntry{{
        DataflowBindingFact{
            moveSourceBinding,
            MvmTypeKind::VectorFloat64,
            InitState::Initialized,
            IdentityState::exact(
                ValueInstanceId{8910}),
        },
        DataflowBindingFact{
            moveDestinationBinding,
            MvmTypeKind::VectorFloat64,
            InitState::Uninitialized,
            IdentityState::none(),
        },
    }};

    const auto expectedMove =
        transferDataflowAssignment(
            moveEntry,
            moveSourceBinding,
            moveDestinationBinding);

    if (!expectedMove.has_value()) {
      moveModule.erase();
      module.erase();
      return 30;
    }

    const std::vector<BindingHandleMapping>
        moveMappings{
            BindingHandleMapping{
                moveSourceDeclaration.getBinding(),
                moveSourceBinding,
            },
            BindingHandleMapping{
                moveDestinationDeclaration.getBinding(),
                moveDestinationBinding,
            },
        };

    mlir::DataFlowSolver moveSolver(
        mlir::DataFlowConfig()
            .setInterprocedural(false));

    mlir::dataflow::loadBaselineAnalyses(
        moveSolver);

    moveSolver.load<
        InitIdentityDenseAnalysis>(
            moveEntry,
            moveMappings);

    if (mlir::failed(
            moveSolver.initializeAndRun(
                moveModule.getOperation()))) {
      moveModule.erase();
      module.erase();
      return 31;
    }

    const auto* moveLattice =
        moveSolver.lookupState<
            EnvironmentLattice>(
                moveSolver.getProgramPointAfter(
                    moveMarker.getOperation()));

    if (moveLattice == nullptr ||
        moveLattice->isInvalid()) {
      moveModule.erase();
      module.erase();
      return 32;
    }

    const DataflowEnvironment*
        moveResult =
            moveLattice->getEnvironment();

    if (moveResult == nullptr) {
      moveModule.erase();
      module.erase();
      return 33;
    }

    if (!dataflowEnvironmentsEquivalent(
            *moveResult,
            *expectedMove)) {
      moveModule.erase();
      module.erase();
      return 34;
    }

    const DataflowBindingFact*
        movedSource =
            findDataflowBindingFact(
                *moveResult,
                moveSourceBinding);

    const DataflowBindingFact*
        movedDestination =
            findDataflowBindingFact(
                *moveResult,
                moveDestinationBinding);

    if (movedSource == nullptr ||
        movedDestination == nullptr) {
      moveModule.erase();
      module.erase();
      return 35;
    }

    if (movedSource->init !=
            InitState::Uninitialized ||
        movedSource->identity !=
            IdentityState::none()) {
      moveModule.erase();
      module.erase();
      return 36;
    }

    if (movedDestination->init !=
            InitState::Initialized ||
        movedDestination->identity !=
            IdentityState::exact(
                ValueInstanceId{8910})) {
      moveModule.erase();
      module.erase();
      return 37;
    }

    moveModule.erase();
  }


  // ----------------------------------------------------------
  // Adapter contract failures.
  //
  // These cases must fail the solver rather than inventing
  // binding identity or silently changing semantic type.
  // ----------------------------------------------------------

  {
    mlir::ModuleOp missingMappingModule =
        mlir::ModuleOp::create(location);

    mlir::OpBuilder builder(&context);
    builder.setInsertionPointToEnd(
        missingMappingModule.getBody());

    const auto bindingType =
        mlir::duj::BindingType::get(
            &context,
            "f64");

    auto source =
        mlir::duj::BindingDeclareOp::create(
            builder,
            location,
            bindingType);

    auto destination =
        mlir::duj::BindingDeclareOp::create(
            builder,
            location,
            bindingType);

    mlir::duj::BindingAssignOp::create(
        builder,
        location,
        source.getBinding(),
        destination.getBinding());

    const BindingId sourceBinding{3420};
    const BindingId destinationBinding{3421};

    const DataflowEnvironment entry{{
        DataflowBindingFact{
            sourceBinding,
            MvmTypeKind::Float64,
            InitState::Initialized,
            IdentityState::exact(
                ValueInstanceId{8920}),
        },
        DataflowBindingFact{
            destinationBinding,
            MvmTypeKind::Float64,
            InitState::Uninitialized,
            IdentityState::none(),
        },
    }};

    // Destination mapping is intentionally missing.
    const std::vector<BindingHandleMapping>
        mappings{
            BindingHandleMapping{
                source.getBinding(),
                sourceBinding,
            },
        };

    mlir::DataFlowSolver solver(
        mlir::DataFlowConfig()
            .setInterprocedural(false));

    mlir::dataflow::loadBaselineAnalyses(solver);

    solver.load<InitIdentityDenseAnalysis>(
        entry,
        mappings);

    if (mlir::succeeded(
            solver.initializeAndRun(
                missingMappingModule.getOperation()))) {
      missingMappingModule.erase();
      module.erase();
      return 40;
    }

    missingMappingModule.erase();
  }

  {
    mlir::ModuleOp aliasMappingModule =
        mlir::ModuleOp::create(location);

    mlir::OpBuilder builder(&context);
    builder.setInsertionPointToEnd(
        aliasMappingModule.getBody());

    const auto bindingType =
        mlir::duj::BindingType::get(
            &context,
            "f64");

    auto source =
        mlir::duj::BindingDeclareOp::create(
            builder,
            location,
            bindingType);

    auto destination =
        mlir::duj::BindingDeclareOp::create(
            builder,
            location,
            bindingType);

    mlir::duj::BindingAssignOp::create(
        builder,
        location,
        source.getBinding(),
        destination.getBinding());

    const BindingId sharedBinding{3430};

    const DataflowEnvironment entry{{
        DataflowBindingFact{
            sharedBinding,
            MvmTypeKind::Float64,
            InitState::Initialized,
            IdentityState::exact(
                ValueInstanceId{8930}),
        },
    }};

    // Two distinct SSA binding handles must never collapse to
    // one analysis-internal BindingId.
    const std::vector<BindingHandleMapping>
        mappings{
            BindingHandleMapping{
                source.getBinding(),
                sharedBinding,
            },
            BindingHandleMapping{
                destination.getBinding(),
                sharedBinding,
            },
        };

    mlir::DataFlowSolver solver(
        mlir::DataFlowConfig()
            .setInterprocedural(false));

    mlir::dataflow::loadBaselineAnalyses(solver);

    solver.load<InitIdentityDenseAnalysis>(
        entry,
        mappings);

    if (mlir::succeeded(
            solver.initializeAndRun(
                aliasMappingModule.getOperation()))) {
      aliasMappingModule.erase();
      module.erase();
      return 41;
    }

    aliasMappingModule.erase();
  }

  {
    mlir::ModuleOp typeMismatchModule =
        mlir::ModuleOp::create(location);

    mlir::OpBuilder builder(&context);
    builder.setInsertionPointToEnd(
        typeMismatchModule.getBody());

    const auto bindingType =
        mlir::duj::BindingType::get(
            &context,
            "f64");

    auto source =
        mlir::duj::BindingDeclareOp::create(
            builder,
            location,
            bindingType);

    auto destination =
        mlir::duj::BindingDeclareOp::create(
            builder,
            location,
            bindingType);

    mlir::duj::BindingAssignOp::create(
        builder,
        location,
        source.getBinding(),
        destination.getBinding());

    const BindingId sourceBinding{3440};
    const BindingId destinationBinding{3441};

    // IR says f64, but the semantic environment deliberately says i64.
    const DataflowEnvironment entry{{
        DataflowBindingFact{
            sourceBinding,
            MvmTypeKind::Int64,
            InitState::Initialized,
            IdentityState::exact(
                ValueInstanceId{8940}),
        },
        DataflowBindingFact{
            destinationBinding,
            MvmTypeKind::Int64,
            InitState::Uninitialized,
            IdentityState::none(),
        },
    }};

    const std::vector<BindingHandleMapping>
        mappings{
            BindingHandleMapping{
                source.getBinding(),
                sourceBinding,
            },
            BindingHandleMapping{
                destination.getBinding(),
                destinationBinding,
            },
        };

    mlir::DataFlowSolver solver(
        mlir::DataFlowConfig()
            .setInterprocedural(false));

    mlir::dataflow::loadBaselineAnalyses(solver);

    solver.load<InitIdentityDenseAnalysis>(
        entry,
        mappings);

    if (mlir::succeeded(
            solver.initializeAndRun(
                typeMismatchModule.getOperation()))) {
      typeMismatchModule.erase();
      module.erase();
      return 42;
    }

    typeMismatchModule.erase();
  }

  module.erase();
  return 0;
}
