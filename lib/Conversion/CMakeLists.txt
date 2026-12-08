add_library(tgvc_conversion STATIC
  LowerToLinalg.cpp
  ToSpirv.cpp
)
add_library(TGVC::Conversion ALIAS tgvc_conversion)

target_include_directories(tgvc_conversion
  PUBLIC
    ${PROJECT_SOURCE_DIR}/include
  SYSTEM PRIVATE
    ${MLIR_INCLUDE_DIRS}
)

target_link_libraries(tgvc_conversion
  PUBLIC
    TGVC::Dialect
    TGVC::Support
    MLIRIR
    MLIRPass
    MLIRFuncDialect
    MLIRArithDialect
    MLIRLinalgDialect
    MLIRTensorDialect
    MLIRTransforms
    MLIRSPIRVDialect
    MLIRSPIRVSerialization
)
