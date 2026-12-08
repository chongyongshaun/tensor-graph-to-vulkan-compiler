#include "TGVC/Conversion/LowerToLinalg.h"
#include "TGVC/Conversion/ToSpirv.h"
#include "TGVC/Dialect/TGVC.h"
#include "TGVC/Frontend/GraphImporter.h"
#include "TGVC/Support/KernelManifest.h"

#include "mlir/Dialect/Arith/IR/Arith.h"
#include "mlir/Dialect/Func/IR/FuncOps.h"
#include "mlir/Dialect/Linalg/IR/Linalg.h"
#include "mlir/Dialect/SPIRV/IR/SPIRVDialect.h"
#include "mlir/Dialect/Tensor/IR/Tensor.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/MLIRContext.h"
#include "mlir/Pass/PassManager.h"
#include "support/files.hpp"
#include "support/golden.hpp"
#include <gtest/gtest.h>

#include <algorithm>
#include <string>
#include <vector>

namespace {

std::string replaceOnce(std::string text, const std::string& from, const std::string& to) {
  const std::size_t position = text.find(from);
  EXPECT_NE(position, std::string::npos) << "pattern not found: " << from;
  if (position != std::string::npos) {
    text.replace(position, from.size(), to);
  }
  return text;
}

class ManifestTest : public ::testing::Test {
protected:
  mlir::MLIRContext context;

  ManifestTest() {
    context.getOrLoadDialect<tgvc::TGVCDialect>();
    context.getOrLoadDialect<mlir::func::FuncDialect>();
    context.getOrLoadDialect<mlir::linalg::LinalgDialect>();
    context.getOrLoadDialect<mlir::tensor::TensorDialect>();
    context.getOrLoadDialect<mlir::arith::ArithDialect>();
    context.getOrLoadDialect<mlir::spirv::SPIRVDialect>();
  }

  mlir::OwningOpRef<mlir::ModuleOp> import(const std::string& json) {
    tgvc::frontend::ImportResult imported = tgvc::frontend::importGraphJson(json, &context);
    EXPECT_TRUE(imported) << imported.error;
    return std::move(imported.module);
  }

  mlir::LogicalResult lower(mlir::ModuleOp module) {
    mlir::PassManager pm(&context);
    pm.addNestedPass<mlir::func::FuncOp>(tgvc::createLowerToLinalgPass());
    pm.addPass(tgvc::createLowerToSpirvPass());
    return pm.run(module.getOperation());
  }

  std::string addFixture() {
    return tgvc::test::ReadFile(tgvc::test::SourceRoot() / "tests" / "fixtures" / "add_2x2.json");
  }

  tgvc::support::KernelManifest derivedManifest() {
    mlir::OwningOpRef<mlir::ModuleOp> module = import(addFixture());
    EXPECT_TRUE(module);
    EXPECT_TRUE(mlir::succeeded(lower(*module)));
    mlir::FailureOr<tgvc::support::KernelManifest> manifest = tgvc::deriveKernelManifest(*module);
    EXPECT_TRUE(mlir::succeeded(manifest));
    return manifest.value_or(tgvc::support::KernelManifest{});
  }
};

TEST_F(ManifestTest, DerivesTheManifestFromTheCompiledKernel) {
  const tgvc::support::KernelManifest manifest = derivedManifest();

  EXPECT_EQ(manifest.schemaVersion, "1.0.0");
  EXPECT_EQ(manifest.name, "add_2x2");
  EXPECT_EQ(manifest.entryPoint, "main");
  EXPECT_EQ(manifest.spirvFile, "main.spv");
  EXPECT_EQ(manifest.spirvVersion, "1.3");
  EXPECT_EQ(manifest.workgroupSize, (std::vector<uint32_t>{64, 1, 1}));
  EXPECT_EQ(manifest.workgroups, (std::vector<uint32_t>{1, 1, 1}));
  EXPECT_EQ(manifest.elementCount, 4u);

  ASSERT_EQ(manifest.buffers.size(), 3u);
  const std::vector<std::string> names{"in0", "in1", "out"};
  const std::vector<std::string> roles{"input", "input", "output"};
  for (std::size_t index = 0; index < manifest.buffers.size(); ++index) {
    const tgvc::support::KernelBuffer& buffer = manifest.buffers[index];
    EXPECT_EQ(buffer.name, names[index]);
    EXPECT_EQ(buffer.role, roles[index]);
    EXPECT_EQ(buffer.binding, index);
    EXPECT_EQ(buffer.descriptorSet, 0u);
    EXPECT_EQ(buffer.elementCount, 4u);
    EXPECT_EQ(buffer.sizeBytes, 16u);
  }
}

TEST_F(ManifestTest, CanonicalTextIsDeterministicAndSortsBuffers) {
  tgvc::support::KernelManifest manifest = derivedManifest();
  const std::string first = tgvc::support::writeKernelManifest(manifest);
  EXPECT_EQ(first, tgvc::support::writeKernelManifest(manifest));

  std::reverse(manifest.buffers.begin(), manifest.buffers.end());
  const std::string sorted = tgvc::support::writeKernelManifest(manifest);
  EXPECT_EQ(first, sorted);
  EXPECT_NE(first.find("\"schema_version\""), std::string::npos);
  EXPECT_NE(first.find("\"entry_point\""), std::string::npos);
  EXPECT_EQ(first.back(), '\n');
}

TEST_F(ManifestTest, ValidatesItsOwnOutput) {
  const std::string text = tgvc::support::writeKernelManifest(derivedManifest());
  std::string error;
  EXPECT_TRUE(tgvc::support::validateKernelManifest(text, error)) << error;
  EXPECT_TRUE(error.empty());
}

TEST_F(ManifestTest, RejectsAMalformedDocument) {
  std::string error;
  EXPECT_FALSE(tgvc::support::validateKernelManifest("{", error));
  EXPECT_NE(error.find("invalid JSON"), std::string::npos) << error;

  const std::string text = tgvc::support::writeKernelManifest(derivedManifest());
  const std::string changed =
      replaceOnce(text, "\"schema_version\": \"1.0.0\"", "\"schema_version\": \"2.0.0\"");
  EXPECT_FALSE(tgvc::support::validateKernelManifest(changed, error));
  EXPECT_NE(error.find("schema_version"), std::string::npos) << error;
}

TEST_F(ManifestTest, RejectsDuplicateDescriptorBindings) {
  std::string text = tgvc::support::writeKernelManifest(derivedManifest());
  text = replaceOnce(text, "\"binding\": 1", "\"binding\": 0");
  std::string error;
  EXPECT_FALSE(tgvc::support::validateKernelManifest(text, error));
  EXPECT_NE(error.find("duplicate descriptor binding"), std::string::npos) << error;
}

TEST_F(ManifestTest, RejectsAMismatchedBufferSize) {
  std::string text = tgvc::support::writeKernelManifest(derivedManifest());
  text = replaceOnce(text, "\"size_bytes\": 16", "\"size_bytes\": 12");
  std::string error;
  EXPECT_FALSE(tgvc::support::validateKernelManifest(text, error));
  EXPECT_NE(error.find("size_bytes"), std::string::npos) << error;
}

TEST_F(ManifestTest, RejectsAMissingOutputBuffer) {
  std::string text = tgvc::support::writeKernelManifest(derivedManifest());
  text = replaceOnce(text, "\"role\": \"output\"", "\"role\": \"input\"");
  std::string error;
  EXPECT_FALSE(tgvc::support::validateKernelManifest(text, error));
  EXPECT_NE(error.find("output"), std::string::npos) << error;
}

TEST_F(ManifestTest, RejectsWorkgroupsThatDoNotCoverTheDomain) {
  tgvc::support::KernelManifest manifest = derivedManifest();
  manifest.workgroups[0] = 2;
  const std::string text = tgvc::support::writeKernelManifest(manifest);
  std::string error;
  EXPECT_FALSE(tgvc::support::validateKernelManifest(text, error));
  EXPECT_NE(error.find("workgroups"), std::string::npos) << error;
}

TEST_F(ManifestTest, RejectsDerivationWithoutASpirvModule) {
  mlir::OwningOpRef<mlir::ModuleOp> module = import(addFixture());
  ASSERT_TRUE(module);
  EXPECT_TRUE(mlir::failed(tgvc::deriveKernelManifest(*module)));
}

TEST_F(ManifestTest, MatchesTheApprovedGoldenManifest) {
  tgvc::test::golden::ExpectGolden("add_2x2_manifest",
                                   tgvc::support::writeKernelManifest(derivedManifest()));
}

} // namespace
