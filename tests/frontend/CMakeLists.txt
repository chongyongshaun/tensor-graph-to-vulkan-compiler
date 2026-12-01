add_executable(tgvc_frontend_tests
  importer_test.cpp
  roundtrip_test.cpp
)

target_compile_definitions(tgvc_frontend_tests PRIVATE
  TGVC_SOURCE_ROOT="${PROJECT_SOURCE_DIR}"
)

target_include_directories(tgvc_frontend_tests SYSTEM PRIVATE
  ${MLIR_INCLUDE_DIRS}
)

target_link_libraries(tgvc_frontend_tests
  PRIVATE
    tgvc_warnings
    tgvc_sanitizers
    TGVC::Frontend
    GTest::gtest_main
    MLIRParser
    MLIRIR
    MLIRSupport
    MLIRFuncDialect
    nlohmann_json::nlohmann_json
)

gtest_discover_tests(tgvc_frontend_tests
  TEST_PREFIX "frontend."
)

set(TGVC_OPT "$<TARGET_FILE:tgvc-opt>")
set(FRONTEND_INPUTS "${CMAKE_CURRENT_SOURCE_DIR}/inputs")

add_test(NAME frontend.cli_imports_json
         COMMAND ${TGVC_OPT} --import-json "${PROJECT_SOURCE_DIR}/tests/fixtures/add_2x2.json")
set_tests_properties(frontend.cli_imports_json PROPERTIES
                     PASS_REGULAR_EXPRESSION "tgvc.add")

add_test(NAME frontend.cli_dumps_inferred_shapes
         COMMAND ${TGVC_OPT} --import-json "${PROJECT_SOURCE_DIR}/tests/fixtures/add_2x2.json" --dump-shapes)
set_tests_properties(frontend.cli_dumps_inferred_shapes PROPERTIES
                     PASS_REGULAR_EXPRESSION "arg\\[0\\]: !tgvc.tensor<2x2xf32>")

add_test(NAME frontend.cli_prints_support_report
         COMMAND ${TGVC_OPT} --support-report)
set_tests_properties(frontend.cli_prints_support_report PROPERTIES
                     PASS_REGULAR_EXPRESSION "MatMul")

add_test(NAME frontend.cli_rejects_an_invalid_graph
         COMMAND ${TGVC_OPT} --import-json "${FRONTEND_INPUTS}/invalid_graph.json")
set_tests_properties(frontend.cli_rejects_an_invalid_graph PROPERTIES WILL_FAIL TRUE)
