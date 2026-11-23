#include "TGVC/Dialect/TGVC.h"

#include "TGVC/Dialect/TGVCAttrs.h"
#include "TGVC/Dialect/TGVCOps.h"
#include "TGVC/Dialect/TGVCTypes.h"

#include "mlir/IR/DialectImplementation.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/Support/raw_ostream.h"

namespace tgvc {

TGVCDialect::TGVCDialect(mlir::MLIRContext* context)
    : Dialect(getDialectNamespace(), context, mlir::TypeID::get<TGVCDialect>()) {
  registerTypes();
  registerAttributes();
  addOperations<ConstantOp, AddOp, MulOp, ReluOp, MatMulOp, ReshapeOp, TransposeOp>();
}

void TGVCDialect::registerTypes() {
  addTypes<TensorType>();
}

void TGVCDialect::registerAttributes() {
  addAttributes<LayoutAttr>();
}

mlir::Type TGVCDialect::parseType(mlir::DialectAsmParser& parser) const {
  if (mlir::failed(parser.parseKeyword("tensor"))) {
    return {};
  }
  if (mlir::failed(parser.parseLess())) {
    return {};
  }

  llvm::SmallVector<int64_t, 4> shape;
  // allowDynamic is false: a '?' in the dimension list is a parse error that
  // names the rule, because a dynamic shape is not representable in this IR.
  if (mlir::failed(parser.parseDimensionList(shape, /*allowDynamic=*/false,
                                             /*withTrailingX=*/true))) {
    return {};
  }

  mlir::Type elementType;
  if (mlir::failed(parser.parseType(elementType))) {
    return {};
  }
  if (mlir::failed(parser.parseGreater())) {
    return {};
  }

  if (shape.empty() || shape.size() > static_cast<std::size_t>(TensorType::kMaxRank)) {
    parser.emitError(parser.getNameLoc())
        << "expected a rank between 1 and " << TensorType::kMaxRank << ", got " << shape.size();
    return {};
  }
  for (const int64_t dimension : shape) {
    if (dimension <= 0) {
      parser.emitError(parser.getNameLoc())
          << "dimension " << dimension << " is not a positive integer literal";
      return {};
    }
  }
  const int64_t count = TensorType::elementCount(shape);
  if (count < 0 || count > TensorType::kMaxElements) {
    parser.emitError(parser.getNameLoc())
        << "tensor has " << (count < 0 ? 0 : count) << " elements, exceeding the limit of "
        << TensorType::kMaxElements;
    return {};
  }
  if (!elementType.isF32()) {
    parser.emitError(parser.getNameLoc()) << "expected element type f32, got " << elementType
                                          << " (float32 is the only supported dtype)";
    return {};
  }

  return TensorType::get(parser.getContext(), shape, elementType);
}

void TGVCDialect::printType(mlir::Type type, mlir::DialectAsmPrinter& printer) const {
  if (auto tensor = mlir::dyn_cast<TensorType>(type)) {
    printer << "tensor<";
    for (const int64_t dimension : tensor.getShape()) {
      printer << dimension << 'x';
    }
    printer << tensor.getElementType() << '>';
    return;
  }
  llvm::report_fatal_error("unexpected tgvc type");
}

mlir::Attribute TGVCDialect::parseAttribute(mlir::DialectAsmParser& parser,
                                            mlir::Type /*type*/) const {
  if (mlir::failed(parser.parseKeyword("layout"))) {
    return {};
  }
  if (mlir::failed(parser.parseLess())) {
    return {};
  }
  std::string name;
  if (mlir::failed(parser.parseKeywordOrString(&name))) {
    return {};
  }
  if (mlir::failed(parser.parseGreater())) {
    return {};
  }
  const std::optional<LayoutAttr::Layout> layout = LayoutAttr::parse(name);
  if (!layout) {
    parser.emitError(parser.getNameLoc())
        << "unknown layout '" << name << "', expected row_major or column_major";
    return {};
  }
  return LayoutAttr::get(parser.getContext(), *layout);
}

void TGVCDialect::printAttribute(mlir::Attribute attribute,
                                 mlir::DialectAsmPrinter& printer) const {
  if (auto layout = mlir::dyn_cast<LayoutAttr>(attribute)) {
    printer << "layout<" << LayoutAttr::stringify(layout.getLayout()) << '>';
    return;
  }
  llvm::report_fatal_error("unexpected tgvc attribute");
}

} // namespace tgvc
