#include "TGVC/Runtime/Executor.h"
#include "TGVC/Support/KernelManifest.h"
#include "TGVC/Vulkan/Context.h"
#include "TGVC/Vulkan/Loader.h"
#include "support/files.hpp"

#include <gtest/gtest.h>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

namespace tgvc::runtime {
namespace {

struct CompiledKernel {
  support::KernelManifest manifest;
  std::vector<std::uint32_t> spirv;
};

bool CompileAddKernel(CompiledKernel& kernel, std::string& error) {
#ifdef TGVC_OPT
  const std::filesystem::path directory =
      std::filesystem::temp_directory_path() / "tgvc_executor_test";
  std::filesystem::create_directories(directory);
  const std::filesystem::path graph = test::SourceRoot() / "tests/fixtures/add_2x2.json";
  const std::filesystem::path manifestPath = directory / "manifest.json";
  const std::filesystem::path spirvPath = directory / "main.spv";
  const std::string command = std::string(TGVC_OPT) + " --import-json \"" + graph.string() +
                              "\" --lower-to-linalg --lower-to-spirv --emit-spirv \"" +
                              spirvPath.string() + "\" --emit-manifest \"" + manifestPath.string() +
                              "\" >/dev/null 2>&1";
  if (std::system(command.c_str()) != 0) {
    error = "tgvc-opt failed: " + command;
    return false;
  }
  std::string parseError;
  const auto manifest = support::readKernelManifest(test::ReadFile(manifestPath), parseError);
  if (!manifest) {
    error = "manifest: " + parseError;
    return false;
  }
  kernel.manifest = *manifest;
  std::ifstream stream(spirvPath, std::ios::binary);
  if (!stream) {
    error = "cannot read " + spirvPath.string();
    return false;
  }
  stream.seekg(0, std::ios::end);
  const std::streamsize size = stream.tellg();
  stream.seekg(0, std::ios::beg);
  kernel.spirv.resize(static_cast<std::size_t>(size) / sizeof(std::uint32_t));
  stream.read(reinterpret_cast<char*>(kernel.spirv.data()), size);
  if (!stream) {
    error = "cannot read " + spirvPath.string();
    return false;
  }
  return true;
#else
  (void)kernel;
  error = "tgvc-opt was not built with this configuration";
  return false;
#endif
}

class ExecutorTest : public ::testing::Test {
protected:
  void SetUp() override {
    if (!vulkan::Loader::Instance().available()) {
      GTEST_SKIP() << vulkan::unavailableMessage();
    }
    vulkan::Context::Result probe = vulkan::Context::Create({});
    if (!probe.context) {
      GTEST_SKIP() << "no device satisfies the requirements: " << probe.error;
    }
    context_ = std::move(probe.context);
  }

  std::unique_ptr<vulkan::Context> context_;
};

TEST_F(ExecutorTest, RunsTheAddKernel) {
#ifndef TGVC_OPT
  GTEST_SKIP() << "tgvc-opt is not part of this build";
#endif
  CompiledKernel kernel;
  std::string error;
  ASSERT_TRUE(CompileAddKernel(kernel, error)) << error;

  const SingleKernelExecutor executor(*context_);
  const std::vector<std::vector<float>> inputs = {{1, 2, 3, 4}, {10, 20, 30, 40}};
  const SingleKernelExecutor::Result result = executor.Run(kernel.manifest, kernel.spirv, inputs);

  ASSERT_TRUE(result) << result.error;
  ASSERT_EQ(result.outputs.size(), 1U);
  EXPECT_EQ(result.outputs[0], (std::vector<float>{11, 22, 33, 44}));
}

TEST_F(ExecutorTest, ReportsTheFailingStageAndObject) {
#ifndef TGVC_OPT
  GTEST_SKIP() << "tgvc-opt is not part of this build";
#endif
  CompiledKernel kernel;
  std::string error;
  ASSERT_TRUE(CompileAddKernel(kernel, error)) << error;

  const SingleKernelExecutor executor(*context_);
  const std::vector<std::vector<float>> inputs = {{1, 2, 3, 4}};
  const SingleKernelExecutor::Result result = executor.Run(kernel.manifest, kernel.spirv, inputs);

  EXPECT_FALSE(result);
  EXPECT_NE(result.error.find("input"), std::string::npos) << result.error;
  EXPECT_NE(result.error.find(kernel.manifest.name), std::string::npos) << result.error;
}

} // namespace
} // namespace tgvc::runtime
