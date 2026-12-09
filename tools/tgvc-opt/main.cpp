#include "TGVC/Conversion/LowerToLinalg.h"
#include "TGVC/Conversion/ToSpirv.h"
#include "TGVC/Dialect/TGVC.h"
#include "TGVC/Frontend/GraphImporter.h"
#include "TGVC/Frontend/SupportReport.h"

#include "mlir/Dialect/Func/IR/FuncOps.h"
#include "mlir/Dialect/SPIRV/IR/SPIRVDialect.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/MLIRContext.h"
#include "mlir/IR/Verifier.h"
#include "mlir/Parser/Parser.h"
#include "mlir/Pass/PassManager.h"
#include "llvm/ADT/STLExtras.h"
#include "llvm/Support/CommandLine.h"
#include "llvm/Support/InitLLVM.h"
#include "llvm/Support/raw_ostream.h"

#include <fstream>
#include <sstream>
#include <string>

namespace {

llvm::cl::opt<std::string> inputFilename(llvm::cl::Positional, llvm::cl::desc("[<input file>]"),
                                         llvm::cl::init("-"));

llvm::cl::opt<bool> allowUnregisteredDialects(
    "allow-unregistered-dialect",
    llvm::cl::desc("Allow operations from dialects this tool does not know about"),
    llvm::cl::init(false));

llvm::cl::opt<std::string>
    importJson("import-json", llvm::cl::desc("Import a canonical JSON graph and print its TGVC IR"),
               llvm::cl::value_desc("file"));

llvm::cl::opt<bool>
    dumpShapes("dump-shapes",
               llvm::cl::desc("Print every function argument and operation result type"),
               llvm::cl::init(false));

llvm::cl::opt<bool> supportReport("support-report",
                                  llvm::cl::desc("Print the frozen operator support report"),
                                  llvm::cl::init(false));

llvm::cl::opt<bool> lowerToLinalg("lower-to-linalg",
                                  llvm::cl::desc("Lower TGVC operations to standard MLIR Linalg"),
                                  llvm::cl::init(false));

llvm::cl::opt<bool>
    lowerToSpirv("lower-to-spirv",
                 llvm::cl::desc("Lower an elementwise linalg kernel to a SPIR-V compute module"),
                 llvm::cl::init(false));

llvm::cl::opt<std::string> emitSpirv("emit-spirv",
                                     llvm::cl::desc("Serialize the SPIR-V module to a binary file"),
                                     llvm::cl::value_desc("file"));

llvm::cl::opt<std::string> emitManifest("emit-manifest",
                                        llvm::cl::desc("Write the kernel manifest JSON to a file"),
                                        llvm::cl::value_desc("file"));

void dumpShapeReport(mlir::ModuleOp module) {
  bool first = true;
  for (auto function : module.getOps<mlir::func::FuncOp>()) {
    if (!first) {
      llvm::outs() << '\n';
    }
    first = false;
    llvm::outs() << "function " << function.getSymName() << '\n';
    for (auto [index, argument] : llvm::enumerate(function.getArguments())) {
      llvm::outs() << "  arg[" << index << "]: " << argument.getType() << '\n';
    }
    function.walk([&](mlir::Operation* operation) {
      for (mlir::Value result : operation->getResults()) {
        llvm::outs() << "  " << operation->getName().getStringRef() << ": " << result.getType()
                     << '\n';
      }
    });
    for (mlir::Type result : function.getResultTypes()) {
      llvm::outs() << "  return: " << result << '\n';
    }
  }
}

} // namespace

int main(int argc, char** argv) {
  llvm::InitLLVM init(argc, argv);
  llvm::cl::ParseCommandLineOptions(argc, argv, "TGVC IR tool\n");

  if (supportReport) {
    llvm::outs() << tgvc::frontend::supportReport();
    return 0;
  }

  mlir::DialectRegistry registry;
  registry.insert<tgvc::TGVCDialect, mlir::func::FuncDialect, mlir::spirv::SPIRVDialect>();
  mlir::MLIRContext context(registry);
  context.allowUnregisteredDialects(allowUnregisteredDialects);
  context.getOrLoadDialect<tgvc::TGVCDialect>();
  context.getOrLoadDialect<mlir::func::FuncDialect>();
  context.getOrLoadDialect<mlir::spirv::SPIRVDialect>();

  mlir::OwningOpRef<mlir::ModuleOp> module;
  if (!importJson.empty()) {
    std::ifstream file(importJson.getValue());
    if (!file) {
      llvm::errs() << "tgvc-opt: cannot read " << importJson << '\n';
      return 1;
    }
    std::stringstream buffer;
    buffer << file.rdbuf();
    tgvc::frontend::ImportResult imported = tgvc::frontend::importGraphJson(buffer.str(), &context);
    if (!imported) {
      llvm::errs() << "tgvc-opt: " << imported.error << '\n';
      return 1;
    }
    module = std::move(imported.module);
  } else {
    if (inputFilename == "-") {
      llvm::errs() << "tgvc-opt: reading from stdin is not supported yet\n";
      return 2;
    }
    module = mlir::parseSourceFile<mlir::ModuleOp>(inputFilename.getValue(), &context);
    if (!module) {
      llvm::errs() << "tgvc-opt: could not parse " << inputFilename << '\n';
      return 1;
    }
  }

  if (mlir::failed(mlir::verify(*module))) {
    llvm::errs() << "tgvc-opt: verification failed\n";
    return 1;
  }

  if (lowerToLinalg || lowerToSpirv) {
    mlir::PassManager pm(&context);
    if (lowerToLinalg) {
      pm.addNestedPass<mlir::func::FuncOp>(tgvc::createLowerToLinalgPass());
    }
    if (lowerToSpirv) {
      pm.addPass(tgvc::createLowerToSpirvPass());
    }
    if (mlir::failed(pm.run(module->getOperation()))) {
      llvm::errs() << "tgvc-opt: lowering failed\n";
      return 1;
    }
  }

  if (!emitSpirv.empty()) {
    llvm::SmallVector<uint32_t> binary;
    if (mlir::failed(tgvc::serializeSpirvModule(*module, binary))) {
      llvm::errs() << "tgvc-opt: SPIR-V serialization failed\n";
      return 1;
    }
    std::ofstream file(emitSpirv.getValue(), std::ios::binary);
    file.write(reinterpret_cast<const char*>(binary.data()),
               static_cast<std::streamsize>(binary.size() * sizeof(uint32_t)));
    if (!file) {
      llvm::errs() << "tgvc-opt: cannot write " << emitSpirv << '\n';
      return 1;
    }
  }

  if (!emitManifest.empty()) {
    mlir::FailureOr<tgvc::support::KernelManifest> manifest = tgvc::deriveKernelManifest(*module);
    if (mlir::failed(manifest)) {
      llvm::errs() << "tgvc-opt: manifest derivation failed\n";
      return 1;
    }
    const std::string text = tgvc::support::writeKernelManifest(*manifest);
    std::string error;
    if (!tgvc::support::validateKernelManifest(text, error)) {
      llvm::errs() << "tgvc-opt: " << error << '\n';
      return 1;
    }
    std::ofstream file(emitManifest.getValue());
    file << text;
    if (!file) {
      llvm::errs() << "tgvc-opt: cannot write " << emitManifest << '\n';
      return 1;
    }
  }

  if (dumpShapes) {
    dumpShapeReport(*module);
    return 0;
  }

  module->print(llvm::outs());
  llvm::outs() << '\n';
  return 0;
}
