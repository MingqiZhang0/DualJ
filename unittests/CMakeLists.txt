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

add_executable(DualJPhase5AConstructionActivationTests EXCLUDE_FROM_ALL
  DualJ/Semantics/Phase5AConstructionActivationTest.cpp
)

target_link_libraries(DualJPhase5AConstructionActivationTests
  PRIVATE
    DualJSemantics
)

target_compile_features(DualJPhase5AConstructionActivationTests
  PRIVATE
    cxx_std_20
)

add_custom_target(check-dualj-phase5a-construction-activation
  COMMAND $<TARGET_FILE:DualJPhase5AConstructionActivationTests>
  DEPENDS DualJPhase5AConstructionActivationTests
  USES_TERMINAL
)

add_executable(DualJPhase5AConstructionAuthorityTests EXCLUDE_FROM_ALL
  DualJ/Source/Phase5AConstructionAuthorityTest.cpp
)

target_link_libraries(DualJPhase5AConstructionAuthorityTests
  PRIVATE
    DualJSourceFrontend
)

target_compile_features(DualJPhase5AConstructionAuthorityTests
  PRIVATE
    cxx_std_20
)

add_custom_target(check-dualj-phase5a-construction-authority
  COMMAND $<TARGET_FILE:DualJPhase5AConstructionAuthorityTests>
  DEPENDS DualJPhase5AConstructionAuthorityTests
  USES_TERMINAL
)

add_executable(DualJPhase5B1NominalConstructionFrontendTests EXCLUDE_FROM_ALL
  DualJ/Source/Phase5B1NominalConstructionFrontendTest.cpp
)

target_link_libraries(DualJPhase5B1NominalConstructionFrontendTests
  PRIVATE
    DualJSourceFrontend
)

target_compile_features(DualJPhase5B1NominalConstructionFrontendTests
  PRIVATE
    cxx_std_20
)

add_custom_target(check-dualj-phase5b1-nominal-construction-frontend
  COMMAND $<TARGET_FILE:DualJPhase5B1NominalConstructionFrontendTests>
  DEPENDS DualJPhase5B1NominalConstructionFrontendTests
  USES_TERMINAL
)

add_executable(DualJPhase5B1AZeroClauseAuthorityTests EXCLUDE_FROM_ALL
  DualJ/Source/Phase5B1AZeroClauseAuthorityTest.cpp
)

target_link_libraries(DualJPhase5B1AZeroClauseAuthorityTests
  PRIVATE
    DualJSourceFrontend
)

target_compile_features(DualJPhase5B1AZeroClauseAuthorityTests
  PRIVATE
    cxx_std_20
)

add_custom_target(check-dualj-phase5b1a-zero-clause-authority
  COMMAND $<TARGET_FILE:DualJPhase5B1AZeroClauseAuthorityTests>
  DEPENDS DualJPhase5B1AZeroClauseAuthorityTests
  USES_TERMINAL
)

add_executable(DualJPhase5B2RealSourceConstructionTests EXCLUDE_FROM_ALL
  DualJ/Source/Phase5B2RealSourceConstructionTest.cpp
)

target_link_libraries(DualJPhase5B2RealSourceConstructionTests
  PRIVATE
    DualJSourceFrontend
)

target_compile_features(DualJPhase5B2RealSourceConstructionTests
  PRIVATE
    cxx_std_20
)

add_custom_target(check-dualj-phase5b2-real-source-construction
  COMMAND $<TARGET_FILE:DualJPhase5B2RealSourceConstructionTests>
  DEPENDS DualJPhase5B2RealSourceConstructionTests
  USES_TERMINAL
)

add_executable(DualJPhase5B2PublicationTests EXCLUDE_FROM_ALL
  DualJ/Source/Phase5B2PublicationTest.cpp
)

target_link_libraries(DualJPhase5B2PublicationTests
  PRIVATE
    DualJSourceFrontend
)

target_compile_features(DualJPhase5B2PublicationTests
  PRIVATE
    cxx_std_20
)

add_custom_target(check-dualj-phase5b2-publication
  COMMAND $<TARGET_FILE:DualJPhase5B2PublicationTests>
  DEPENDS DualJPhase5B2PublicationTests
  USES_TERMINAL
)

add_executable(DualJStructV0ClosureS1Tests EXCLUDE_FROM_ALL
  DualJ/Source/StructV0ClosureS1Test.cpp
)

target_link_libraries(DualJStructV0ClosureS1Tests
  PRIVATE
    DualJSourceFrontend
)

target_compile_features(DualJStructV0ClosureS1Tests
  PRIVATE
    cxx_std_20
)

add_custom_target(check-dualj-struct-v0-s1
  COMMAND $<TARGET_FILE:DualJStructV0ClosureS1Tests>
  DEPENDS DualJStructV0ClosureS1Tests
  USES_TERMINAL
)

add_executable(DualJStructV0ClosureS2Tests EXCLUDE_FROM_ALL
  DualJ/Source/StructV0ClosureS2Test.cpp
)

target_link_libraries(DualJStructV0ClosureS2Tests
  PRIVATE
    DualJSourceFrontend
)

target_compile_features(DualJStructV0ClosureS2Tests
  PRIVATE
    cxx_std_20
)

add_custom_target(check-dualj-struct-v0-s2
  COMMAND $<TARGET_FILE:DualJStructV0ClosureS2Tests>
  DEPENDS DualJStructV0ClosureS2Tests
  USES_TERMINAL
)

add_executable(DualJStructV0ClosureS3Tests EXCLUDE_FROM_ALL
  DualJ/Source/StructV0ClosureS3Test.cpp
)

target_link_libraries(DualJStructV0ClosureS3Tests
  PRIVATE
    DualJSourceFrontend
)

target_compile_features(DualJStructV0ClosureS3Tests
  PRIVATE
    cxx_std_20
)

add_custom_target(check-dualj-struct-v0-s3
  COMMAND $<TARGET_FILE:DualJStructV0ClosureS3Tests>
  DEPENDS DualJStructV0ClosureS3Tests
  USES_TERMINAL
)

add_executable(DualJStructV0ClosureS4Tests EXCLUDE_FROM_ALL
  DualJ/Source/StructV0ClosureS4Test.cpp
)

target_link_libraries(DualJStructV0ClosureS4Tests
  PRIVATE
    DualJSourceFrontend
)

target_compile_features(DualJStructV0ClosureS4Tests
  PRIVATE
    cxx_std_20
)

add_custom_target(check-dualj-struct-v0-s4
  COMMAND $<TARGET_FILE:DualJStructV0ClosureS4Tests>
  DEPENDS DualJStructV0ClosureS4Tests
  USES_TERMINAL
)

add_executable(DualJArgumentFreshnessTests EXCLUDE_FROM_ALL
  DualJ/Source/ArgumentFreshnessTest.cpp
)

target_link_libraries(DualJArgumentFreshnessTests
  PRIVATE
    DualJSourceFrontend
)

target_compile_features(DualJArgumentFreshnessTests
  PRIVATE
    cxx_std_20
)

add_custom_target(check-dualj-argument-freshness
  COMMAND $<TARGET_FILE:DualJArgumentFreshnessTests>
  DEPENDS DualJArgumentFreshnessTests
  USES_TERMINAL
)

add_executable(DualJParamBoundarySurfaceTests EXCLUDE_FROM_ALL
  DualJ/Source/ParamBoundarySurfaceTest.cpp
)

target_link_libraries(DualJParamBoundarySurfaceTests
  PRIVATE
    DualJSourceFrontend
)

target_compile_features(DualJParamBoundarySurfaceTests
  PRIVATE
    cxx_std_20
)

add_custom_target(check-dualj-param-surface
  COMMAND $<TARGET_FILE:DualJParamBoundarySurfaceTests>
  DEPENDS DualJParamBoundarySurfaceTests
  USES_TERMINAL
)

add_executable(DualJStructV0ClosureS5Tests EXCLUDE_FROM_ALL
  DualJ/Source/StructV0ClosureS5Test.cpp
)

target_link_libraries(DualJStructV0ClosureS5Tests
  PRIVATE
    DualJSourceFrontend
)

target_compile_features(DualJStructV0ClosureS5Tests
  PRIVATE
    cxx_std_20
)

add_custom_target(check-dualj-struct-v0-s5
  COMMAND $<TARGET_FILE:DualJStructV0ClosureS5Tests>
  DEPENDS DualJStructV0ClosureS5Tests
  USES_TERMINAL
)

# ---------------------------------------------------------------------------
# TYPE-FIRST 0.0.1 mutation sugar semantic certificates
# ---------------------------------------------------------------------------

add_executable(DualJMutationSugarSemanticsTests EXCLUDE_FROM_ALL
  DualJ/Source/MutationSugarSemanticsTest.cpp
)

target_link_libraries(DualJMutationSugarSemanticsTests
  PRIVATE
    DualJReferenceRuntime
)

target_compile_features(DualJMutationSugarSemanticsTests
  PRIVATE
    cxx_std_20
)

add_custom_target(check-dualj-mutation-sugar
  COMMAND $<TARGET_FILE:DualJMutationSugarSemanticsTests>
  DEPENDS DualJMutationSugarSemanticsTests
  USES_TERMINAL
)

# ---------------------------------------------------------------------------
# Step 240 reference execution core
# ---------------------------------------------------------------------------

add_executable(DualJReferenceRuntimeValueTests EXCLUDE_FROM_ALL
  DualJ/Runtime/ReferenceRuntimeValueTest.cpp
)

target_link_libraries(DualJReferenceRuntimeValueTests
  PRIVATE
    DualJReferenceRuntime
)

target_compile_features(DualJReferenceRuntimeValueTests
  PRIVATE
    cxx_std_20
)

add_executable(DualJReferenceExecutionTests EXCLUDE_FROM_ALL
  DualJ/Runtime/ReferenceExecutionTest.cpp
)

target_link_libraries(DualJReferenceExecutionTests
  PRIVATE
    DualJReferenceRuntime
)

target_compile_features(DualJReferenceExecutionTests
  PRIVATE
    cxx_std_20
)

add_custom_target(check-dualj-reference-execution
  COMMAND $<TARGET_FILE:DualJReferenceRuntimeValueTests>
  COMMAND $<TARGET_FILE:DualJReferenceExecutionTests>
  DEPENDS
    DualJReferenceRuntimeValueTests
    DualJReferenceExecutionTests
  USES_TERMINAL
)

add_executable(DualJResultAlternativesV0Tests EXCLUDE_FROM_ALL
  DualJ/Runtime/ResultAlternativesV0Test.cpp
)

target_link_libraries(DualJResultAlternativesV0Tests
  PRIVATE
    DualJReferenceRuntime
)

target_compile_features(DualJResultAlternativesV0Tests PRIVATE cxx_std_20)

add_custom_target(check-dualj-result-alternatives-v0
  COMMAND $<TARGET_FILE:DualJResultAlternativesV0Tests>
  DEPENDS DualJResultAlternativesV0Tests
  USES_TERMINAL
)

add_executable(DualJAdaptiveExecutionTimeFormatTests EXCLUDE_FROM_ALL
  DualJ/Tool/AdaptiveExecutionTimeFormatTest.cpp
)

target_link_libraries(DualJAdaptiveExecutionTimeFormatTests
  PRIVATE
    DualJToolDriver
)

target_compile_features(DualJAdaptiveExecutionTimeFormatTests
  PRIVATE
    cxx_std_20
)

add_custom_target(check-dualj-execution-time-format
  COMMAND $<TARGET_FILE:DualJAdaptiveExecutionTimeFormatTests>
  DEPENDS DualJAdaptiveExecutionTimeFormatTests
  USES_TERMINAL
)

add_executable(DualJToolLoggerTests EXCLUDE_FROM_ALL
  DualJ/Tool/DualJToolLoggerTest.cpp
)

target_link_libraries(DualJToolLoggerTests
  PRIVATE
    DualJToolDriver
)

target_compile_features(DualJToolLoggerTests
  PRIVATE
    cxx_std_20
)

add_custom_target(check-dualj-tool-logger
  COMMAND $<TARGET_FILE:DualJToolLoggerTests>
  DEPENDS DualJToolLoggerTests
  USES_TERMINAL
)

add_executable(DualJWhileInitializerExecutionTests EXCLUDE_FROM_ALL
  DualJ/Runtime/WhileInitializerExecutionTest.cpp
)

target_link_libraries(DualJWhileInitializerExecutionTests
  PRIVATE
    DualJReferenceRuntime
)

target_compile_features(DualJWhileInitializerExecutionTests
  PRIVATE
    cxx_std_20
)

add_custom_target(check-dualj-while-initializer-execution
  COMMAND $<TARGET_FILE:DualJWhileInitializerExecutionTests>
  DEPENDS DualJWhileInitializerExecutionTests
  USES_TERMINAL
)

add_executable(DualJLoopLocalLifetimeExecutionTests EXCLUDE_FROM_ALL
  DualJ/Runtime/LoopLocalLifetimeExecutionTest.cpp
)

target_link_libraries(DualJLoopLocalLifetimeExecutionTests
  PRIVATE
    DualJReferenceRuntime
)

target_compile_features(DualJLoopLocalLifetimeExecutionTests
  PRIVATE
    cxx_std_20
)

add_custom_target(check-dualj-loop-local-lifetime-execution
  COMMAND $<TARGET_FILE:DualJLoopLocalLifetimeExecutionTests>
  DEPENDS DualJLoopLocalLifetimeExecutionTests
  USES_TERMINAL
)

add_executable(DualJOccupiedSlotGuardTests EXCLUDE_FROM_ALL
  DualJ/Runtime/OccupiedSlotGuardTest.cpp
)

target_link_libraries(DualJOccupiedSlotGuardTests
  PRIVATE
    DualJReferenceRuntime
)

target_compile_features(DualJOccupiedSlotGuardTests
  PRIVATE
    cxx_std_20
)

add_custom_target(check-dualj-occupied-slot-guard
  COMMAND $<TARGET_FILE:DualJOccupiedSlotGuardTests>
  DEPENDS DualJOccupiedSlotGuardTests
  USES_TERMINAL
)

add_executable(DualJStringLiteralSyntaxTests EXCLUDE_FROM_ALL
  DualJ/Source/StringLiteralSyntaxTest.cpp
)

target_link_libraries(DualJStringLiteralSyntaxTests
  PRIVATE
    DualJSourceFrontend
)

target_compile_features(DualJStringLiteralSyntaxTests
  PRIVATE
    cxx_std_20
)

add_custom_target(check-dualj-string-literal-syntax
  COMMAND $<TARGET_FILE:DualJStringLiteralSyntaxTests>
  DEPENDS DualJStringLiteralSyntaxTests
  USES_TERMINAL
)

add_executable(DualJStringExecutionTests EXCLUDE_FROM_ALL
  DualJ/Runtime/StringExecutionTest.cpp
)

target_link_libraries(DualJStringExecutionTests
  PRIVATE
    DualJReferenceRuntime
)

target_compile_features(DualJStringExecutionTests
  PRIVATE
    cxx_std_20
)

add_custom_target(check-dualj-string-execution
  COMMAND $<TARGET_FILE:DualJStringExecutionTests>
  DEPENDS DualJStringExecutionTests
  USES_TERMINAL
)

add_executable(DualJStringStorageLifetimeTests EXCLUDE_FROM_ALL
  DualJ/Runtime/StringStorageLifetimeTest.cpp
)

target_link_libraries(DualJStringStorageLifetimeTests
  PRIVATE
    DualJReferenceRuntime
)

target_compile_features(DualJStringStorageLifetimeTests
  PRIVATE
    cxx_std_20
)

add_custom_target(check-dualj-string-storage-lifetime
  COMMAND $<TARGET_FILE:DualJStringStorageLifetimeTests>
  DEPENDS DualJStringStorageLifetimeTests
  USES_TERMINAL
)
