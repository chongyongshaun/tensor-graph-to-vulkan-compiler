#ifndef TGVC_DIALECT_TGVCTYPES_H
#define TGVC_DIALECT_TGVCTYPES_H

#include "mlir/IR/BuiltinTypes.h"
#include "mlir/IR/Types.h"
#include "mlir/Support/LLVM.h"
#include "llvm/ADT/ArrayRef.h"

#include <cstdint>
#include <optional>
#include <utility>

namespace tgvc {

namespace detail {

struct TensorTypeStorage : public mlir::TypeStorage {
  using KeyTy = std::pair<llvm::ArrayRef<int64_t>, mlir::Type>;

  explicit TensorTypeStorage(const KeyTy& key) : shape(key.first), elementType(key.second) {}

  bool operator==(const KeyTy& key) const {
    return key.first == shape && key.second == elementType;
  }

  static TensorTypeStorage* construct(mlir::TypeStorageAllocator& allocator, const KeyTy& key) {
    // copyInto gives the storage a stable copy of the shape in the allocator.
    const KeyTy copy(allocator.copyInto(key.first), key.second);
    return new (allocator.allocate<TensorTypeStorage>()) TensorTypeStorage(copy);
  }

  llvm::ArrayRef<int64_t> shape;
  mlir::Type elementType;
};

} // namespace detail

// A ranked, statically shaped float32 tensor: `!tgvc.tensor<2x2xf32>`.
//
// The type carries the project's MVP invariant in the IR itself. Rank is 1 to 4,
// every dimension is a positive literal, and the element count is bounded so a
// graph cannot ask for an allocation the runtime will refuse anyway.
class TensorType : public mlir::Type::TypeBase<TensorType, mlir::Type, detail::TensorTypeStorage,
                                               mlir::ShapedType::Trait> {
public:
  using Base::Base;

  // Registry name used by mlir::AbstractType when the dialect registers this
  // class; it must match the namespace prefix printed in the IR.
  static constexpr ::llvm::StringLiteral name = "tgvc.tensor";

  static constexpr int64_t kMaxRank = 4;
  static constexpr int64_t kMaxElements = 1 << 24; // 16 777 216

  static TensorType get(mlir::MLIRContext* context, llvm::ArrayRef<int64_t> shape,
                        mlir::Type elementType) {
    return Base::get(context, std::make_pair(shape, elementType));
  }

  // ShapedType interface: the type is always ranked and every dimension is a
  // known literal, which is what lets a `dense<...>` literal be parsed against
  // it and lets constant folding produce attributes.
  llvm::ArrayRef<int64_t> getShape() const {
    return getImpl()->shape;
  }
  mlir::Type getElementType() const {
    return getImpl()->elementType;
  }
  bool hasRank() const {
    return true;
  }

  TensorType cloneWith(std::optional<llvm::ArrayRef<int64_t>> shape, mlir::Type elementType) const {
    return TensorType::get(getContext(), shape ? *shape : getShape(), elementType);
  }
  int64_t getRank() const {
    return static_cast<int64_t>(getShape().size());
  }
  int64_t getNumElements() const;

  // True when the shape obeys the frozen matrix: rank 1..4, dims > 0, and a
  // total element count within kMaxElements. Used by the parser so the message
  // can say which rule was broken.
  static bool isValidShape(llvm::ArrayRef<int64_t> shape);

  // The number of elements, or -1 when the shape is invalid (overflow included).
  static int64_t elementCount(llvm::ArrayRef<int64_t> shape);
};

} // namespace tgvc

#endif // TGVC_DIALECT_TGVCTYPES_H
