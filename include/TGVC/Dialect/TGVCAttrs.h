#ifndef TGVC_DIALECT_TGVCATTRS_H
#define TGVC_DIALECT_TGVCATTRS_H

#include "mlir/IR/Attributes.h"
#include "llvm/ADT/StringRef.h"

#include <cstdint>
#include <optional>

namespace tgvc {

namespace detail {

struct LayoutAttrStorage : public mlir::AttributeStorage {
  using KeyTy = uint32_t;

  explicit LayoutAttrStorage(uint32_t encoded) : value(encoded) {}

  bool operator==(const KeyTy& key) const { return key == value; }

  static LayoutAttrStorage* construct(mlir::AttributeStorageAllocator& allocator,
                                      const KeyTy& key) {
    return new (allocator.allocate<LayoutAttrStorage>()) LayoutAttrStorage(key);
  }

  uint32_t value;
};

}  // namespace detail

// Memory layout of a tensor value: `#tgvc.layout<row_major>`.
//
// The MVP is row-major only; column-major exists in the syntax so that the
// choice is explicit and a future schedule can name what it wants, rather than
// having "row major" be an unstated assumption.
class LayoutAttr
    : public mlir::Attribute::AttrBase<LayoutAttr, mlir::Attribute,
                                       detail::LayoutAttrStorage> {
 public:
  using Base::Base;

  static constexpr ::llvm::StringLiteral name = "tgvc.layout";

  enum class Layout : uint32_t {
    RowMajor = 0,
    ColumnMajor = 1,
  };

  static LayoutAttr get(mlir::MLIRContext* context, Layout layout) {
    return Base::get(context, static_cast<uint32_t>(layout));
  }

  Layout getLayout() const { return static_cast<Layout>(getImpl()->value); }

  static llvm::StringRef stringify(Layout layout);
  static std::optional<Layout> parse(llvm::StringRef name);
};

}  // namespace tgvc

#endif  // TGVC_DIALECT_TGVCATTRS_H
