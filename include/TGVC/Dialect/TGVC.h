#ifndef TGVC_DIALECT_TGVC_H
#define TGVC_DIALECT_TGVC_H

#include "mlir/IR/Dialect.h"

namespace tgvc {

// The TGVC dialect is the canonical in-memory form of a graph: one operation
// per supported operator, operating on statically shaped float32 tensors. It
// deliberately has no representation for a dynamic dimension - such a graph is
// unparseable rather than merely rejected later.
class TGVCDialect : public mlir::Dialect {
 public:
  explicit TGVCDialect(mlir::MLIRContext* context);

  static llvm::StringRef getDialectNamespace() { return "tgvc"; }

  mlir::Type parseType(mlir::DialectAsmParser& parser) const override;
  void printType(mlir::Type type, mlir::DialectAsmPrinter& printer) const override;

  mlir::Attribute parseAttribute(mlir::DialectAsmParser& parser,
                                 mlir::Type type) const override;
  void printAttribute(mlir::Attribute attribute,
                      mlir::DialectAsmPrinter& printer) const override;

 private:
  void registerTypes();
  void registerAttributes();
};

}  // namespace tgvc

#endif  // TGVC_DIALECT_TGVC_H
