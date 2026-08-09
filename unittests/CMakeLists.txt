add_executable(DualJSemanticsTests EXCLUDE_FROM_ALL
  DualJ/Semantics/SemanticTypesTest.cpp
  DualJ/Semantics/DataflowStateTest.cpp
  DualJ/Semantics/DataflowTransferTest.cpp
  DualJ/Semantics/PublicContractTest.cpp
  DualJ/Semantics/PublicContractOriginTest.cpp
)

target_link_libraries(DualJSemanticsTests
  PRIVATE
    DualJSemantics
)

target_compile_features(DualJSemanticsTests
  PRIVATE
    cxx_std_20
)

add_executable(DualJSemanticsRuntimeTests EXCLUDE_FROM_ALL
  DualJ/Semantics/PublicContractExplainTest.cpp
)

target_link_libraries(DualJSemanticsRuntimeTests
  PRIVATE
    DualJSemantics
)

target_compile_features(DualJSemanticsRuntimeTests
  PRIVATE
    cxx_std_20
)

add_custom_target(check-dualj-semantics
  COMMAND $<TARGET_FILE:DualJSemanticsTests>
  COMMAND $<TARGET_FILE:DualJSemanticsRuntimeTests>
  DEPENDS
    DualJSemanticsTests
    DualJSemanticsRuntimeTests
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
