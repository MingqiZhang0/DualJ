add_mlir_library(DualJMLIRDataflowAdapter
  MLIRDataflowAdapter.cpp

  ADDITIONAL_HEADER_DIRS
    ${PROJECT_SOURCE_DIR}/include/DualJ/Semantics

  LINK_LIBS PUBLIC
    DualJSemantics
    MLIRDualJ
    MLIRAnalysis
    MLIRIR
)
