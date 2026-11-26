#ifndef TGVC_VULKAN_LOADER_H
#define TGVC_VULKAN_LOADER_H

#include <vulkan/vulkan.h>

#include <string>

namespace tgvc::vulkan {

// The Vulkan loader is opened at run time rather than linked at build time, so
// a machine without a driver can still build and run every test that does not
// need a device, and the failure to find one is a sentence rather than a
// process abort.
class Loader {
public:
  static const Loader& Instance();

  bool available() const {
    return handle_ != nullptr;
  }
  const std::string& error() const {
    return error_;
  }

  PFN_vkGetInstanceProcAddr getInstanceProcAddr() const {
    return getInstanceProcAddr_;
  }

  // Resolved through vkGetInstanceProcAddr, which is the only entry point a
  // loader guarantees. Returns nullptr when the driver does not export it.
  template <typename Function> Function resolve(const char* name) const {
    if (getInstanceProcAddr_ == nullptr) {
      return nullptr;
    }
    return reinterpret_cast<Function>(getInstanceProcAddr_(nullptr, name));
  }

private:
  Loader();

  void* handle_ = nullptr;
  PFN_vkGetInstanceProcAddr getInstanceProcAddr_ = nullptr;
  std::string error_;
};

// The reason no device can be used, phrased for a user rather than a log.
std::string unavailableMessage();

} // namespace tgvc::vulkan

#endif // TGVC_VULKAN_LOADER_H
