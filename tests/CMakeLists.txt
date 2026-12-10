# Test suites and the repository test entry-point policy.
#
# CTest is the single entry point for every test in this repository:
#   * C++ policy, unit and IR tests are gtest suites registered here;
#   * Python tests are registered in this same suite with add_test() where the
#     backlog mandates Python (NumPy differential oracles, TF-025), so `ctest`
#     remains the one command that runs everything.
#
# Each subdirectory contributes one tgvc_<suite>_tests target.

include(GoogleTest)

# Build smoke tests: the artifact has to answer for itself. These run the driver
# this build produces, so a broken target, install layout or output fails here.
add_test(NAME build.cli_version COMMAND tgvc --version)
set_tests_properties(build.cli_version PROPERTIES
  PASS_REGULAR_EXPRESSION "TGVC [0-9]+\\.[0-9]+\\.[0-9]+"
)
add_test(NAME build.cli_help COMMAND tgvc --help)
set_tests_properties(build.cli_help PROPERTIES
  PASS_REGULAR_EXPRESSION "Usage: tgvc <command>"
)
add_test(NAME build.cli_rejects_unknown_option COMMAND tgvc --not-a-real-option)
set_tests_properties(build.cli_rejects_unknown_option PROPERTIES WILL_FAIL TRUE)

add_subdirectory(smoke)
add_subdirectory(scope)
add_subdirectory(unit)

if(TGVC_HAVE_VULKAN_HEADERS)
  add_subdirectory(runtime)
endif()
add_subdirectory(target)
add_subdirectory(fixtures)

# The dialect layer exists only with MLIR, like the library it tests.
if(TGVC_HAVE_MLIR)
  add_subdirectory(dialect)
  add_subdirectory(frontend)
  add_subdirectory(conversion)
  add_subdirectory(reference)
  if(TGVC_HAVE_VULKAN_HEADERS)
    add_subdirectory(e2e)
  endif()
else()
  message(STATUS "MLIR not found: the dialect tests are not registered (pass -DMLIR_DIR=...)")
endif()

# lit layer: behavioural tests of what the driver prints and exits with. The
# layer is optional so a machine without lit still builds and tests; the suite
# says so out loud instead of silently narrowing coverage.
find_package(Python3 COMPONENTS Interpreter)
find_program(TGVC_LIT_EXECUTABLE NAMES lit)
if(TGVC_LIT_EXECUTABLE AND Python3_Interpreter_FOUND)
  # lit runs tests in a multiprocessing pool. A sandbox that forbids creating
  # POSIX semaphores (some agent shells mount no usable /dev/shm) cannot run it
  # at all, so probe once rather than register a test that always fails here.
  execute_process(
    COMMAND ${Python3_EXECUTABLE} -c "import multiprocessing; multiprocessing.Lock()"
    RESULT_VARIABLE TGVC_SEMAPHORE_PROBE
    OUTPUT_QUIET ERROR_QUIET
  )
  if(TGVC_SEMAPHORE_PROBE EQUAL 0)
    add_test(
      NAME lit.driver
      COMMAND ${TGVC_LIT_EXECUTABLE} -v
              --param tgvc_bin=$<TARGET_FILE:tgvc>
              ${CMAKE_CURRENT_SOURCE_DIR}/lit
    )
  else()
    message(STATUS "POSIX semaphores unavailable: the lit layer is not registered here")
  endif()
else()
  message(STATUS "lit not found: the lit layer is not registered (pip install lit)")
endif()

# pytest layer: the Python harness. Registered here so `ctest` stays the one
# command that runs every test in the repository.
find_program(TGVC_PYTEST_EXECUTABLE NAMES pytest)
if(TGVC_PYTEST_EXECUTABLE)
  add_test(
    NAME python.driver
    COMMAND ${TGVC_PYTEST_EXECUTABLE} -q ${CMAKE_CURRENT_SOURCE_DIR}/python
  )
  set_tests_properties(python.driver PROPERTIES
    ENVIRONMENT "TGVC_BIN=$<TARGET_FILE:tgvc>"
  )
else()
  message(STATUS "pytest not found: the Python layer is not registered (pip install pytest)")
endif()
