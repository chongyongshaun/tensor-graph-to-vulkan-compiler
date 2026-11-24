#ifndef TGVC_DIALECT_INFERENCE_H
#define TGVC_DIALECT_INFERENCE_H

#include "mlir/IR/Location.h"
#include "mlir/Support/LogicalResult.h"
#include "llvm/ADT/ArrayRef.h"
#include "llvm/ADT/SmallVector.h"

#include <cstdint>

namespace tgvc {

// Shape contracts of the MVP matrix, in one place.
//
// The operation verifiers call these functions instead of repeating the rules,
// so a rule can only be wrong once and a test of the function is a test of the
// verifier. Every failure carries the diagnostic a user will actually read.
using Shape = llvm::SmallVector<int64_t, 4>;

// Elementwise operations: no broadcasting, no implicit conversion.
mlir::LogicalResult checkIdenticalShapes(mlir::Location location, llvm::ArrayRef<int64_t> lhs,
                                         llvm::ArrayRef<int64_t> rhs,
                                         llvm::ArrayRef<int64_t> result);

// MatMul: rank 2, inner dimensions equal, result is lhs[0] x rhs[1].
mlir::LogicalResult checkMatMulShape(mlir::Location location, llvm::ArrayRef<int64_t> lhs,
                                     llvm::ArrayRef<int64_t> rhs, llvm::ArrayRef<int64_t> result);

// Reshape: the declared result holds the same number of elements.
mlir::LogicalResult checkReshapeShape(mlir::Location location, llvm::ArrayRef<int64_t> input,
                                      llvm::ArrayRef<int64_t> result);

// Transpose: the permutation is complete, unique, in range, and the result is
// the permuted input shape.
mlir::LogicalResult checkTransposeShape(mlir::Location location, llvm::ArrayRef<int64_t> input,
                                        llvm::ArrayRef<int64_t> permutation,
                                        llvm::ArrayRef<int64_t> result);

// The element count, or -1 on overflow. Used when a rule needs the number
// rather than the shape.
int64_t elementCount(llvm::ArrayRef<int64_t> shape);

} // namespace tgvc

#endif // TGVC_DIALECT_INFERENCE_H
