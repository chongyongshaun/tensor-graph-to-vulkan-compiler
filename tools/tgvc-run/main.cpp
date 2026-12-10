#include "TGVC/Conversion/LowerToLinalg.h"
#include "TGVC/Conversion/ToSpirv.h"
#include "TGVC/Dialect/TGVC.h"
#include "TGVC/Frontend/GraphImporter.h"
#include "TGVC/Runtime/Executor.h"
#include "TGVC/Support/KernelManifest.h"
#include "TGVC/Vulkan/Context.h"
#include "TGVC/Vulkan/Loader.h"

#include "mlir/Dialect/Func/IR/FuncOps.h"
#include "mlir/Dialect/SPIRV/IR/SPIRVDialect.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/MLIRContext.h"
#include "mlir/IR/Verifier.h"
#include "mlir/Pass/PassManager.h"
#include "llvm/Support/CommandLine.h"
#include "llvm/Support/InitLLVM.h"
#include "llvm/Support/raw_ostream.h"

#include <nlohmann/json.hpp>

#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace {

llvm::cl::opt<std::string> graphFile("graph", llvm::cl::desc("Canonical JSON graph to compile"),
                                     llvm::cl::value_desc("file"), llvm::cl::Required);

llvm::cl::opt<std::string> inputsFile("inputs",
                                      llvm::cl::desc("JSON object mapping input buffer names to "
                                                     "flat float arrays"),
                                      llvm::cl::value_desc("file"), llvm::cl::Required);

llvm::cl::opt<std::string>
    artifactsDir("artifacts", llvm::cl::desc("Directory that receives main.spv and manifest.json"),
                 llvm::cl::value_desc("dir"), llvm::cl::Required);

bool readText(const std::filesystem::path& path, std::string& text) {
  std::ifstream file(path);
  if (!file) {
    return false;
  }
  std::stringstream buffer;
  buffer << file.rdbuf();
  text = buffer.str();
  return true;
}

} // namespace

int main(int argc, char** argv) {
  llvm::InitLLVM init(argc, argv);
  llvm::cl::ParseCommandLineOptions(argc, argv, "TGVC end-to-end runner\n");

  mlir::DialectRegistry registry;
  registry.insert<tgvc::TGVCDialect, mlir::func::FuncDialect, mlir::spirv::SPIRVDialect>();
  mlir::MLIRContext context(registry);
  context.getOrLoadDialect<tgvc::TGVCDialect>();
  context.getOrLoadDialect<mlir::func::FuncDialect>();
  context.getOrLoadDialect<mlir::spirv::SPIRVDialect>();

  std::string graphText;
  if (!readText(graphFile.getValue(), graphText)) {
    llvm::errs() << "tgvc-run: cannot read " << graphFile << '\n';
    return 1;
  }
  tgvc::frontend::ImportResult imported = tgvc::frontend::importGraphJson(graphText, &context);
  if (!imported) {
    llvm::errs() << "tgvc-run: " << imported.error << '\n';
    return 1;
  }
  mlir::OwningOpRef<mlir::ModuleOp> module = std::move(imported.module);
  if (mlir::failed(mlir::verify(*module))) {
    llvm::errs() << "tgvc-run: verification failed\n";
    return 1;
  }

  mlir::PassManager pm(&context);
  pm.addNestedPass<mlir::func::FuncOp>(tgvc::createLowerToLinalgPass());
  pm.addPass(tgvc::createLowerToSpirvPass());
  if (mlir::failed(pm.run(module->getOperation()))) {
    llvm::errs() << "tgvc-run: lowering failed\n";
    return 1;
  }

  mlir::SmallVector<std::uint32_t> binary;
  if (mlir::failed(tgvc::serializeSpirvModule(*module, binary))) {
    llvm::errs() << "tgvc-run: SPIR-V serialization failed\n";
    return 1;
  }
  mlir::FailureOr<tgvc::support::KernelManifest> manifest = tgvc::deriveKernelManifest(*module);
  if (mlir::failed(manifest)) {
    llvm::errs() << "tgvc-run: manifest derivation failed\n";
    return 1;
  }
  const std::string manifestText = tgvc::support::writeKernelManifest(*manifest);
  std::string error;
  if (!tgvc::support::validateKernelManifest(manifestText, error)) {
    llvm::errs() << "tgvc-run: " << error << '\n';
    return 1;
  }

  std::error_code filesystemError;
  std::filesystem::create_directories(artifactsDir.getValue(), filesystemError);
  if (filesystemError) {
    llvm::errs() << "tgvc-run: cannot create " << artifactsDir << ": " << filesystemError.message()
                 << '\n';
    return 1;
  }
  const std::filesystem::path directory = artifactsDir.getValue();
  const std::filesystem::path spirvPath = directory / (*manifest).spirvFile;
  const std::filesystem::path manifestPath = directory / "manifest.json";
  {
    std::ofstream file(spirvPath, std::ios::binary);
    file.write(reinterpret_cast<const char*>(binary.data()),
               static_cast<std::streamsize>(binary.size() * sizeof(std::uint32_t)));
    if (!file) {
      llvm::errs() << "tgvc-run: cannot write " << spirvPath << '\n';
      return 1;
    }
  }
  {
    std::ofstream file(manifestPath);
    file << manifestText;
    if (!file) {
      llvm::errs() << "tgvc-run: cannot write " << manifestPath << '\n';
      return 1;
    }
  }

  std::string loadedManifestText;
  if (!readText(manifestPath, loadedManifestText)) {
    llvm::errs() << "tgvc-run: cannot read " << manifestPath << '\n';
    return 1;
  }
  std::optional<tgvc::support::KernelManifest> loaded =
      tgvc::support::readKernelManifest(loadedManifestText, error);
  if (!loaded) {
    llvm::errs() << "tgvc-run: " << error << '\n';
    return 1;
  }
  std::vector<std::uint32_t> loadedBinary;
  {
    std::ifstream file(spirvPath, std::ios::binary | std::ios::ate);
    if (!file) {
      llvm::errs() << "tgvc-run: cannot read " << spirvPath << '\n';
      return 1;
    }
    const std::streamsize size = file.tellg();
    if (size <= 0 || size % static_cast<std::streamsize>(sizeof(std::uint32_t)) != 0) {
      llvm::errs() << "tgvc-run: " << spirvPath << " is not a SPIR-V word stream\n";
      return 1;
    }
    file.seekg(0);
    loadedBinary.resize(static_cast<std::size_t>(size) / sizeof(std::uint32_t));
    file.read(reinterpret_cast<char*>(loadedBinary.data()), size);
    if (!file) {
      llvm::errs() << "tgvc-run: cannot read " << spirvPath << '\n';
      return 1;
    }
  }

  std::string inputsText;
  if (!readText(inputsFile.getValue(), inputsText)) {
    llvm::errs() << "tgvc-run: cannot read " << inputsFile << '\n';
    return 1;
  }
  nlohmann::json inputsDocument;
  try {
    inputsDocument = nlohmann::json::parse(inputsText);
  } catch (const std::exception&) {
    llvm::errs() << "tgvc-run: invalid inputs JSON\n";
    return 1;
  }
  if (!inputsDocument.is_object()) {
    llvm::errs() << "tgvc-run: inputs: expected a JSON object\n";
    return 1;
  }
  std::vector<std::vector<float>> inputs;
  for (const tgvc::support::KernelBuffer& buffer : loaded->buffers) {
    if (buffer.role != "input") {
      continue;
    }
    if (!inputsDocument.contains(buffer.name) || !inputsDocument[buffer.name].is_array()) {
      llvm::errs() << "tgvc-run: inputs: " << buffer.name << ": missing float array\n";
      return 1;
    }
    std::vector<float> values;
    for (const nlohmann::json& value : inputsDocument[buffer.name]) {
      if (!value.is_number()) {
        llvm::errs() << "tgvc-run: inputs: " << buffer.name << ": array holds a non-number\n";
        return 1;
      }
      values.push_back(value.get<float>());
    }
    inputs.push_back(std::move(values));
  }

  if (!tgvc::vulkan::Loader::Instance().available()) {
    llvm::errs() << "tgvc-run: " << tgvc::vulkan::unavailableMessage() << '\n';
    return 1;
  }
  const tgvc::vulkan::Context::Result contextResult = tgvc::vulkan::Context::Create({});
  if (!contextResult.context) {
    llvm::errs() << "tgvc-run: " << contextResult.error << '\n';
    return 1;
  }
  const tgvc::runtime::SingleKernelExecutor executor(*contextResult.context);
  const tgvc::runtime::SingleKernelExecutor::Result result =
      executor.Run(*loaded, loadedBinary, inputs);
  if (!result) {
    llvm::errs() << "tgvc-run: " << result.error << '\n';
    return 1;
  }

  nlohmann::ordered_json output;
  for (const tgvc::support::KernelBuffer& buffer : loaded->buffers) {
    if (buffer.role == "output") {
      output[buffer.name] = result.outputs.front();
      break;
    }
  }
  std::cout << output.dump(2) << '\n';
  return 0;
}
