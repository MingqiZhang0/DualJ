add_library(DualJSemantics STATIC
  SemanticTypes.cpp
  PublicContractExplain.cpp
)

target_include_directories(DualJSemantics
  PUBLIC
    ${PROJECT_SOURCE_DIR}/include
)

target_compile_features(DualJSemantics
  PUBLIC
    cxx_std_20
)

add_subdirectory(MLIR)
