#include "TGVC/Dialect/TGVCTypes.h"

#include <limits>

namespace tgvc {

int64_t TensorType::elementCount(llvm::ArrayRef<int64_t> shape) {
  if (shape.empty()) {
    return -1;
  }
  int64_t count = 1;
  for (const int64_t dimension : shape) {
    if (dimension <= 0) {
      return -1;
    }
    if (count > std::numeric_limits<int64_t>::max() / dimension) {
      return -1;
    }
    count *= dimension;
  }
  return count;
}

bool TensorType::isValidShape(llvm::ArrayRef<int64_t> shape) {
  if (shape.size() > static_cast<std::size_t>(kMaxRank)) {
    return false;
  }
  const int64_t count = elementCount(shape);
  return count > 0 && count <= kMaxElements;
}

int64_t TensorType::getNumElements() const {
  return elementCount(getShape());
}

} // namespace tgvc
