add_library(DualJToolDriver STATIC
  LoadedSourceFile.cpp
  DualJToolDriver.cpp
  AdaptiveExecutionTimeFormat.cpp
  DualJToolLogger.cpp
)

target_include_directories(DualJToolDriver
  PUBLIC
    ${PROJECT_SOURCE_DIR}/include
)

target_compile_features(DualJToolDriver
  PUBLIC
    cxx_std_20
)

target_link_libraries(DualJToolDriver
  PUBLIC
    DualJReferenceRuntime
)
