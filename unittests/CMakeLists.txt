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
  DualJ/Semantics/NumericClassificationAuthorityTest.cpp
  DualJ/Semantics/ExactSqrtClassificationTest.cpp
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

add_executable(DualJStructuredControlAssignmentSummaryTests EXCLUDE_FROM_ALL
  DualJ/Source/StructuredControlAssignmentSummaryTest.cpp
)

target_link_libraries(DualJStructuredControlAssignmentSummaryTests
  PRIVATE
    DualJSourceFrontend
)

target_compile_features(DualJStructuredControlAssignmentSummaryTests
  PRIVATE
    cxx_std_20
)

add_custom_target(check-dualj-structured-control-assignment-summary
  COMMAND $<TARGET_FILE:DualJStructuredControlAssignmentSummaryTests>
  DEPENDS DualJStructuredControlAssignmentSummaryTests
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

add_executable(DualJAggregateWorldValidationWitnessTests EXCLUDE_FROM_ALL
  DualJ/Source/AggregateWorldValidationWitnessTest.cpp
)

target_link_libraries(DualJAggregateWorldValidationWitnessTests
  PRIVATE
    DualJSourceFrontend
)

target_compile_features(DualJAggregateWorldValidationWitnessTests
  PRIVATE
    cxx_std_20
)

add_custom_target(check-dualj-source-results
  COMMAND $<TARGET_FILE:DualJSourceSyntaxTests>
  COMMAND $<TARGET_FILE:DualJLexicalResolutionTests>
  COMMAND $<TARGET_FILE:DualJStructuredControlAssignmentSummaryTests>
  COMMAND $<TARGET_FILE:DualJQuantitySymbolTests>
  COMMAND $<TARGET_FILE:DualJSourceControlFlowTests>
  COMMAND $<TARGET_FILE:DualJSourceResultTests>
  COMMAND ${CMAKE_COMMAND} -E env
    DUALJ_PERF_DETAIL=1
    DUALJ_QV011_MODE=unrecognized-reference
    $<TARGET_FILE:DualJAggregateWorldValidationWitnessTests>
    production reference
  COMMAND ${CMAKE_COMMAND} -E env
    --unset=DUALJ_QV011_MODE
    DUALJ_PERF_DETAIL=1
    $<TARGET_FILE:DualJAggregateWorldValidationWitnessTests>
    production validated
  COMMAND ${CMAKE_COMMAND} -E env
    DUALJ_PERF_DETAIL=1
    DUALJ_QV011_MODE=validated
    $<TARGET_FILE:DualJAggregateWorldValidationWitnessTests>
    production validated
  COMMAND ${CMAKE_COMMAND} -E env
    DUALJ_PERF_DETAIL=1
    DUALJ_QV011_MODE=verify
    $<TARGET_FILE:DualJAggregateWorldValidationWitnessTests>
    production verify
  COMMAND ${CMAKE_COMMAND} -E env
    DUALJ_PERF_DETAIL=1
    DUALJ_QV011_MODE=validated
    DUALJ_QV011_FORCE_UNKNOWN=1
    $<TARGET_FILE:DualJAggregateWorldValidationWitnessTests>
    production unknown
  COMMAND ${CMAKE_COMMAND} -E env
    DUALJ_PERF_DETAIL=1
    DUALJ_QV011_MODE=verify
    DUALJ_QV011_FORCE_UNKNOWN=1
    $<TARGET_FILE:DualJAggregateWorldValidationWitnessTests>
    production verify-unknown
  COMMAND ${CMAKE_COMMAND} -E env
    DUALJ_PERF_DETAIL=1
    DUALJ_QV011_MODE=validated
    DUALJ_QV011_TEST_PERMIT_FAULT=owner
    $<TARGET_FILE:DualJAggregateWorldValidationWitnessTests>
    production unknown
  COMMAND ${CMAKE_COMMAND} -E env
    DUALJ_PERF_DETAIL=1
    DUALJ_QV011_MODE=validated
    DUALJ_QV011_TEST_PERMIT_FAULT=generation
    $<TARGET_FILE:DualJAggregateWorldValidationWitnessTests>
    production unknown
  COMMAND ${CMAKE_COMMAND} -E env
    DUALJ_PERF_DETAIL=1
    DUALJ_QV011_MODE=validated
    DUALJ_QV011_TEST_PERMIT_FAULT=context
    $<TARGET_FILE:DualJAggregateWorldValidationWitnessTests>
    production unknown
  COMMAND ${CMAKE_COMMAND} -E env
    DUALJ_PERF_DETAIL=1
    DUALJ_QV011_MODE=validated
    DUALJ_QV011_TEST_INITIAL_GENERATION=max-1
    $<TARGET_FILE:DualJAggregateWorldValidationWitnessTests>
    exhaustion validated
  COMMAND $<TARGET_FILE:DualJCallableInvocationTests>
  DEPENDS
    DualJSourceSyntaxTests
    DualJLexicalResolutionTests
    DualJStructuredControlAssignmentSummaryTests
    DualJQuantitySymbolTests
    DualJSourceResultTests
    DualJAggregateWorldValidationWitnessTests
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
  COMMAND ${CMAKE_COMMAND} -E env
    --unset=DUALJ_FLOW_VALIDATION
    --unset=DUALJ_FLOW_VALIDATION_FORCE_UNKNOWN
    --unset=DUALJ_PROJECT_MODE
    DUALJ_PERF_DETAIL=1
    DUALJ_FLOW_VALIDATION_EXPECT=default-validated
    DUALJ_PROJECT_MODE_EXPECT=default-fast
    $<TARGET_FILE:DualJSourceControlFlowTests>
  COMMAND ${CMAKE_COMMAND} -E env
    --unset=DUALJ_FLOW_VALIDATION_FORCE_UNKNOWN
    DUALJ_PERF_DETAIL=1
    DUALJ_FLOW_VALIDATION=reference
    DUALJ_FLOW_VALIDATION_EXPECT=reference
    DUALJ_PROJECT_MODE=reference
    DUALJ_PROJECT_MODE_EXPECT=reference
    $<TARGET_FILE:DualJSourceControlFlowTests>
  COMMAND ${CMAKE_COMMAND} -E env
    --unset=DUALJ_FLOW_VALIDATION_FORCE_UNKNOWN
    DUALJ_PERF_DETAIL=1
    DUALJ_FLOW_VALIDATION=unrecognized-fail-safe
    DUALJ_FLOW_VALIDATION_EXPECT=reference
    DUALJ_PROJECT_MODE=unrecognized-fail-safe
    DUALJ_PROJECT_MODE_EXPECT=reference
    $<TARGET_FILE:DualJSourceControlFlowTests>
  COMMAND ${CMAKE_COMMAND} -E env
    --unset=DUALJ_FLOW_VALIDATION_FORCE_UNKNOWN
    DUALJ_PERF_DETAIL=1
    DUALJ_FLOW_VALIDATION=validated
    DUALJ_FLOW_VALIDATION_EXPECT=validated
    DUALJ_PROJECT_MODE=fast
    DUALJ_PROJECT_MODE_EXPECT=fast
    $<TARGET_FILE:DualJSourceControlFlowTests>
  COMMAND ${CMAKE_COMMAND} -E env
    --unset=DUALJ_FLOW_VALIDATION_FORCE_UNKNOWN
    DUALJ_PERF_DETAIL=1
    DUALJ_FLOW_VALIDATION=verify
    DUALJ_FLOW_VALIDATION_EXPECT=verify
    DUALJ_PROJECT_MODE=verify
    DUALJ_PROJECT_MODE_EXPECT=verify
    $<TARGET_FILE:DualJSourceControlFlowTests>
  COMMAND ${CMAKE_COMMAND} -E env
    DUALJ_PERF_DETAIL=1
    DUALJ_FLOW_VALIDATION=validated
    DUALJ_FLOW_VALIDATION_FORCE_UNKNOWN=1
    DUALJ_FLOW_VALIDATION_EXPECT=force-unknown
    DUALJ_PROJECT_MODE=fast
    DUALJ_PROJECT_MODE_EXPECT=fast
    $<TARGET_FILE:DualJSourceControlFlowTests>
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

add_executable(DualJAuthorityWitnessPromotionOracleTests EXCLUDE_FROM_ALL
  DualJ/Source/AuthorityWitnessPromotionOracleTest.cpp
)

target_link_libraries(DualJAuthorityWitnessPromotionOracleTests
  PRIVATE
    DualJSourceFrontend
)

target_compile_features(DualJAuthorityWitnessPromotionOracleTests
  PRIVATE
    cxx_std_20
)

add_custom_target(check-dualj-authority-witness-promotion-oracle
  COMMAND $<TARGET_FILE:DualJAuthorityWitnessPromotionOracleTests>
  DEPENDS DualJAuthorityWitnessPromotionOracleTests
  USES_TERMINAL
)

add_executable(DualJArtifactPromotionTests EXCLUDE_FROM_ALL
  DualJ/Source/ArtifactPromotionTest.cpp
)

target_link_libraries(DualJArtifactPromotionTests
  PRIVATE
    DualJSourceFrontend
)

target_compile_features(DualJArtifactPromotionTests PRIVATE cxx_std_20)

add_custom_target(check-dualj-artifact-promotion
  COMMAND $<TARGET_FILE:DualJArtifactPromotionTests>
  DEPENDS DualJArtifactPromotionTests
  USES_TERMINAL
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
# F7-3I0 differential aggregate-validator oracle harness: frozen test-local
# reference predicates vs production validators on pinned and deterministic
# random worlds. Test infrastructure only; no production algorithm changes.
# ---------------------------------------------------------------------------

add_executable(DualJAggregateValidationEquivalenceTests EXCLUDE_FROM_ALL
  DualJ/Source/AggregateValidationEquivalenceTest.cpp
)

target_link_libraries(DualJAggregateValidationEquivalenceTests
  PRIVATE
    DualJSourceFrontend
)

target_compile_features(DualJAggregateValidationEquivalenceTests
  PRIVATE
    cxx_std_20
)

add_custom_target(check-dualj-aggregate-validation-equivalence
  COMMAND $<TARGET_FILE:DualJAggregateValidationEquivalenceTests>
  DEPENDS DualJAggregateValidationEquivalenceTests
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

add_executable(DualJRuntimeValueRootAccountingTests EXCLUDE_FROM_ALL
  DualJ/Runtime/RuntimeValueRootAccountingTest.cpp
)

target_link_libraries(DualJRuntimeValueRootAccountingTests
  PRIVATE
    DualJReferenceRuntime
)

target_compile_features(DualJRuntimeValueRootAccountingTests
  PRIVATE
    cxx_std_20
)

add_custom_target(check-dualj-runtime-value-root-accounting
  COMMAND $<TARGET_FILE:DualJRuntimeValueRootAccountingTests>
  DEPENDS DualJRuntimeValueRootAccountingTests
  USES_TERMINAL
)

add_custom_target(check-dualj-reference-execution
  COMMAND $<TARGET_FILE:DualJReferenceRuntimeValueTests>
  COMMAND $<TARGET_FILE:DualJReferenceExecutionTests>
  DEPENDS
    DualJReferenceRuntimeValueTests
    DualJReferenceExecutionTests
  USES_TERMINAL
)

# N1.5.1 readiness/capability provenance adversarial audit: same-analysis
# replay of a Ready certificate against capability-different preparations
# must fail closed at the preparation/certificate boundary.
add_executable(DualJReadinessCapabilityProvenanceTests EXCLUDE_FROM_ALL
  DualJ/Runtime/ReadinessCapabilityProvenanceTest.cpp
)

target_link_libraries(DualJReadinessCapabilityProvenanceTests
  PRIVATE
    DualJReferenceRuntime
)

target_compile_features(DualJReadinessCapabilityProvenanceTests
  PRIVATE
    cxx_std_20
)

add_custom_target(check-dualj-readiness-capability-provenance
  COMMAND $<TARGET_FILE:DualJReadinessCapabilityProvenanceTests>
  DEPENDS
    DualJReadinessCapabilityProvenanceTests
  USES_TERMINAL
)

# N1.5.1 third pass: semantic-premise (provenance) integrity — copied
# analyses must not be premise-mutable under one provenance token.
add_executable(DualJReadinessPremiseIntegrityTests EXCLUDE_FROM_ALL
  DualJ/Runtime/ReadinessPremiseIntegrityTest.cpp
)

target_link_libraries(DualJReadinessPremiseIntegrityTests
  PRIVATE
    DualJReferenceRuntime
)

target_compile_features(DualJReadinessPremiseIntegrityTests
  PRIVATE
    cxx_std_20
)

add_custom_target(check-dualj-readiness-premise-integrity
  COMMAND $<TARGET_FILE:DualJReadinessPremiseIntegrityTests>
  DEPENDS
    DualJReadinessPremiseIntegrityTests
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

add_executable(DualJNumericClassificationForkV0Tests EXCLUDE_FROM_ALL
  DualJ/Source/NumericClassificationForkV0Test.cpp
)

target_link_libraries(DualJNumericClassificationForkV0Tests
  PRIVATE
    DualJReferenceRuntime
)

target_compile_features(DualJNumericClassificationForkV0Tests PRIVATE cxx_std_20)

add_custom_target(check-dualj-numeric-classification-fork-v0
  COMMAND $<TARGET_FILE:DualJNumericClassificationForkV0Tests>
  DEPENDS DualJNumericClassificationForkV0Tests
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

# N2 Gate C: interpolated String `$"..."` lexer/parser certificates.
# Backend independent: syntax is the same OFF and ON.
add_executable(DualJInterpolatedStringSyntaxTests EXCLUDE_FROM_ALL
  DualJ/Source/InterpolatedStringSyntaxTest.cpp
)

target_link_libraries(DualJInterpolatedStringSyntaxTests
  PRIVATE
    DualJSourceFrontend
)

target_compile_features(DualJInterpolatedStringSyntaxTests
  PRIVATE
    cxx_std_20
)

add_custom_target(check-dualj-interpolated-string-syntax
  COMMAND $<TARGET_FILE:DualJInterpolatedStringSyntaxTests>
  DEPENDS DualJInterpolatedStringSyntaxTests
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

# N2 Gate A: Unified Presentation Authority. Built in BOTH backend
# configurations: scalar/String/fail-closed behavior is backend
# independent; the exact-value section is compile-time guarded.
add_executable(DualJReferencePresentationTests EXCLUDE_FROM_ALL
  DualJ/Runtime/ReferencePresentationTest.cpp
)

target_link_libraries(DualJReferencePresentationTests
  PRIVATE
    DualJReferenceRuntime
)

target_compile_features(DualJReferencePresentationTests PRIVATE cxx_std_20)

add_custom_target(check-dualj-reference-presentation
  COMMAND $<TARGET_FILE:DualJReferencePresentationTests>
  DEPENDS DualJReferencePresentationTests
  USES_TERMINAL
)

# N1.2 optional exact-algebraic backend tests: registered only when the
# backend is enabled (default OFF). The ordinary DualJ test suite never
# depends on GMP/MPFR/FLINT.
if(DUALJ_EXACT_ALGEBRAIC_BACKEND)
  add_executable(DualJExactAlgebraicBackendTests EXCLUDE_FROM_ALL
    DualJ/Runtime/ExactAlgebraicBackendTest.cpp
  )

  target_link_libraries(DualJExactAlgebraicBackendTests
    PRIVATE
      DualJExactAlgebraicBackend
  )

  target_compile_features(DualJExactAlgebraicBackendTests
    PRIVATE
      cxx_std_20
  )

  add_custom_target(check-dualj-exact-algebraic-backend
    COMMAND $<TARGET_FILE:DualJExactAlgebraicBackendTests>
    DEPENDS DualJExactAlgebraicBackendTests
    USES_TERMINAL
  )
endif()

# N2 Gate C: interpolated String execution through the ONE Presentation
# Authority. Built in BOTH backend configurations.
add_executable(DualJInterpolationExecutionTests EXCLUDE_FROM_ALL
  DualJ/Runtime/InterpolationExecutionTest.cpp
)

target_link_libraries(DualJInterpolationExecutionTests
  PRIVATE
    DualJReferenceRuntime
)

target_compile_features(DualJInterpolationExecutionTests PRIVATE cxx_std_20)

add_custom_target(check-dualj-interpolation-execution
  COMMAND $<TARGET_FILE:DualJInterpolationExecutionTests>
  DEPENDS DualJInterpolationExecutionTests
  USES_TERMINAL
)

# N2 Gate B: print/println execution through the ONE Presentation
# Authority. Built in BOTH backend configurations: the byte laws are
# backend independent; the exact-value section is compile-time guarded.
add_executable(DualJPrintExecutionTests EXCLUDE_FROM_ALL
  DualJ/Runtime/PrintExecutionTest.cpp
)

target_link_libraries(DualJPrintExecutionTests
  PRIVATE
    DualJReferenceRuntime
)

target_compile_features(DualJPrintExecutionTests PRIVATE cxx_std_20)

add_custom_target(check-dualj-print-execution
  COMMAND $<TARGET_FILE:DualJPrintExecutionTests>
  DEPENDS DualJPrintExecutionTests
  USES_TERMINAL
)

# Approximation Gate: bit-level conversion certificates (backend ON only;
# the Int64 integer path is backend-free but tested alongside).
if(DUALJ_EXACT_ALGEBRAIC_BACKEND)
  add_executable(DualJApproximationBitsTests EXCLUDE_FROM_ALL
    DualJ/Runtime/ApproximationBitsTest.cpp
  )

  target_link_libraries(DualJApproximationBitsTests
    PRIVATE
      DualJExactAlgebraicBackend
  )

  # The MPFR oracle cross-check reads backend headers directly (test-only).
  target_include_directories(DualJApproximationBitsTests
    PRIVATE
      ${DUALJ_FLINT_INCLUDE_DIR}
      ${DUALJ_GMP_INCLUDE_DIR}
      ${DUALJ_MPFR_INCLUDE_DIR}
  )

  target_compile_features(DualJApproximationBitsTests PRIVATE cxx_std_20)

  add_custom_target(check-dualj-approximation-bits
    COMMAND $<TARGET_FILE:DualJApproximationBitsTests>
    DEPENDS DualJApproximationBitsTests
    USES_TERMINAL
  )
endif()

# Approximation Gate: source-level approx.* execution. Built in BOTH
# backend configurations (Int64 approximation is backend-free; the
# exact-value section is compile-time guarded).
add_executable(DualJApproximationExecutionTests EXCLUDE_FROM_ALL
  DualJ/Runtime/ApproximationExecutionTest.cpp
)

target_link_libraries(DualJApproximationExecutionTests
  PRIVATE
    DualJReferenceRuntime
)

target_compile_features(DualJApproximationExecutionTests PRIVATE cxx_std_20)

add_custom_target(check-dualj-approximation-execution
  COMMAND $<TARGET_FILE:DualJApproximationExecutionTests>
  DEPENDS DualJApproximationExecutionTests
  USES_TERMINAL
)

# N2 Gate A substrate: exact presentation tests — only with the backend.
if(DUALJ_EXACT_ALGEBRAIC_BACKEND)
  add_executable(DualJExactPresentationTests EXCLUDE_FROM_ALL
    DualJ/Runtime/ExactPresentationTest.cpp
  )

  target_link_libraries(DualJExactPresentationTests
    PRIVATE
      DualJExactAlgebraicBackend
  )

  target_compile_features(DualJExactPresentationTests
    PRIVATE
      cxx_std_20
  )

  add_custom_target(check-dualj-exact-presentation
    COMMAND $<TARGET_FILE:DualJExactPresentationTests>
    DEPENDS DualJExactPresentationTests
    USES_TERMINAL
  )
endif()

# N1.3 exact value runtime integration tests: only with the backend.
if(DUALJ_EXACT_ALGEBRAIC_BACKEND)
  add_executable(DualJExactValueRuntimeIntegrationTests EXCLUDE_FROM_ALL
    DualJ/Runtime/ExactValueRuntimeIntegrationTest.cpp
  )

  target_link_libraries(DualJExactValueRuntimeIntegrationTests
    PRIVATE
      DualJExactAlgebraicBackend
  )

  target_compile_features(DualJExactValueRuntimeIntegrationTests
    PRIVATE
      cxx_std_20
  )

  add_custom_target(check-dualj-exact-value-runtime
    COMMAND $<TARGET_FILE:DualJExactValueRuntimeIntegrationTests>
    DEPENDS DualJExactValueRuntimeIntegrationTests
    USES_TERMINAL
  )
endif()

add_executable(DualJExactSqrtSourceTests EXCLUDE_FROM_ALL
  DualJ/Source/ExactSqrtSourceTest.cpp
)

target_link_libraries(DualJExactSqrtSourceTests
  PRIVATE
    DualJReferenceRuntime
)

target_compile_features(DualJExactSqrtSourceTests PRIVATE cxx_std_20)

add_custom_target(check-dualj-exact-sqrt-source
  COMMAND $<TARGET_FILE:DualJExactSqrtSourceTests>
  DEPENDS DualJExactSqrtSourceTests
  USES_TERMINAL
)

# N1.4/N1.5 exact execution integration tests: only with the backend.
if(DUALJ_EXACT_ALGEBRAIC_BACKEND)
  add_executable(DualJExactExecutionTests EXCLUDE_FROM_ALL
    DualJ/Runtime/ExactExecutionTest.cpp
  )

  target_link_libraries(DualJExactExecutionTests
    PRIVATE
      DualJExactAlgebraicBackend
  )

  target_compile_features(DualJExactExecutionTests
    PRIVATE
      cxx_std_20
  )

  add_custom_target(check-dualj-exact-execution
    COMMAND $<TARGET_FILE:DualJExactExecutionTests>
    DEPENDS DualJExactExecutionTests
    USES_TERMINAL
  )
endif()

# Gate D (D2+): persistent exact-classification binding U/Q/I execution
# tests: only with the backend (backend OFF keeps the same programs
# Valid + NotExecutable; that boundary is lit-covered).
if(DUALJ_EXACT_ALGEBRAIC_BACKEND)
  add_executable(DualJExactClassDomainExecutionTests EXCLUDE_FROM_ALL
    DualJ/Runtime/ExactClassDomainExecutionTest.cpp
  )

  target_link_libraries(DualJExactClassDomainExecutionTests
    PRIVATE
      DualJExactAlgebraicBackend
  )

  target_compile_features(DualJExactClassDomainExecutionTests
    PRIVATE
      cxx_std_20
  )

  add_custom_target(check-dualj-exact-class-domain-execution
    COMMAND $<TARGET_FILE:DualJExactClassDomainExecutionTests>
    DEPENDS DualJExactClassDomainExecutionTests
    USES_TERMINAL
  )
endif()

# Gate G1+: typestate observation is backend-independent source semantics.
# Backend-ON additionally executes the exact payload states; backend-OFF
# certifies the unchanged fail-closed readiness boundary.
add_executable(DualJTypeObservationExecutionTests EXCLUDE_FROM_ALL
  DualJ/Runtime/TypeObservationExecutionTest.cpp
)

target_link_libraries(DualJTypeObservationExecutionTests
  PRIVATE
    DualJReferenceRuntime
)

target_compile_features(DualJTypeObservationExecutionTests PRIVATE cxx_std_20)

add_custom_target(check-dualj-type-observation
  COMMAND $<TARGET_FILE:DualJTypeObservationExecutionTests>
  DEPENDS DualJTypeObservationExecutionTests
  USES_TERMINAL
)
