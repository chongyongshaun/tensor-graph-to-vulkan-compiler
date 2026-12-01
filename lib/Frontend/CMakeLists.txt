add_library(tgvc_frontend STATIC
  GraphImporter.cpp
  Diagnostics.cpp
  SupportReport.cpp
)
add_library(TGVC::Frontend ALIAS tgvc_frontend)

target_include_directories(tgvc_frontend
  PUBLIC
    ${PROJECT_SOURCE_DIR}/include
  SYSTEM PRIVATE
    ${MLIR_INCLUDE_DIRS}
)

target_link_libraries(tgvc_frontend
  PUBLIC
    TGVC::Dialect
    MLIRIR
    MLIRFuncDialect
    MLIRSupport
  PRIVATE
    nlohmann_json::nlohmann_json
)
