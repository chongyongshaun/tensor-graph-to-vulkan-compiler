add_library(tgvc_reference STATIC
  Interpreter.cpp
)
add_library(TGVC::Reference ALIAS tgvc_reference)

target_include_directories(tgvc_reference
  PUBLIC
    ${PROJECT_SOURCE_DIR}/include
  SYSTEM PRIVATE
    ${MLIR_INCLUDE_DIRS}
)

target_link_libraries(tgvc_reference
  PUBLIC
    TGVC::Dialect
    MLIRIR
    MLIRFuncDialect
    MLIRSupport
)
