# -*- Python -*-

import os

import lit.formats
import lit.util

from lit.llvm import llvm_config
from lit.llvm.subst import ToolSubst
from lit.llvm.subst import FindTool

# Configuration file for the 'lit' test runner.

# name: The name of this test suite.
config.name = "STANDALONE"

config.test_format = lit.formats.ShTest(not llvm_config.use_lit_shell)

# suffixes: A list of file extensions to treat as test files.
config.suffixes = [".mlir"]

# test_source_root: The root path where tests are located.
config.test_source_root = os.path.dirname(__file__)

# test_exec_root: The root path where tests should be run.
config.test_exec_root = os.path.join(config.standalone_obj_root, "test")

config.substitutions.append(("%PATH%", config.environment["PATH"]))
config.substitutions.append(("%shlibext", config.llvm_shlib_ext))

# TD-08 closure: the test environment is deliberately minimal and
# deterministic. The host's HOME/INCLUDE/LIB/TMP/TEMP are NOT inherited:
# no test compiles C++ at test time (INCLUDE/LIB are MSVC ambient state),
# no test reads HOME, and lit manages its own scratch space, so none of
# these may silently influence results. PATH remains the only inherited
# variable (tool discovery) and is handled below via %PATH%/with_environment.
llvm_config.use_default_substitutions()

# excludes: A list of directories to exclude from the testsuite. The 'Inputs'
# subdirectories contain auxiliary inputs for various tests in their parent
# directories.
config.excludes = ["Inputs", "Examples", "CMakeLists.txt", "README.txt", "LICENSE.txt"]

# test_exec_root: The root path where tests should be run.
config.test_exec_root = os.path.join(config.standalone_obj_root, "test")
config.standalone_tools_dir = os.path.join(config.standalone_obj_root, "bin")
config.standalone_libs_dir = os.path.join(config.standalone_obj_root, "lib")

config.substitutions.append(("%standalone_libs", config.standalone_libs_dir))
config.substitutions.append(
    ("%duj_tool_binary", os.path.join(config.standalone_tools_dir, "dualj"))
)

# Tweak the PATH to include the tools dir.
llvm_config.with_environment("PATH", config.llvm_tools_dir, append_path=True)

# N1.4: the optional exact-algebraic backend changes EXECUTION
# capability only (never source semantics); lit expectations that depend
# on executability are gated on these features.
if getattr(config, "dualj_exact_backend", False):
    config.available_features.add("exact-backend")
else:
    config.available_features.add("no-exact-backend")

tool_dirs = [config.standalone_tools_dir, config.llvm_tools_dir]
tools = [
    "dualj",
    "mlir-opt",
    "standalone-capi-test",
    "standalone-opt",
    "standalone-translate",
]

llvm_config.add_tool_substitutions(tools, tool_dirs)

# TD-08 closure: only the deterministic build-tree package path is added;
# the ambient host PYTHONPATH is never appended, so tests cannot pass or
# fail because of undeclared host Python state.
python_path = [os.path.join(config.mlir_obj_dir, "python_packages", "standalone")]

llvm_config.with_environment("PYTHONPATH", python_path, append_path=True)
