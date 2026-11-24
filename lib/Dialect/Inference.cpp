#include "TGVC/Dialect/Inference.h"

#include "mlir/IR/Diagnostics.h"

namespace tgvc {

int64_t elementCount(llvm::ArrayRef<int64_t> shape) {
  int64_t count = 1;
  for (const int64_t dimension : shape) {
    count *= dimension;
  }
  return count;
}

mlir::LogicalResult checkIdenticalShapes(mlir::Location location, llvm::ArrayRef<int64_t> lhs,
                                         llvm::ArrayRef<int64_t> rhs,
                                         llvm::ArrayRef<int64_t> result) {
  if (lhs != rhs) {
    return mlir::emitError(location, "operands must have identical shapes, got ")
           << lhs << " and " << rhs << "; broadcasting is not part of the frozen matrix";
  }
  if (lhs != result) {
    return mlir::emitError(location, "result shape must be ") << lhs << ", got " << result;
  }
  return mlir::success();
}

mlir::LogicalResult checkMatMulShape(mlir::Location location, llvm::ArrayRef<int64_t> lhs,
                                     llvm::ArrayRef<int64_t> rhs, llvm::ArrayRef<int64_t> result) {
  if (lhs.size() != 2 || rhs.size() != 2) {
    return mlir::emitError(location, "matmul takes rank-2 tensors, got rank ")
           << lhs.size() << " and " << rhs.size();
  }
  if (lhs[1] != rhs[0]) {
    return mlir::emitError(location, "inner dimensions disagree: lhs is ")
           << lhs << " and rhs is " << rhs;
  }
  const Shape expected{lhs[0], rhs[1]};
  if (llvm::ArrayRef(expected) != result) {
    return mlir::emitError(location, "result shape must be ")
           << llvm::ArrayRef(expected) << ", got " << result;
  }
  return mlir::success();
}

mlir::LogicalResult checkReshapeShape(mlir::Location location, llvm::ArrayRef<int64_t> input,
                                      llvm::ArrayRef<int64_t> result) {
  const int64_t before = elementCount(input);
  const int64_t after = elementCount(result);
  if (before != after) {
    return mlir::emitError(location, "reshape must preserve the element count: ")
           << before << " elements become " << after;
  }
  return mlir::success();
}

mlir::LogicalResult checkTransposeShape(mlir::Location location, llvm::ArrayRef<int64_t> input,
                                        llvm::ArrayRef<int64_t> permutation,
                                        llvm::ArrayRef<int64_t> result) {
  const auto rank = static_cast<int64_t>(input.size());
  if (static_cast<int64_t>(permutation.size()) != rank) {
    return mlir::emitError(location, "the permutation must name every dimension: rank is ")
           << rank << " but the permutation has " << permutation.size() << " entries";
  }
  llvm::SmallVector<bool, 4> seen(permutation.size(), false);
  for (const int64_t index : permutation) {
    if (index < 0 || index >= rank) {
      return mlir::emitError(location, "permutation entry ") << index << " is out of range";
    }
    if (seen[index]) {
      return mlir::emitError(location, "permutation entry ") << index << " repeats";
    }
    seen[index] = true;
  }
  Shape expected;
  expected.reserve(permutation.size());
  for (const int64_t index : permutation) {
    expected.push_back(input[index]);
  }
  if (llvm::ArrayRef(expected) != result) {
    return mlir::emitError(location, "result shape must be ")
           << llvm::ArrayRef(expected) << ", got " << result;
  }
  return mlir::success();
}

} // namespace tgvc
