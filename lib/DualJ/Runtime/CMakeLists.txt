add_library(DualJReferenceRuntime STATIC
  ReferenceRuntimeValue.cpp
  RuntimeValueRootAccounting.cpp
  ReferenceExecutionContext.cpp
  ReferenceProgramPreparation.cpp
  ReferencePresentation.cpp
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

# N1.2 optional exact-algebraic backend (default OFF; see the root
# option). Dependency direction is HARD: only this Runtime backend links
# GMP/MPFR/FLINT, PRIVATELY — Source/Semantics targets never see them.
if(DUALJ_EXACT_ALGEBRAIC_BACKEND)
  find_path(DUALJ_GMP_INCLUDE_DIR gmp.h REQUIRED)
  find_library(DUALJ_GMP_LIBRARY NAMES gmp REQUIRED)
  find_path(DUALJ_MPFR_INCLUDE_DIR mpfr.h REQUIRED)
  find_library(DUALJ_MPFR_LIBRARY NAMES mpfr REQUIRED)
  find_path(DUALJ_FLINT_INCLUDE_DIR flint/qqbar.h REQUIRED)
  find_library(DUALJ_FLINT_LIBRARY NAMES flint REQUIRED)

  # The exact-algebraic backend is compiled INTO the runtime library:
  # the executor (N1.4) calls the construction authority and the
  # construction authority calls the store, so the two are one link
  # unit. FLINT/GMP/MPFR stay PRIVATE: headers and libraries are
  # confined to this Runtime library — Source/Semantics targets never
  # see them, and the default (backend-OFF) build has none of this.
  target_sources(DualJReferenceRuntime PRIVATE
    ExactAlgebraicValue.cpp
    ExactValueConstruction.cpp
  )

  target_include_directories(DualJReferenceRuntime
    PRIVATE
      ${DUALJ_FLINT_INCLUDE_DIR}
      ${DUALJ_GMP_INCLUDE_DIR}
      ${DUALJ_MPFR_INCLUDE_DIR}
  )

  target_link_libraries(DualJReferenceRuntime
    PRIVATE
      ${DUALJ_FLINT_LIBRARY}
      ${DUALJ_MPFR_LIBRARY}
      ${DUALJ_GMP_LIBRARY}
  )

  # Test-facing umbrella: the backend's public headers/APIs come with
  # the runtime library it is compiled into.
  add_library(DualJExactAlgebraicBackend INTERFACE)
  target_link_libraries(DualJExactAlgebraicBackend
    INTERFACE
      DualJReferenceRuntime
  )

  # -------------------------------------------------------------------
  # Private backend runtime closure at INSTALL time (0.0.2 install
  # closeout). dualj NEEDs libflint's SONAME directly; MPFR/GMP arrive
  # transitively through FLINT/MPFR RUNPATHs. The build tree resolves
  # them through the toolchain RUNPATH; the INSTALLED tree must be
  # relocatable: the SONAME-visible artifacts (versioned real library +
  # SONAME symlink) are installed next to dualj ($ORIGIN/../lib) and the
  # installed FLINT/MPFR RUNPATH is retargeted to $ORIGIN so the private
  # closure resolves inside the prefix. The toolchain originals are
  # NEVER modified; unversioned development links and headers are
  # deliberately not installed (runtime closure, not SDK). Backend OFF
  # installs none of this.
  include(GNUInstallDirs)
  find_program(DUALJ_READELF NAMES readelf REQUIRED)

  set(_dualj_backend_runtime_code "")
  set(_dualj_backend_sonames "")
  set(_dualj_backend_realnames "")
  foreach(_backend_lib IN ITEMS
          "${DUALJ_FLINT_LIBRARY}" "${DUALJ_MPFR_LIBRARY}"
          "${DUALJ_GMP_LIBRARY}")
    get_filename_component(_backend_real "${_backend_lib}" REALPATH)
    get_filename_component(_backend_real_name "${_backend_real}" NAME)
    # The ELF SONAME (e.g. libflint.so.24) is the loader-visible name;
    # read it from the library itself rather than guessing from the
    # filename.
    execute_process(
      COMMAND "${DUALJ_READELF}" -d "${_backend_real}"
      OUTPUT_VARIABLE _backend_dynamic
      COMMAND_ERROR_IS_FATAL ANY)
    string(REGEX MATCH "Library soname: \\[([A-Za-z0-9._+-]+)\\]"
           _backend_soname_match "${_backend_dynamic}")
    if(NOT CMAKE_MATCH_1)
      message(FATAL_ERROR
              "DualJ backend install: no SONAME in ${_backend_real}")
    endif()
    set(_backend_soname "${CMAKE_MATCH_1}")
    list(APPEND _dualj_backend_sonames "${_backend_soname}")
    list(APPEND _dualj_backend_realnames "${_backend_real_name}")
    install(FILES "${_backend_real}"
            DESTINATION ${CMAKE_INSTALL_LIBDIR})
    string(APPEND _dualj_backend_runtime_code "
      set(_libdir \"\${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_LIBDIR}\")
      file(REMOVE \"\${_libdir}/${_backend_soname}\")
      file(CREATE_LINK \"${_backend_real_name}\"
           \"\${_libdir}/${_backend_soname}\" SYMBOLIC)
    ")
  endforeach()

  # Retarget the installed FLINT/MPFR RUNPATH: the toolchain copies carry
  # an absolute RUNPATH back to the development tree. The installed
  # copies must resolve their private dependencies from the prefix's own
  # lib directory. (GMP carries no private RUNPATH and needs nothing.)
  get_filename_component(_backend_toolchain_libdir
                         "${DUALJ_FLINT_LIBRARY}" DIRECTORY)
  # FLINT and MPFR are the two RUNPATH-carrying libraries (the first two
  # of the closure list).
  list(GET _dualj_backend_sonames 0 _flint_soname)
  list(GET _dualj_backend_sonames 1 _mpfr_soname)
  list(GET _dualj_backend_realnames 0 _flint_realname)
  list(GET _dualj_backend_realnames 1 _mpfr_realname)
  foreach(_runpath_realname IN ITEMS "${_flint_realname}" "${_mpfr_realname}")
    string(APPEND _dualj_backend_runtime_code "
      file(RPATH_CHANGE FILE \"\${_libdir}/${_runpath_realname}\"
           OLD_RPATH \"${_backend_toolchain_libdir}\"
           NEW_RPATH \"\$ORIGIN\")
    ")
  endforeach()
  install(CODE "${_dualj_backend_runtime_code}")
endif()
