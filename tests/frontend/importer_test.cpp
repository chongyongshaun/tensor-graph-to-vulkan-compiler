#include "TGVC/Dialect/TGVC.h"
#include "TGVC/Dialect/TGVCOps.h"
#include "TGVC/Dialect/TGVCTypes.h"
#include "TGVC/Frontend/Diagnostics.h"
#include "TGVC/Frontend/GraphImporter.h"

#include "mlir/Dialect/Func/IR/FuncOps.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/MLIRContext.h"
#include "mlir/IR/Verifier.h"
#include "llvm/Support/raw_ostream.h"

#include <gtest/gtest.h>

#include <fstream>
#include <sstream>
#include <string>

namespace {

using namespace tgvc::frontend;

std::string readFixture(const std::string& relative) {
  std::ifstream file(std::string(TGVC_SOURCE_ROOT) + "/" + relative);
  std::stringstream buffer;
  buffer << file.rdbuf();
  return buffer.str();
}

std::string printModule(mlir::ModuleOp module) {
  std::string text;
  llvm::raw_string_ostream stream(text);
  module.print(stream);
  stream.flush();
  return text;
}

bool contains(const std::string& text, const std::string& needle) {
  return text.find(needle) != std::string::npos;
}

std::string graph(const std::string& inputs, const std::string& ops, const std::string& outputs) {
  return R"({"schema_version":"1.0.0","name":"case","inputs":{)" + inputs + R"(},"ops":[)" + ops +
         R"(],"outputs":[)" + outputs + R"(]})";
}

const std::string kInputs =
    R"("a":{"shape":[2,2],"dtype":"float32"},"b":{"shape":[2,2],"dtype":"float32"})";

class FrontendTest : public ::testing::Test {
protected:
  mlir::MLIRContext context;
};

TEST_F(FrontendTest, ImportsAddGraphFromFixture) {
  ImportResult result = importGraphJson(readFixture("tests/fixtures/add_2x2.json"), &context);
  ASSERT_TRUE(result) << result.error;
  mlir::ModuleOp module = *result.module;
  EXPECT_EQ(module.getSymName(), "add_2x2");
  auto function = module.lookupSymbol<mlir::func::FuncOp>("main");
  ASSERT_TRUE(function != nullptr);
  ASSERT_EQ(function.getNumArguments(), 2u);
  const auto argument = mlir::dyn_cast<tgvc::TensorType>(function.getArgumentTypes().front());
  ASSERT_TRUE(argument != nullptr);
  EXPECT_EQ(argument.getShape(), (llvm::ArrayRef<int64_t>{2, 2}));
  EXPECT_TRUE(mlir::succeeded(mlir::verify(module)));

  auto it = function.getBody().front().begin();
  EXPECT_TRUE(mlir::isa<tgvc::AddOp>(&*it));
  ++it;
  EXPECT_TRUE(mlir::isa<mlir::func::ReturnOp>(&*it));
}

TEST_F(FrontendTest, ImportsEveryOperatorInTheMatrix) {
  ImportResult result =
      importGraphJson(readFixture("tests/frontend/inputs/all_operators.json"), &context);
  ASSERT_TRUE(result) << result.error;
  mlir::ModuleOp module = *result.module;
  EXPECT_TRUE(mlir::succeeded(mlir::verify(module)));
  auto function = module.lookupSymbol<mlir::func::FuncOp>("main");
  ASSERT_TRUE(function != nullptr);

  unsigned constants = 0;
  unsigned adds = 0;
  unsigned muls = 0;
  unsigned relus = 0;
  unsigned matmuls = 0;
  unsigned transposes = 0;
  unsigned reshapes = 0;
  function.walk([&](mlir::Operation* operation) {
    constants += mlir::isa<tgvc::ConstantOp>(operation) ? 1 : 0;
    adds += mlir::isa<tgvc::AddOp>(operation) ? 1 : 0;
    muls += mlir::isa<tgvc::MulOp>(operation) ? 1 : 0;
    relus += mlir::isa<tgvc::ReluOp>(operation) ? 1 : 0;
    matmuls += mlir::isa<tgvc::MatMulOp>(operation) ? 1 : 0;
    transposes += mlir::isa<tgvc::TransposeOp>(operation) ? 1 : 0;
    reshapes += mlir::isa<tgvc::ReshapeOp>(operation) ? 1 : 0;
  });
  EXPECT_EQ(constants, 1u);
  EXPECT_EQ(adds, 1u);
  EXPECT_EQ(muls, 1u);
  EXPECT_EQ(relus, 1u);
  EXPECT_EQ(matmuls, 1u);
  EXPECT_EQ(transposes, 1u);
  EXPECT_EQ(reshapes, 1u);
}

TEST_F(FrontendTest, ImportsAreDeterministic) {
  const std::string json = readFixture("tests/fixtures/add_2x2.json");
  ImportResult first = importGraphJson(json, &context);
  ImportResult second = importGraphJson(json, &context);
  ASSERT_TRUE(first) << first.error;
  ASSERT_TRUE(second) << second.error;
  EXPECT_EQ(printModule(*first.module), printModule(*second.module));
}

TEST_F(FrontendTest, RejectsUnsupportedOperator) {
  ImportResult result = importGraphJson(
      graph(kInputs, R"({"op":"Conv","inputs":["a"],"output":"out"})", R"("a")"), &context);
  EXPECT_FALSE(result);
  EXPECT_TRUE(contains(result.error, "unsupported_operator")) << result.error;
  EXPECT_TRUE(contains(result.error, "case: ops[0].op")) << result.error;
}

TEST_F(FrontendTest, RejectsUnsupportedDtype) {
  const std::string json =
      R"({"schema_version":"1.0.0","name":"case","inputs":{"a":{"shape":[2,2],"dtype":"float16"}},"ops":[{"op":"ReLU","inputs":["a"],"output":"out"}],"outputs":["out"]})";
  ImportResult result = importGraphJson(json, &context);
  EXPECT_FALSE(result);
  EXPECT_TRUE(contains(result.error, "unsupported_dtype")) << result.error;
  EXPECT_TRUE(contains(result.error, "inputs.a.dtype")) << result.error;
}

TEST_F(FrontendTest, RejectsUnsupportedRank) {
  const std::string json =
      R"({"schema_version":"1.0.0","name":"case","inputs":{"a":{"shape":[1,2,3,4,5],"dtype":"float32"}},"ops":[{"op":"ReLU","inputs":["a"],"output":"out"}],"outputs":["out"]})";
  ImportResult result = importGraphJson(json, &context);
  EXPECT_FALSE(result);
  EXPECT_TRUE(contains(result.error, "unsupported_rank")) << result.error;
  EXPECT_TRUE(contains(result.error, "inputs.a.shape")) << result.error;
}

TEST_F(FrontendTest, RejectsDynamicDimensions) {
  for (const std::string& shape : {std::string("null"), std::string("\"N\"")}) {
    const std::string json =
        R"({"schema_version":"1.0.0","name":"case","inputs":{"a":{"shape":[)" + shape +
        R"(,2],"dtype":"float32"}},"ops":[{"op":"ReLU","inputs":["a"],"output":"out"}],"outputs":["out"]})";
    ImportResult result = importGraphJson(json, &context);
    EXPECT_FALSE(result);
    EXPECT_TRUE(contains(result.error, "dynamic_dimension")) << result.error;
    EXPECT_TRUE(contains(result.error, "inputs.a.shape[0]")) << result.error;
  }
}

TEST_F(FrontendTest, RejectsNonPositiveDimension) {
  const std::string json =
      R"({"schema_version":"1.0.0","name":"case","inputs":{"a":{"shape":[0,2],"dtype":"float32"}},"ops":[{"op":"ReLU","inputs":["a"],"output":"out"}],"outputs":["out"]})";
  ImportResult result = importGraphJson(json, &context);
  EXPECT_FALSE(result);
  EXPECT_TRUE(contains(result.error, "malformed_graph")) << result.error;
  EXPECT_TRUE(contains(result.error, "inputs.a.shape[0]")) << result.error;
}

TEST_F(FrontendTest, RejectsBroadcasting) {
  const std::string inputs =
      R"("a":{"shape":[2,2],"dtype":"float32"},"b":{"shape":[2,3],"dtype":"float32"})";
  ImportResult result = importGraphJson(
      graph(inputs, R"({"op":"Add","inputs":["a","b"],"output":"out"})", R"("out")"), &context);
  EXPECT_FALSE(result);
  EXPECT_TRUE(contains(result.error, "malformed_graph")) << result.error;
  EXPECT_TRUE(contains(result.error, "ops[0].inputs")) << result.error;
}

TEST_F(FrontendTest, RejectsUnknownInput) {
  ImportResult result = importGraphJson(
      graph(kInputs, R"({"op":"Add","inputs":["a","missing"],"output":"out"})", R"("out")"),
      &context);
  EXPECT_FALSE(result);
  EXPECT_TRUE(contains(result.error, "malformed_graph")) << result.error;
  EXPECT_TRUE(contains(result.error, "ops[0].inputs[1]")) << result.error;
}

TEST_F(FrontendTest, RejectsDuplicateTensorName) {
  ImportResult result = importGraphJson(
      graph(kInputs, R"({"op":"Add","inputs":["a","b"],"output":"a"})", R"("a")"), &context);
  EXPECT_FALSE(result);
  EXPECT_TRUE(contains(result.error, "malformed_graph")) << result.error;
  EXPECT_TRUE(contains(result.error, "ops[0].output")) << result.error;
}

TEST_F(FrontendTest, RejectsUnexpectedAttribute) {
  ImportResult result = importGraphJson(
      graph(kInputs, R"({"op":"Add","inputs":["a","b"],"output":"out","axis":0})", R"("out")"),
      &context);
  EXPECT_FALSE(result);
  EXPECT_TRUE(contains(result.error, "unsupported_attribute")) << result.error;
  EXPECT_TRUE(contains(result.error, "ops[0].axis")) << result.error;
}

TEST_F(FrontendTest, RejectsUnknownTopLevelField) {
  const std::string json =
      R"({"schema_version":"1.0.0","name":"case","metadata":{},"inputs":{"a":{"shape":[2,2],"dtype":"float32"}},"ops":[{"op":"ReLU","inputs":["a"],"output":"out"}],"outputs":["out"]})";
  ImportResult result = importGraphJson(json, &context);
  EXPECT_FALSE(result);
  EXPECT_TRUE(contains(result.error, "unsupported_attribute")) << result.error;
}

TEST_F(FrontendTest, RejectsUnknownSchemaVersion) {
  const std::string json =
      R"({"schema_version":"2.0.0","name":"case","inputs":{"a":{"shape":[2,2],"dtype":"float32"}},"ops":[{"op":"ReLU","inputs":["a"],"output":"out"}],"outputs":["out"]})";
  ImportResult result = importGraphJson(json, &context);
  EXPECT_FALSE(result);
  EXPECT_TRUE(contains(result.error, "schema_version")) << result.error;
}

TEST_F(FrontendTest, RejectsMalformedJson) {
  ImportResult result = importGraphJson("{\"schema_version\":", &context);
  EXPECT_FALSE(result);
  EXPECT_TRUE(contains(result.error, "malformed_graph")) << result.error;
  EXPECT_TRUE(contains(result.error, "source")) << result.error;
}

TEST_F(FrontendTest, RejectsArityMismatch) {
  ImportResult result = importGraphJson(
      graph(kInputs, R"({"op":"Add","inputs":["a"],"output":"out"})", R"("out")"), &context);
  EXPECT_FALSE(result);
  EXPECT_TRUE(contains(result.error, "malformed_graph")) << result.error;
  EXPECT_TRUE(contains(result.error, "ops[0].inputs")) << result.error;
}

TEST_F(FrontendTest, ResolvesInferredReshapeDimension) {
  const std::string json =
      R"({"schema_version":"1.0.0","name":"case","inputs":{"a":{"shape":[2,3],"dtype":"float32"}},"ops":[{"op":"Reshape","inputs":["a"],"output":"out","shape":[-1,2]}],"outputs":["out"]})";
  ImportResult result = importGraphJson(json, &context);
  ASSERT_TRUE(result) << result.error;
  auto function = result.module->lookupSymbol<mlir::func::FuncOp>("main");
  ASSERT_TRUE(function != nullptr);
  const auto resultType = mlir::dyn_cast<tgvc::TensorType>(function.getResultTypes().front());
  ASSERT_TRUE(resultType != nullptr);
  EXPECT_EQ(resultType.getShape(), (llvm::ArrayRef<int64_t>{3, 2}));
}

TEST_F(FrontendTest, RejectsMultipleInferredReshapeDimensions) {
  const std::string json =
      R"({"schema_version":"1.0.0","name":"case","inputs":{"a":{"shape":[2,3],"dtype":"float32"}},"ops":[{"op":"Reshape","inputs":["a"],"output":"out","shape":[-1,-1]}],"outputs":["out"]})";
  ImportResult result = importGraphJson(json, &context);
  EXPECT_FALSE(result);
  EXPECT_TRUE(contains(result.error, "malformed_graph")) << result.error;
  EXPECT_TRUE(contains(result.error, "ops[0].shape")) << result.error;
}

TEST_F(FrontendTest, RejectsReshapeThatChangesElementCount) {
  const std::string json =
      R"({"schema_version":"1.0.0","name":"case","inputs":{"a":{"shape":[2,3],"dtype":"float32"}},"ops":[{"op":"Reshape","inputs":["a"],"output":"out","shape":[4]}],"outputs":["out"]})";
  ImportResult result = importGraphJson(json, &context);
  EXPECT_FALSE(result);
  EXPECT_TRUE(contains(result.error, "malformed_graph")) << result.error;
  EXPECT_TRUE(contains(result.error, "ops[0].shape")) << result.error;
}

TEST_F(FrontendTest, RejectsDuplicateTransposePermutation) {
  ImportResult result = importGraphJson(
      graph(kInputs, R"({"op":"Transpose","inputs":["a"],"output":"out","perm":[0,0]})",
            R"("out")"),
      &context);
  EXPECT_FALSE(result);
  EXPECT_TRUE(contains(result.error, "malformed_graph")) << result.error;
  EXPECT_TRUE(contains(result.error, "ops[0].perm[1]")) << result.error;
}

TEST_F(FrontendTest, RejectsOutOfRangeTransposePermutation) {
  ImportResult result = importGraphJson(
      graph(kInputs, R"({"op":"Transpose","inputs":["a"],"output":"out","perm":[0,2]})",
            R"("out")"),
      &context);
  EXPECT_FALSE(result);
  EXPECT_TRUE(contains(result.error, "malformed_graph")) << result.error;
  EXPECT_TRUE(contains(result.error, "ops[0].perm[1]")) << result.error;
}

TEST_F(FrontendTest, RejectsWrongLengthTransposePermutation) {
  ImportResult result = importGraphJson(
      graph(kInputs, R"({"op":"Transpose","inputs":["a"],"output":"out","perm":[0]})", R"("out")"),
      &context);
  EXPECT_FALSE(result);
  EXPECT_TRUE(contains(result.error, "malformed_graph")) << result.error;
  EXPECT_TRUE(contains(result.error, "ops[0].perm")) << result.error;
}

TEST_F(FrontendTest, RejectsMatMulInnerDimensionMismatch) {
  const std::string inputs =
      R"("a":{"shape":[2,2],"dtype":"float32"},"b":{"shape":[3,2],"dtype":"float32"})";
  ImportResult result = importGraphJson(
      graph(inputs, R"({"op":"MatMul","inputs":["a","b"],"output":"out"})", R"("out")"), &context);
  EXPECT_FALSE(result);
  EXPECT_TRUE(contains(result.error, "malformed_graph")) << result.error;
  EXPECT_TRUE(contains(result.error, "ops[0].inputs")) << result.error;
}

TEST_F(FrontendTest, RejectsRankOneMatMulOperand) {
  const std::string inputs =
      R"("a":{"shape":[2,2],"dtype":"float32"},"b":{"shape":[2],"dtype":"float32"})";
  ImportResult result = importGraphJson(
      graph(inputs, R"({"op":"MatMul","inputs":["a","b"],"output":"out"})", R"("out")"), &context);
  EXPECT_FALSE(result);
  EXPECT_TRUE(contains(result.error, "unsupported_rank")) << result.error;
}

TEST_F(FrontendTest, RejectsConstantLiteralCountMismatch) {
  ImportResult result = importGraphJson(
      graph(kInputs, R"({"op":"Constant","output":"out","shape":[2,2],"value":[1,2,3]})",
            R"("out")"),
      &context);
  EXPECT_FALSE(result);
  EXPECT_TRUE(contains(result.error, "malformed_graph")) << result.error;
  EXPECT_TRUE(contains(result.error, "ops[0].value")) << result.error;
}

TEST_F(FrontendTest, RejectsNonNumericConstantLiteral) {
  ImportResult result = importGraphJson(
      graph(kInputs, R"({"op":"Constant","output":"out","shape":[2,2],"value":["x",1,2,3]})",
            R"("out")"),
      &context);
  EXPECT_FALSE(result);
  EXPECT_TRUE(contains(result.error, "unsupported_dtype")) << result.error;
  EXPECT_TRUE(contains(result.error, "ops[0].value[0]")) << result.error;
}

TEST_F(FrontendTest, RejectsUnknownOutput) {
  ImportResult result = importGraphJson(
      graph(kInputs, R"({"op":"Add","inputs":["a","b"],"output":"out"})", R"("missing")"),
      &context);
  EXPECT_FALSE(result);
  EXPECT_TRUE(contains(result.error, "malformed_graph")) << result.error;
  EXPECT_TRUE(contains(result.error, "outputs[0]")) << result.error;
}

} // namespace
