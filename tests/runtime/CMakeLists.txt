# The runtime suite needs the Vulkan headers, so it is registered only when they
# were fetched; the integration cases inside it still skip when no driver exists.
add_executable(tgvc_runtime_tests
  device_selection_test.cpp
  vulkan_context_test.cpp
)

target_link_libraries(tgvc_runtime_tests
  PRIVATE
    tgvc_warnings
    tgvc_sanitizers
    TGVC::Vulkan
    GTest::gtest_main
)

gtest_discover_tests(tgvc_runtime_tests
  TEST_PREFIX "runtime."
  DISCOVERY_TIMEOUT 60
)
