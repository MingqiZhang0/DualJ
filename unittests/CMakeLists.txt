add_executable(DualJSemanticsTests EXCLUDE_FROM_ALL
  DualJ/Semantics/SemanticTypesTest.cpp
  DualJ/Semantics/DataflowStateTest.cpp
  DualJ/Semantics/DataflowTransferTest.cpp
)

target_link_libraries(DualJSemanticsTests
  PRIVATE
    DualJSemantics
)

target_compile_features(DualJSemanticsTests
  PRIVATE
    cxx_std_20
)

add_custom_target(check-dualj-semantics
  COMMAND $<TARGET_FILE:DualJSemanticsTests>
  DEPENDS DualJSemanticsTests
  USES_TERMINAL
)

add_executable(DualJMLIRDataflowAdapterTests EXCLUDE_FROM_ALL
  DualJ/Semantics/MLIRDataflowAdapterTest.cpp
)

target_link_libraries(DualJMLIRDataflowAdapterTests
  PRIVATE
    DualJMLIRDataflowAdapter
    MLIRDualJ
    MLIRAnalysis
    MLIRArithDialect
    MLIRIR
)

target_compile_features(DualJMLIRDataflowAdapterTests
  PRIVATE
    cxx_std_20
)

llvm_update_compile_flags(DualJMLIRDataflowAdapterTests)

add_custom_target(check-dualj-mlir-dataflow
  COMMAND $<TARGET_FILE:DualJMLIRDataflowAdapterTests>
  DEPENDS DualJMLIRDataflowAdapterTests
  USES_TERMINAL
)
