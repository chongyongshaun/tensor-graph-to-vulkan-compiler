#ifndef TGVC_FRONTEND_GRAPHIMPORTER_H
#define TGVC_FRONTEND_GRAPHIMPORTER_H

#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/MLIRContext.h"
#include "mlir/IR/OwningOpRef.h"
#include "llvm/ADT/StringRef.h"

#include <string>

namespace tgvc::frontend {

struct ImportResult {
  mlir::OwningOpRef<mlir::ModuleOp> module;
  std::string error;

  explicit operator bool() const {
    return error.empty();
  }
};

ImportResult importGraphJson(llvm::StringRef json, mlir::MLIRContext* context);
ImportResult importGraphFile(llvm::StringRef path, mlir::MLIRContext* context);

} // namespace tgvc::frontend

#endif // TGVC_FRONTEND_GRAPHIMPORTER_H
