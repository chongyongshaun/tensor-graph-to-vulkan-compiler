add_executable(tgvc_conversion_tests lowering_test.cpp)

target_compile_definitions(tgvc_conversion_tests PRIVATE
  TGVC_SOURCE_ROOT="${PROJECT_SOURCE_DIR}"
)

target_include_directories(tgvc_conversion_tests SYSTEM PRIVATE
  ${MLIR_INCLUDE_DIRS}
)

target_link_libraries(tgvc_conversion_tests
  PRIVATE
    tgvc_warnings
    tgvc_sanitizers
    TGVC::Conversion
    TGVC::Frontend
    TGVC::Dialect
    GTest::gtest_main
    MLIRParser
    MLIRIR
    MLIRSupport
    MLIRFuncDialect
    MLIRLinalgDialect
    MLIRTensorDialect
    MLIRArithDialect
    MLIRPass
    MLIRTransforms
)

gtest_discover_tests(tgvc_conversion_tests
  TEST_PREFIX "conversion."
  DISCOVERY_TIMEOUT 60
)

set(TGVC_OPT "$<TARGET_FILE:tgvc-opt>")

add_test(NAME conversion.cli_lowers_add
         COMMAND ${TGVC_OPT} --import-json ${PROJECT_SOURCE_DIR}/tests/fixtures/add_2x2.json
                 --lower-to-linalg)
set_tests_properties(conversion.cli_lowers_add PROPERTIES
                     PASS_REGULAR_EXPRESSION "linalg.generic"
                     FAIL_REGULAR_EXPRESSION "tgvc.add")

add_test(NAME conversion.cli_rejects_unlowerable_graph
         COMMAND ${TGVC_OPT} --import-json ${CMAKE_CURRENT_SOURCE_DIR}/inputs/matmul_only.json
                 --lower-to-linalg)
set_tests_properties(conversion.cli_rejects_unlowerable_graph PROPERTIES WILL_FAIL TRUE)
