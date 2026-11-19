#include "TGVC/Dialect/TGVC.h"
#include "TGVC/Dialect/TGVCAttrs.h"
#include "TGVC/Dialect/TGVCTypes.h"

#include "gtest/gtest.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/Diagnostics.h"
#include "mlir/IR/MLIRContext.h"
#include "mlir/Parser/Parser.h"
#include "llvm/Support/raw_ostream.h"

#include <string>
#include <vector>

namespace {

class DialectTest : public ::testing::Test {
 protected:
  void SetUp() override {
    context_.getOrLoadDialect<tgvc::TGVCDialect>();
    context_.allowUnregisteredDialects(true);
  }

  // Parses `source`, collecting every diagnostic the parser emits.
  mlir::OwningOpRef<mlir::ModuleOp> Parse(llvm::StringRef source,
                                          std::vector<std::string>* diagnostics = nullptr) {
    mlir::ScopedDiagnosticHandler handler(
        &context_, [diagnostics](mlir::Diagnostic& diagnostic) {
          if (diagnostics != nullptr) {
            diagnostics->push_back(diagnostic.str());
          }
        });
    return mlir::parseSourceString<mlir::ModuleOp>(source, mlir::ParserConfig(&context_));
  }

  static std::string Print(mlir::ModuleOp module) {
    std::string text;
    llvm::raw_string_ostream os(text);
    module.print(os);
    os.flush();
    return text;
  }

  mlir::MLIRContext context_;
};

// `!tgvc.tensor<2x2xf32>` carries its shape and element type, so the invariants
// of the frozen matrix live in the IR rather than in a verifier's memory.
TEST_F(DialectTest, TensorTypeCarriesShapeAndElementType) {
  const auto type = tgvc::TensorType::get(&context_, {2, 3}, mlir::Float32Type::get(&context_));
  EXPECT_EQ(type.getRank(), 2);
  EXPECT_EQ(type.getShape()[0], 2);
  EXPECT_EQ(type.getShape()[1], 3);
  EXPECT_EQ(type.getNumElements(), 6);
  EXPECT_TRUE(type.getElementType().isF32());
}

TEST_F(DialectTest, TensorTypeRejectsShapesOutsideTheFrozenMatrix) {
  using tgvc::TensorType;
  EXPECT_FALSE(TensorType::isValidShape({}));                  // rank 0
  EXPECT_FALSE(TensorType::isValidShape({1, 1, 1, 1, 1}));     // rank 5
  EXPECT_FALSE(TensorType::isValidShape({0, 2}));              // zero dimension
  EXPECT_FALSE(TensorType::isValidShape({-3, 2}));             // negative dimension
  EXPECT_FALSE(TensorType::isValidShape({4097, 4096}));        // 16 781 312 elements
  EXPECT_TRUE(TensorType::isValidShape({4096, 4096}));         // exactly 16 777 216
}

TEST_F(DialectTest, ElementCountRefusesOverflow) {
  using tgvc::TensorType;
  EXPECT_EQ(TensorType::elementCount({2, 2}), 4);
  EXPECT_EQ(TensorType::elementCount({}), -1);
  EXPECT_EQ(TensorType::elementCount({0, 2}), -1);
  // 2^32 * 2^32 overflows int64; the count must report failure, not wrap.
  EXPECT_EQ(TensorType::elementCount({1LL << 32, 1LL << 32}), -1);
}

TEST_F(DialectTest, LayoutAttributeRoundTripsItsSyntax) {
  const auto layout = tgvc::LayoutAttr::get(&context_, tgvc::LayoutAttr::Layout::ColumnMajor);
  EXPECT_EQ(tgvc::LayoutAttr::stringify(layout.getLayout()), "column_major");
  EXPECT_EQ(tgvc::LayoutAttr::parse("row_major"), tgvc::LayoutAttr::Layout::RowMajor);
  EXPECT_EQ(tgvc::LayoutAttr::parse("column_major"), tgvc::LayoutAttr::Layout::ColumnMajor);
  EXPECT_EQ(tgvc::LayoutAttr::parse("weird"), std::nullopt);
}

TEST_F(DialectTest, ParsesAndPrintsTensorTypes) {
  auto module = Parse(R"(module { "test.use"() : () -> !tgvc.tensor<2x3xf32> })");
  ASSERT_TRUE(module);
  EXPECT_NE(Print(*module).find("!tgvc.tensor<2x3xf32>"), std::string::npos);
}

TEST_F(DialectTest, ParsesLayoutAttributes) {
  auto module = Parse(R"(module {
    "test.use"() {layout = #tgvc.layout<column_major>} : () -> ()
  })");
  ASSERT_TRUE(module);
  EXPECT_NE(Print(*module).find("#tgvc.layout<column_major>"), std::string::npos);
}

// Each rejection is asserted on its message, not just on failure: a compiler
// that refuses the right input for the wrong reason is still wrong.
TEST_F(DialectTest, RejectsDynamicDimensionsWithAStaticShapeMessage) {
  std::vector<std::string> messages;
  EXPECT_FALSE(Parse(R"(module { "t"() : () -> !tgvc.tensor<?xf32> })", &messages));
  ASSERT_FALSE(messages.empty());
  EXPECT_NE(messages.front().find("expected static shape"), std::string::npos);
}

TEST_F(DialectTest, RejectsRankAboveFour) {
  std::vector<std::string> messages;
  EXPECT_FALSE(Parse(R"(module { "t"() : () -> !tgvc.tensor<1x1x1x1x1xf32> })", &messages));
  ASSERT_FALSE(messages.empty());
  EXPECT_NE(messages.front().find("expected a rank between 1 and 4, got 5"), std::string::npos);
}

TEST_F(DialectTest, RejectsAZeroDimension) {
  std::vector<std::string> messages;
  EXPECT_FALSE(Parse(R"(module { "t"() : () -> !tgvc.tensor<0x2xf32> })", &messages));
  ASSERT_FALSE(messages.empty());
  EXPECT_NE(messages.front().find("dimension 0 is not a positive integer literal"),
            std::string::npos);
}

TEST_F(DialectTest, RejectsAnOversizedTensor) {
  std::vector<std::string> messages;
  EXPECT_FALSE(Parse(R"(module { "t"() : () -> !tgvc.tensor<4097x4096xf32> })", &messages));
  ASSERT_FALSE(messages.empty());
  EXPECT_NE(messages.front().find("exceeding the limit of 16777216"), std::string::npos);
}

TEST_F(DialectTest, RejectsNonFloat32ElementTypes) {
  std::vector<std::string> messages;
  EXPECT_FALSE(Parse(R"(module { "t"() : () -> !tgvc.tensor<2x2xf64> })", &messages));
  ASSERT_FALSE(messages.empty());
  EXPECT_NE(messages.front().find("expected element type f32"), std::string::npos);
}

TEST_F(DialectTest, RejectsUnknownLayouts) {
  std::vector<std::string> messages;
  EXPECT_FALSE(Parse(R"(module { "t"() {l = #tgvc.layout<weird>} : () -> () })", &messages));
  ASSERT_FALSE(messages.empty());
  EXPECT_NE(messages.front().find("unknown layout 'weird'"), std::string::npos);
}

}  // namespace
