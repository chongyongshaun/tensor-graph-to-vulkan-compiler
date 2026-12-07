#include "TGVC/Conversion/LowerToLinalg.h"
#include "TGVC/Conversion/ToSpirv.h"
#include "TGVC/Dialect/TGVC.h"
#include "TGVC/Frontend/GraphImporter.h"

#include "mlir/Dialect/Arith/IR/Arith.h"
#include "mlir/Dialect/Func/IR/FuncOps.h"
#include "mlir/Dialect/Linalg/IR/Linalg.h"
#include "mlir/Dialect/SPIRV/IR/SPIRVDialect.h"
#include "mlir/Dialect/SPIRV/IR/SPIRVOps.h"
#include "mlir/Dialect/SPIRV/IR/SPIRVTypes.h"
#include "mlir/Dialect/Tensor/IR/Tensor.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/MLIRContext.h"
#include "mlir/IR/Verifier.h"
#include "mlir/Pass/PassManager.h"
#include "support/files.hpp"
#include "support/golden.hpp"
#include <gtest/gtest.h>

#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <vector>

using tgvc::frontend::ImportResult;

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

class SpirvTest : public ::testing::Test {
protected:
  mlir::MLIRContext context;

  SpirvTest() {
    context.getOrLoadDialect<tgvc::TGVCDialect>();
    context.getOrLoadDialect<mlir::func::FuncDialect>();
    context.getOrLoadDialect<mlir::linalg::LinalgDialect>();
    context.getOrLoadDialect<mlir::tensor::TensorDialect>();
    context.getOrLoadDialect<mlir::arith::ArithDialect>();
    context.getOrLoadDialect<mlir::spirv::SPIRVDialect>();
  }

  mlir::OwningOpRef<mlir::ModuleOp> import(const std::string& json) {
    ImportResult imported = tgvc::frontend::importGraphJson(json, &context);
    EXPECT_TRUE(imported) << imported.error;
    return std::move(imported.module);
  }

  mlir::LogicalResult lower(mlir::ModuleOp module, bool toSpirv = true) {
    mlir::PassManager pm(&context);
    pm.addNestedPass<mlir::func::FuncOp>(tgvc::createLowerToLinalgPass());
    if (toSpirv) {
      pm.addPass(tgvc::createLowerToSpirvPass());
    }
    return pm.run(module.getOperation());
  }

  llvm::SmallVector<mlir::spirv::GlobalVariableOp> storageBuffers(mlir::ModuleOp module) {
    llvm::SmallVector<mlir::spirv::GlobalVariableOp> variables;
    module.walk([&](mlir::spirv::GlobalVariableOp variable) {
      auto pointer = mlir::dyn_cast<mlir::spirv::PointerType>(variable.getType());
      if (pointer && pointer.getStorageClass() == mlir::spirv::StorageClass::StorageBuffer) {
        variables.push_back(variable);
      }
    });
    return variables;
  }
};

TEST_F(SpirvTest, EmitsASingleComputeEntryPoint) {
  mlir::OwningOpRef<mlir::ModuleOp> module = import(addGraph());
  ASSERT_TRUE(module);
  ASSERT_TRUE(mlir::succeeded(lower(*module)));
  ASSERT_TRUE(mlir::succeeded(mlir::verify(*module)));

  int spirvModules = 0;
  int entryPoints = 0;
  int executionModes = 0;
  module->walk([&](mlir::spirv::ModuleOp spirvModule) {
    (void)spirvModule;
    ++spirvModules;
  });
  module->walk([&](mlir::spirv::EntryPointOp entry) {
    ++entryPoints;
    EXPECT_EQ(entry.getExecutionModel(), mlir::spirv::ExecutionModel::GLCompute);
  });
  module->walk([&](mlir::spirv::ExecutionModeOp mode) {
    ++executionModes;
    EXPECT_EQ(mode.getExecutionMode(), mlir::spirv::ExecutionMode::LocalSize);
  });
  EXPECT_EQ(spirvModules, 1);
  EXPECT_EQ(entryPoints, 1);
  EXPECT_EQ(executionModes, 1);
}

TEST_F(SpirvTest, BindsThreeStorageBuffers) {
  mlir::OwningOpRef<mlir::ModuleOp> module = import(addGraph());
  ASSERT_TRUE(module);
  ASSERT_TRUE(mlir::succeeded(lower(*module)));

  auto variables = storageBuffers(*module);
  ASSERT_EQ(variables.size(), 3u);

  std::vector<std::string> names;
  std::set<uint32_t> bindings;
  for (auto variable : variables) {
    names.push_back(variable.getSymName().str());
    ASSERT_TRUE(variable.getBinding());
    bindings.insert(*variable.getBinding());
    ASSERT_TRUE(variable.getDescriptorSet());
    EXPECT_EQ(*variable.getDescriptorSet(), 0u);
    auto pointer = mlir::cast<mlir::spirv::PointerType>(variable.getType());
    auto storage = mlir::cast<mlir::spirv::StructType>(pointer.getPointeeType());
    auto members = storage.getElementTypes();
    ASSERT_EQ(members.size(), 1u);
    auto array = mlir::dyn_cast<mlir::spirv::ArrayType>(members.front());
    ASSERT_TRUE(array);
    EXPECT_EQ(array.getNumElements(), 4u);
    EXPECT_EQ(array.getArrayStride(), 4u);
  }
  EXPECT_EQ(names, (std::vector<std::string>{"in0", "in1", "out"}));
  EXPECT_EQ(bindings, (std::set<uint32_t>{0u, 1u, 2u}));
}

TEST_F(SpirvTest, GuardsEveryElementAccess) {
  mlir::OwningOpRef<mlir::ModuleOp> module = import(oddGraph());
  ASSERT_TRUE(module);
  ASSERT_TRUE(mlir::succeeded(lower(*module)));

  int guards = 0;
  module->walk([&](mlir::spirv::ULessThanOp less) {
    ++guards;
    auto constant = mlir::dyn_cast_or_null<mlir::spirv::ConstantOp>(
        less.getOperand2().getDefiningOp());
    ASSERT_TRUE(constant);
    auto value = mlir::dyn_cast<mlir::IntegerAttr>(constant.getValue());
    ASSERT_TRUE(value);
    EXPECT_EQ(value.getInt(), 15);
  });
  EXPECT_EQ(guards, 1);

  bool foundInvocationId = false;
  module->walk([&](mlir::spirv::GlobalVariableOp variable) {
    if (variable.getSymName() == "gl_GlobalInvocationID") {
      foundInvocationId = true;
      auto builtin = variable->getAttrOfType<mlir::StringAttr>("built_in");
      ASSERT_TRUE(builtin);
      EXPECT_EQ(builtin.getValue(), "GlobalInvocationId");
      auto pointer = mlir::cast<mlir::spirv::PointerType>(variable.getType());
      EXPECT_EQ(pointer.getStorageClass(), mlir::spirv::StorageClass::Input);
    }
  });
  EXPECT_TRUE(foundInvocationId);
}

TEST_F(SpirvTest, HandlesCountsThatAreNotMultiplesOfTheWorkgroupSize) {
  mlir::OwningOpRef<mlir::ModuleOp> module = import(oddGraph());
  ASSERT_TRUE(module);
  ASSERT_TRUE(mlir::succeeded(lower(*module)));

  std::vector<int64_t> localSize;
  module->walk([&](mlir::spirv::ExecutionModeOp mode) {
    if (mode.getExecutionMode() == mlir::spirv::ExecutionMode::LocalSize) {
      for (mlir::Attribute value : mode.getValues()) {
        localSize.push_back(mlir::cast<mlir::IntegerAttr>(value).getInt());
      }
    }
  });
  EXPECT_EQ(localSize, (std::vector<int64_t>{64, 1, 1}));
}

TEST_F(SpirvTest, LowersReluToAnOrderedCompareAndSelect) {
  mlir::OwningOpRef<mlir::ModuleOp> module = import(reluGraph());
  ASSERT_TRUE(module);
  ASSERT_TRUE(mlir::succeeded(lower(*module)));

  int compares = 0;
  int selects = 0;
  module->walk([&](mlir::spirv::FOrdGreaterThanOp) { ++compares; });
  module->walk([&](mlir::spirv::SelectOp) { ++selects; });
  EXPECT_EQ(compares, 1);
  EXPECT_EQ(selects, 1);
}

TEST_F(SpirvTest, LowersMulToAFloatMultiply) {
  mlir::OwningOpRef<mlir::ModuleOp> module = import(mulGraph());
  ASSERT_TRUE(module);
  ASSERT_TRUE(mlir::succeeded(lower(*module)));

  int multiplies = 0;
  module->walk([&](mlir::spirv::FMulOp) { ++multiplies; });
  EXPECT_EQ(multiplies, 1);
}

TEST_F(SpirvTest, RejectsAFunctionWithoutAKernel) {
  mlir::OwningOpRef<mlir::ModuleOp> module = import(addGraph());
  ASSERT_TRUE(module);
  mlir::PassManager pm(&context);
  pm.addPass(tgvc::createLowerToSpirvPass());
  EXPECT_TRUE(mlir::failed(pm.run(module->getOperation())));
}

TEST_F(SpirvTest, SerializesToAValidSpirvModule) {
  mlir::OwningOpRef<mlir::ModuleOp> module = import(addGraph());
  ASSERT_TRUE(module);
  ASSERT_TRUE(mlir::succeeded(lower(*module)));

  llvm::SmallVector<uint32_t> binary;
  ASSERT_TRUE(mlir::succeeded(tgvc::serializeSpirvModule(*module, binary)));
  ASSERT_GE(binary.size(), 5u);
  EXPECT_EQ(binary[0], 0x07230203u);
  EXPECT_EQ(binary[1], 0x00010300u);
  EXPECT_GT(binary[3], 4u);
  EXPECT_EQ(binary[4], 0u);
}

TEST_F(SpirvTest, MatchesTheApprovedGoldenBinary) {
  mlir::OwningOpRef<mlir::ModuleOp> module = import(addGraph());
  ASSERT_TRUE(module);
  ASSERT_TRUE(mlir::succeeded(lower(*module)));

  llvm::SmallVector<uint32_t> binary;
  ASSERT_TRUE(mlir::succeeded(tgvc::serializeSpirvModule(*module, binary)));
  std::string actual(reinterpret_cast<const char*>(binary.data()),
                     binary.size() * sizeof(uint32_t));

  const std::filesystem::path path = tgvc::test::golden::GoldenPath("add_2x2_spv");
  if (tgvc::test::golden::UpdateRequested()) {
    tgvc::test::WriteFile(path, actual);
    return;
  }
  std::error_code error;
  ASSERT_TRUE(std::filesystem::exists(path, error))
      << "golden file is missing: " << path.string()
      << "\nrun scripts/update_goldens.sh, then review the diff";
  const std::string expected = tgvc::test::ReadFile(path);
  EXPECT_EQ(expected.size(), actual.size());
  EXPECT_EQ(expected, actual);
}

} // namespace
