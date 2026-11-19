#include "TGVC/Dialect/TGVCAttrs.h"

namespace tgvc {

llvm::StringRef LayoutAttr::stringify(Layout layout) {
  switch (layout) {
    case Layout::RowMajor:
      return "row_major";
    case Layout::ColumnMajor:
      return "column_major";
  }
  return "row_major";
}

std::optional<LayoutAttr::Layout> LayoutAttr::parse(llvm::StringRef name) {
  if (name == "row_major") {
    return Layout::RowMajor;
  }
  if (name == "column_major") {
    return Layout::ColumnMajor;
  }
  return std::nullopt;
}

}  // namespace tgvc
