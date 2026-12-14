add_executable(tgvc_frontend_tests
  diagnostics_test.cpp
  importer_test.cpp
  roundtrip_test.cpp
)

target_compile_definitions(tgvc_frontend_tests PRIVATE
  TGVC_SOURCE_ROOT="${PROJECT_SOURCE_DIR}"
)

target_include_directories(tgvc_frontend_tests PRIVATE
  ${PROJECT_SOURCE_DIR}/tests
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

foreach(negative unsupported_operator unsupported_dtype unsupported_rank
                 dynamic_dimension unsupported_attribute malformed_graph)
  add_test(NAME frontend.cli_rejects_${negative}
           COMMAND ${TGVC_OPT} --import-json "${FRONTEND_INPUTS}/negative/${negative}.json")
  set_tests_properties(frontend.cli_rejects_${negative} PROPERTIES WILL_FAIL TRUE)
endforeach()

if(TARGET tgvc-run)
  add_test(NAME frontend.negative_models_never_create_artifacts
           COMMAND ${CMAKE_COMMAND}
                   -DTGVC_RUN=$<TARGET_FILE:tgvc-run>
                   -DNEGATIVE_DIR=${FRONTEND_INPUTS}/negative
                   -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/negative_artifacts
                   -P ${CMAKE_CURRENT_SOURCE_DIR}/expect_no_artifacts.cmake)
endif()
