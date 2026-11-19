# MLIR integration.
#
# MLIR is an optional dependency: the dialect, the IR tooling and their tests
# exist only when a suitable installation is found. Machines without MLIR still
# build the runtime, the driver and every other suite, and the configure output
# says which targets were skipped rather than failing the whole build.
find_package(MLIR QUIET CONFIG)

if(MLIR_FOUND)
  set(TGVC_HAVE_MLIR ON)
  message(STATUS "MLIR found at ${MLIR_DIR}; dialect and IR targets are enabled")
else()
  set(TGVC_HAVE_MLIR OFF)
  message(STATUS
    "MLIR not found; dialect and IR targets are skipped "
    "(pass -DMLIR_DIR=<prefix>/lib/cmake/mlir to enable them)")
endif()
