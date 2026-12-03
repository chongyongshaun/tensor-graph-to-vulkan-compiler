#include "TGVC/Conversion/LowerToLinalg.h"
#include "TGVC/Dialect/TGVC.h"
#include "TGVC/Frontend/GraphImporter.h"
#include "TGVC/Frontend/SupportReport.h"

#include "mlir/Dialect/Func/IR/FuncOps.h"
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
  registry.insert<tgvc::TGVCDialect, mlir::func::FuncDialect>();
  mlir::MLIRContext context(registry);
  context.allowUnregisteredDialects(allowUnregisteredDialects);
  context.getOrLoadDialect<tgvc::TGVCDialect>();
  context.getOrLoadDialect<mlir::func::FuncDialect>();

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

  if (lowerToLinalg) {
    mlir::PassManager pm(&context);
    pm.addNestedPass<mlir::func::FuncOp>(tgvc::createLowerToLinalgPass());
    if (mlir::failed(pm.run(module->getOperation()))) {
      llvm::errs() << "tgvc-opt: lowering failed\n";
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
