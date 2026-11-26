#include "TGVC/Vulkan/Loader.h"

#include <dlfcn.h>

namespace tgvc::vulkan {
namespace {

constexpr const char* kLoaderNames[] = {"libvulkan.so.1", "libvulkan.so"};

} // namespace

Loader::Loader() {
  for (const char* name : kLoaderNames) {
    handle_ = dlopen(name, RTLD_NOW | RTLD_LOCAL);
    if (handle_ != nullptr) {
      break;
    }
  }
  if (handle_ == nullptr) {
    error_ = "no Vulkan loader found (tried libvulkan.so.1 and libvulkan.so); "
             "install a Vulkan runtime or set the tests that need a device aside";
    return;
  }
  getInstanceProcAddr_ =
      reinterpret_cast<PFN_vkGetInstanceProcAddr>(dlsym(handle_, "vkGetInstanceProcAddr"));
  if (getInstanceProcAddr_ == nullptr) {
    error_ = "libvulkan.so was found but does not export "
             "vkGetInstanceProcAddr; the library is not a Vulkan loader";
    dlclose(handle_);
    handle_ = nullptr;
  }
}

const Loader& Loader::Instance() {
  static const Loader loader;
  return loader;
}

std::string unavailableMessage() {
  const Loader& loader = Loader::Instance();
  if (!loader.available()) {
    return loader.error();
  }
  return "the Vulkan loader is present but no device could be used";
}

} // namespace tgvc::vulkan
