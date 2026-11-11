#include "TGVC/Runtime/Runtime.h"

namespace tgvc::runtime {

BackendInfo backendInfo() {
  return BackendInfo{"vulkan", 1, 2};
}

} // namespace tgvc::runtime
