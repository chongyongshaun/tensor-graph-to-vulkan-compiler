# The runtime suite needs the Vulkan headers, so it is registered only when they
# were fetched; the integration cases inside it still skip when no driver exists.
add_executable(tgvc_runtime_tests
  device_selection_test.cpp
  vulkan_context_test.cpp
  executor_test.cpp
  profile_query_test.cpp
)

target_compile_definitions(tgvc_runtime_tests PRIVATE
  TGVC_SOURCE_ROOT="${PROJECT_SOURCE_DIR}"
)

target_include_directories(tgvc_runtime_tests PRIVATE
  ${PROJECT_SOURCE_DIR}/tests
)

if(TARGET tgvc-opt)
  target_compile_definitions(tgvc_runtime_tests PRIVATE
    TGVC_OPT="$<TARGET_FILE:tgvc-opt>"
  )
endif()

target_link_libraries(tgvc_runtime_tests
  PRIVATE
    tgvc_warnings
    tgvc_sanitizers
    TGVC::Vulkan
    TGVC::Runtime
    TGVC::Support
    TGVC::Target
    GTest::gtest_main
)

gtest_discover_tests(tgvc_runtime_tests
  TEST_PREFIX "runtime."
  DISCOVERY_TIMEOUT 60
)
