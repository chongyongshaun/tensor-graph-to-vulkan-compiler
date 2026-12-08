add_executable(tgvc_conversion_tests lowering_test.cpp spirv_test.cpp manifest_test.cpp)

target_compile_definitions(tgvc_conversion_tests PRIVATE
  TGVC_SOURCE_ROOT="${PROJECT_SOURCE_DIR}"
)

target_include_directories(tgvc_conversion_tests PRIVATE
  ${PROJECT_SOURCE_DIR}/tests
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
    MLIRSPIRVDialect
    MLIRSPIRVSerialization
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

add_test(NAME conversion.cli_lowers_add_to_spirv
         COMMAND ${TGVC_OPT} --import-json ${PROJECT_SOURCE_DIR}/tests/fixtures/add_2x2.json
                 --lower-to-linalg --lower-to-spirv)
set_tests_properties(conversion.cli_lowers_add_to_spirv PROPERTIES
                     PASS_REGULAR_EXPRESSION "spirv.EntryPoint"
                     FAIL_REGULAR_EXPRESSION "linalg.generic")

add_test(NAME conversion.cli_emits_spirv_binary
         COMMAND ${TGVC_OPT} --import-json ${PROJECT_SOURCE_DIR}/tests/fixtures/add_2x2.json
                 --lower-to-linalg --lower-to-spirv --emit-spirv
                 ${CMAKE_CURRENT_BINARY_DIR}/add_2x2.spv)
add_test(NAME conversion.spirv_binary_has_the_magic_word
         COMMAND ${CMAKE_COMMAND} -DSPV_FILE=${CMAKE_CURRENT_BINARY_DIR}/add_2x2.spv
                 -P ${CMAKE_CURRENT_SOURCE_DIR}/check_spirv.cmake)
set_tests_properties(conversion.spirv_binary_has_the_magic_word PROPERTIES
                     DEPENDS conversion.cli_emits_spirv_binary)

add_test(NAME conversion.cli_emits_manifest
         COMMAND ${TGVC_OPT} --import-json ${PROJECT_SOURCE_DIR}/tests/fixtures/add_2x2.json
                 --lower-to-linalg --lower-to-spirv --emit-spirv
                 ${CMAKE_CURRENT_BINARY_DIR}/add_2x2.spv --emit-manifest
                 ${CMAKE_CURRENT_BINARY_DIR}/add_2x2.manifest.json)
add_test(NAME conversion.manifest_has_required_fields
         COMMAND ${CMAKE_COMMAND} -DMANIFEST_FILE=${CMAKE_CURRENT_BINARY_DIR}/add_2x2.manifest.json
                 -P ${CMAKE_CURRENT_SOURCE_DIR}/check_manifest.cmake)
set_tests_properties(conversion.manifest_has_required_fields PROPERTIES
                     DEPENDS conversion.cli_emits_manifest)

find_program(TGVC_SPIRV_VAL spirv-val)
if(TGVC_SPIRV_VAL)
  add_test(NAME conversion.spirv_validates_with_spirv_val
           COMMAND ${TGVC_SPIRV_VAL} ${CMAKE_CURRENT_BINARY_DIR}/add_2x2.spv)
  set_tests_properties(conversion.spirv_validates_with_spirv_val PROPERTIES
                       DEPENDS conversion.cli_emits_spirv_binary)
endif()
