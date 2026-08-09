add_executable(DualJSemanticsTests EXCLUDE_FROM_ALL
  DualJ/Semantics/SemanticTypesTest.cpp
  DualJ/Semantics/DataflowStateTest.cpp
)

target_link_libraries(DualJSemanticsTests
  PRIVATE
    DualJSemantics
)

target_compile_features(DualJSemanticsTests
  PRIVATE
    cxx_std_20
)

add_custom_target(check-dualj-semantics
  COMMAND $<TARGET_FILE:DualJSemanticsTests>
  DEPENDS DualJSemanticsTests
  USES_TERMINAL
)
