#include "TGVC/Frontend/GraphImporter.h"

#include "TGVC/Dialect/Inference.h"
#include "TGVC/Dialect/TGVC.h"
#include "TGVC/Dialect/TGVCOps.h"
#include "TGVC/Dialect/TGVCTypes.h"
#include "TGVC/Frontend/Diagnostics.h"

#include "mlir/Dialect/Func/IR/FuncOps.h"
#include "mlir/IR/BuiltinAttributes.h"
#include "mlir/IR/BuiltinTypes.h"
#include "llvm/ADT/APFloat.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/Support/MemoryBuffer.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cstdint>
#include <limits>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace tgvc::frontend {
namespace {

using json = nlohmann::json;

struct ParseFailure {
  DiagnosticCode code;
  std::string field;
  std::string message;
};

[[noreturn]] void fail(DiagnosticCode code, std::string field, std::string message) {
  throw ParseFailure{code, std::move(field), std::move(message)};
}

std::string at(const std::string& base, const std::string& key) {
  if (base.empty()) {
    return key;
  }
  return base + "." + key;
}

std::string atIndex(const std::string& base, std::size_t index) {
  return base + "[" + std::to_string(index) + "]";
}

bool isIntegerLiteral(const json& value) {
  return value.is_number_integer() || value.is_number_unsigned();
}

bool isValidName(const std::string& name) {
  if (name.empty()) {
    return false;
  }
  for (const char character : name) {
    const bool valid = (character >= 'a' && character <= 'z') ||
                       (character >= 'A' && character <= 'Z') ||
                       (character >= '0' && character <= '9') || character == '_' ||
                       character == '-' || character == '.';
    if (!valid) {
      return false;
    }
  }
  return true;
}

std::string shapeToString(llvm::ArrayRef<int64_t> shape) {
  std::string text = "[";
  for (std::size_t i = 0; i < shape.size(); ++i) {
    if (i != 0) {
      text += ", ";
    }
    text += std::to_string(shape[i]);
  }
  text += "]";
  return text;
}

void requireString(const json& object, const std::string& key, const std::string& path) {
  const std::string field = at(path, key);
  if (!object.contains(key)) {
    fail(DiagnosticCode::MalformedGraph, field, "missing field \"" + key + "\"");
  }
  if (!object.at(key).is_string()) {
    fail(DiagnosticCode::MalformedGraph, field, "field \"" + key + "\" must be a string");
  }
}

std::vector<int64_t> parseShape(const json& shapeJson, const std::string& path,
                                bool allowInferred) {
  if (!shapeJson.is_array()) {
    fail(DiagnosticCode::MalformedGraph, path, "shape must be an array of integers");
  }
  const std::size_t rank = shapeJson.size();
  if (rank < 1 || rank > static_cast<std::size_t>(TensorType::kMaxRank)) {
    fail(DiagnosticCode::UnsupportedRank, path,
         "tensor rank " + std::to_string(rank) + " is outside the supported range 1.." +
             std::to_string(TensorType::kMaxRank));
  }
  std::vector<int64_t> shape;
  shape.reserve(rank);
  for (std::size_t i = 0; i < rank; ++i) {
    const json& dimension = shapeJson.at(i);
    const std::string dimensionPath = atIndex(path, i);
    if (dimension.is_null()) {
      fail(DiagnosticCode::DynamicDimension, dimensionPath,
           "dynamic dimension null is not supported; use a positive integer literal");
    }
    if (dimension.is_string()) {
      fail(DiagnosticCode::DynamicDimension, dimensionPath,
           "symbolic dimension " + dimension.dump() +
               " is not supported; use a positive integer literal");
    }
    if (!isIntegerLiteral(dimension)) {
      fail(DiagnosticCode::MalformedGraph, dimensionPath, "dimension must be an integer literal");
    }
    int64_t value = 0;
    if (dimension.is_number_unsigned()) {
      const uint64_t raw = dimension.get<uint64_t>();
      if (raw > static_cast<uint64_t>(std::numeric_limits<int64_t>::max())) {
        fail(DiagnosticCode::MalformedGraph, dimensionPath, "dimension is too large");
      }
      value = static_cast<int64_t>(raw);
    } else {
      value = dimension.get<int64_t>();
    }
    if (allowInferred && value == -1) {
      shape.push_back(value);
      continue;
    }
    if (value <= 0) {
      fail(DiagnosticCode::MalformedGraph, dimensionPath,
           "dimension must be positive, got " + std::to_string(value));
    }
    shape.push_back(value);
  }
  return shape;
}

void checkElementLimit(const std::vector<int64_t>& shape, const std::string& path) {
  int64_t count = 1;
  for (const int64_t dimension : shape) {
    if (dimension > TensorType::kMaxElements) {
      fail(DiagnosticCode::MalformedGraph, path,
           "tensor has a dimension of " + std::to_string(dimension) +
               ", more than the supported maximum of " + std::to_string(TensorType::kMaxElements) +
               " elements");
    }
    count *= dimension;
    if (count > TensorType::kMaxElements) {
      fail(DiagnosticCode::MalformedGraph, path,
           "tensor has " + std::to_string(count) +
               " elements, more than the supported maximum of " +
               std::to_string(TensorType::kMaxElements));
    }
  }
}

struct Node {
  std::string kind;
  std::string output;
  std::vector<std::string> inputs;
  std::vector<int64_t> shape;
  std::vector<float> values;
  std::vector<int64_t> perm;
};

struct Graph {
  std::string name;
  std::vector<std::string> inputNames;
  std::map<std::string, std::vector<int64_t>> shapes;
  std::vector<Node> nodes;
  std::vector<std::string> outputs;
};

bool isKnownOperator(const std::string& name) {
  return name == "Constant" || name == "Add" || name == "Mul" || name == "ReLU" ||
         name == "MatMul" || name == "Reshape" || name == "Transpose";
}

class GraphParser {
public:
  explicit GraphParser(const json& root) : root_(root) {}

  Graph parse() {
    if (!root_.is_object()) {
      fail(DiagnosticCode::MalformedGraph, "", "graph must be a JSON object");
    }
    for (const auto& entry : root_.items()) {
      const std::string& key = entry.key();
      if (key != "schema_version" && key != "name" && key != "seed" && key != "inputs" &&
          key != "ops" && key != "outputs") {
        fail(DiagnosticCode::UnsupportedAttribute, key, "unknown top-level field \"" + key + "\"");
      }
    }
    requireString(root_, "schema_version", "");
    const std::string version = root_.at("schema_version").get<std::string>();
    if (version != "1.0.0") {
      fail(DiagnosticCode::MalformedGraph, "schema_version",
           "graph schema version \"" + version + "\" is not supported; expected \"1.0.0\"");
    }
    requireString(root_, "name", "");
    graph_.name = root_.at("name").get<std::string>();
    if (!isValidName(graph_.name)) {
      fail(DiagnosticCode::MalformedGraph, "name", "graph name must be a non-empty identifier");
    }
    if (root_.contains("seed") && !isIntegerLiteral(root_.at("seed"))) {
      fail(DiagnosticCode::MalformedGraph, "seed", "seed must be an integer literal");
    }
    parseInputs();
    parseOps();
    parseOutputs();
    return std::move(graph_);
  }

private:
  std::vector<int64_t> parseDescriptor(const json& descriptor, const std::string& path) {
    if (!descriptor.is_object()) {
      fail(DiagnosticCode::MalformedGraph, path, "tensor descriptor must be an object");
    }
    for (const auto& entry : descriptor.items()) {
      const std::string& key = entry.key();
      if (key != "shape" && key != "dtype") {
        fail(DiagnosticCode::UnsupportedAttribute, at(path, key),
             "unknown tensor attribute \"" + key + "\"");
      }
    }
    if (!descriptor.contains("shape")) {
      fail(DiagnosticCode::MalformedGraph, at(path, "shape"), "missing field \"shape\"");
    }
    if (!descriptor.contains("dtype")) {
      fail(DiagnosticCode::MalformedGraph, at(path, "dtype"), "missing field \"dtype\"");
    }
    const json& dtype = descriptor.at("dtype");
    if (!dtype.is_string()) {
      fail(DiagnosticCode::MalformedGraph, at(path, "dtype"), "field \"dtype\" must be a string");
    }
    const std::string dtypeName = dtype.get<std::string>();
    if (dtypeName != "float32") {
      fail(DiagnosticCode::UnsupportedDtype, at(path, "dtype"),
           "element type \"" + dtypeName + "\" is not supported; the frozen dtype is float32");
    }
    std::vector<int64_t> shape = parseShape(descriptor.at("shape"), at(path, "shape"), false);
    checkElementLimit(shape, at(path, "shape"));
    return shape;
  }

  void parseInputs() {
    if (!root_.contains("inputs")) {
      fail(DiagnosticCode::MalformedGraph, "inputs", "missing field \"inputs\"");
    }
    const json& inputs = root_.at("inputs");
    if (!inputs.is_object()) {
      fail(DiagnosticCode::MalformedGraph, "inputs",
           "field \"inputs\" must be an object of named tensors");
    }
    if (inputs.empty()) {
      fail(DiagnosticCode::MalformedGraph, "inputs",
           "graph must declare at least one input tensor");
    }
    for (const auto& entry : inputs.items()) {
      const std::string& name = entry.key();
      const std::string path = at("inputs", name);
      if (!isValidName(name)) {
        fail(DiagnosticCode::MalformedGraph, path,
             "tensor name \"" + name + "\" is not a valid identifier");
      }
      graph_.shapes[name] = parseDescriptor(entry.value(), path);
      graph_.inputNames.push_back(name);
    }
    std::sort(graph_.inputNames.begin(), graph_.inputNames.end());
  }

  void parseOps() {
    if (!root_.contains("ops")) {
      fail(DiagnosticCode::MalformedGraph, "ops", "missing field \"ops\"");
    }
    const json& ops = root_.at("ops");
    if (!ops.is_array()) {
      fail(DiagnosticCode::MalformedGraph, "ops", "field \"ops\" must be an array");
    }
    if (ops.empty()) {
      fail(DiagnosticCode::MalformedGraph, "ops", "graph must contain at least one operation");
    }
    for (std::size_t i = 0; i < ops.size(); ++i) {
      parseOp(ops.at(i), atIndex("ops", i));
    }
  }

  void parseOp(const json& node, const std::string& path) {
    if (!node.is_object()) {
      fail(DiagnosticCode::MalformedGraph, path, "operation must be an object");
    }
    if (!node.contains("op") || !node.at("op").is_string()) {
      fail(DiagnosticCode::MalformedGraph, at(path, "op"),
           "operation must name its kind with a string field \"op\"");
    }
    const std::string opName = node.at("op").get<std::string>();
    if (!isKnownOperator(opName)) {
      fail(DiagnosticCode::UnsupportedOperator, at(path, "op"),
           "operator \"" + opName + "\" is not in the MVP operator set");
    }
    checkAttributes(node, path, opName);
    if (opName == "Constant") {
      parseConstant(node, path);
    } else if (opName == "Add" || opName == "Mul") {
      parseElementwise(node, path, opName);
    } else if (opName == "ReLU") {
      parseRelu(node, path);
    } else if (opName == "MatMul") {
      parseMatMul(node, path);
    } else if (opName == "Reshape") {
      parseReshape(node, path);
    } else if (opName == "Transpose") {
      parseTranspose(node, path);
    } else {
      fail(DiagnosticCode::MalformedGraph, path, "unhandled operator \"" + opName + "\"");
    }
  }

  void checkAttributes(const json& node, const std::string& path, const std::string& opName) {
    std::set<std::string> allowed{"op", "inputs", "output"};
    if (opName == "Constant") {
      allowed = {"op", "output", "shape", "value"};
    } else if (opName == "Reshape") {
      allowed = {"op", "inputs", "output", "shape"};
    } else if (opName == "Transpose") {
      allowed = {"op", "inputs", "output", "perm"};
    }
    for (const auto& entry : node.items()) {
      const std::string& key = entry.key();
      if (allowed.count(key) == 0) {
        fail(DiagnosticCode::UnsupportedAttribute, at(path, key),
             "operator " + opName + " does not accept attribute \"" + key + "\"");
      }
    }
  }

  std::string requireOutput(const json& node, const std::string& path) {
    requireString(node, "output", path);
    const std::string output = node.at("output").get<std::string>();
    if (!isValidName(output)) {
      fail(DiagnosticCode::MalformedGraph, at(path, "output"),
           "tensor name \"" + output + "\" is not a valid identifier");
    }
    if (graph_.shapes.count(output) != 0) {
      fail(DiagnosticCode::MalformedGraph, at(path, "output"),
           "tensor \"" + output + "\" is defined more than once");
    }
    return output;
  }

  std::vector<std::string> requireInputs(const json& node, const std::string& path,
                                         std::size_t expected, const std::string& opName) {
    if (!node.contains("inputs")) {
      fail(DiagnosticCode::MalformedGraph, at(path, "inputs"), "missing field \"inputs\"");
    }
    const json& inputs = node.at("inputs");
    if (!inputs.is_array()) {
      fail(DiagnosticCode::MalformedGraph, at(path, "inputs"),
           "field \"inputs\" must be an array of tensor names");
    }
    if (inputs.size() != expected) {
      fail(DiagnosticCode::MalformedGraph, at(path, "inputs"),
           "operator " + opName + " expects " + std::to_string(expected) + " inputs, got " +
               std::to_string(inputs.size()));
    }
    std::vector<std::string> names;
    names.reserve(expected);
    for (std::size_t i = 0; i < inputs.size(); ++i) {
      const std::string inputPath = atIndex(at(path, "inputs"), i);
      if (!inputs.at(i).is_string()) {
        fail(DiagnosticCode::MalformedGraph, inputPath, "input must be a tensor name");
      }
      names.push_back(inputs.at(i).get<std::string>());
    }
    return names;
  }

  std::vector<int64_t> requireShape(const std::string& name, const std::string& field) const {
    const auto it = graph_.shapes.find(name);
    if (it == graph_.shapes.end()) {
      fail(DiagnosticCode::MalformedGraph, field, "unknown tensor \"" + name + "\"");
    }
    return it->second;
  }

  void define(const std::string& output, const std::vector<int64_t>& shape, const std::string& kind,
              const std::vector<std::string>& inputs, std::vector<float> values = {},
              std::vector<int64_t> perm = {}) {
    graph_.shapes[output] = shape;
    Node node;
    node.kind = kind;
    node.output = output;
    node.inputs = inputs;
    node.shape = shape;
    node.values = std::move(values);
    node.perm = std::move(perm);
    graph_.nodes.push_back(std::move(node));
  }

  void parseConstant(const json& node, const std::string& path) {
    const std::string output = requireOutput(node, path);
    if (!node.contains("shape")) {
      fail(DiagnosticCode::MalformedGraph, at(path, "shape"), "missing field \"shape\"");
    }
    if (!node.contains("value")) {
      fail(DiagnosticCode::MalformedGraph, at(path, "value"), "missing field \"value\"");
    }
    std::vector<int64_t> shape = parseShape(node.at("shape"), at(path, "shape"), false);
    checkElementLimit(shape, at(path, "shape"));
    const json& value = node.at("value");
    if (!value.is_array()) {
      fail(DiagnosticCode::MalformedGraph, at(path, "value"),
           "field \"value\" must be an array of numbers");
    }
    std::vector<float> values;
    values.reserve(value.size());
    for (std::size_t i = 0; i < value.size(); ++i) {
      const json& element = value.at(i);
      const std::string elementPath = atIndex(at(path, "value"), i);
      if (!element.is_number()) {
        fail(DiagnosticCode::UnsupportedDtype, elementPath,
             "constant literal " + element.dump() + " is not a float32 number");
      }
      values.push_back(static_cast<float>(element.get<double>()));
    }
    const int64_t expected = tgvc::elementCount(shape);
    if (static_cast<int64_t>(values.size()) != expected) {
      fail(DiagnosticCode::MalformedGraph, at(path, "value"),
           "constant has " + std::to_string(values.size()) + " values but shape " +
               shapeToString(shape) + " needs " + std::to_string(expected));
    }
    define(output, shape, "Constant", {}, std::move(values));
  }

  void parseElementwise(const json& node, const std::string& path, const std::string& opName) {
    const std::string output = requireOutput(node, path);
    const std::vector<std::string> inputs = requireInputs(node, path, 2, opName);
    const std::vector<int64_t> lhs = requireShape(inputs[0], atIndex(at(path, "inputs"), 0));
    const std::vector<int64_t> rhs = requireShape(inputs[1], atIndex(at(path, "inputs"), 1));
    if (lhs != rhs) {
      fail(DiagnosticCode::MalformedGraph, at(path, "inputs"),
           "operands have shapes " + shapeToString(lhs) + " and " + shapeToString(rhs) +
               "; elementwise broadcasting is outside the frozen matrix");
    }
    define(output, lhs, opName, inputs);
  }

  void parseRelu(const json& node, const std::string& path) {
    const std::string output = requireOutput(node, path);
    const std::vector<std::string> inputs = requireInputs(node, path, 1, "ReLU");
    const std::vector<int64_t> input = requireShape(inputs[0], atIndex(at(path, "inputs"), 0));
    define(output, input, "ReLU", inputs);
  }

  void parseMatMul(const json& node, const std::string& path) {
    const std::string output = requireOutput(node, path);
    const std::vector<std::string> inputs = requireInputs(node, path, 2, "MatMul");
    const std::vector<int64_t> lhs = requireShape(inputs[0], atIndex(at(path, "inputs"), 0));
    const std::vector<int64_t> rhs = requireShape(inputs[1], atIndex(at(path, "inputs"), 1));
    if (lhs.size() != 2 || rhs.size() != 2) {
      fail(DiagnosticCode::UnsupportedRank, at(path, "inputs"),
           "MatMul requires rank-2 operands, got ranks " + std::to_string(lhs.size()) + " and " +
               std::to_string(rhs.size()));
    }
    if (lhs[1] != rhs[0]) {
      fail(DiagnosticCode::MalformedGraph, at(path, "inputs"),
           "MatMul inner dimensions differ: " + std::to_string(lhs[1]) + " and " +
               std::to_string(rhs[0]));
    }
    const std::vector<int64_t> result{lhs[0], rhs[1]};
    checkElementLimit(result, at(path, "output"));
    define(output, result, "MatMul", inputs);
  }

  void parseReshape(const json& node, const std::string& path) {
    const std::string output = requireOutput(node, path);
    const std::vector<std::string> inputs = requireInputs(node, path, 1, "Reshape");
    const std::vector<int64_t> input = requireShape(inputs[0], atIndex(at(path, "inputs"), 0));
    if (!node.contains("shape")) {
      fail(DiagnosticCode::MalformedGraph, at(path, "shape"), "missing field \"shape\"");
    }
    const std::string shapePath = at(path, "shape");
    std::vector<int64_t> requested = parseShape(node.at("shape"), shapePath, true);
    std::size_t inferredCount = 0;
    std::size_t inferredPosition = 0;
    for (std::size_t i = 0; i < requested.size(); ++i) {
      if (requested[i] == -1) {
        ++inferredCount;
        inferredPosition = i;
      }
    }
    if (inferredCount > 1) {
      fail(DiagnosticCode::MalformedGraph, shapePath,
           "Reshape allows at most one inferred dimension (-1), got " +
               std::to_string(inferredCount));
    }
    const int64_t total = tgvc::elementCount(input);
    int64_t known = 1;
    for (const int64_t dimension : requested) {
      if (dimension == -1) {
        continue;
      }
      if (dimension > TensorType::kMaxElements) {
        fail(DiagnosticCode::MalformedGraph, shapePath,
             "Reshape dimension " + std::to_string(dimension) + " exceeds the supported maximum");
      }
      known *= dimension;
      if (known > TensorType::kMaxElements) {
        fail(DiagnosticCode::MalformedGraph, shapePath,
             "requested Reshape shape exceeds the supported maximum of " +
                 std::to_string(TensorType::kMaxElements) + " elements");
      }
    }
    if (inferredCount == 1) {
      if (total % known != 0) {
        fail(DiagnosticCode::MalformedGraph, shapePath,
             "cannot infer the Reshape dimension: " + std::to_string(total) +
                 " elements are not divisible by " + std::to_string(known));
      }
      requested[inferredPosition] = total / known;
    } else if (tgvc::elementCount(requested) != total) {
      fail(DiagnosticCode::MalformedGraph, shapePath,
           "Reshape must preserve the element count: input has " + std::to_string(total) +
               " elements, requested shape " + shapeToString(requested) + " has " +
               std::to_string(tgvc::elementCount(requested)));
    }
    define(output, requested, "Reshape", inputs);
  }

  void parseTranspose(const json& node, const std::string& path) {
    const std::string output = requireOutput(node, path);
    const std::vector<std::string> inputs = requireInputs(node, path, 1, "Transpose");
    const std::vector<int64_t> input = requireShape(inputs[0], atIndex(at(path, "inputs"), 0));
    if (!node.contains("perm")) {
      fail(DiagnosticCode::MalformedGraph, at(path, "perm"), "missing field \"perm\"");
    }
    const json& permJson = node.at("perm");
    const std::string permPath = at(path, "perm");
    if (!permJson.is_array()) {
      fail(DiagnosticCode::MalformedGraph, permPath, "field \"perm\" must be an array of integers");
    }
    if (permJson.size() != input.size()) {
      fail(DiagnosticCode::MalformedGraph, permPath,
           "permutation has length " + std::to_string(permJson.size()) +
               ", expected the input rank " + std::to_string(input.size()));
    }
    std::vector<int64_t> perm;
    perm.reserve(permJson.size());
    std::vector<bool> seen(input.size(), false);
    for (std::size_t i = 0; i < permJson.size(); ++i) {
      const json& element = permJson.at(i);
      const std::string elementPath = atIndex(permPath, i);
      if (!isIntegerLiteral(element)) {
        fail(DiagnosticCode::MalformedGraph, elementPath, "permutation entry must be an integer");
      }
      const int64_t value = element.get<int64_t>();
      if (value < 0 || value >= static_cast<int64_t>(input.size())) {
        fail(DiagnosticCode::MalformedGraph, elementPath,
             "permutation entry " + std::to_string(value) + " is outside the input rank " +
                 std::to_string(input.size()));
      }
      if (seen[static_cast<std::size_t>(value)]) {
        fail(DiagnosticCode::MalformedGraph, elementPath,
             "permutation contains duplicate entry " + std::to_string(value));
      }
      seen[static_cast<std::size_t>(value)] = true;
      perm.push_back(value);
    }
    std::vector<int64_t> result(input.size(), 0);
    for (std::size_t i = 0; i < input.size(); ++i) {
      result[i] = input[static_cast<std::size_t>(perm[i])];
    }
    define(output, result, "Transpose", inputs, {}, std::move(perm));
  }

  void parseOutputs() {
    if (!root_.contains("outputs")) {
      fail(DiagnosticCode::MalformedGraph, "outputs", "missing field \"outputs\"");
    }
    const json& outputs = root_.at("outputs");
    if (!outputs.is_array() || outputs.empty()) {
      fail(DiagnosticCode::MalformedGraph, "outputs",
           "field \"outputs\" must be a non-empty array of tensor names");
    }
    std::set<std::string> seen;
    for (std::size_t i = 0; i < outputs.size(); ++i) {
      const std::string outputPath = atIndex("outputs", i);
      if (!outputs.at(i).is_string()) {
        fail(DiagnosticCode::MalformedGraph, outputPath, "output must be a tensor name");
      }
      const std::string name = outputs.at(i).get<std::string>();
      if (graph_.shapes.count(name) == 0) {
        fail(DiagnosticCode::MalformedGraph, outputPath,
             "output \"" + name + "\" is not a defined value");
      }
      if (!seen.insert(name).second) {
        fail(DiagnosticCode::MalformedGraph, outputPath,
             "output \"" + name + "\" is listed more than once");
      }
      graph_.outputs.push_back(name);
    }
  }

  const json& root_;
  Graph graph_;
};

std::string graphNameOf(const json& root) {
  if (root.is_object()) {
    const auto it = root.find("name");
    if (it != root.end() && it->is_string()) {
      return it->get<std::string>();
    }
  }
  return {};
}

ImportResult importFailure(std::string message) {
  ImportResult result;
  result.error = std::move(message);
  return result;
}

ImportResult buildModule(const Graph& graph, mlir::MLIRContext* context) {
  context->getOrLoadDialect<tgvc::TGVCDialect>();
  context->getOrLoadDialect<mlir::func::FuncDialect>();
  const mlir::Location location = mlir::UnknownLoc::get(context);
  const mlir::Type floatType = mlir::Float32Type::get(context);
  const auto makeType = [&](const std::vector<int64_t>& shape) -> mlir::Type {
    return TensorType::get(context, llvm::ArrayRef<int64_t>(shape), floatType);
  };

  llvm::SmallVector<mlir::Type> inputTypes;
  inputTypes.reserve(graph.inputNames.size());
  for (const std::string& name : graph.inputNames) {
    inputTypes.push_back(makeType(graph.shapes.at(name)));
  }
  llvm::SmallVector<mlir::Type> outputTypes;
  outputTypes.reserve(graph.outputs.size());
  for (const std::string& name : graph.outputs) {
    outputTypes.push_back(makeType(graph.shapes.at(name)));
  }

  mlir::OwningOpRef<mlir::ModuleOp> module =
      mlir::ModuleOp::create(location, mlir::StringRef(graph.name));
  mlir::OpBuilder moduleBuilder(module->getBodyRegion());
  mlir::func::FuncOp function = moduleBuilder.create<mlir::func::FuncOp>(
      location, "main", mlir::FunctionType::get(context, inputTypes, outputTypes));
  mlir::Block* entry = function.addEntryBlock();
  mlir::OpBuilder builder(entry, entry->end());

  std::map<std::string, mlir::Value> values;
  for (std::size_t i = 0; i < graph.inputNames.size(); ++i) {
    values[graph.inputNames[i]] = entry->getArgument(static_cast<unsigned>(i));
  }

  for (const Node& node : graph.nodes) {
    const mlir::Type resultType = makeType(graph.shapes.at(node.output));
    if (node.kind == "Constant") {
      const auto shapedType =
          mlir::RankedTensorType::get(llvm::ArrayRef<int64_t>(node.shape), floatType);
      llvm::SmallVector<mlir::APFloat> literals;
      literals.reserve(node.values.size());
      for (const float raw : node.values) {
        literals.emplace_back(raw);
      }
      const mlir::DenseElementsAttr literal =
          mlir::DenseElementsAttr::get(shapedType, llvm::ArrayRef<mlir::APFloat>(literals));
      values[node.output] =
          builder.create<tgvc::ConstantOp>(location, resultType, literal).getResult();
    } else if (node.kind == "Add") {
      values[node.output] =
          builder
              .create<tgvc::AddOp>(location, resultType, values.at(node.inputs[0]),
                                   values.at(node.inputs[1]))
              .getResult();
    } else if (node.kind == "Mul") {
      values[node.output] =
          builder
              .create<tgvc::MulOp>(location, resultType, values.at(node.inputs[0]),
                                   values.at(node.inputs[1]))
              .getResult();
    } else if (node.kind == "ReLU") {
      values[node.output] =
          builder.create<tgvc::ReluOp>(location, resultType, values.at(node.inputs[0])).getResult();
    } else if (node.kind == "MatMul") {
      values[node.output] =
          builder
              .create<tgvc::MatMulOp>(location, resultType, values.at(node.inputs[0]),
                                      values.at(node.inputs[1]))
              .getResult();
    } else if (node.kind == "Reshape") {
      values[node.output] =
          builder.create<tgvc::ReshapeOp>(location, resultType, values.at(node.inputs[0]))
              .getResult();
    } else if (node.kind == "Transpose") {
      values[node.output] =
          builder
              .create<tgvc::TransposeOp>(location, resultType, values.at(node.inputs[0]),
                                         llvm::ArrayRef<int64_t>(node.perm))
              .getResult();
    }
  }

  llvm::SmallVector<mlir::Value> results;
  results.reserve(graph.outputs.size());
  for (const std::string& name : graph.outputs) {
    results.push_back(values.at(name));
  }
  builder.create<mlir::func::ReturnOp>(location, llvm::ArrayRef<mlir::Value>(results));

  ImportResult result;
  result.module = std::move(module);
  return result;
}

} // namespace

ImportResult importGraphJson(llvm::StringRef source, mlir::MLIRContext* context) {
  json root;
  try {
    root = json::parse(source.begin(), source.end());
  } catch (const json::parse_error& error) {
    return importFailure(formatGraphDiagnostic(DiagnosticCode::MalformedGraph, "", "source",
                                               std::string("invalid JSON: ") + error.what()));
  }
  try {
    GraphParser parser(root);
    Graph graph = parser.parse();
    return buildModule(graph, context);
  } catch (const ParseFailure& failure) {
    return importFailure(
        formatGraphDiagnostic(failure.code, graphNameOf(root), failure.field, failure.message));
  }
}

ImportResult importGraphFile(llvm::StringRef path, mlir::MLIRContext* context) {
  auto buffer = llvm::MemoryBuffer::getFile(path);
  if (!buffer) {
    return importFailure(formatGraphDiagnostic(DiagnosticCode::MalformedGraph, "", "path",
                                               "cannot read graph file " + path.str()));
  }
  return importGraphJson((*buffer)->getBuffer(), context);
}

} // namespace tgvc::frontend
