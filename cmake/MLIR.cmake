# MLIR integration.
#
# MLIR is an optional dependency: the dialect, the IR tooling and their tests
# exist only when a suitable installation is found. Machines without MLIR still
# build the runtime, the driver and every other suite, and the configure output
# says which targets were skipped rather than failing the whole build.
find_package(MLIR QUIET CONFIG)

if(MLIR_FOUND)
  set(TGVC_HAVE_MLIR ON)
  # TableGen helpers: tablegen() comes from LLVM's CMake package, mlir_tablegen()
  # from MLIR's. MLIR_TABLEGEN_EXE must be on PATH (it ships next to mlir-opt).
  include(${LLVM_CMAKE_DIR}/TableGen.cmake)
  include(${MLIR_CMAKE_DIR}/AddMLIR.cmake)
  # tablegen(MLIR ...) only passes -I ${CMAKE_CURRENT_SOURCE_DIR} by itself, so
  # the MLIR include roots have to be added explicitly or `include
  # "mlir/IR/OpBase.td"` cannot be resolved.
  foreach(_mlir_include IN LISTS MLIR_INCLUDE_DIRS)
    list(APPEND LLVM_TABLEGEN_FLAGS "-I${_mlir_include}")
  endforeach()
  unset(_mlir_include)
  message(STATUS "MLIR found at ${MLIR_DIR}; dialect and IR targets are enabled")
else()
  set(TGVC_HAVE_MLIR OFF)
  message(STATUS
    "MLIR not found; dialect and IR targets are skipped "
    "(pass -DMLIR_DIR=<prefix>/lib/cmake/mlir to enable them)")
endif()
