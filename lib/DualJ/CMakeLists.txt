add_subdirectory(Semantics)
add_subdirectory(Source)
add_subdirectory(Runtime)
add_subdirectory(Tool)

add_mlir_dialect_library(MLIRDualJ
  DualJDialect.cpp
  DualJOps.cpp
  DualJTypes.cpp

  ADDITIONAL_HEADER_DIRS
  ${PROJECT_SOURCE_DIR}/include/DualJ

  DEPENDS
  MLIRDualJOpsIncGen

  LINK_LIBS PUBLIC
  MLIRIR
)

add_subdirectory(Conversion)
