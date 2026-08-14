add_library(DualJSourceFrontend STATIC
  CallableInvocation.cpp
  QuantitySymbol.cpp
  SourceSyntax.cpp
  SourceLexicalResolution.cpp
  SourceControlFlowAnalysis.cpp
  SourceResultProducer.cpp
  SourceCallableContractFormation.cpp
  SourceProgramReadiness.cpp
  SourceProgramTypeContext.cpp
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
