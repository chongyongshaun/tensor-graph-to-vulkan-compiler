add_executable(tgvc_fixture_tests golden_policy_test.cpp)

# Supports the shared harness headers under tests/support.
target_include_directories(tgvc_fixture_tests PRIVATE ${PROJECT_SOURCE_DIR}/tests)

target_link_libraries(tgvc_fixture_tests
  PRIVATE
    tgvc_warnings
    tgvc_sanitizers
    TGVC::Support
    GTest::gtest_main
    nlohmann_json::nlohmann_json
)

target_compile_definitions(tgvc_fixture_tests PRIVATE
  TGVC_SOURCE_ROOT="${PROJECT_SOURCE_DIR}"
)

include(GoogleTest)
gtest_discover_tests(tgvc_fixture_tests
  TEST_PREFIX "fixtures."
  DISCOVERY_TIMEOUT 60
)
