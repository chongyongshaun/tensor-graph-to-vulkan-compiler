#include "TGVC/Dialect/TGVCOps.h"

#include "TGVC/Dialect/TGVCTypes.h"

#include "mlir/IR/BuiltinAttributes.h"
#include "mlir/IR/BuiltinTypes.h"
#include "mlir/IR/PatternMatch.h"
#include "llvm/ADT/SmallVector.h"

namespace tgvc {

using namespace mlir;

ParseResult ConstantOp::parse(OpAsmParser& parser, OperationState& result) {
  DenseElementsAttr value;
  if (parser.parseAttribute(value, "value", result.attributes)) {
    return failure();
  }
  const auto shaped = mlir::dyn_cast<ShapedType>(value.getType());
  if (!shaped) {
    return parser.emitError(parser.getCurrentLocation(),
                            "constant value must carry a shaped tensor type");
  }
  if (!TensorType::isValidShape(shaped.getShape())) {
    return parser.emitError(parser.getCurrentLocation())
           << "constant shape " << shaped.getShape() << " is outside the frozen matrix";
  }
  if (!shaped.getElementType().isF32()) {
    return parser.emitError(parser.getCurrentLocation())
           << "expected element type f32, got " << shaped.getElementType();
  }
  result.addTypes(TensorType::get(parser.getContext(), shaped.getShape(), shaped.getElementType()));
  return success();
}

void ConstantOp::print(OpAsmPrinter& printer) {
  printer << ' ';
  printer.printAttribute(getValue());
  printer.printOptionalAttrDict((*this)->getAttrs(), {"value"});
}

LogicalResult ConstantOp::verify() {
  const auto tensorType = mlir::dyn_cast<TensorType>(getType());
  if (!tensorType) {
    return emitOpError("result must be a !tgvc.tensor type, got ") << getType();
  }

  const auto valueType = mlir::dyn_cast<ShapedType>(getValue().getType());
  if (!valueType) {
    return emitOpError("value must carry a shaped type, got ") << getValue().getType();
  }
  if (valueType.getShape() != tensorType.getShape()) {
    return emitOpError("value shape ")
           << valueType.getShape() << " does not match result shape " << tensorType.getShape();
  }
  if (valueType.getElementType() != tensorType.getElementType()) {
    return emitOpError("value element type ")
           << valueType.getElementType() << " does not match result element type "
           << tensorType.getElementType();
  }
  return success();
}

namespace {

// TensorType implements ShapedType, so a DenseElementsAttr can carry the
// dialect type directly and folding is type-preserving.
std::optional<DenseElementsAttr> constantValues(Value value) {
  if (auto constant = value.getDefiningOp<ConstantOp>()) {
    return mlir::cast<DenseElementsAttr>(constant.getValue());
  }
  return std::nullopt;
}

DenseElementsAttr tensorOf(TensorType type, llvm::ArrayRef<APFloat> values) {
  return DenseElementsAttr::get(ShapedType(type), llvm::ArrayRef(values));
}

template <typename Op> struct FoldBinaryOfConstants : OpRewritePattern<Op> {
  using OpRewritePattern<Op>::OpRewritePattern;

  LogicalResult matchAndRewrite(Op op, PatternRewriter& rewriter) const override {
    const auto lhs = constantValues(op.getLhs());
    const auto rhs = constantValues(op.getRhs());
    if (!lhs || !rhs) {
      return failure();
    }
    const auto type = mlir::cast<TensorType>(op.getType());
    llvm::SmallVector<APFloat> values;
    for (const auto [left, right] :
         llvm::zip(lhs->template getValues<APFloat>(), rhs->template getValues<APFloat>())) {
      APFloat result = left;
      compute(result, right);
      values.push_back(result);
    }
    rewriter.replaceOpWithNewOp<ConstantOp>(op, type, tensorOf(type, values));
    return success();
  }

  virtual void compute(APFloat& accumulator, const APFloat& operand) const = 0;
};

struct FoldAddOfConstants : FoldBinaryOfConstants<AddOp> {
  using FoldBinaryOfConstants<AddOp>::FoldBinaryOfConstants;

  void compute(APFloat& accumulator, const APFloat& operand) const override {
    accumulator.add(operand, APFloat::rmNearestTiesToEven);
  }
};

struct FoldMulOfConstants : FoldBinaryOfConstants<MulOp> {
  using FoldBinaryOfConstants<MulOp>::FoldBinaryOfConstants;

  void compute(APFloat& accumulator, const APFloat& operand) const override {
    accumulator.multiply(operand, APFloat::rmNearestTiesToEven);
  }
};

struct FoldReluOfConstant : OpRewritePattern<ReluOp> {
  using OpRewritePattern<ReluOp>::OpRewritePattern;

  LogicalResult matchAndRewrite(ReluOp op, PatternRewriter& rewriter) const override {
    const auto input = constantValues(op.getInput());
    if (!input) {
      return failure();
    }
    const auto type = mlir::cast<TensorType>(op.getType());
    llvm::SmallVector<APFloat> values;
    for (const APFloat value : input->template getValues<APFloat>()) {
      const bool negative = value.isNegative() && !value.isZero();
      values.push_back(negative ? APFloat::getZero(value.getSemantics()) : value);
    }
    rewriter.replaceOpWithNewOp<ConstantOp>(op, type, tensorOf(type, values));
    return success();
  }
};

} // namespace

LogicalResult MatMulOp::verify() {
  const auto lhs = mlir::cast<TensorType>(getLhs().getType());
  const auto rhs = mlir::cast<TensorType>(getRhs().getType());
  const auto result = mlir::cast<TensorType>(getResult().getType());
  if (lhs.getRank() != 2 || rhs.getRank() != 2) {
    return emitOpError("matmul takes rank-2 tensors, got rank ")
           << lhs.getRank() << " and " << rhs.getRank();
  }
  if (lhs.getElementType() != rhs.getElementType() ||
      lhs.getElementType() != result.getElementType()) {
    return emitOpError("operands and result must share one element type, got ")
           << lhs.getElementType() << ", " << rhs.getElementType() << " and "
           << result.getElementType();
  }
  if (lhs.getShape()[1] != rhs.getShape()[0]) {
    return emitOpError("inner dimensions disagree: lhs is ")
           << lhs.getShape() << " and rhs is " << rhs.getShape();
  }
  const auto expected = llvm::SmallVector<int64_t, 2>{lhs.getShape()[0], rhs.getShape()[1]};
  if (result.getShape() != llvm::ArrayRef(expected)) {
    return emitOpError("result shape must be ")
           << llvm::ArrayRef(expected) << ", got " << result.getShape();
  }
  return success();
}

LogicalResult ReshapeOp::verify() {
  const auto input = mlir::cast<TensorType>(getInput().getType());
  const auto result = mlir::cast<TensorType>(getResult().getType());
  if (input.getElementType() != result.getElementType()) {
    return emitOpError("reshape must preserve the element type, got ")
           << input.getElementType() << " and " << result.getElementType();
  }
  if (input.getNumElements() != result.getNumElements()) {
    return emitOpError("reshape must preserve the element count: ")
           << input.getNumElements() << " elements become " << result.getNumElements();
  }
  return success();
}

LogicalResult TransposeOp::verify() {
  const auto input = mlir::cast<TensorType>(getInput().getType());
  const auto result = mlir::cast<TensorType>(getResult().getType());
  const llvm::ArrayRef<int64_t> permutation = getPerm();
  if (static_cast<int64_t>(permutation.size()) != input.getRank()) {
    return emitOpError("the permutation must name every dimension: rank is ")
           << input.getRank() << " but the permutation has " << permutation.size() << " entries";
  }
  llvm::SmallVector<bool> seen(permutation.size(), false);
  for (const int64_t index : permutation) {
    if (index < 0 || index >= input.getRank()) {
      return emitOpError("permutation entry ") << index << " is out of range";
    }
    if (seen[index]) {
      return emitOpError("permutation entry ") << index << " repeats";
    }
    seen[index] = true;
  }
  llvm::SmallVector<int64_t> expected;
  expected.reserve(permutation.size());
  for (const int64_t index : permutation) {
    expected.push_back(input.getShape()[index]);
  }
  if (llvm::ArrayRef(expected) != result.getShape()) {
    return emitOpError("result shape must be ")
           << llvm::ArrayRef(expected) << ", got " << result.getShape();
  }
  return success();
}

void AddOp::getCanonicalizationPatterns(RewritePatternSet& results, MLIRContext* context) {
  results.add<FoldAddOfConstants>(context);
}

void MulOp::getCanonicalizationPatterns(RewritePatternSet& results, MLIRContext* context) {
  results.add<FoldMulOfConstants>(context);
}

void ReluOp::getCanonicalizationPatterns(RewritePatternSet& results, MLIRContext* context) {
  results.add<FoldReluOfConstant>(context);
}

} // namespace tgvc

#define GET_OP_CLASSES
#include "TGVCOps.cpp.inc"
