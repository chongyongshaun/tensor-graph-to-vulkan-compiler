add_executable(tgvc_frontend_tests
  importer_test.cpp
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
)

gtest_discover_tests(tgvc_frontend_tests
  TEST_PREFIX "frontend."
)
