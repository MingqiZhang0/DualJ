add_executable(DualJSemanticsTests EXCLUDE_FROM_ALL
  DualJ/Semantics/SemanticTypesTest.cpp
  DualJ/Semantics/DataflowStateTest.cpp
  DualJ/Semantics/DataflowTransferTest.cpp
  DualJ/Semantics/FunctionSemanticsTest.cpp
  DualJ/Semantics/FunctionCompletionAnalysisTest.cpp
  DualJ/Semantics/FunctionResultTypeCheckingTest.cpp
  DualJ/Semantics/FunctionResultEvidenceTest.cpp
  DualJ/Semantics/OwnedFunctionResultStagingTest.cpp
  DualJ/Semantics/CleanupDomainSemanticsTest.cpp
  DualJ/Semantics/FunctionResultLifetimeProvenanceTest.cpp
  DualJ/Semantics/FunctionBoundaryAnalysisTest.cpp
  DualJ/Semantics/ParameterAccessAnalysisTest.cpp
  DualJ/Semantics/CallerVisibleParameterAttributionTest.cpp
  DualJ/Semantics/FunctionBoundaryAccessAnalysisTest.cpp
  DualJ/Semantics/NumericContractAnalysisTest.cpp
  DualJ/Semantics/FunctionNumericContractCompositionTest.cpp
  DualJ/Semantics/ResultAnalysisTest.cpp
  DualJ/Semantics/FunctionBodySummaryTest.cpp
  DualJ/Semantics/ContractProjectionReadinessTest.cpp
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

add_executable(DualJTypeUniverseTests EXCLUDE_FROM_ALL
  DualJ/Semantics/TypeUniverseTest.cpp
)

target_link_libraries(DualJTypeUniverseTests
  PRIVATE
    DualJSemantics
)

target_compile_features(DualJTypeUniverseTests
  PRIVATE
    cxx_std_20
)

add_custom_target(check-dualj-type-universe
  COMMAND $<TARGET_FILE:DualJTypeUniverseTests>
  DEPENDS DualJTypeUniverseTests
  USES_TERMINAL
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

add_executable(DualJContractProjectionRuntimeTests EXCLUDE_FROM_ALL
  DualJ/Semantics/ContractProjectionTest.cpp
)

target_link_libraries(DualJContractProjectionRuntimeTests
  PRIVATE
    DualJSemantics
)

target_compile_features(DualJContractProjectionRuntimeTests
  PRIVATE
    cxx_std_20
)

add_executable(DualJContractProjectionOriginRuntimeTests EXCLUDE_FROM_ALL
  DualJ/Semantics/ContractProjectionOriginTest.cpp
)

target_link_libraries(DualJContractProjectionOriginRuntimeTests
  PRIVATE
    DualJSemantics
)

target_compile_features(DualJContractProjectionOriginRuntimeTests
  PRIVATE
    cxx_std_20
)

add_executable(DualJResultProjectionRuntimeTests EXCLUDE_FROM_ALL
  DualJ/Semantics/ResultProjectionIntegrationTest.cpp
  DualJ/Semantics/FunctionResultProjectionBridgeTest.cpp
)

target_link_libraries(DualJResultProjectionRuntimeTests
  PRIVATE
    DualJSemantics
)

target_compile_features(DualJResultProjectionRuntimeTests
  PRIVATE
    cxx_std_20
)

add_custom_target(check-dualj-semantics
  COMMAND $<TARGET_FILE:DualJSemanticsTests>
  COMMAND $<TARGET_FILE:DualJSemanticsRuntimeTests>
  COMMAND $<TARGET_FILE:DualJContractProjectionRuntimeTests>
  COMMAND $<TARGET_FILE:DualJResultProjectionRuntimeTests>
  COMMAND $<TARGET_FILE:DualJContractProjectionOriginRuntimeTests>
  DEPENDS
    DualJSemanticsTests
    DualJSemanticsRuntimeTests
    DualJContractProjectionRuntimeTests
    DualJResultProjectionRuntimeTests
    DualJContractProjectionOriginRuntimeTests
  USES_TERMINAL
)

add_executable(DualJSourceSyntaxTests EXCLUDE_FROM_ALL
  DualJ/Source/SourceSyntaxTest.cpp
)

target_link_libraries(DualJSourceSyntaxTests
  PRIVATE
    DualJSourceFrontend
)

target_compile_features(DualJSourceSyntaxTests
  PRIVATE
    cxx_std_20
)

add_custom_target(check-dualj-source-syntax
  COMMAND $<TARGET_FILE:DualJSourceSyntaxTests>
  DEPENDS DualJSourceSyntaxTests
  USES_TERMINAL
)

add_executable(DualJLexicalResolutionTests EXCLUDE_FROM_ALL
  DualJ/Source/SourceLexicalResolutionTest.cpp
)

target_link_libraries(DualJLexicalResolutionTests
  PRIVATE
    DualJSourceFrontend
)

target_compile_features(DualJLexicalResolutionTests
  PRIVATE
    cxx_std_20
)

target_compile_definitions(DualJLexicalResolutionTests
  PRIVATE
    DUALJ_SOURCE_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/DualJ/Source/Fixtures"
)

add_custom_target(check-dualj-lexical-resolution
  COMMAND $<TARGET_FILE:DualJLexicalResolutionTests>
  DEPENDS DualJLexicalResolutionTests
  USES_TERMINAL
)

add_executable(DualJQuantitySymbolTests EXCLUDE_FROM_ALL
  DualJ/Source/QuantitySymbolTest.cpp
)

target_link_libraries(DualJQuantitySymbolTests
  PRIVATE
    DualJSourceFrontend
)

target_compile_features(DualJQuantitySymbolTests
  PRIVATE
    cxx_std_20
)

target_compile_definitions(DualJQuantitySymbolTests
  PRIVATE
    DUALJ_SOURCE_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/DualJ/Source/Fixtures"
)

add_custom_target(check-dualj-quantity-symbols
  COMMAND $<TARGET_FILE:DualJQuantitySymbolTests>
  DEPENDS DualJQuantitySymbolTests
  USES_TERMINAL
)

add_executable(DualJSourceResultTests EXCLUDE_FROM_ALL
  DualJ/Source/SourceResultProducerTest.cpp
)

target_link_libraries(DualJSourceResultTests
  PRIVATE
    DualJSourceFrontend
)

target_compile_features(DualJSourceResultTests
  PRIVATE
    cxx_std_20
)

target_compile_definitions(DualJSourceResultTests
  PRIVATE
    DUALJ_SOURCE_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/DualJ/Source/Fixtures"
)

add_custom_target(check-dualj-source-results
  COMMAND $<TARGET_FILE:DualJSourceSyntaxTests>
  COMMAND $<TARGET_FILE:DualJLexicalResolutionTests>
  COMMAND $<TARGET_FILE:DualJQuantitySymbolTests>
  COMMAND $<TARGET_FILE:DualJSourceControlFlowTests>
  COMMAND $<TARGET_FILE:DualJSourceResultTests>
  COMMAND $<TARGET_FILE:DualJCallableInvocationTests>
  DEPENDS
    DualJSourceSyntaxTests
    DualJLexicalResolutionTests
    DualJQuantitySymbolTests
    DualJSourceResultTests
    DualJCallableInvocationTests
  USES_TERMINAL
)

add_executable(DualJCallableInvocationTests EXCLUDE_FROM_ALL
  DualJ/Source/CallableInvocationTest.cpp
)

target_link_libraries(DualJCallableInvocationTests
  PRIVATE
    DualJSourceFrontend
)

target_compile_features(DualJCallableInvocationTests PRIVATE cxx_std_20)

add_custom_target(check-dualj-callable-invocation
  COMMAND $<TARGET_FILE:DualJCallableInvocationTests>
  DEPENDS DualJCallableInvocationTests
  USES_TERMINAL
)

add_executable(DualJSourceControlFlowTests EXCLUDE_FROM_ALL
  DualJ/Source/SourceControlFlowAnalysisTest.cpp
)

target_link_libraries(DualJSourceControlFlowTests
  PRIVATE
    DualJSourceFrontend
)

target_compile_features(DualJSourceControlFlowTests
  PRIVATE
    cxx_std_20
)

target_compile_definitions(DualJSourceControlFlowTests
  PRIVATE
    DUALJ_SOURCE_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/DualJ/Source/Fixtures"
)

add_custom_target(check-dualj-source-control-flow
  COMMAND $<TARGET_FILE:DualJSourceControlFlowTests>
  DEPENDS DualJSourceControlFlowTests
  USES_TERMINAL
)

add_dependencies(check-dualj-source-results
  DualJSourceControlFlowTests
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

add_executable(DualJCallableContractFormationTests EXCLUDE_FROM_ALL
  DualJ/Source/CallableContractFormationTest.cpp
)

target_link_libraries(DualJCallableContractFormationTests
  PRIVATE
    DualJSourceFrontend
)

target_compile_features(DualJCallableContractFormationTests PRIVATE cxx_std_20)

target_compile_definitions(DualJCallableContractFormationTests
  PRIVATE
    DUALJ_SOURCE_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/DualJ/Source/Fixtures"
)

add_custom_target(check-dualj-callable-contract-formation
  COMMAND $<TARGET_FILE:DualJCallableContractFormationTests>
  DEPENDS DualJCallableContractFormationTests
  USES_TERMINAL
)

add_executable(DualJSourceProgramReadinessTests EXCLUDE_FROM_ALL
  DualJ/Source/SourceProgramReadinessTest.cpp
)

target_link_libraries(DualJSourceProgramReadinessTests
  PRIVATE
    DualJSourceFrontend
)

target_compile_features(DualJSourceProgramReadinessTests PRIVATE cxx_std_20)

target_compile_definitions(DualJSourceProgramReadinessTests
  PRIVATE
    DUALJ_SOURCE_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/DualJ/Source/Fixtures"
)

add_custom_target(check-dualj-source-program-readiness
  COMMAND $<TARGET_FILE:DualJSourceProgramReadinessTests>
  DEPENDS DualJSourceProgramReadinessTests
  USES_TERMINAL
)

add_executable(DualJSourceProgramTypeContextTests EXCLUDE_FROM_ALL
  DualJ/Source/SourceProgramTypeContextTest.cpp
)

target_link_libraries(DualJSourceProgramTypeContextTests
  PRIVATE
    DualJSourceFrontend
)

target_compile_features(DualJSourceProgramTypeContextTests
  PRIVATE
    cxx_std_20
)

add_custom_target(check-dualj-source-program-type-context
  COMMAND $<TARGET_FILE:DualJSourceProgramTypeContextTests>
  DEPENDS DualJSourceProgramTypeContextTests
  USES_TERMINAL
)

add_executable(DualJPhase3AFieldIdentityProjectionTests EXCLUDE_FROM_ALL
  DualJ/Source/Phase3AFieldIdentityProjectionTest.cpp
)

target_link_libraries(DualJPhase3AFieldIdentityProjectionTests
  PRIVATE
    DualJSourceFrontend
)

target_compile_features(DualJPhase3AFieldIdentityProjectionTests
  PRIVATE
    cxx_std_20
)

add_custom_target(check-dualj-phase3a-field-identity-projection
  COMMAND $<TARGET_FILE:DualJPhase3AFieldIdentityProjectionTests>
  DEPENDS DualJPhase3AFieldIdentityProjectionTests
  USES_TERMINAL
)

add_executable(DualJPhase3BPlaceAuthorityTests EXCLUDE_FROM_ALL
  DualJ/Source/Phase3BPlaceAuthorityTest.cpp
)

target_link_libraries(DualJPhase3BPlaceAuthorityTests
  PRIVATE
    DualJSourceFrontend
)

target_compile_features(DualJPhase3BPlaceAuthorityTests
  PRIVATE
    cxx_std_20
)

add_custom_target(check-dualj-phase3b-place-authority
  COMMAND $<TARGET_FILE:DualJPhase3BPlaceAuthorityTests>
  DEPENDS DualJPhase3BPlaceAuthorityTests
  USES_TERMINAL
)

add_executable(DualJPhase3CFieldReadTests EXCLUDE_FROM_ALL
  DualJ/Source/Phase3CFieldReadTest.cpp
)

target_link_libraries(DualJPhase3CFieldReadTests
  PRIVATE
    DualJSourceFrontend
)

target_compile_features(DualJPhase3CFieldReadTests
  PRIVATE
    cxx_std_20
)

add_custom_target(check-dualj-phase3c-field-read
  COMMAND $<TARGET_FILE:DualJPhase3CFieldReadTests>
  DEPENDS DualJPhase3CFieldReadTests
  USES_TERMINAL
)

add_executable(DualJPhase4AggregateOwnershipTests EXCLUDE_FROM_ALL
  DualJ/Semantics/Phase4AggregateOwnershipTest.cpp
)

target_link_libraries(DualJPhase4AggregateOwnershipTests
  PRIVATE
    DualJSemantics
)

target_compile_features(DualJPhase4AggregateOwnershipTests
  PRIVATE
    cxx_std_20
)

add_custom_target(check-dualj-phase4-aggregate-ownership
  COMMAND $<TARGET_FILE:DualJPhase4AggregateOwnershipTests>
  DEPENDS DualJPhase4AggregateOwnershipTests
  USES_TERMINAL
)

add_executable(DualJPhase4AggregateEvidenceTests EXCLUDE_FROM_ALL
  DualJ/Source/Phase4AggregateEvidenceTest.cpp
)

target_link_libraries(DualJPhase4AggregateEvidenceTests
  PRIVATE
    DualJSourceFrontend
)

target_compile_features(DualJPhase4AggregateEvidenceTests
  PRIVATE
    cxx_std_20
)

add_custom_target(check-dualj-phase4a-aggregate-evidence
  COMMAND $<TARGET_FILE:DualJPhase4AggregateEvidenceTests>
  DEPENDS DualJPhase4AggregateEvidenceTests
  USES_TERMINAL
)
