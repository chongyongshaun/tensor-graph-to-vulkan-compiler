add_executable(tgvc-opt main.cpp)

target_link_libraries(tgvc-opt
  PRIVATE
    tgvc_warnings
    tgvc_sanitizers
    TGVC::Dialect
    TGVC::Frontend
    TGVC::Conversion
    MLIRParser
    MLIRPass
    MLIRIR
    MLIRSupport
)

target_include_directories(tgvc-opt
  SYSTEM PRIVATE
    ${MLIR_INCLUDE_DIRS}
)
