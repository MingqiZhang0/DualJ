add_mlir_conversion_library(MLIRDualJToLLVM
  DualJToLLVM.cpp

  ADDITIONAL_HEADER_DIRS
  ${PROJECT_SOURCE_DIR}/include/DualJ/Conversion

  LINK_COMPONENTS
  Core

  LINK_LIBS PUBLIC
  MLIRDualJ
  MLIRLLVMCommonConversion
  MLIRLLVMDialect
)
