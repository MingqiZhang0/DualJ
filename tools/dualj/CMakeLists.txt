add_llvm_executable(dualj
  dualj.cpp
  )

llvm_update_compile_flags(dualj)
target_link_libraries(dualj PRIVATE
  DualJToolDriver
  )

mlir_check_all_link_libraries(dualj)

# DualJ 0.0.1 CLI install closeout: the standard CMake install rule for
# the dualj executable. `cmake --install <build-dir> --prefix <prefix>`
# installs THE SAME binary as the build tree (no wrapper, no symlink) to
# <prefix>/bin via GNUInstallDirs. No language/CLI semantics involved.
include(GNUInstallDirs)
install(
  TARGETS dualj
  RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
