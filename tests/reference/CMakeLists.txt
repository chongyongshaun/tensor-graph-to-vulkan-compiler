add_executable(tgvc_reference_tests interpreter_test.cpp)

target_compile_definitions(tgvc_reference_tests PRIVATE
  TGVC_SOURCE_ROOT="${PROJECT_SOURCE_DIR}"
)

target_include_directories(tgvc_reference_tests SYSTEM PRIVATE
  ${MLIR_INCLUDE_DIRS}
)

target_link_libraries(tgvc_reference_tests
  PRIVATE
    tgvc_warnings
    tgvc_sanitizers
    TGVC::Reference
    TGVC::Frontend
    TGVC::Dialect
    GTest::gtest_main
    MLIRParser
    MLIRIR
    MLIRSupport
    MLIRFuncDialect
)

gtest_discover_tests(tgvc_reference_tests
  TEST_PREFIX "reference."
  DISCOVERY_TIMEOUT 60
)

set(TGVC_REFERENCE "$<TARGET_FILE:tgvc-reference>")

add_test(NAME reference.cli_evaluates_add
         COMMAND ${TGVC_REFERENCE} ${PROJECT_SOURCE_DIR}/tests/fixtures/add_2x2.json
                 --inputs ${CMAKE_CURRENT_SOURCE_DIR}/inputs/add_inputs.json)
set_tests_properties(reference.cli_evaluates_add PROPERTIES
                     PASS_REGULAR_EXPRESSION "\\[5\\.0,7\\.0,9\\.0,11\\.0\\]")

add_test(NAME reference.cli_dumps_intermediates
         COMMAND ${TGVC_REFERENCE} ${PROJECT_SOURCE_DIR}/tests/fixtures/add_2x2.json
                 --inputs ${CMAKE_CURRENT_SOURCE_DIR}/inputs/add_inputs.json
                 --dump-intermediates)
set_tests_properties(reference.cli_dumps_intermediates PROPERTIES
                     PASS_REGULAR_EXPRESSION "%0 = tgvc.add \\[5, 7, 9, 11\\]")

add_test(NAME reference.cli_rejects_missing_inputs
         COMMAND ${TGVC_REFERENCE} ${PROJECT_SOURCE_DIR}/tests/fixtures/add_2x2.json
                 --inputs ${CMAKE_CURRENT_SOURCE_DIR}/inputs/missing_input.json)
set_tests_properties(reference.cli_rejects_missing_inputs PROPERTIES WILL_FAIL TRUE)
