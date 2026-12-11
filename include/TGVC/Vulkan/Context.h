#ifndef TGVC_VULKAN_CONTEXT_H
#define TGVC_VULKAN_CONTEXT_H

#include <vulkan/vulkan.h>

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace tgvc::vulkan {

// What a device can do, in the terms the scheduler and the code generator use.
struct DeviceCapabilities {
  std::string name;
  std::uint32_t apiVersion = 0;
  std::uint32_t maxWorkgroupInvocations = 0;
  std::array<std::uint32_t, 3> maxWorkgroupSize{0, 0, 0};
  std::uint64_t maxLocalMemoryBytes = 0;
  std::uint64_t maxStorageBufferRange = 0;
  std::uint32_t vendorId = 0;
  std::uint32_t deviceId = 0;
  std::uint32_t driverVersion = 0;
  std::uint32_t subgroupSize = 0;
  bool subgroupSupported = false;
};

// A candidate device, described without any Vulkan handles so that selection
// can be tested without a GPU.
struct DeviceRecord {
  std::string name;
  std::uint32_t apiVersion = 0;
  bool hasComputeQueue = false;
  bool hasStorageBuffers = false;
  DeviceCapabilities capabilities;
};

struct Requirements {
  std::uint32_t minWorkgroupInvocations = 1;
  std::uint64_t minLocalMemoryBytes = 0;
  std::uint64_t minStorageBufferRange = 0;
  bool needStorageBuffers = true;
};

struct Selection {
  bool found = false;
  std::size_t index = 0;
  std::string reason; // why nothing matched, when found is false
};

// Chooses the first device that satisfies every requirement, and explains
// itself when it cannot. Pure logic: the caller supplies the candidates.
Selection selectDevice(const std::vector<DeviceRecord>& candidates,
                       const Requirements& requirements);

// An instance, a device, a compute queue and a command pool, owned together.
// Every handle is destroyed by the destructor, including on the failure paths
// of Create.
class Context {
public:
  struct Result {
    std::unique_ptr<Context> context;
    std::string error;
  };

  static Result Create(const Requirements& requirements = {});

  ~Context();
  Context(const Context&) = delete;
  Context& operator=(const Context&) = delete;

  const DeviceCapabilities& capabilities() const {
    return capabilities_;
  }

  VkInstance instance() const {
    return instance_;
  }

  VkPhysicalDevice physicalDevice() const {
    return physicalDevice_;
  }

  VkDevice device() const {
    return device_;
  }

  VkQueue queue() const {
    return queue_;
  }

  VkCommandPool commandPool() const {
    return commandPool_;
  }

  template <typename Function> Function resolve(const char* name) const {
    if (getInstanceProcAddr_ == nullptr) {
      return nullptr;
    }
    return reinterpret_cast<Function>(getInstanceProcAddr_(instance_, name));
  }

  template <typename Function> Function resolveDevice(const char* name) const {
    if (getDeviceProcAddr_ == nullptr) {
      return nullptr;
    }
    return reinterpret_cast<Function>(getDeviceProcAddr_(device_, name));
  }

  // Live contexts, exposed so a test can assert that destruction released
  // everything: a leak shows up as a non-zero count, not as a crash later.
  static int liveContexts();

private:
  Context() = default;

  void destroy();

  DeviceCapabilities capabilities_;
  VkInstance instance_ = VK_NULL_HANDLE;
  VkPhysicalDevice physicalDevice_ = VK_NULL_HANDLE;
  VkDevice device_ = VK_NULL_HANDLE;
  VkQueue queue_ = VK_NULL_HANDLE;
  VkCommandPool commandPool_ = VK_NULL_HANDLE;
  PFN_vkGetInstanceProcAddr getInstanceProcAddr_ = nullptr;
  PFN_vkGetDeviceProcAddr getDeviceProcAddr_ = nullptr;
};

} // namespace tgvc::vulkan

#endif // TGVC_VULKAN_CONTEXT_H
