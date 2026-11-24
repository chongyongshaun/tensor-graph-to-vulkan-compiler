# Operation definitions are generated from TGVCOps.td. The generated headers land
# in this directory's binary path and are included as "TGVC/Dialect/TGVCOps.h.inc".
set(LLVM_TARGET_DEFINITIONS ${PROJECT_SOURCE_DIR}/include/TGVC/Dialect/TGVCOps.td)
mlir_tablegen(TGVCOps.h.inc -gen-op-decls)
mlir_tablegen(TGVCOps.cpp.inc -gen-op-defs)
add_custom_target(TGVCOpsIncGen DEPENDS ${TABLEGEN_OUTPUT})

add_library(tgvc_dialect STATIC
  TGVC.cpp
  TGVCOps.cpp
  TGVCTypes.cpp
  TGVCAttrs.cpp
  Inference.cpp
)

add_library(TGVC::Dialect ALIAS tgvc_dialect)
add_dependencies(tgvc_dialect TGVCOpsIncGen)

target_include_directories(tgvc_dialect
  PUBLIC
    ${PROJECT_SOURCE_DIR}/include
)
# TableGen output is not -Wshadow clean; keep it as a system include so the
# project's warning policy applies to our code, not to generated declarations.
target_include_directories(tgvc_dialect SYSTEM PUBLIC
    ${CMAKE_CURRENT_BINARY_DIR}
  SYSTEM PRIVATE
    ${MLIR_INCLUDE_DIRS}
)

target_link_libraries(tgvc_dialect
  PUBLIC
    MLIRIR
    MLIRSupport
    MLIRInferTypeOpInterface
    MLIRSideEffectInterfaces
)
