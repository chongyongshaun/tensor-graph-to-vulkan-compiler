// The shape rules of the MVP matrix, tested directly.
//
// The operation verifiers call these functions, so a case here is also a case
// for the verifier; the dialect tests still cover the user-facing diagnostics.
#include "TGVC/Dialect/Inference.h"

#include "mlir/IR/Diagnostics.h"
#include "mlir/IR/MLIRContext.h"
#include "llvm/ADT/SmallVector.h"
#include "gtest/gtest.h"

#include <string>

namespace tgvc {
namespace {

class InferenceTest : public ::testing::Test {
protected:
  InferenceTest() : context_(mlir::MLIRContext::Threading::DISABLED) {}

  // Runs a rule with the diagnostics captured, so a rejection can be asserted
  // on its message rather than on a return code alone.
  template <typename Callable> mlir::LogicalResult Capture(Callable&& callable) {
    diagnostics_.clear();
    mlir::ScopedDiagnosticHandler handler(&context_, [this](mlir::Diagnostic& diagnostic) {
      diagnostics_ += diagnostic.str() + "\n";
      return mlir::success();
    });
    return callable();
  }

  mlir::Location loc() {
    return mlir::UnknownLoc::get(&context_);
  }

  // The rule wrappers emit through the context above, so each case asserts on
  // the emitted message as well as on the result.
  void ExpectAccept(mlir::LogicalResult result) {
    EXPECT_TRUE(mlir::succeeded(result));
  }
  void ExpectReject(mlir::LogicalResult result, const std::string& expected) {
    EXPECT_TRUE(mlir::failed(result));
    EXPECT_NE(diagnostics_.find(expected), std::string::npos) << diagnostics_;
  }

  mlir::MLIRContext context_;
  std::string diagnostics_;
};

TEST_F(InferenceTest, ElementwiseAcceptsIdenticalShapes) {
  ExpectAccept(Capture([&] { return checkIdenticalShapes(loc(), {2, 2}, {2, 2}, {2, 2}); }));
}

TEST_F(InferenceTest, ElementwiseRejectsBroadcasting) {
  ExpectReject(Capture([&] { return checkIdenticalShapes(loc(), {2, 2}, {1, 2}, {2, 2}); }),
               "broadcasting is not part of the frozen matrix");
}

TEST_F(InferenceTest, ElementwiseRejectsAResultThatDiffers) {
  ExpectReject(Capture([&] { return checkIdenticalShapes(loc(), {2, 2}, {2, 2}, {4}); }),
               "result shape must be");
}

TEST_F(InferenceTest, MatMulAcceptsRankTwo) {
  ExpectAccept(Capture([&] { return checkMatMulShape(loc(), {2, 3}, {3, 2}, {2, 2}); }));
}

TEST_F(InferenceTest, MatMulRejectsRankThree) {
  ExpectReject(Capture([&] { return checkMatMulShape(loc(), {1, 2, 2}, {2, 2}, {1, 2, 2}); }),
               "matmul takes rank-2 tensors");
}

TEST_F(InferenceTest, MatMulRejectsMismatchedInnerDimensions) {
  ExpectReject(Capture([&] { return checkMatMulShape(loc(), {2, 2}, {3, 2}, {2, 2}); }),
               "inner dimensions disagree");
}

TEST_F(InferenceTest, MatMulRejectsAnImpossibleResultShape) {
  ExpectReject(Capture([&] { return checkMatMulShape(loc(), {2, 3}, {3, 2}, {3, 2}); }),
               "result shape must be");
}

TEST_F(InferenceTest, ReshapeAcceptsTheSameElementCount) {
  ExpectAccept(Capture([&] { return checkReshapeShape(loc(), {2, 2}, {4}); }));
}

TEST_F(InferenceTest, ReshapeRejectsADifferentElementCount) {
  ExpectReject(Capture([&] { return checkReshapeShape(loc(), {2, 2}, {5}); }), "element count");
}

TEST_F(InferenceTest, TransposeAcceptsACompletePermutation) {
  ExpectAccept(Capture([&] { return checkTransposeShape(loc(), {2, 3}, {1, 0}, {3, 2}); }));
}

TEST_F(InferenceTest, TransposeRejectsAnIncompletePermutation) {
  ExpectReject(Capture([&] { return checkTransposeShape(loc(), {2, 2}, {0}, {2, 2}); }),
               "must name every dimension");
}

TEST_F(InferenceTest, TransposeRejectsARepeatedEntry) {
  ExpectReject(Capture([&] { return checkTransposeShape(loc(), {2, 2}, {0, 0}, {2, 2}); }),
               "repeats");
}

TEST_F(InferenceTest, TransposeRejectsAnOutOfRangeEntry) {
  ExpectReject(Capture([&] { return checkTransposeShape(loc(), {2, 2}, {0, 2}, {2, 2}); }),
               "out of range");
}

TEST_F(InferenceTest, ElementCountOfARankFourShape) {
  EXPECT_EQ(elementCount({2, 3, 4, 2}), 48);
}

} // namespace
} // namespace tgvc
