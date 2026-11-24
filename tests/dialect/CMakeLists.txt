# The dialect tests build only when MLIR is available, mirroring the dialect
# itself. They exercise the type and attribute contract directly and the
# tgvc-opt CLI end to end.
add_executable(tgvc_dialect_tests dialect_test.cpp ops_test.cpp matrix_ops_test.cpp inference_test.cpp conformance_test.cpp)

target_link_libraries(tgvc_dialect_tests
  PRIVATE
    tgvc_warnings
    tgvc_sanitizers
    TGVC::Dialect
    GTest::gtest_main
    MLIRParser
    MLIRIR
    MLIRSupport
    MLIRPass
    MLIRTransforms
    nlohmann_json::nlohmann_json
)

target_compile_definitions(tgvc_dialect_tests
  PRIVATE
    TGVC_SOURCE_ROOT="${PROJECT_SOURCE_DIR}"
)

target_include_directories(tgvc_dialect_tests
  SYSTEM PRIVATE
    ${MLIR_INCLUDE_DIRS}
)

gtest_discover_tests(tgvc_dialect_tests
  TEST_PREFIX "dialect."
  DISCOVERY_TIMEOUT 60
)

# The file-level contract: a module written by hand must load through the same
# executable the JSON frontend will drive later.
set(TGVC_OPT "$<TARGET_FILE:tgvc-opt>")
set(DIALECT_INPUTS "${CMAKE_CURRENT_SOURCE_DIR}/inputs")

add_test(NAME dialect.cli_accepts_a_tensor_module
         COMMAND ${TGVC_OPT} --allow-unregistered-dialect ${DIALECT_INPUTS}/tensor.mlir)
set_tests_properties(dialect.cli_accepts_a_tensor_module PROPERTIES
                     PASS_REGULAR_EXPRESSION "!tgvc.tensor<2x2xf32>")

add_test(NAME dialect.cli_rejects_a_dynamic_dimension
         COMMAND ${TGVC_OPT} --allow-unregistered-dialect ${DIALECT_INPUTS}/dynamic.mlir)
# WILL_FAIL alone: CTest inverts the pass flag, so a PASS_REGULAR_EXPRESSION next
# to it would flip back and pass on the very output it is meant to reject. The
# exact message is asserted by the gtest RejectsDynamicDimensionsWithAStaticShapeMessage.
set_tests_properties(dialect.cli_rejects_a_dynamic_dimension PROPERTIES WILL_FAIL TRUE)

add_test(NAME dialect.cli_accepts_operations
         COMMAND ${TGVC_OPT} ${DIALECT_INPUTS}/ops.mlir)
set_tests_properties(dialect.cli_accepts_operations PROPERTIES
                     PASS_REGULAR_EXPRESSION "tgvc.relu")

add_test(NAME dialect.cli_rejects_broadcasting
         COMMAND ${TGVC_OPT} ${DIALECT_INPUTS}/broadcast.mlir)
set_tests_properties(dialect.cli_rejects_broadcasting PROPERTIES WILL_FAIL TRUE)
