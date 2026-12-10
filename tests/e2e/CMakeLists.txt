find_program(TGVC_PYTEST_EXECUTABLE NAMES pytest)

if(TGVC_PYTEST_EXECUTABLE AND TARGET tgvc-run)
  add_test(
    NAME e2e.add_vulkan
    COMMAND ${TGVC_PYTEST_EXECUTABLE} -q ${CMAKE_CURRENT_SOURCE_DIR}
  )
  set_tests_properties(e2e.add_vulkan PROPERTIES
    ENVIRONMENT "TGVC_RUN=$<TARGET_FILE:tgvc-run>"
  )
endif()
