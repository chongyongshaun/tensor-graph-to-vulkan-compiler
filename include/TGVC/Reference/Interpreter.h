#ifndef TGVC_REFERENCE_INTERPRETER_H
#define TGVC_REFERENCE_INTERPRETER_H

#include "mlir/IR/BuiltinOps.h"

#include <cstdint>
#include <string>
#include <vector>

namespace tgvc::reference {

struct Tensor {
  std::vector<int64_t> shape;
  std::vector<float> values;
};

struct Result {
  std::vector<Tensor> outputs;
  std::string dump;
  std::string error;

  explicit operator bool() const {
    return error.empty();
  }
};

Result evaluate(mlir::ModuleOp module, const std::vector<Tensor>& inputs,
                bool dumpIntermediates = false);

} // namespace tgvc::reference

#endif // TGVC_REFERENCE_INTERPRETER_H
