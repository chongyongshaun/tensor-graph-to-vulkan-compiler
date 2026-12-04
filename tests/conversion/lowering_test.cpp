#include "TGVC/Conversion/LowerToLinalg.h"
#include "TGVC/Dialect/TGVC.h"
#include "TGVC/Dialect/TGVCOps.h"
#include "TGVC/Dialect/TGVCTypes.h"
#include "TGVC/Frontend/GraphImporter.h"

#include "mlir/Dialect/Arith/IR/Arith.h"
#include "mlir/Dialect/Func/IR/FuncOps.h"
#include "mlir/Dialect/Linalg/IR/Linalg.h"
#include "mlir/Dialect/Tensor/IR/Tensor.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/BuiltinTypes.h"
#include "mlir/IR/MLIRContext.h"
#include "mlir/IR/Verifier.h"
#include "mlir/Pass/PassManager.h"

#include <gtest/gtest.h>

#include <string>

namespace {

std::string addGraph() {
  return R"({
    "schema_version": "1.0.0",
    "seed": 1,
    "name": "add_graph",
    "inputs": {
      "a": { "shape": [2, 2], "dtype": "float32" },
      "b": { "shape": [2, 2], "dtype": "float32" }
    },
    "ops": [
      { "op": "Add", "inputs": ["a", "b"], "output": "sum" }
    ],
    "outputs": ["sum"]
  })";
}

std::string mulGraph() {
  return R"({
    "schema_version": "1.0.0",
    "seed": 1,
    "name": "mul_graph",
    "inputs": {
      "a": { "shape": [2, 2], "dtype": "float32" },
      "b": { "shape": [2, 2], "dtype": "float32" }
    },
    "ops": [
      { "op": "Mul", "inputs": ["a", "b"], "output": "product" }
    ],
    "outputs": ["product"]
  })";
}

std::string reluGraph() {
  return R"({
    "schema_version": "1.0.0",
    "seed": 1,
    "name": "relu_graph",
    "inputs": {
      "a": { "shape": [2, 2], "dtype": "float32" }
    },
    "ops": [
      { "op": "ReLU", "inputs": ["a"], "output": "act" }
    ],
    "outputs": ["act"]
  })";
}

std::string matmulGraph() {
  return R"({
    "schema_version": "1.0.0",
    "seed": 1,
    "name": "matmul_graph",
    "inputs": {
      "a": { "shape": [2, 2], "dtype": "float32" },
      "b": { "shape": [2, 2], "dtype": "float32" }
    },
    "ops": [
      { "op": "MatMul", "inputs": ["a", "b"], "output": "product" }
    ],
    "outputs": ["product"]
  })";
}

std::string oddGraph() {
  return R"({
    "schema_version": "1.0.0",
    "seed": 1,
    "name": "odd_graph",
    "inputs": {
      "a": { "shape": [3, 5], "dtype": "float32" },
      "b": { "shape": [3, 5], "dtype": "float32" }
    },
    "ops": [
      { "op": "Add", "inputs": ["a", "b"], "output": "sum" }
    ],
    "outputs": ["sum"]
  })";
}

class ConversionTest : public ::testing::Test {
protected:
  mlir::MLIRContext context;

  ConversionTest() {
    context.getOrLoadDialect<tgvc::TGVCDialect>();
    context.getOrLoadDialect<mlir::func::FuncDialect>();
    context.getOrLoadDialect<mlir::linalg::LinalgDialect>();
    context.getOrLoadDialect<mlir::tensor::TensorDialect>();
    context.getOrLoadDialect<mlir::arith::ArithDialect>();
  }

  mlir::OwningOpRef<mlir::ModuleOp> import(const std::string& json) {
    tgvc::frontend::ImportResult imported = tgvc::frontend::importGraphJson(json, &context);
    EXPECT_TRUE(imported) << imported.error;
    return std::move(imported.module);
  }

  mlir::LogicalResult lower(mlir::ModuleOp module) {
    mlir::PassManager pm(&context);
    pm.addNestedPass<mlir::func::FuncOp>(tgvc::createLowerToLinalgPass());
    return pm.run(module.getOperation());
  }
};

TEST_F(ConversionTest, LowersAddToLinalgGeneric) {
  mlir::OwningOpRef<mlir::ModuleOp> module = import(addGraph());
  ASSERT_TRUE(module);

  ASSERT_TRUE(mlir::succeeded(lower(*module)));

  int tgvcAdds = 0;
  int generics = 0;
  module->walk([&](tgvc::AddOp operation) {
    (void)operation;
    ++tgvcAdds;
  });
  module->walk([&](mlir::linalg::GenericOp operation) {
    ++generics;
    EXPECT_TRUE(operation.getResultTypes().front().isa<mlir::RankedTensorType>());
    EXPECT_EQ(operation.getResultTypes().front(),
              mlir::RankedTensorType::get({2, 2}, mlir::Float32Type::get(&context)));
  });
  EXPECT_EQ(tgvcAdds, 0);
  EXPECT_EQ(generics, 1);
  EXPECT_TRUE(mlir::succeeded(mlir::verify(*module)));
}

TEST_F(ConversionTest, KeepsFunctionShapeAndElementType) {
  mlir::OwningOpRef<mlir::ModuleOp> module = import(addGraph());
  ASSERT_TRUE(module);

  ASSERT_TRUE(mlir::succeeded(lower(*module)));

  auto function = module->lookupSymbol<mlir::func::FuncOp>("main");
  ASSERT_TRUE(function);
  const auto expected = tgvc::TensorType::get(&context, {2, 2}, mlir::Float32Type::get(&context));
  ASSERT_EQ(function.getResultTypes().size(), 1u);
  EXPECT_EQ(function.getResultTypes().front(), expected);
  ASSERT_EQ(function.getArgumentTypes().size(), 2u);
  EXPECT_EQ(function.getArgumentTypes().front(), expected);
}

TEST_F(ConversionTest, LowersMulToLinalgGeneric) {
  mlir::OwningOpRef<mlir::ModuleOp> module = import(mulGraph());
  ASSERT_TRUE(module);

  ASSERT_TRUE(mlir::succeeded(lower(*module)));

  int tgvcMuls = 0;
  int generics = 0;
  module->walk([&](tgvc::MulOp operation) {
    (void)operation;
    ++tgvcMuls;
  });
  module->walk([&](mlir::linalg::GenericOp operation) {
    ++generics;
    EXPECT_EQ(operation.getIndexingMapsArray().size(), 3u);
    for (mlir::AffineMap map : operation.getIndexingMapsArray()) {
      EXPECT_EQ(map, mlir::AffineMap::getMultiDimIdentityMap(2, &context));
    }
  });
  EXPECT_EQ(tgvcMuls, 0);
  EXPECT_EQ(generics, 1);
}

TEST_F(ConversionTest, LowersReluToLinalgGeneric) {
  mlir::OwningOpRef<mlir::ModuleOp> module = import(reluGraph());
  ASSERT_TRUE(module);

  ASSERT_TRUE(mlir::succeeded(lower(*module)));

  int tgvcRelus = 0;
  int generics = 0;
  module->walk([&](tgvc::ReluOp operation) {
    (void)operation;
    ++tgvcRelus;
  });
  module->walk([&](mlir::linalg::GenericOp operation) {
    ++generics;
    EXPECT_EQ(operation.getIndexingMapsArray().size(), 2u);
    EXPECT_EQ(operation.getIndexingMapsArray().front(),
              mlir::AffineMap::getMultiDimIdentityMap(2, &context));
  });
  EXPECT_EQ(tgvcRelus, 0);
  EXPECT_EQ(generics, 1);
}

TEST_F(ConversionTest, LowersOddSizedElementwise) {
  mlir::OwningOpRef<mlir::ModuleOp> module = import(oddGraph());
  ASSERT_TRUE(module);

  ASSERT_TRUE(mlir::succeeded(lower(*module)));

  int tgvcAdds = 0;
  int generics = 0;
  module->walk([&](tgvc::AddOp operation) {
    (void)operation;
    ++tgvcAdds;
  });
  module->walk([&](mlir::linalg::GenericOp operation) {
    ++generics;
    EXPECT_EQ(operation.getResultTypes().front(),
              mlir::RankedTensorType::get({3, 5}, mlir::Float32Type::get(&context)));
    for (mlir::AffineMap map : operation.getIndexingMapsArray()) {
      EXPECT_EQ(map, mlir::AffineMap::getMultiDimIdentityMap(2, &context));
    }
    for (mlir::utils::IteratorType iterator : operation.getIteratorTypesArray()) {
      EXPECT_EQ(iterator, mlir::utils::IteratorType::parallel);
    }
  });
  EXPECT_EQ(tgvcAdds, 0);
  EXPECT_EQ(generics, 1);
  EXPECT_TRUE(mlir::succeeded(mlir::verify(*module)));
}

TEST_F(ConversionTest, FailsWhenAnOperationCannotBeLowered) {
  mlir::OwningOpRef<mlir::ModuleOp> module = import(matmulGraph());
  ASSERT_TRUE(module);

  EXPECT_TRUE(mlir::failed(lower(*module)));
}

} // namespace
