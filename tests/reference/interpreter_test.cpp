#include "TGVC/Dialect/TGVC.h"
#include "TGVC/Dialect/TGVCTypes.h"
#include "TGVC/Frontend/GraphImporter.h"
#include "TGVC/Reference/Interpreter.h"

#include "mlir/Dialect/Func/IR/FuncOps.h"
#include "mlir/IR/Builders.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/MLIRContext.h"
#include "mlir/IR/Verifier.h"
#include "mlir/Parser/Parser.h"

#include <gtest/gtest.h>

#include <string>
#include <vector>

namespace {

std::string graph(const std::string& inputs, const std::string& ops, const std::string& outputs) {
  return R"({"schema_version":"1.0.0","seed":1,"name":"graph","inputs":)" + inputs + R"(,"ops":)" +
         ops + R"(,"outputs":)" + outputs + "}";
}

class InterpreterTest : public ::testing::Test {
protected:
  mlir::MLIRContext context;

  InterpreterTest() {
    context.getOrLoadDialect<tgvc::TGVCDialect>();
    context.getOrLoadDialect<mlir::func::FuncDialect>();
  }

  mlir::OwningOpRef<mlir::ModuleOp> import(const std::string& json) {
    tgvc::frontend::ImportResult imported = tgvc::frontend::importGraphJson(json, &context);
    EXPECT_TRUE(imported) << imported.error;
    return std::move(imported.module);
  }
};

TEST_F(InterpreterTest, EvaluatesAdd) {
  auto module = import(
      graph(R"({"a":{"shape":[2,2],"dtype":"float32"},"b":{"shape":[2,2],"dtype":"float32"}})",
            R"([{"op":"Add","inputs":["a","b"],"output":"sum"}])", R"(["sum"])"));
  tgvc::reference::Result result =
      tgvc::reference::evaluate(module.get(), {{{2, 2}, {1, 2, 3, 4}}, {{2, 2}, {4, 5, 6, 7}}});
  ASSERT_TRUE(result) << result.error;
  ASSERT_EQ(result.outputs.size(), 1U);
  EXPECT_EQ(result.outputs[0].values, (std::vector<float>{5, 7, 9, 11}));
}

TEST_F(InterpreterTest, EvaluatesMul) {
  auto module = import(
      graph(R"({"a":{"shape":[2,2],"dtype":"float32"},"b":{"shape":[2,2],"dtype":"float32"}})",
            R"([{"op":"Mul","inputs":["a","b"],"output":"prod"}])", R"(["prod"])"));
  tgvc::reference::Result result =
      tgvc::reference::evaluate(module.get(), {{{2, 2}, {1, 2, 3, 4}}, {{2, 2}, {5, 6, 7, 8}}});
  ASSERT_TRUE(result) << result.error;
  EXPECT_EQ(result.outputs[0].values, (std::vector<float>{5, 12, 21, 32}));
}

TEST_F(InterpreterTest, EvaluatesRelu) {
  auto module = import(graph(R"({"a":{"shape":[4],"dtype":"float32"}})",
                             R"([{"op":"ReLU","inputs":["a"],"output":"out"}])", R"(["out"])"));
  tgvc::reference::Result result = tgvc::reference::evaluate(module.get(), {{{4}, {-1, 0, 2, -3}}});
  ASSERT_TRUE(result) << result.error;
  EXPECT_EQ(result.outputs[0].values, (std::vector<float>{0, 0, 2, 0}));
}

TEST_F(InterpreterTest, EvaluatesMatMul) {
  auto module = import(
      graph(R"({"a":{"shape":[2,2],"dtype":"float32"},"b":{"shape":[2,2],"dtype":"float32"}})",
            R"([{"op":"MatMul","inputs":["a","b"],"output":"out"}])", R"(["out"])"));
  tgvc::reference::Result result =
      tgvc::reference::evaluate(module.get(), {{{2, 2}, {1, 2, 3, 4}}, {{2, 2}, {5, 6, 7, 8}}});
  ASSERT_TRUE(result) << result.error;
  EXPECT_EQ(result.outputs[0].values, (std::vector<float>{19, 22, 43, 50}));
}

TEST_F(InterpreterTest, EvaluatesReshape) {
  auto module = import(graph(R"({"a":{"shape":[2,2],"dtype":"float32"}})",
                             R"([{"op":"Reshape","inputs":["a"],"output":"out","shape":[4]}])",
                             R"(["out"])"));
  tgvc::reference::Result result =
      tgvc::reference::evaluate(module.get(), {{{2, 2}, {1, 2, 3, 4}}});
  ASSERT_TRUE(result) << result.error;
  EXPECT_EQ(result.outputs[0].shape, (std::vector<int64_t>{4}));
  EXPECT_EQ(result.outputs[0].values, (std::vector<float>{1, 2, 3, 4}));
}

TEST_F(InterpreterTest, EvaluatesTranspose) {
  auto module = import(graph(R"({"a":{"shape":[2,2],"dtype":"float32"}})",
                             R"([{"op":"Transpose","inputs":["a"],"output":"out","perm":[1,0]}])",
                             R"(["out"])"));
  tgvc::reference::Result result =
      tgvc::reference::evaluate(module.get(), {{{2, 2}, {1, 2, 3, 4}}});
  ASSERT_TRUE(result) << result.error;
  EXPECT_EQ(result.outputs[0].values, (std::vector<float>{1, 3, 2, 4}));
}

TEST_F(InterpreterTest, EvaluatesConstant) {
  auto module = import(graph(R"({"a":{"shape":[2,2],"dtype":"float32"}})",
                             R"([{"op":"Constant","output":"c","shape":[2,2],"value":[1,2,3,4]},
          {"op":"Add","inputs":["a","c"],"output":"out"}])",
                             R"(["out"])"));
  tgvc::reference::Result result =
      tgvc::reference::evaluate(module.get(), {{{2, 2}, {10, 20, 30, 40}}});
  ASSERT_TRUE(result) << result.error;
  EXPECT_EQ(result.outputs[0].values, (std::vector<float>{11, 22, 33, 44}));
}

TEST_F(InterpreterTest, DumpsIntermediates) {
  auto module = import(
      graph(R"({"a":{"shape":[2,2],"dtype":"float32"},"b":{"shape":[2,2],"dtype":"float32"}})",
            R"([{"op":"Add","inputs":["a","b"],"output":"sum"}])", R"(["sum"])"));
  tgvc::reference::Result result = tgvc::reference::evaluate(
      module.get(), {{{2, 2}, {1, 2, 3, 4}}, {{2, 2}, {4, 5, 6, 7}}}, true);
  ASSERT_TRUE(result) << result.error;
  EXPECT_NE(result.dump.find("%0 = tgvc.add [5, 7, 9, 11]"), std::string::npos) << result.dump;
}

TEST_F(InterpreterTest, RejectsInputShapeMismatch) {
  auto module = import(
      graph(R"({"a":{"shape":[2,2],"dtype":"float32"},"b":{"shape":[2,2],"dtype":"float32"}})",
            R"([{"op":"Add","inputs":["a","b"],"output":"sum"}])", R"(["sum"])"));
  tgvc::reference::Result result = tgvc::reference::evaluate(
      module.get(), {{{2, 3}, {1, 2, 3, 4, 5, 6}}, {{2, 2}, {4, 5, 6, 7}}});
  EXPECT_FALSE(result);
  EXPECT_NE(result.error.find("shape does not match"), std::string::npos) << result.error;
}

TEST_F(InterpreterTest, RejectsWrongInputCount) {
  auto module = import(
      graph(R"({"a":{"shape":[2,2],"dtype":"float32"},"b":{"shape":[2,2],"dtype":"float32"}})",
            R"([{"op":"Add","inputs":["a","b"],"output":"sum"}])", R"(["sum"])"));
  tgvc::reference::Result result =
      tgvc::reference::evaluate(module.get(), {{{2, 2}, {1, 2, 3, 4}}});
  EXPECT_FALSE(result);
  EXPECT_NE(result.error.find("expects 2 inputs"), std::string::npos) << result.error;
}

TEST_F(InterpreterTest, RejectsValueCountMismatch) {
  auto module = import(graph(R"({"a":{"shape":[2,2],"dtype":"float32"}})",
                             R"([{"op":"ReLU","inputs":["a"],"output":"out"}])", R"(["out"])"));
  tgvc::reference::Result result = tgvc::reference::evaluate(module.get(), {{{2, 2}, {1, 2, 3}}});
  EXPECT_FALSE(result);
  EXPECT_NE(result.error.find("value count does not match"), std::string::npos) << result.error;
}

TEST_F(InterpreterTest, RejectsUnverifiedModule) {
  mlir::OpBuilder builder(&context);
  mlir::ModuleOp module = mlir::ModuleOp::create(builder.getUnknownLoc());
  builder.setInsertionPointToStart(module.getBody());
  auto lhsType = tgvc::TensorType::get(&context, {2, 2}, builder.getF32Type());
  auto rhsType = tgvc::TensorType::get(&context, {2, 3}, builder.getF32Type());
  auto resultType = tgvc::TensorType::get(&context, {2, 2}, builder.getF32Type());
  auto function = mlir::func::FuncOp::create(
      builder.getUnknownLoc(), "main", builder.getFunctionType({lhsType, rhsType}, {resultType}));
  module.push_back(function);
  mlir::Block* block = function.addEntryBlock();
  builder.setInsertionPointToStart(block);
  mlir::OperationState state(builder.getUnknownLoc(), "tgvc.add");
  state.addOperands({block->getArgument(0), block->getArgument(1)});
  state.addTypes(resultType);
  mlir::Operation* add = builder.create(state);
  builder.create<mlir::func::ReturnOp>(builder.getUnknownLoc(), add->getResult(0));

  tgvc::reference::Result result = tgvc::reference::evaluate(module, {});
  EXPECT_FALSE(result);
  EXPECT_NE(result.error.find("has not passed verification"), std::string::npos) << result.error;
}

TEST_F(InterpreterTest, RejectsUnsupportedOperations) {
  auto module = mlir::parseSourceString<mlir::ModuleOp>(R"mlir(
module {
  func.func private @identity(!tgvc.tensor<2x2xf32>) -> !tgvc.tensor<2x2xf32>
  func.func @main(%a: !tgvc.tensor<2x2xf32>) -> !tgvc.tensor<2x2xf32> {
    %0 = func.call @identity(%a) : (!tgvc.tensor<2x2xf32>) -> !tgvc.tensor<2x2xf32>
    return %0 : !tgvc.tensor<2x2xf32>
  }
}
)mlir",
                                                        &context);
  ASSERT_TRUE(module.get() != nullptr);
  ASSERT_TRUE(mlir::succeeded(mlir::verify(*module)));
  tgvc::reference::Result result =
      tgvc::reference::evaluate(module.get(), {{{2, 2}, {1, 2, 3, 4}}});
  EXPECT_FALSE(result);
  EXPECT_NE(result.error.find("unsupported operation"), std::string::npos) << result.error;
}

} // namespace
