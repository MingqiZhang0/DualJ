cmake_minimum_required(VERSION 3.20.0)
project(standalone-dialect LANGUAGES CXX C)

set(CMAKE_BUILD_WITH_INSTALL_NAME_DIR ON)

set(CMAKE_CXX_STANDARD 20 CACHE STRING "C++ standard to conform to")

# N1.2: optional FLINT-backed exact-algebraic Reference Engine backend.
# OFF by default: the ordinary DualJ build keeps LLVM/MLIR as its only
# external dependency. When ON, GMP/MPFR/FLINT are located through the
# usual CMake search paths (hint: -DCMAKE_PREFIX_PATH=<prefix>). The
# backend is a Runtime-only dependency boundary: Source/Semantics never
# see it, and availability may only affect Executable/Ready, never the
# meaning of Valid source.
option(DUALJ_EXACT_ALGEBRAIC_BACKEND
       "Enable the optional FLINT-backed exact-algebraic runtime backend"
       OFF)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  set(EXTERNAL_PROJECT_BUILD FALSE)
  find_package(MLIR REQUIRED CONFIG)

  # Define the default argument to use by `lit` when testing.
  set(LLVM_LIT_ARGS "-sv" CACHE STRING "Default options for lit")

  message(STATUS "Using MLIRConfig.cmake in: ${MLIR_DIR}")
  message(STATUS "Using LLVMConfig.cmake in: ${LLVM_DIR}")

  set(LLVM_RUNTIME_OUTPUT_INTDIR ${CMAKE_BINARY_DIR}/bin)
  set(LLVM_LIBRARY_OUTPUT_INTDIR ${CMAKE_BINARY_DIR}/lib)
  set(MLIR_BINARY_DIR ${CMAKE_BINARY_DIR})

  list(APPEND CMAKE_MODULE_PATH "${MLIR_CMAKE_DIR}")
  list(APPEND CMAKE_MODULE_PATH "${LLVM_CMAKE_DIR}")

  include(TableGen)
  include(AddLLVM)
  include(AddMLIR)
  include(HandleLLVMOptions)
else()
  set(EXTERNAL_PROJECT_BUILD TRUE)
  # Build via external projects mechanism
  set(LLVM_RUNTIME_OUTPUT_INTDIR ${CMAKE_BINARY_DIR}/bin)
  set(LLVM_LIBRARY_OUTPUT_INTDIR ${CMAKE_BINARY_DIR}/tools/Standalone/lib)

  set(MLIR_BINARY_DIR ${CMAKE_BINARY_DIR})
  set(MLIR_MAIN_SRC_DIR ${LLVM_MAIN_SRC_DIR}/../mlir)
  set(MLIR_INCLUDE_DIR ${MLIR_MAIN_SRC_DIR}/include)
  set(MLIR_GENERATED_INCLUDE_DIR ${LLVM_BINARY_DIR}/tools/mlir/include)
  set(MLIR_INCLUDE_DIRS "${MLIR_INCLUDE_DIR};${MLIR_GENERATED_INCLUDE_DIR}")

  list(APPEND CMAKE_MODULE_PATH "${MLIR_MAIN_SRC_DIR}/cmake/modules")
  list(APPEND CMAKE_MODULE_PATH "${LLVM_MAIN_SRC_DIR}/cmake/modules")
endif()

if(MLIR_ENABLE_BINDINGS_PYTHON)
  include(MLIRDetectPythonEnv)
  mlir_configure_python_dev_packages()
endif()

set(STANDALONE_SOURCE_DIR ${PROJECT_SOURCE_DIR})
set(STANDALONE_BINARY_DIR ${PROJECT_BINARY_DIR})
include_directories(${LLVM_INCLUDE_DIRS})
include_directories(${MLIR_INCLUDE_DIRS})
include_directories(${STANDALONE_SOURCE_DIR}/include)
include_directories(${STANDALONE_BINARY_DIR}/include)
link_directories(${LLVM_BUILD_LIBRARY_DIR})
add_definitions(${LLVM_DEFINITIONS})

# N1.2/N1.4: gates backend-only execution paths (support gate, prepared
# exact expressions, executor exact paths) and backend-aware tests. This
# is a compile definition only — Source/Semantics link no backend code.
# It MUST come after find_package(MLIR): HandleLLVMOptions rebuilds
# LLVM_DEFINITIONS from the top-level COMPILE_DEFINITIONS property, so a
# definition added earlier would be re-emitted in malformed form.
if(DUALJ_EXACT_ALGEBRAIC_BACKEND)
  add_compile_definitions(DUALJ_EXACT_ALGEBRAIC_BACKEND=1)
endif()

add_subdirectory(include)
add_subdirectory(lib)
if(MLIR_ENABLE_BINDINGS_PYTHON)
  message(STATUS "Enabling Python API")
  include(MLIRDetectPythonEnv)
  mlir_configure_python_dev_packages()
  # Note: for EXTERNAL_PROJECT_BUILD this must be set from the command line.
  if(NOT MLIR_PYTHON_PACKAGE_PREFIX)
    set(MLIR_PYTHON_PACKAGE_PREFIX "mlir_standalone" CACHE STRING "" FORCE)
  endif()
  if(NOT MLIR_BINDINGS_PYTHON_NB_DOMAIN)
    set(MLIR_BINDINGS_PYTHON_NB_DOMAIN "mlir_standalone" CACHE STRING "" FORCE)
  endif()
  if(NOT MLIR_BINDINGS_PYTHON_INSTALL_PREFIX)
    set(MLIR_BINDINGS_PYTHON_INSTALL_PREFIX "python_packages/standalone/${MLIR_PYTHON_PACKAGE_PREFIX}" CACHE STRING "" FORCE)
  endif()
  add_subdirectory(python)
endif()
if(MLIR_INCLUDE_TESTS)
  # TD-07 closure: robust llvm-lit discovery. An installed LLVM/MLIR
  # toolchain is not required to ship llvm-lit; without discovery, every
  # lit run depended on a hand-known host-specific source-tree path. The
  # search order is: (1) an explicitly provided LLVM_EXTERNAL_LIT that
  # exists, (2) an installed llvm-lit next to the toolchain binaries,
  # (3) a compatible LLVM source-tree lit derived from the toolchain
  # layout (the sibling src/ tree of the install prefix), (4) PATH. When
  # nothing is found, AddLLVM's default applies and the message below says
  # exactly how to point the build at a runner.
  if(LLVM_EXTERNAL_LIT AND NOT EXISTS "${LLVM_EXTERNAL_LIT}")
    message(STATUS
      "DualJ tests: LLVM_EXTERNAL_LIT='${LLVM_EXTERNAL_LIT}' does not "
      "exist; attempting automatic discovery")
  endif()
  if(NOT LLVM_EXTERNAL_LIT OR NOT EXISTS "${LLVM_EXTERNAL_LIT}")
    set(_dualj_lit_candidates)
    if(LLVM_TOOLS_BINARY_DIR)
      list(APPEND _dualj_lit_candidates
           "${LLVM_TOOLS_BINARY_DIR}/llvm-lit"
           "${LLVM_TOOLS_BINARY_DIR}/llvm-lit.py")
    endif()
    if(LLVM_INSTALL_PREFIX)
      list(APPEND _dualj_lit_candidates
           "${LLVM_INSTALL_PREFIX}/../src/llvm/utils/lit/lit.py")
    endif()
    set(_dualj_lit_resolved "")
    foreach(_dualj_lit_candidate IN LISTS _dualj_lit_candidates)
      if(NOT _dualj_lit_resolved AND EXISTS "${_dualj_lit_candidate}")
        get_filename_component(_dualj_lit_resolved "${_dualj_lit_candidate}"
                               REALPATH)
      endif()
    endforeach()
    if(NOT _dualj_lit_resolved)
      find_program(_dualj_lit_resolved NAMES llvm-lit llvm-lit.py)
    endif()
    if(_dualj_lit_resolved)
      message(STATUS "DualJ tests: lit runner: ${_dualj_lit_resolved}")
      set(LLVM_EXTERNAL_LIT "${_dualj_lit_resolved}"
          CACHE STRING "Command used to spawn lit" FORCE)
    else()
      message(STATUS
        "DualJ tests: no llvm-lit discovered; lit suites need "
        "-DLLVM_EXTERNAL_LIT=/path/to/llvm-lit( or utils/lit/lit.py)")
    endif()
  endif()
  add_subdirectory(test)
  add_subdirectory(unittests)
endif()
add_subdirectory(standalone-opt)
if(NOT WIN32)
  add_subdirectory(standalone-plugin)
endif()
add_subdirectory(tools)
add_subdirectory(standalone-translate)
