# The target profile model has no dependency on MLIR or on a GPU: it is a pure
# parser plus the rules a profile has to satisfy.
add_executable(tgvc_target_tests profile_test.cpp device_profile_test.cpp)

target_link_libraries(tgvc_target_tests
  PRIVATE
    tgvc_warnings
    tgvc_sanitizers
    TGVC::Target
    GTest::gtest_main
)

target_compile_definitions(tgvc_target_tests
  PRIVATE
    TGVC_SOURCE_ROOT="${PROJECT_SOURCE_DIR}"
)

gtest_discover_tests(tgvc_target_tests
  TEST_PREFIX "target."
  DISCOVERY_TIMEOUT 60
)
