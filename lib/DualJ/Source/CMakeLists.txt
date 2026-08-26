add_library(DualJSourceFrontend STATIC
  CallableInvocation.cpp
  QuantitySymbol.cpp
  SourceSyntax.cpp
  SourceLexicalResolution.cpp
  StructuredControlAssignmentSummary.cpp
  SourceControlFlowAnalysis.cpp
  SourceResultProducer.cpp
  SourceArtifactPromotionOracle.cpp
  SourceCallableContractFormation.cpp
  SourceNominalConstruction.cpp
  SourceProgramReadiness.cpp
  SourceProgramTypeContext.cpp
  ProductionSourceDiscardabilityAuthority.cpp
  StandardHostCallables.cpp
)

target_include_directories(DualJSourceFrontend
  PUBLIC
    ${PROJECT_SOURCE_DIR}/include
)

target_compile_features(DualJSourceFrontend
  PUBLIC
    cxx_std_20
)

target_link_libraries(DualJSourceFrontend
  PUBLIC
    DualJSemantics
)

# TD-02 safety certificate: the readiness classifiers are deliberately
# exhaustive switches with no default. Make the enum-omission tripwire a
# hard build error for this translation unit only (never leaks into the
# third-party LLVM/MLIR build or other DualJ sources).
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  set_source_files_properties(SourceProgramReadiness.cpp PROPERTIES
    COMPILE_OPTIONS "-Wswitch-enum;-Werror=switch;-Werror=return-type")
endif()
