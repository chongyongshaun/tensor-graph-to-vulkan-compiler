#include "TGVC/Reference/Interpreter.h"

#include "TGVC/Dialect/TGVCOps.h"
#include "TGVC/Dialect/TGVCTypes.h"

#include "mlir/Dialect/Func/IR/FuncOps.h"
#include "mlir/IR/BuiltinAttributes.h"
#include "mlir/IR/Verifier.h"
#include "llvm/ADT/APFloat.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/STLExtras.h"
#include "llvm/Support/raw_ostream.h"

#include <algorithm>
#include <cmath>
#include <sstream>
#include <string>

namespace tgvc::reference {
namespace {

constexpr const char* kMainFunction = "main";

std::string formatTensor(const Tensor& tensor) {
  std::ostringstream out;
  out << '[';
  for (size_t i = 0; i < tensor.values.size(); ++i) {
    if (i != 0) {
      out << ", ";
    }
    out << tensor.values[i];
  }
  out << ']';
  return out.str();
}

std::vector<int64_t> shapeOf(mlir::Type type) {
  auto tensorType = mlir::dyn_cast<tgvc::TensorType>(type);
  if (!tensorType) {
    return {};
  }
  return tensorType.getShape().vec();
}

bool sameShape(const std::vector<int64_t>& left, const std::vector<int64_t>& right) {
  return left == right;
}

int64_t elementCount(const std::vector<int64_t>& shape) {
  int64_t count = 1;
  for (int64_t dimension : shape) {
    count *= dimension;
  }
  return count;
}

std::vector<float> elementwise(const std::vector<float>& left, const std::vector<float>& right,
                               bool multiply) {
  std::vector<float> out(left.size());
  for (size_t i = 0; i < left.size(); ++i) {
    out[i] = multiply ? left[i] * right[i] : left[i] + right[i];
  }
  return out;
}

std::vector<float> matmul(const Tensor& left, const Tensor& right, std::vector<int64_t>& shape) {
  const int64_t m = left.shape[0];
  const int64_t k = left.shape[1];
  const int64_t n = right.shape[1];
  shape = {m, n};
  std::vector<float> out(static_cast<size_t>(m * n), 0.0f);
  for (int64_t i = 0; i < m; ++i) {
    for (int64_t j = 0; j < n; ++j) {
      double sum = 0.0;
      for (int64_t p = 0; p < k; ++p) {
        sum += static_cast<double>(left.values[static_cast<size_t>(i * k + p)]) *
               static_cast<double>(right.values[static_cast<size_t>(p * n + j)]);
      }
      out[static_cast<size_t>(i * n + j)] = static_cast<float>(sum);
    }
  }
  return out;
}

std::vector<int64_t> stridesOf(const std::vector<int64_t>& shape) {
  std::vector<int64_t> strides(shape.size(), 1);
  for (int64_t d = static_cast<int64_t>(shape.size()) - 2; d >= 0; --d) {
    strides[static_cast<size_t>(d)] =
        strides[static_cast<size_t>(d + 1)] * shape[static_cast<size_t>(d + 1)];
  }
  return strides;
}

std::vector<float> transpose(const Tensor& input, const std::vector<int64_t>& perm,
                             std::vector<int64_t>& shape) {
  const size_t rank = input.shape.size();
  shape.resize(rank);
  for (size_t d = 0; d < rank; ++d) {
    shape[d] = input.shape[static_cast<size_t>(perm[d])];
  }
  const std::vector<int64_t> inStrides = stridesOf(input.shape);
  const std::vector<int64_t> outStrides = stridesOf(shape);
  std::vector<float> out(input.values.size(), 0.0f);
  for (int64_t linear = 0; linear < static_cast<int64_t>(input.values.size()); ++linear) {
    int64_t remaining = linear;
    int64_t outLinear = 0;
    for (size_t d = 0; d < rank; ++d) {
      const int64_t coordinate = remaining / inStrides[d];
      remaining %= inStrides[d];
      outLinear += coordinate * outStrides[static_cast<size_t>(perm[d])];
    }
    out[static_cast<size_t>(outLinear)] = input.values[static_cast<size_t>(linear)];
  }
  return out;
}

} // namespace

Result evaluate(mlir::ModuleOp module, const std::vector<Tensor>& inputs, bool dumpIntermediates) {
  Result result;
  if (mlir::failed(mlir::verify(module))) {
    result.error = "graph has not passed verification";
    return result;
  }

  auto function = module.lookupSymbol<mlir::func::FuncOp>(kMainFunction);
  if (!function || function.getBody().empty()) {
    result.error = "graph has no entry function named 'main'";
    return result;
  }

  const size_t expectedInputs = function.getNumArguments();
  if (inputs.size() != expectedInputs) {
    result.error = "graph expects " + std::to_string(expectedInputs) + " inputs, got " +
                   std::to_string(inputs.size());
    return result;
  }

  llvm::DenseMap<mlir::Value, Tensor> values;
  for (size_t index = 0; index < expectedInputs; ++index) {
    const std::vector<int64_t> expectedShape = shapeOf(function.getArgumentTypes()[index]);
    if (!sameShape(inputs[index].shape, expectedShape)) {
      result.error = "input " + std::to_string(index) + " shape does not match the graph";
      return result;
    }
    if (static_cast<int64_t>(inputs[index].values.size()) != elementCount(expectedShape)) {
      result.error = "input " + std::to_string(index) + " value count does not match its shape";
      return result;
    }
    values.insert({function.getArgument(index), inputs[index]});
  }

  for (mlir::Operation& operation : function.getBody().front().getOperations()) {
    if (auto returnOp = llvm::dyn_cast<mlir::func::ReturnOp>(operation)) {
      for (mlir::Value operand : returnOp.getOperands()) {
        auto found = values.find(operand);
        if (found == values.end()) {
          result.error = "returned value was never computed";
          return result;
        }
        result.outputs.push_back(found->second);
      }
      return result;
    }

    Tensor produced;
    if (auto constant = llvm::dyn_cast<tgvc::ConstantOp>(operation)) {
      produced.shape = shapeOf(constant.getResult().getType());
      auto dense = llvm::cast<mlir::DenseElementsAttr>(constant.getValue());
      for (llvm::APFloat value : dense.getValues<llvm::APFloat>()) {
        produced.values.push_back(value.convertToFloat());
      }
    } else if (auto add = llvm::dyn_cast<tgvc::AddOp>(operation)) {
      const Tensor& lhs = values.find(add.getLhs())->second;
      const Tensor& rhs = values.find(add.getRhs())->second;
      produced.shape = shapeOf(add.getResult().getType());
      produced.values = elementwise(lhs.values, rhs.values, false);
    } else if (auto mul = llvm::dyn_cast<tgvc::MulOp>(operation)) {
      const Tensor& lhs = values.find(mul.getLhs())->second;
      const Tensor& rhs = values.find(mul.getRhs())->second;
      produced.shape = shapeOf(mul.getResult().getType());
      produced.values = elementwise(lhs.values, rhs.values, true);
    } else if (auto relu = llvm::dyn_cast<tgvc::ReluOp>(operation)) {
      const Tensor& input = values.find(relu.getInput())->second;
      produced.shape = shapeOf(relu.getResult().getType());
      produced.values.resize(input.values.size());
      for (size_t i = 0; i < input.values.size(); ++i) {
        produced.values[i] = input.values[i] < 0.0f ? 0.0f : input.values[i];
      }
    } else if (auto matmulOp = llvm::dyn_cast<tgvc::MatMulOp>(operation)) {
      produced.values = matmul(values.find(matmulOp.getLhs())->second,
                               values.find(matmulOp.getRhs())->second, produced.shape);
    } else if (auto reshape = llvm::dyn_cast<tgvc::ReshapeOp>(operation)) {
      const Tensor& input = values.find(reshape.getInput())->second;
      produced.shape = shapeOf(reshape.getResult().getType());
      produced.values = input.values;
    } else if (auto trans = llvm::dyn_cast<tgvc::TransposeOp>(operation)) {
      produced.values =
          transpose(values.find(trans.getInput())->second, trans.getPerm().vec(), produced.shape);
    } else {
      result.error = "unsupported operation in the reference interpreter: " +
                     operation.getName().getStringRef().str();
      return result;
    }

    for (mlir::Value res : operation.getResults()) {
      values.insert({res, produced});
    }
    if (dumpIntermediates) {
      for (mlir::Value res : operation.getResults()) {
        std::string name;
        llvm::raw_string_ostream os(name);
        res.printAsOperand(os, mlir::OpPrintingFlags());
        result.dump += os.str() + " = " + operation.getName().getStringRef().str() + " " +
                       formatTensor(produced) + "\n";
      }
    }
  }

  result.error = "graph did not return a value";
  return result;
}

} // namespace tgvc::reference
