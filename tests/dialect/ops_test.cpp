// Operation-level tests: the four MVP operators must build, verify and fold.
//
// The folded values are checked as numbers rather than as text so a change in
// printing cannot make a folding bug look like a pass.
#include "TGVC/Dialect/TGVC.h"
#include "TGVC/Dialect/TGVCOps.h"
#include "TGVC/Dialect/TGVCTypes.h"

#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/Diagnostics.h"
#include "mlir/IR/MLIRContext.h"
#include "mlir/IR/Verifier.h"
#include "mlir/Parser/Parser.h"
#include "mlir/Pass/PassManager.h"
#include "mlir/Transforms/Passes.h"
#include "llvm/Support/raw_ostream.h"
#include "gtest/gtest.h"

#include <string>
#include <vector>

namespace tgvc {
namespace {

class OpsTest : public ::testing::Test {
protected:
  OpsTest() : context_(mlir::MLIRContext::Threading::DISABLED) {
    context_.allowUnregisteredDialects(true);
    context_.getOrLoadDialect<TGVCDialect>();
  }

  mlir::OwningOpRef<mlir::ModuleOp> Parse(const std::string& source) {
    diagnostics_.clear();
    mlir::ScopedDiagnosticHandler handler(&context_, [this](mlir::Diagnostic& diagnostic) {
      std::string text;
      llvm::raw_string_ostream stream(text);
      diagnostic.print(stream);
      diagnostics_ += stream.str();
      diagnostics_ += '\n';
      return mlir::success();
    });
    return mlir::parseSourceString<mlir::ModuleOp>(source, mlir::ParserConfig(&context_));
  }

  // Runs the canonicalizer, which is where constant folding lives.
  mlir::LogicalResult Canonicalize(mlir::ModuleOp module) {
    mlir::PassManager manager(&context_);
    manager.addPass(mlir::createCanonicalizerPass());
    return manager.run(module);
  }

  static std::string Print(mlir::ModuleOp module) {
    std::string text;
    llvm::raw_string_ostream stream(text);
    module.print(stream);
    return stream.str();
  }

  // The folded values of a module that must contain exactly one constant.
  static std::vector<float> FoldedValues(mlir::ModuleOp module) {
    std::vector<float> values;
    ConstantOp constant;
    module.walk([&](ConstantOp op) { constant = op; });
    if (!constant) {
      return values;
    }
    for (const llvm::APFloat value : constant.getValue().getValues<llvm::APFloat>()) {
      values.push_back(value.convertToFloat());
    }
    return values;
  }

  static std::size_t OpCount(mlir::ModuleOp module) {
    std::size_t count = 0;
    module.walk([&](mlir::Operation* op) {
      if (!mlir::isa<mlir::ModuleOp>(op)) {
        ++count;
      }
    });
    return count;
  }

  mlir::MLIRContext context_;
  std::string diagnostics_;
};

TEST_F(OpsTest, BuildsAndVerifiesTheFourOperators) {
  const auto module = Parse(R"mlir(
module {
  %a = tgvc.constant dense<[[1.0, 2.0], [3.0, 4.0]]> : !tgvc.tensor<2x2xf32>
  %b = tgvc.constant dense<[[5.0, 6.0], [7.0, 8.0]]> : !tgvc.tensor<2x2xf32>
  %sum = tgvc.add %a, %b : !tgvc.tensor<2x2xf32>
  %product = tgvc.mul %sum, %a : !tgvc.tensor<2x2xf32>
  %clamped = tgvc.relu %product : !tgvc.tensor<2x2xf32>
}
)mlir");
  ASSERT_TRUE(module) << diagnostics_;
  ASSERT_TRUE(mlir::succeeded(mlir::verify(*module))) << diagnostics_;
  EXPECT_EQ(OpCount(*module), 5u);
}

TEST_F(OpsTest, AddsConstantsAtCompileTime) {
  const auto module = Parse(R"mlir(
module {
  %a = tgvc.constant dense<[[1.0, 2.0], [3.0, 4.0]]> : !tgvc.tensor<2x2xf32>
  %b = tgvc.constant dense<[[5.0, 6.0], [7.0, 8.0]]> : !tgvc.tensor<2x2xf32>
  %sum = tgvc.add %a, %b : !tgvc.tensor<2x2xf32>
  "test.use"(%sum) : (!tgvc.tensor<2x2xf32>) -> ()
}
)mlir");
  ASSERT_TRUE(module) << diagnostics_;
  ASSERT_TRUE(mlir::succeeded(Canonicalize(*module)));
  const auto values = FoldedValues(*module);
  ASSERT_EQ(values.size(), 4u);
  EXPECT_FLOAT_EQ(values[0], 6.0F);
  EXPECT_FLOAT_EQ(values[1], 8.0F);
  EXPECT_FLOAT_EQ(values[2], 10.0F);
  EXPECT_FLOAT_EQ(values[3], 12.0F);
}

TEST_F(OpsTest, MultipliesConstantsAtCompileTime) {
  const auto module = Parse(R"mlir(
module {
  %a = tgvc.constant dense<[[1.0, 2.0], [3.0, 4.0]]> : !tgvc.tensor<2x2xf32>
  %b = tgvc.constant dense<[[5.0, 6.0], [7.0, 8.0]]> : !tgvc.tensor<2x2xf32>
  %product = tgvc.mul %a, %b : !tgvc.tensor<2x2xf32>
  "test.use"(%product) : (!tgvc.tensor<2x2xf32>) -> ()
}
)mlir");
  ASSERT_TRUE(module) << diagnostics_;
  ASSERT_TRUE(mlir::succeeded(Canonicalize(*module)));
  const auto values = FoldedValues(*module);
  ASSERT_EQ(values.size(), 4u);
  EXPECT_FLOAT_EQ(values[0], 5.0F);
  EXPECT_FLOAT_EQ(values[1], 12.0F);
  EXPECT_FLOAT_EQ(values[2], 21.0F);
  EXPECT_FLOAT_EQ(values[3], 32.0F);
}

TEST_F(OpsTest, ReluFoldsNegativesToZero) {
  const auto module = Parse(R"mlir(
module {
  %a = tgvc.constant dense<[[-1.5, 0.0], [2.5, -0.0]]> : !tgvc.tensor<2x2xf32>
  %clamped = tgvc.relu %a : !tgvc.tensor<2x2xf32>
  "test.use"(%clamped) : (!tgvc.tensor<2x2xf32>) -> ()
}
)mlir");
  ASSERT_TRUE(module) << diagnostics_;
  ASSERT_TRUE(mlir::succeeded(Canonicalize(*module)));
  const auto values = FoldedValues(*module);
  ASSERT_EQ(values.size(), 4u);
  EXPECT_FLOAT_EQ(values[0], 0.0F);
  EXPECT_FLOAT_EQ(values[1], 0.0F);
  EXPECT_FLOAT_EQ(values[2], 2.5F);
  EXPECT_FLOAT_EQ(values[3], 0.0F);
}

TEST_F(OpsTest, RejectsOperandsThatWouldBroadcast) {
  const auto module = Parse(R"mlir(
module {
  %a = tgvc.constant dense<[[1.0, 2.0], [3.0, 4.0]]> : !tgvc.tensor<2x2xf32>
  %b = tgvc.constant dense<[[1.0, 2.0, 3.0], [4.0, 5.0, 6.0]]> : !tgvc.tensor<2x3xf32>
  %sum = "tgvc.add"(%a, %b) : (!tgvc.tensor<2x2xf32>, !tgvc.tensor<2x3xf32>) -> !tgvc.tensor<2x2xf32>
}
)mlir");
  // SameOperandsAndResultType rejects the mismatch at parse time, before the
  // module can exist: 2x3 cannot be read as 2x2.
  EXPECT_FALSE(module);
  EXPECT_NE(diagnostics_.find("requires the same type"), std::string::npos) << diagnostics_;
}

TEST_F(OpsTest, RejectsAnUnknownElementTypeInAConstant) {
  const auto module = Parse(R"mlir(
module {
  %a = tgvc.constant dense<[[1.0, 2.0], [3.0, 4.0]]> : tensor<2x2xf64>
}
)mlir");
  EXPECT_FALSE(module);
  EXPECT_NE(diagnostics_.find("expected element type f32"), std::string::npos) << diagnostics_;
}

TEST_F(OpsTest, RejectsAConstantWhoseShapeIsOutsideTheMatrix) {
  const auto module = Parse(R"mlir(
module {
  %a = tgvc.constant dense<0.0> : !tgvc.tensor<0x0xf32>
}
)mlir");
  EXPECT_FALSE(module);
  EXPECT_NE(diagnostics_.find("positive integer literal"), std::string::npos) << diagnostics_;
}

TEST_F(OpsTest, PrintsTheCustomAssembly) {
  const auto module = Parse(R"mlir(
module {
  %a = tgvc.constant dense<[[1.0, 2.0], [3.0, 4.0]]> : !tgvc.tensor<2x2xf32>
  %b = tgvc.constant dense<[[5.0, 6.0], [7.0, 8.0]]> : !tgvc.tensor<2x2xf32>
  %sum = tgvc.add %a, %b : !tgvc.tensor<2x2xf32>
}
)mlir");
  ASSERT_TRUE(module) << diagnostics_;
  const std::string printed = Print(*module);
  EXPECT_NE(printed.find("tgvc.constant dense<"), std::string::npos) << printed;
  EXPECT_NE(printed.find("tgvc.add %0, %1 : !tgvc.tensor<2x2xf32>"), std::string::npos) << printed;
}

} // namespace
} // namespace tgvc
