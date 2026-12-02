#include "TGVC/Dialect/TGVC.h"
#include "TGVC/Frontend/GraphImporter.h"
#include "TGVC/Reference/Interpreter.h"

#include "mlir/Dialect/Func/IR/FuncOps.h"
#include "mlir/IR/BuiltinOps.h"
#include "mlir/IR/MLIRContext.h"

#include "nlohmann/json.hpp"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace {

constexpr const char* kUsage =
    R"(Usage: tgvc-reference <graph.json> --inputs <inputs.json> [--dump-intermediates]

Evaluates a verified TGVC graph on the CPU. The inputs file maps each graph input to
a flat, row-major array of floats. The output is a JSON object keyed by output name.)";

bool readFile(const std::string& path, std::string& text) {
  std::ifstream file(path);
  if (!file) {
    return false;
  }
  std::stringstream buffer;
  buffer << file.rdbuf();
  text = buffer.str();
  return true;
}

tgvc::reference::Tensor tensorFromJson(const nlohmann::json& shapeJson,
                                       const nlohmann::json& valuesJson, bool& ok) {
  tgvc::reference::Tensor tensor;
  for (const auto& dimension : shapeJson) {
    tensor.shape.push_back(dimension.get<int64_t>());
  }
  if (!valuesJson.is_array()) {
    ok = false;
    return tensor;
  }
  for (const auto& value : valuesJson) {
    if (!value.is_number()) {
      ok = false;
      return tensor;
    }
    tensor.values.push_back(value.get<float>());
  }
  ok = true;
  return tensor;
}

} // namespace

int main(int argc, char** argv) {
  std::string graphPath;
  std::string inputsPath;
  bool dumpIntermediates = false;

  for (int index = 1; index < argc; ++index) {
    const std::string argument = argv[index];
    if (argument == "--help" || argument == "-h") {
      std::cout << kUsage << '\n';
      return 0;
    }
    if (argument == "--dump-intermediates") {
      dumpIntermediates = true;
      continue;
    }
    if (argument == "--inputs") {
      if (index + 1 >= argc) {
        std::cerr << "tgvc-reference: --inputs needs a file\n";
        return 2;
      }
      inputsPath = argv[++index];
      continue;
    }
    if (argument.rfind("-", 0) == 0) {
      std::cerr << "tgvc-reference: unknown option '" << argument << "'\n";
      return 2;
    }
    if (!graphPath.empty()) {
      std::cerr << "tgvc-reference: expected one graph path\n";
      return 2;
    }
    graphPath = argument;
  }

  if (graphPath.empty() || inputsPath.empty()) {
    std::cerr << kUsage << '\n';
    return 2;
  }

  std::string graphText;
  std::string inputsText;
  if (!readFile(graphPath, graphText)) {
    std::cerr << "tgvc-reference: cannot read " << graphPath << '\n';
    return 1;
  }
  if (!readFile(inputsPath, inputsText)) {
    std::cerr << "tgvc-reference: cannot read " << inputsPath << '\n';
    return 1;
  }

  nlohmann::json graphJson = nlohmann::json::parse(graphText, nullptr, false);
  if (graphJson.is_discarded() || !graphJson.is_object()) {
    std::cerr << "tgvc-reference: malformed_graph: the graph document is not valid JSON\n";
    return 1;
  }
  nlohmann::json inputsJson = nlohmann::json::parse(inputsText, nullptr, false);
  if (inputsJson.is_discarded() || !inputsJson.is_object()) {
    std::cerr << "tgvc-reference: the inputs document is not a JSON object\n";
    return 1;
  }

  std::vector<tgvc::reference::Tensor> inputs;
  for (const auto& [name, spec] : graphJson.at("inputs").items()) {
    auto found = inputsJson.find(name);
    if (found == inputsJson.end()) {
      std::cerr << "tgvc-reference: inputs: missing tensor '" << name << "'\n";
      return 1;
    }
    bool ok = false;
    inputs.push_back(tensorFromJson(spec.at("shape"), *found, ok));
    if (!ok) {
      std::cerr << "tgvc-reference: inputs: tensor '" << name << "' must be an array of numbers\n";
      return 1;
    }
  }

  mlir::DialectRegistry registry;
  registry.insert<tgvc::TGVCDialect, mlir::func::FuncDialect>();
  mlir::MLIRContext context(registry);
  context.getOrLoadDialect<tgvc::TGVCDialect>();
  context.getOrLoadDialect<mlir::func::FuncDialect>();

  tgvc::frontend::ImportResult imported = tgvc::frontend::importGraphJson(graphText, &context);
  if (!imported) {
    std::cerr << "tgvc-reference: " << imported.error << '\n';
    return 1;
  }

  tgvc::reference::Result result =
      tgvc::reference::evaluate(*imported.module, inputs, dumpIntermediates);
  if (!result) {
    std::cerr << "tgvc-reference: " << result.error << '\n';
    return 1;
  }

  if (dumpIntermediates) {
    std::cerr << result.dump;
  }

  nlohmann::json output = nlohmann::json::object();
  const auto& outputNames = graphJson.at("outputs");
  for (size_t index = 0; index < result.outputs.size() && index < outputNames.size(); ++index) {
    output[outputNames[index].get<std::string>()] = result.outputs[index].values;
  }
  std::cout << output.dump() << '\n';
  return 0;
}
