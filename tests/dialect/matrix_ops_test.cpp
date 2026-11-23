// MatMul, Reshape and Transpose: the shape contracts that are easy to get
// wrong, so every rejection is checked against its exact message.
#include "TGVC/Dialect/TGVC.h"
#include "TGVC/Dialect/TGVCOps.h"
#include "TGVC/Dialect/TGVCTypes.h"

#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/Diagnostics.h"
#include "mlir/IR/MLIRContext.h"
#include "mlir/IR/Verifier.h"
#include "mlir/Parser/Parser.h"
#include "llvm/Support/raw_ostream.h"
#include "gtest/gtest.h"

#include <string>

namespace tgvc {
namespace {

class MatrixOpsTest : public ::testing::Test {
protected:
  MatrixOpsTest() : context_(mlir::MLIRContext::Threading::DISABLED) {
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

  // A module is valid when it parses and verifies.
  void ExpectValid(const std::string& source) {
    const auto module = Parse(source);
    ASSERT_TRUE(module) << diagnostics_;
    EXPECT_TRUE(mlir::succeeded(mlir::verify(*module))) << diagnostics_;
  }

  // A module is rejected when parsing or verification refuses it, and the
  // message has to say why.
  void ExpectRejected(const std::string& source, const std::string& expected) {
    const auto module = Parse(source);
    if (module && mlir::succeeded(mlir::verify(*module))) {
      ADD_FAILURE() << "expected a rejection containing '" << expected
                    << "', but the module verified";
      return;
    }
    EXPECT_NE(diagnostics_.find(expected), std::string::npos) << diagnostics_;
  }

  mlir::MLIRContext context_;
  std::string diagnostics_;
};

TEST_F(MatrixOpsTest, MultipliesA2x3ByA3x2) {
  ExpectValid(R"mlir(
module {
  %a = tgvc.constant dense<[[1.0, 2.0, 3.0], [4.0, 5.0, 6.0]]> : !tgvc.tensor<2x3xf32>
  %b = tgvc.constant dense<[[7.0, 8.0], [9.0, 10.0], [11.0, 12.0]]> : !tgvc.tensor<3x2xf32>
  %c = tgvc.matmul %a, %b : !tgvc.tensor<2x3xf32>, !tgvc.tensor<3x2xf32> -> !tgvc.tensor<2x2xf32>
}
)mlir");
}

TEST_F(MatrixOpsTest, RejectsMatMulWithMismatchedInnerDimensions) {
  ExpectRejected(R"mlir(
module {
  %a = tgvc.constant dense<[[1.0, 2.0], [3.0, 4.0]]> : !tgvc.tensor<2x2xf32>
  %b = tgvc.constant dense<[[1.0, 2.0], [3.0, 4.0], [5.0, 6.0]]> : !tgvc.tensor<3x2xf32>
  %c = tgvc.matmul %a, %b : !tgvc.tensor<2x2xf32>, !tgvc.tensor<3x2xf32> -> !tgvc.tensor<2x2xf32>
}
)mlir",
                 "inner dimensions disagree");
}

TEST_F(MatrixOpsTest, RejectsMatMulOnRankThreeTensors) {
  ExpectRejected(R"mlir(
module {
  %a = tgvc.constant dense<[[[1.0, 2.0], [3.0, 4.0]]]> : !tgvc.tensor<1x2x2xf32>
  %b = tgvc.constant dense<[[1.0, 2.0], [3.0, 4.0]]> : !tgvc.tensor<2x2xf32>
  %c = tgvc.matmul %a, %b : !tgvc.tensor<1x2x2xf32>, !tgvc.tensor<2x2xf32> -> !tgvc.tensor<1x2x2xf32>
}
)mlir",
                 "matmul takes rank-2 tensors");
}

TEST_F(MatrixOpsTest, RejectsAResultShapeThatMatMulCannotProduce) {
  ExpectRejected(R"mlir(
module {
  %a = tgvc.constant dense<[[1.0, 2.0], [3.0, 4.0]]> : !tgvc.tensor<2x2xf32>
  %b = tgvc.constant dense<[[1.0, 2.0], [3.0, 4.0]]> : !tgvc.tensor<2x2xf32>
  %c = tgvc.matmul %a, %b : !tgvc.tensor<2x2xf32>, !tgvc.tensor<2x2xf32> -> !tgvc.tensor<4x1xf32>
}
)mlir",
                 "result shape must be");
}

TEST_F(MatrixOpsTest, ReshapesWithoutChangingTheElementCount) {
  ExpectValid(R"mlir(
module {
  %a = tgvc.constant dense<[[1.0, 2.0], [3.0, 4.0]]> : !tgvc.tensor<2x2xf32>
  %flat = tgvc.reshape %a : !tgvc.tensor<2x2xf32> -> !tgvc.tensor<4xf32>
}
)mlir");
}

TEST_F(MatrixOpsTest, RejectsAReshapeThatChangesTheElementCount) {
  ExpectRejected(R"mlir(
module {
  %a = tgvc.constant dense<[[1.0, 2.0], [3.0, 4.0]]> : !tgvc.tensor<2x2xf32>
  %bad = tgvc.reshape %a : !tgvc.tensor<2x2xf32> -> !tgvc.tensor<5xf32>
}
)mlir",
                 "element count");
}

TEST_F(MatrixOpsTest, TransposesWithACompletePermutation) {
  ExpectValid(R"mlir(
module {
  %a = tgvc.constant dense<[[1.0, 2.0, 3.0], [4.0, 5.0, 6.0]]> : !tgvc.tensor<2x3xf32>
  %t = tgvc.transpose %a {perm = array<i64: 1, 0>} : !tgvc.tensor<2x3xf32> -> !tgvc.tensor<3x2xf32>
}
)mlir");
}

TEST_F(MatrixOpsTest, RejectsAnIncompletePermutation) {
  ExpectRejected(R"mlir(
module {
  %a = tgvc.constant dense<[[1.0, 2.0], [3.0, 4.0]]> : !tgvc.tensor<2x2xf32>
  %t = tgvc.transpose %a {perm = array<i64: 0>} : !tgvc.tensor<2x2xf32> -> !tgvc.tensor<2x2xf32>
}
)mlir",
                 "must name every dimension");
}

TEST_F(MatrixOpsTest, RejectsARepeatedPermutationEntry) {
  ExpectRejected(R"mlir(
module {
  %a = tgvc.constant dense<[[1.0, 2.0], [3.0, 4.0]]> : !tgvc.tensor<2x2xf32>
  %t = tgvc.transpose %a {perm = array<i64: 0, 0>} : !tgvc.tensor<2x2xf32> -> !tgvc.tensor<2x2xf32>
}
)mlir",
                 "repeats");
}

TEST_F(MatrixOpsTest, RejectsAnOutOfRangePermutationEntry) {
  ExpectRejected(R"mlir(
module {
  %a = tgvc.constant dense<[[1.0, 2.0], [3.0, 4.0]]> : !tgvc.tensor<2x2xf32>
  %t = tgvc.transpose %a {perm = array<i64: 0, 2>} : !tgvc.tensor<2x2xf32> -> !tgvc.tensor<2x2xf32>
}
)mlir",
                 "out of range");
}

TEST_F(MatrixOpsTest, RejectsATransposeWhoseResultShapeIgnoresThePermutation) {
  ExpectRejected(R"mlir(
module {
  %a = tgvc.constant dense<[[1.0, 2.0, 3.0], [4.0, 5.0, 6.0]]> : !tgvc.tensor<2x3xf32>
  %t = tgvc.transpose %a {perm = array<i64: 1, 0>} : !tgvc.tensor<2x3xf32> -> !tgvc.tensor<2x3xf32>
}
)mlir",
                 "result shape must be");
}

} // namespace
} // namespace tgvc
