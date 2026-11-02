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
