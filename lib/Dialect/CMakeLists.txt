# The dialect library builds only when MLIR is available (see cmake/MLIR.cmake).
# MLIR and LLVM headers are SYSTEM includes: they are warning-clean enough for
# their own builds, but this project compiles with -Werror and LLVM 18 headers
# are not written against that.

add_library(tgvc_dialect STATIC
  TGVC.cpp
  TGVCTypes.cpp
  TGVCAttrs.cpp
)

add_library(TGVC::Dialect ALIAS tgvc_dialect)

target_include_directories(tgvc_dialect
  PUBLIC
    ${PROJECT_SOURCE_DIR}/include
  SYSTEM PRIVATE
    ${MLIR_INCLUDE_DIRS}
)

target_link_libraries(tgvc_dialect
  PUBLIC
    MLIRIR
    MLIRSupport
)
