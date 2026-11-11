add_executable(tgvc_unit_tests version_test.cpp)

target_link_libraries(tgvc_unit_tests
  PRIVATE
    tgvc_warnings
    tgvc_sanitizers
    TGVC::Support
    GTest::gtest_main
)

# The build version is the single source of truth; the unit suite fails if
# kVersion in the header drifts away from project(TGVC VERSION ...).
target_compile_definitions(tgvc_unit_tests PRIVATE TGVC_EXPECTED_VERSION="${PROJECT_VERSION}")

include(GoogleTest)
gtest_discover_tests(tgvc_unit_tests
  TEST_PREFIX "unit."
  DISCOVERY_TIMEOUT 60
)
