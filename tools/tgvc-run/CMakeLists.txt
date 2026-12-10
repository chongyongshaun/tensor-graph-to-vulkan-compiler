add_executable(tgvc-run main.cpp)

target_link_libraries(tgvc-run
  PRIVATE
    tgvc_warnings
    tgvc_sanitizers
    TGVC::Dialect
    TGVC::Frontend
    TGVC::Conversion
    TGVC::Support
    TGVC::Vulkan
    TGVC::Runtime
    MLIRIR
    MLIRPass
    MLIRParser
    MLIRSupport
    MLIRFuncDialect
    MLIRSPIRVDialect
    nlohmann_json::nlohmann_json
)

target_include_directories(tgvc-run
  SYSTEM PRIVATE
    ${MLIR_INCLUDE_DIRS}
)
