#include "TGVC/Vulkan/Context.h"

#include "TGVC/Vulkan/Loader.h"

#include <atomic>
#include <cstring>
#include <sstream>

namespace tgvc::vulkan {
namespace {

std::atomic<int> g_liveContexts{0};

std::string describe(std::uint32_t apiVersion) {
  std::ostringstream text;
  text << VK_VERSION_MAJOR(apiVersion) << '.' << VK_VERSION_MINOR(apiVersion) << '.'
       << VK_VERSION_PATCH(apiVersion);
  return text.str();
}

} // namespace

Selection selectDevice(const std::vector<DeviceRecord>& candidates,
                       const Requirements& requirements) {
  if (candidates.empty()) {
    Selection selection;
    selection.reason = "no Vulkan devices were enumerated; a driver or a software rasteriser "
                       "such as lavapipe is needed to run workload tests";
    return selection;
  }

  for (std::size_t index = 0; index < candidates.size(); ++index) {
    const DeviceRecord& candidate = candidates[index];
    const std::string where = "device '" + candidate.name + "'";

    if (!candidate.hasComputeQueue) {
      continue;
    }
    if (requirements.needStorageBuffers && !candidate.hasStorageBuffers) {
      continue;
    }
    if (candidate.capabilities.maxWorkgroupInvocations < requirements.minWorkgroupInvocations) {
      continue;
    }
    if (candidate.capabilities.maxLocalMemoryBytes < requirements.minLocalMemoryBytes) {
      continue;
    }
    if (candidate.capabilities.maxStorageBufferRange < requirements.minStorageBufferRange) {
      continue;
    }

    Selection selection;
    selection.found = true;
    selection.index = index;
    return selection;
  }

  // Nothing matched: say why in the terms the caller asked about, so the fix is
  // "lower the requirement" or "use another machine", not "read the source".
  std::ostringstream reason;
  reason << "no device satisfies the requirements (workgroup invocations >= "
         << requirements.minWorkgroupInvocations
         << ", local memory >= " << requirements.minLocalMemoryBytes
         << " bytes, storage range >= " << requirements.minStorageBufferRange << " bytes); saw ";
  for (std::size_t index = 0; index < candidates.size(); ++index) {
    if (index != 0) {
      reason << ", ";
    }
    const DeviceRecord& candidate = candidates[index];
    reason << '\'' << candidate.name << "' (" << describe(candidate.apiVersion)
           << ", compute queue: " << (candidate.hasComputeQueue ? "yes" : "no")
           << ", storage buffers: " << (candidate.hasStorageBuffers ? "yes" : "no")
           << ", invocations " << candidate.capabilities.maxWorkgroupInvocations
           << ", local memory " << candidate.capabilities.maxLocalMemoryBytes << ", storage range "
           << candidate.capabilities.maxStorageBufferRange << ")";
  }
  Selection selection;
  selection.reason = reason.str();
  return selection;
}

Context::Result Context::Create(const Requirements& requirements) {
  Result result;
  const Loader& loader = Loader::Instance();
  if (!loader.available()) {
    result.error = loader.error();
    return result;
  }

  // Only global commands answer without an instance; everything else must be
  // resolved from the instance once it exists.
  const auto getInstanceProcAddr = loader.getInstanceProcAddr();
  const auto createInstance = loader.resolve<PFN_vkCreateInstance>("vkCreateInstance");
  if (getInstanceProcAddr == nullptr || createInstance == nullptr) {
    result.error = "the Vulkan loader does not export vkCreateInstance; the installation "
                   "looks incomplete";
    return result;
  }

  VkApplicationInfo application{};
  application.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
  application.pApplicationName = "TGVC";
  application.applicationVersion = VK_MAKE_VERSION(0, 1, 0);
  application.pEngineName = "TGVC";
  application.engineVersion = VK_MAKE_VERSION(0, 1, 0);
  application.apiVersion = VK_API_VERSION_1_2;

  VkInstanceCreateInfo instanceInfo{};
  instanceInfo.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
  instanceInfo.pApplicationInfo = &application;

  VkInstance instance = VK_NULL_HANDLE;
  VkResult status = createInstance(&instanceInfo, nullptr, &instance);
  if (status != VK_SUCCESS) {
    std::ostringstream message;
    message << "vkCreateInstance failed with VkResult " << static_cast<int>(status)
            << " (Vulkan 1.2 is required)";
    result.error = message.str();
    return result;
  }

  // Instance-level commands are only reachable through the instance.
  const auto resolve = [&](const char* name) { return getInstanceProcAddr(instance, name); };
  const auto enumerateDevices =
      reinterpret_cast<PFN_vkEnumeratePhysicalDevices>(resolve("vkEnumeratePhysicalDevices"));
  const auto getProperties =
      reinterpret_cast<PFN_vkGetPhysicalDeviceProperties>(resolve("vkGetPhysicalDeviceProperties"));
  const auto getProperties2 = reinterpret_cast<PFN_vkGetPhysicalDeviceProperties2>(
      resolve("vkGetPhysicalDeviceProperties2"));
  const auto getQueueFamilies = reinterpret_cast<PFN_vkGetPhysicalDeviceQueueFamilyProperties>(
      resolve("vkGetPhysicalDeviceQueueFamilyProperties"));
  const auto createDevice = reinterpret_cast<PFN_vkCreateDevice>(resolve("vkCreateDevice"));
  const auto getDeviceQueue = reinterpret_cast<PFN_vkGetDeviceQueue>(resolve("vkGetDeviceQueue"));
  const auto createCommandPool =
      reinterpret_cast<PFN_vkCreateCommandPool>(resolve("vkCreateCommandPool"));
  const auto destroyInstance =
      reinterpret_cast<PFN_vkDestroyInstance>(resolve("vkDestroyInstance"));
  const auto getDeviceProcAddr =
      reinterpret_cast<PFN_vkGetDeviceProcAddr>(resolve("vkGetDeviceProcAddr"));

  if (enumerateDevices == nullptr || getProperties == nullptr || getQueueFamilies == nullptr ||
      createDevice == nullptr || getDeviceQueue == nullptr || createCommandPool == nullptr ||
      destroyInstance == nullptr || getDeviceProcAddr == nullptr) {
    destroyInstance(instance, nullptr);
    result.error = "the Vulkan instance does not expose the functions the runtime needs; "
                   "the installation looks incomplete";
    return result;
  }

  // From here on every failure has to destroy what was created.
  // Every failure from here on leaves nothing behind: the instance created
  // above is destroyed before the error is returned.
  auto fail = [&](const std::string& message) -> Result {
    destroyInstance(instance, nullptr);
    Result failure;
    failure.error = message;
    return failure;
  };

  std::uint32_t deviceCount = 0;
  status = enumerateDevices(instance, &deviceCount, nullptr);
  if (status != VK_SUCCESS || deviceCount == 0) {
    return fail("no Vulkan devices were enumerated; a driver or a software "
                "rasteriser such as lavapipe is required");
  }

  std::vector<VkPhysicalDevice> devices(deviceCount);
  status = enumerateDevices(instance, &deviceCount, devices.data());
  if (status != VK_SUCCESS) {
    return fail("vkEnumeratePhysicalDevices failed on the second query");
  }
  devices.resize(deviceCount);

  std::vector<DeviceRecord> records;
  records.reserve(devices.size());
  for (const VkPhysicalDevice physical : devices) {
    VkPhysicalDeviceProperties properties{};
    getProperties(physical, &properties);

    std::uint32_t queueCount = 0;
    getQueueFamilies(physical, &queueCount, nullptr);
    std::vector<VkQueueFamilyProperties> families(queueCount);
    getQueueFamilies(physical, &queueCount, families.data());

    DeviceRecord record;
    record.name = properties.deviceName;
    record.apiVersion = properties.apiVersion;
    record.hasStorageBuffers = true; // core in Vulkan 1.1+ compute
    for (const VkQueueFamilyProperties& family : families) {
      if ((family.queueFlags & VK_QUEUE_COMPUTE_BIT) != 0) {
        record.hasComputeQueue = true;
        break;
      }
    }
    record.capabilities.name = record.name;
    record.capabilities.apiVersion = properties.apiVersion;
    record.capabilities.maxWorkgroupInvocations = properties.limits.maxComputeWorkGroupInvocations;
    record.capabilities.maxWorkgroupSize = {properties.limits.maxComputeWorkGroupSize[0],
                                            properties.limits.maxComputeWorkGroupSize[1],
                                            properties.limits.maxComputeWorkGroupSize[2]};
    record.capabilities.maxLocalMemoryBytes = properties.limits.maxComputeSharedMemorySize;
    record.capabilities.maxStorageBufferRange = properties.limits.maxStorageBufferRange;
    record.capabilities.vendorId = properties.vendorID;
    record.capabilities.deviceId = properties.deviceID;
    record.capabilities.driverVersion = properties.driverVersion;
    if (getProperties2 != nullptr) {
      VkPhysicalDeviceSubgroupProperties subgroup{};
      subgroup.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SUBGROUP_PROPERTIES;
      VkPhysicalDeviceProperties2 properties2{};
      properties2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2;
      properties2.pNext = &subgroup;
      getProperties2(physical, &properties2);
      record.capabilities.subgroupSize = subgroup.subgroupSize;
      record.capabilities.subgroupSupported =
          subgroup.subgroupSize > 0 &&
          (subgroup.supportedOperations & VK_SUBGROUP_FEATURE_BASIC_BIT) != 0;
    }
    records.push_back(record);
  }

  const Selection selection = selectDevice(records, requirements);
  if (!selection.found) {
    return fail(selection.reason);
  }

  const VkPhysicalDevice physical = devices[selection.index];

  std::uint32_t queueCount = 0;
  getQueueFamilies(physical, &queueCount, nullptr);
  std::vector<VkQueueFamilyProperties> families(queueCount);
  getQueueFamilies(physical, &queueCount, families.data());
  std::uint32_t queueFamily = static_cast<std::uint32_t>(-1);
  for (std::uint32_t index = 0; index < queueCount; ++index) {
    if ((families[index].queueFlags & VK_QUEUE_COMPUTE_BIT) != 0) {
      queueFamily = index;
      break;
    }
  }
  if (queueFamily == static_cast<std::uint32_t>(-1)) {
    return fail("the selected device lost its compute queue between queries");
  }

  const float priority = 1.0F;
  VkDeviceQueueCreateInfo queueInfo{};
  queueInfo.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
  queueInfo.queueFamilyIndex = queueFamily;
  queueInfo.queueCount = 1;
  queueInfo.pQueuePriorities = &priority;

  VkDeviceCreateInfo deviceInfo{};
  deviceInfo.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
  deviceInfo.queueCreateInfoCount = 1;
  deviceInfo.pQueueCreateInfos = &queueInfo;

  VkDevice device = VK_NULL_HANDLE;
  status = createDevice(physical, &deviceInfo, nullptr, &device);
  if (status != VK_SUCCESS) {
    std::ostringstream message;
    message << "vkCreateDevice failed with VkResult " << static_cast<int>(status) << " on device '"
            << records[selection.index].name << "'";
    return fail(message.str());
  }

  const auto destroyDeviceFn = loader.resolve<PFN_vkDestroyDevice>("vkDestroyDevice");
  const auto destroyCommandPool = loader.resolve<PFN_vkDestroyCommandPool>("vkDestroyCommandPool");
  (void)getDeviceProcAddr;

  VkCommandPoolCreateInfo poolInfo{};
  poolInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
  poolInfo.flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT;
  poolInfo.queueFamilyIndex = queueFamily;
  VkCommandPool pool = VK_NULL_HANDLE;
  status = createCommandPool(device, &poolInfo, nullptr, &pool);
  if (status != VK_SUCCESS) {
    std::ostringstream message;
    message << "vkCreateCommandPool failed with VkResult " << static_cast<int>(status);
    if (destroyDeviceFn != nullptr) {
      destroyDeviceFn(device, nullptr);
    }
    destroyInstance(instance, nullptr);
    result.error = message.str();
    return result;
  }

  VkQueue queue = VK_NULL_HANDLE;
  getDeviceQueue(device, queueFamily, 0, &queue);
  if (queue == VK_NULL_HANDLE) {
    if (destroyCommandPool != nullptr) {
      destroyCommandPool(device, pool, nullptr);
    }
    if (destroyDeviceFn != nullptr) {
      destroyDeviceFn(device, nullptr);
    }
    destroyInstance(instance, nullptr);
    result.error = "vkGetDeviceQueue returned a null compute queue";
    return result;
  }

  result.context.reset(new Context());
  result.context->instance_ = instance;
  result.context->physicalDevice_ = physical;
  result.context->device_ = device;
  result.context->queue_ = queue;
  result.context->commandPool_ = pool;
  result.context->getInstanceProcAddr_ = getInstanceProcAddr;
  result.context->getDeviceProcAddr_ = getDeviceProcAddr;
  result.context->capabilities_ = records[selection.index].capabilities;
  g_liveContexts.fetch_add(1, std::memory_order_relaxed);
  return result;
}

void Context::destroy() {
  const Loader& loader = Loader::Instance();
  if (commandPool_ != VK_NULL_HANDLE) {
    if (const auto destroy = loader.resolve<PFN_vkDestroyCommandPool>("vkDestroyCommandPool")) {
      destroy(device_, commandPool_, nullptr);
    }
    commandPool_ = VK_NULL_HANDLE;
  }
  if (device_ != VK_NULL_HANDLE) {
    if (const auto destroy = loader.resolve<PFN_vkDestroyDevice>("vkDestroyDevice")) {
      destroy(device_, nullptr);
    }
    device_ = VK_NULL_HANDLE;
  }
  if (instance_ != VK_NULL_HANDLE) {
    if (const auto destroy = loader.resolve<PFN_vkDestroyInstance>("vkDestroyInstance")) {
      destroy(instance_, nullptr);
    }
    instance_ = VK_NULL_HANDLE;
  }
}

Context::~Context() {
  destroy();
  g_liveContexts.fetch_sub(1, std::memory_order_relaxed);
}

int Context::liveContexts() {
  return g_liveContexts.load(std::memory_order_relaxed);
}

} // namespace tgvc::vulkan
