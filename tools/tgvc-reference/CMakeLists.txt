add_executable(tgvc-reference main.cpp)

target_link_libraries(tgvc-reference
  PRIVATE
    tgvc_warnings
    tgvc_sanitizers
    TGVC::Reference
    TGVC::Frontend
    TGVC::Dialect
    MLIRParser
    MLIRIR
    MLIRSupport
    MLIRFuncDialect
    nlohmann_json::nlohmann_json
)

target_include_directories(tgvc-reference
  SYSTEM PRIVATE
    ${MLIR_INCLUDE_DIRS}
)
