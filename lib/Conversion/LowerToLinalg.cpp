#include "TGVC/Conversion/LowerToLinalg.h"

#include "TGVC/Dialect/TGVCOps.h"
#include "TGVC/Dialect/TGVCTypes.h"

#include "mlir/Dialect/Arith/IR/Arith.h"
#include "mlir/Dialect/Func/IR/FuncOps.h"
#include "mlir/Dialect/Linalg/IR/Linalg.h"
#include "mlir/Dialect/Tensor/IR/Tensor.h"
#include "mlir/IR/BuiltinTypes.h"
#include "mlir/IR/PatternMatch.h"
#include "mlir/Transforms/DialectConversion.h"

namespace tgvc {
namespace {

mlir::TypeConverter makeTypeConverter() {
  mlir::TypeConverter converter;
  converter.addConversion([](TensorType type) {
    return mlir::RankedTensorType::get(type.getShape(), type.getElementType());
  });
  auto cast = [](mlir::OpBuilder& builder, mlir::Type resultType, mlir::ValueRange inputs,
                 mlir::Location loc) -> mlir::Value {
    return builder.create<mlir::UnrealizedConversionCastOp>(loc, resultType, inputs).getResult(0);
  };
  converter.addSourceMaterialization(cast);
  converter.addTargetMaterialization(cast);
  return converter;
}

struct AddToLinalg : public mlir::OpConversionPattern<AddOp> {
  using mlir::OpConversionPattern<AddOp>::OpConversionPattern;

  mlir::LogicalResult matchAndRewrite(AddOp op, OpAdaptor adaptor,
                                      mlir::ConversionPatternRewriter& rewriter) const override {
    auto resultType =
        mlir::dyn_cast<mlir::RankedTensorType>(getTypeConverter()->convertType(op.getType()));
    if (!resultType) {
      return mlir::failure();
    }
    const int64_t rank = resultType.getRank();
    llvm::SmallVector<mlir::AffineMap> maps(
        3, mlir::AffineMap::getMultiDimIdentityMap(rank, rewriter.getContext()));
    llvm::SmallVector<mlir::utils::IteratorType> iterators(static_cast<size_t>(rank),
                                                           mlir::utils::IteratorType::parallel);
    auto empty = rewriter.create<mlir::tensor::EmptyOp>(op.getLoc(), resultType.getShape(),
                                                        resultType.getElementType());
    llvm::SmallVector<mlir::Value> inputs = {adaptor.getLhs(), adaptor.getRhs()};
    llvm::SmallVector<mlir::Value> outputs = {empty};
    auto generic = rewriter.create<mlir::linalg::GenericOp>(
        op.getLoc(), mlir::TypeRange{resultType}, inputs, outputs, maps, iterators,
        [](mlir::OpBuilder& builder, mlir::Location loc, mlir::ValueRange arguments) {
          auto sum = builder.create<mlir::arith::AddFOp>(loc, arguments[0], arguments[1]);
          builder.create<mlir::linalg::YieldOp>(loc, sum.getResult());
        });
    rewriter.replaceOp(op, generic.getResults());
    return mlir::success();
  }
};

struct LowerToLinalgPass
    : public mlir::PassWrapper<LowerToLinalgPass, mlir::OperationPass<mlir::func::FuncOp>> {
  MLIR_DEFINE_EXPLICIT_INTERNAL_INLINE_TYPE_ID(LowerToLinalgPass)

  llvm::StringRef getArgument() const final {
    return "lower-to-linalg";
  }

  llvm::StringRef getDescription() const final {
    return "Lower TGVC operations to standard MLIR Linalg";
  }

  void getDependentDialects(mlir::DialectRegistry& registry) const override {
    registry.insert<mlir::arith::ArithDialect, mlir::linalg::LinalgDialect,
                    mlir::tensor::TensorDialect>();
  }

  void runOnOperation() override {
    mlir::func::FuncOp function = getOperation();
    mlir::ConversionTarget target(*function.getContext());
    mlir::TypeConverter converter = makeTypeConverter();
    target.addLegalDialect<mlir::arith::ArithDialect, mlir::func::FuncDialect,
                           mlir::linalg::LinalgDialect, mlir::tensor::TensorDialect>();
    target.addIllegalDialect<tgvc::TGVCDialect>();

    mlir::RewritePatternSet patterns(function.getContext());
    patterns.add<AddToLinalg>(converter, function.getContext());

    if (mlir::failed(mlir::applyPartialConversion(function, target, std::move(patterns)))) {
      signalPassFailure();
    }
  }
};

} // namespace

std::unique_ptr<mlir::Pass> createLowerToLinalgPass() {
  return std::make_unique<LowerToLinalgPass>();
}

} // namespace tgvc
