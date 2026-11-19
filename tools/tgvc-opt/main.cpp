// tgvc-opt: parse TGVC IR, verify it and print it back.
//
// The tool exists so the dialect has a file-level contract: a module written by
// hand, by a test or by the JSON frontend must load, verify and round-trip
// through this executable. Passes arrive on top of it later.
#include "TGVC/Dialect/TGVC.h"

#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/MLIRContext.h"
#include "mlir/IR/Verifier.h"
#include "mlir/Parser/Parser.h"
#include "llvm/Support/CommandLine.h"
#include "llvm/Support/InitLLVM.h"
#include "llvm/Support/raw_ostream.h"

#include <string>

namespace {

llvm::cl::opt<std::string> inputFilename(llvm::cl::Positional,
                                         llvm::cl::desc("<input file>"),
                                         llvm::cl::init("-"));

llvm::cl::opt<bool> allowUnregisteredDialects(
    "allow-unregistered-dialect",
    llvm::cl::desc("Allow operations from dialects this tool does not know about"),
    llvm::cl::init(false));

}  // namespace

int main(int argc, char** argv) {
  llvm::InitLLVM init(argc, argv);
  llvm::cl::ParseCommandLineOptions(argc, argv, "TGVC IR tool\n");

  mlir::DialectRegistry registry;
  registry.insert<tgvc::TGVCDialect>();
  mlir::MLIRContext context(registry);
  context.allowUnregisteredDialects(allowUnregisteredDialects);
  context.getOrLoadDialect<tgvc::TGVCDialect>();

  if (inputFilename == "-") {
    llvm::errs() << "tgvc-opt: reading from stdin is not supported yet\n";
    return 2;
  }

  auto module =
      mlir::parseSourceFile<mlir::ModuleOp>(inputFilename.getValue(), &context);
  if (!module) {
    llvm::errs() << "tgvc-opt: could not parse " << inputFilename << '\n';
    return 1;
  }
  if (mlir::failed(mlir::verify(*module))) {
    llvm::errs() << "tgvc-opt: verification failed for " << inputFilename << '\n';
    return 1;
  }

  module->print(llvm::outs());
  llvm::outs() << '\n';
  return 0;
}
