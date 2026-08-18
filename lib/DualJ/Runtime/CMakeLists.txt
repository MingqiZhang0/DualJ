add_library(DualJReferenceRuntime STATIC
  ReferenceRuntimeValue.cpp
  ReferenceExecutionContext.cpp
  ReferenceProgramPreparation.cpp
  ReferenceExecutor.cpp
)

target_include_directories(DualJReferenceRuntime
  PUBLIC
    ${PROJECT_SOURCE_DIR}/include
)

target_compile_features(DualJReferenceRuntime
  PUBLIC
    cxx_std_20
)

target_link_libraries(DualJReferenceRuntime
  PUBLIC
    DualJSourceFrontend
)
