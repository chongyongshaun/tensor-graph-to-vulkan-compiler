#include "TGVC/Runtime/Executor.h"

#include <cstring>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace tgvc::runtime {
namespace {

constexpr std::uint64_t kWaitTimeoutNanoseconds = 10'000'000'000ULL;

struct Scope {
  std::vector<std::function<void()>> actions;

  ~Scope() {
    for (auto action = actions.rbegin(); action != actions.rend(); ++action) {
      (*action)();
    }
  }

  void add(std::function<void()> action) {
    actions.push_back(std::move(action));
  }
};

std::string describe(std::string_view stage, std::string_view object, std::string_view detail) {
  return std::string(stage) + ": " + std::string(object) + ": " + std::string(detail);
}

std::string failed(std::string_view stage, std::string_view object, std::string_view call,
                   VkResult status) {
  return describe(stage, object,
                  std::string(call) + " failed with VkResult " + std::to_string(status));
}

struct Api {
  PFN_vkGetPhysicalDeviceMemoryProperties getMemoryProperties = nullptr;
  PFN_vkCreateBuffer createBuffer = nullptr;
  PFN_vkDestroyBuffer destroyBuffer = nullptr;
  PFN_vkGetBufferMemoryRequirements bufferMemoryRequirements = nullptr;
  PFN_vkAllocateMemory allocateMemory = nullptr;
  PFN_vkFreeMemory freeMemory = nullptr;
  PFN_vkBindBufferMemory bindBufferMemory = nullptr;
  PFN_vkCreateDescriptorSetLayout createDescriptorSetLayout = nullptr;
  PFN_vkDestroyDescriptorSetLayout destroyDescriptorSetLayout = nullptr;
  PFN_vkCreatePipelineLayout createPipelineLayout = nullptr;
  PFN_vkDestroyPipelineLayout destroyPipelineLayout = nullptr;
  PFN_vkCreateDescriptorPool createDescriptorPool = nullptr;
  PFN_vkDestroyDescriptorPool destroyDescriptorPool = nullptr;
  PFN_vkAllocateDescriptorSets allocateDescriptorSets = nullptr;
  PFN_vkUpdateDescriptorSets updateDescriptorSets = nullptr;
  PFN_vkCreateShaderModule createShaderModule = nullptr;
  PFN_vkDestroyShaderModule destroyShaderModule = nullptr;
  PFN_vkCreateComputePipelines createComputePipelines = nullptr;
  PFN_vkDestroyPipeline destroyPipeline = nullptr;
  PFN_vkAllocateCommandBuffers allocateCommandBuffers = nullptr;
  PFN_vkFreeCommandBuffers freeCommandBuffers = nullptr;
  PFN_vkBeginCommandBuffer beginCommandBuffer = nullptr;
  PFN_vkEndCommandBuffer endCommandBuffer = nullptr;
  PFN_vkCmdBindPipeline cmdBindPipeline = nullptr;
  PFN_vkCmdBindDescriptorSets cmdBindDescriptorSets = nullptr;
  PFN_vkCmdDispatch cmdDispatch = nullptr;
  PFN_vkQueueSubmit queueSubmit = nullptr;
  PFN_vkCreateFence createFence = nullptr;
  PFN_vkDestroyFence destroyFence = nullptr;
  PFN_vkWaitForFences waitForFences = nullptr;

  std::string resolve(const vulkan::Context& context) {
    std::string missing;
    auto take = [&context, &missing](auto& slot, const char* name) {
      slot = context.resolveDevice<std::decay_t<decltype(slot)>>(name);
      if (slot == nullptr && missing.empty()) {
        missing = name;
      }
    };
    take(createBuffer, "vkCreateBuffer");
    take(destroyBuffer, "vkDestroyBuffer");
    take(bufferMemoryRequirements, "vkGetBufferMemoryRequirements");
    take(allocateMemory, "vkAllocateMemory");
    take(freeMemory, "vkFreeMemory");
    take(bindBufferMemory, "vkBindBufferMemory");
    take(createDescriptorSetLayout, "vkCreateDescriptorSetLayout");
    take(destroyDescriptorSetLayout, "vkDestroyDescriptorSetLayout");
    take(createPipelineLayout, "vkCreatePipelineLayout");
    take(destroyPipelineLayout, "vkDestroyPipelineLayout");
    take(createDescriptorPool, "vkCreateDescriptorPool");
    take(destroyDescriptorPool, "vkDestroyDescriptorPool");
    take(allocateDescriptorSets, "vkAllocateDescriptorSets");
    take(updateDescriptorSets, "vkUpdateDescriptorSets");
    take(createShaderModule, "vkCreateShaderModule");
    take(destroyShaderModule, "vkDestroyShaderModule");
    take(createComputePipelines, "vkCreateComputePipelines");
    take(destroyPipeline, "vkDestroyPipeline");
    take(allocateCommandBuffers, "vkAllocateCommandBuffers");
    take(freeCommandBuffers, "vkFreeCommandBuffers");
    take(beginCommandBuffer, "vkBeginCommandBuffer");
    take(endCommandBuffer, "vkEndCommandBuffer");
    take(cmdBindPipeline, "vkCmdBindPipeline");
    take(cmdBindDescriptorSets, "vkCmdBindDescriptorSets");
    take(cmdDispatch, "vkCmdDispatch");
    take(queueSubmit, "vkQueueSubmit");
    take(createFence, "vkCreateFence");
    take(destroyFence, "vkDestroyFence");
    take(waitForFences, "vkWaitForFences");
    if (missing.empty()) {
      getMemoryProperties = context.resolve<PFN_vkGetPhysicalDeviceMemoryProperties>(
          "vkGetPhysicalDeviceMemoryProperties");
      if (getMemoryProperties == nullptr) {
        missing = "vkGetPhysicalDeviceMemoryProperties";
      }
    }
    return missing.empty()
               ? std::string()
               : describe("vulkan", missing, "the device does not expose this function");
  }
};

struct MemoryChoice {
  bool found = false;
  std::uint32_t typeIndex = 0;
};

MemoryChoice chooseMemoryType(const Api& api, VkPhysicalDevice physicalDevice,
                              std::uint32_t typeBits) {
  VkPhysicalDeviceMemoryProperties properties{};
  api.getMemoryProperties(physicalDevice, &properties);
  const VkMemoryPropertyFlags wanted[] = {
      VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
      VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT,
  };
  for (const VkMemoryPropertyFlags flags : wanted) {
    for (std::uint32_t index = 0; index < properties.memoryTypeCount; ++index) {
      if ((typeBits & (1u << index)) == 0) {
        continue;
      }
      if ((properties.memoryTypes[index].propertyFlags & flags) == flags) {
        return {true, index};
      }
    }
  }
  return {};
}

} // namespace

SingleKernelExecutor::SingleKernelExecutor(const vulkan::Context& context) : context_(context) {}

SingleKernelExecutor::Result
SingleKernelExecutor::Run(const support::KernelManifest& manifest,
                          const std::vector<std::uint32_t>& spirv,
                          const std::vector<std::vector<float>>& inputs) const {
  Result result;

  if (manifest.buffers.empty()) {
    result.error = describe("manifest", manifest.name, "contains no buffers");
    return result;
  }
  if (manifest.workgroups.size() != 3 || manifest.workgroups[0] == 0 ||
      manifest.workgroups[1] == 0 || manifest.workgroups[2] == 0) {
    result.error =
        describe("manifest", manifest.name, "workgroups must be three positive dimensions");
    return result;
  }
  if (spirv.size() < 5 || spirv[0] != 0x07230203u) {
    result.error =
        describe("dispatch", manifest.name, "the SPIR-V module is empty or has no magic number");
    return result;
  }

  std::vector<std::size_t> inputOrder;
  std::optional<std::size_t> outputOrder;
  for (std::size_t index = 0; index < manifest.buffers.size(); ++index) {
    const support::KernelBuffer& entry = manifest.buffers[index];
    if (entry.role == "input") {
      inputOrder.push_back(index);
    } else if (entry.role == "output") {
      if (outputOrder.has_value()) {
        result.error = describe("manifest", manifest.name, "has more than one output buffer");
        return result;
      }
      outputOrder = index;
    } else {
      result.error = describe("manifest", entry.name, "has an unknown role '" + entry.role + "'");
      return result;
    }
  }
  if (!outputOrder.has_value()) {
    result.error = describe("manifest", manifest.name, "has no output buffer");
    return result;
  }
  if (inputs.size() != inputOrder.size()) {
    result.error = describe("input", manifest.name,
                            "expected " + std::to_string(inputOrder.size()) +
                                " input buffers but got " + std::to_string(inputs.size()));
    return result;
  }
  for (std::size_t index = 0; index < inputOrder.size(); ++index) {
    const support::KernelBuffer& entry = manifest.buffers[inputOrder[index]];
    if (inputs[index].size() != entry.elementCount) {
      result.error = describe("input", entry.name,
                              "expected " + std::to_string(entry.elementCount) +
                                  " elements but got " + std::to_string(inputs[index].size()));
      return result;
    }
  }

  Api api;
  result.error = api.resolve(context_);
  if (!result.error.empty()) {
    return result;
  }

  const VkDevice device = context_.device();
  Scope scope;
  VkResult status = VK_SUCCESS;

  struct Storage {
    VkBuffer buffer = VK_NULL_HANDLE;
    VkDeviceMemory memory = VK_NULL_HANDLE;
  };
  std::vector<Storage> storage(manifest.buffers.size());

  for (std::size_t index = 0; index < manifest.buffers.size(); ++index) {
    const support::KernelBuffer& entry = manifest.buffers[index];
    if (entry.elementCount == 0) {
      result.error = describe("allocate", entry.name, "buffer element count must be positive");
      return result;
    }
    VkBufferCreateInfo bufferInfo{};
    bufferInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    bufferInfo.size = entry.elementCount * sizeof(float);
    bufferInfo.usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;
    bufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    VkBuffer buffer = VK_NULL_HANDLE;
    status = api.createBuffer(device, &bufferInfo, nullptr, &buffer);
    if (status != VK_SUCCESS) {
      result.error = failed("allocate", entry.name, "vkCreateBuffer", status);
      return result;
    }
    scope.add([&api, device, buffer]() { api.destroyBuffer(device, buffer, nullptr); });

    VkMemoryRequirements requirements{};
    api.bufferMemoryRequirements(device, buffer, &requirements);
    const MemoryChoice choice =
        chooseMemoryType(api, context_.physicalDevice(), requirements.memoryTypeBits);
    if (!choice.found) {
      result.error = describe("allocate", entry.name, "no host-visible memory type is available");
      return result;
    }
    VkMemoryAllocateInfo allocateInfo{};
    allocateInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    allocateInfo.allocationSize = requirements.size;
    allocateInfo.memoryTypeIndex = choice.typeIndex;
    VkDeviceMemory memory = VK_NULL_HANDLE;
    status = api.allocateMemory(device, &allocateInfo, nullptr, &memory);
    if (status != VK_SUCCESS) {
      result.error = failed("allocate", entry.name, "vkAllocateMemory", status);
      return result;
    }
    scope.add([&api, device, memory]() { api.freeMemory(device, memory, nullptr); });
    status = api.bindBufferMemory(device, buffer, memory, 0);
    if (status != VK_SUCCESS) {
      result.error = failed("allocate", entry.name, "vkBindBufferMemory", status);
      return result;
    }
    storage[index] = {buffer, memory};
  }

  for (std::size_t index = 0; index < inputOrder.size(); ++index) {
    const support::KernelBuffer& entry = manifest.buffers[inputOrder[index]];
    result.error =
        uploadBuffer(context_, storage[inputOrder[index]].buffer, storage[inputOrder[index]].memory,
                     inputs[index].data(),
                     static_cast<std::uint64_t>(inputs[index].size()) * sizeof(float), entry.name);
    if (!result.error.empty()) {
      return result;
    }
  }

  std::vector<VkDescriptorSetLayoutBinding> bindings(manifest.buffers.size());
  for (std::size_t index = 0; index < manifest.buffers.size(); ++index) {
    bindings[index].binding = manifest.buffers[index].binding;
    bindings[index].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
    bindings[index].descriptorCount = 1;
    bindings[index].stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;
  }
  VkDescriptorSetLayoutCreateInfo layoutInfo{};
  layoutInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
  layoutInfo.bindingCount = static_cast<std::uint32_t>(bindings.size());
  layoutInfo.pBindings = bindings.data();
  VkDescriptorSetLayout setLayout = VK_NULL_HANDLE;
  status = api.createDescriptorSetLayout(device, &layoutInfo, nullptr, &setLayout);
  if (status != VK_SUCCESS) {
    result.error = failed("descriptor", manifest.name, "vkCreateDescriptorSetLayout", status);
    return result;
  }
  scope.add(
      [&api, device, setLayout]() { api.destroyDescriptorSetLayout(device, setLayout, nullptr); });

  VkPipelineLayoutCreateInfo pipelineLayoutInfo{};
  pipelineLayoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
  pipelineLayoutInfo.setLayoutCount = 1;
  pipelineLayoutInfo.pSetLayouts = &setLayout;
  VkPipelineLayout pipelineLayout = VK_NULL_HANDLE;
  status = api.createPipelineLayout(device, &pipelineLayoutInfo, nullptr, &pipelineLayout);
  if (status != VK_SUCCESS) {
    result.error = failed("pipeline", manifest.name, "vkCreatePipelineLayout", status);
    return result;
  }
  scope.add([&api, device, pipelineLayout]() {
    api.destroyPipelineLayout(device, pipelineLayout, nullptr);
  });

  VkDescriptorPoolSize poolSize{};
  poolSize.type = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
  poolSize.descriptorCount = static_cast<std::uint32_t>(bindings.size());
  VkDescriptorPoolCreateInfo poolInfo{};
  poolInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
  poolInfo.maxSets = 1;
  poolInfo.poolSizeCount = 1;
  poolInfo.pPoolSizes = &poolSize;
  VkDescriptorPool descriptorPool = VK_NULL_HANDLE;
  status = api.createDescriptorPool(device, &poolInfo, nullptr, &descriptorPool);
  if (status != VK_SUCCESS) {
    result.error = failed("descriptor", manifest.name, "vkCreateDescriptorPool", status);
    return result;
  }
  scope.add([&api, device, descriptorPool]() {
    api.destroyDescriptorPool(device, descriptorPool, nullptr);
  });

  VkDescriptorSetAllocateInfo setInfo{};
  setInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
  setInfo.descriptorPool = descriptorPool;
  setInfo.descriptorSetCount = 1;
  setInfo.pSetLayouts = &setLayout;
  VkDescriptorSet descriptorSet = VK_NULL_HANDLE;
  status = api.allocateDescriptorSets(device, &setInfo, &descriptorSet);
  if (status != VK_SUCCESS) {
    result.error = failed("descriptor", manifest.name, "vkAllocateDescriptorSets", status);
    return result;
  }

  std::vector<VkDescriptorBufferInfo> descriptorBuffers(manifest.buffers.size());
  std::vector<VkWriteDescriptorSet> writes(manifest.buffers.size());
  for (std::size_t index = 0; index < manifest.buffers.size(); ++index) {
    descriptorBuffers[index].buffer = storage[index].buffer;
    descriptorBuffers[index].offset = 0;
    descriptorBuffers[index].range = VK_WHOLE_SIZE;
    writes[index].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    writes[index].dstSet = descriptorSet;
    writes[index].dstBinding = manifest.buffers[index].binding;
    writes[index].dstArrayElement = 0;
    writes[index].descriptorCount = 1;
    writes[index].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
    writes[index].pBufferInfo = &descriptorBuffers[index];
  }
  api.updateDescriptorSets(device, static_cast<std::uint32_t>(writes.size()), writes.data(), 0,
                           nullptr);

  VkShaderModuleCreateInfo shaderInfo{};
  shaderInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
  shaderInfo.codeSize = spirv.size() * sizeof(std::uint32_t);
  shaderInfo.pCode = spirv.data();
  VkShaderModule shaderModule = VK_NULL_HANDLE;
  status = api.createShaderModule(device, &shaderInfo, nullptr, &shaderModule);
  if (status != VK_SUCCESS) {
    result.error = failed("pipeline", manifest.name, "vkCreateShaderModule", status);
    return result;
  }
  scope.add(
      [&api, device, shaderModule]() { api.destroyShaderModule(device, shaderModule, nullptr); });

  VkPipelineShaderStageCreateInfo stageInfo{};
  stageInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
  stageInfo.stage = VK_SHADER_STAGE_COMPUTE_BIT;
  stageInfo.module = shaderModule;
  stageInfo.pName = manifest.entryPoint.c_str();
  VkComputePipelineCreateInfo pipelineInfo{};
  pipelineInfo.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO;
  pipelineInfo.stage = stageInfo;
  pipelineInfo.layout = pipelineLayout;
  VkPipeline pipeline = VK_NULL_HANDLE;
  status = api.createComputePipelines(device, VK_NULL_HANDLE, 1, &pipelineInfo, nullptr, &pipeline);
  if (status != VK_SUCCESS) {
    result.error = failed("pipeline", manifest.name, "vkCreateComputePipelines", status);
    return result;
  }
  scope.add([&api, device, pipeline]() { api.destroyPipeline(device, pipeline, nullptr); });

  VkCommandBufferAllocateInfo commandInfo{};
  commandInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
  commandInfo.commandPool = context_.commandPool();
  commandInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
  commandInfo.commandBufferCount = 1;
  VkCommandBuffer commandBuffer = VK_NULL_HANDLE;
  status = api.allocateCommandBuffers(device, &commandInfo, &commandBuffer);
  if (status != VK_SUCCESS) {
    result.error = failed("dispatch", manifest.name, "vkAllocateCommandBuffers", status);
    return result;
  }
  scope.add([&api, &context = context_, device, commandBuffer]() {
    api.freeCommandBuffers(device, context.commandPool(), 1, &commandBuffer);
  });

  VkCommandBufferBeginInfo beginInfo{};
  beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
  beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
  status = api.beginCommandBuffer(commandBuffer, &beginInfo);
  if (status != VK_SUCCESS) {
    result.error = failed("dispatch", manifest.name, "vkBeginCommandBuffer", status);
    return result;
  }
  api.cmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline);
  api.cmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_COMPUTE, pipelineLayout, 0, 1,
                            &descriptorSet, 0, nullptr);
  api.cmdDispatch(commandBuffer, manifest.workgroups[0], manifest.workgroups[1],
                  manifest.workgroups[2]);
  status = api.endCommandBuffer(commandBuffer);
  if (status != VK_SUCCESS) {
    result.error = failed("dispatch", manifest.name, "vkEndCommandBuffer", status);
    return result;
  }

  VkFenceCreateInfo fenceInfo{};
  fenceInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
  VkFence fence = VK_NULL_HANDLE;
  status = api.createFence(device, &fenceInfo, nullptr, &fence);
  if (status != VK_SUCCESS) {
    result.error = failed("dispatch", manifest.name, "vkCreateFence", status);
    return result;
  }
  scope.add([&api, device, fence]() { api.destroyFence(device, fence, nullptr); });

  VkSubmitInfo submitInfo{};
  submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
  submitInfo.commandBufferCount = 1;
  submitInfo.pCommandBuffers = &commandBuffer;
  status = api.queueSubmit(context_.queue(), 1, &submitInfo, fence);
  if (status != VK_SUCCESS) {
    result.error = failed("dispatch", manifest.name, "vkQueueSubmit", status);
    return result;
  }
  status = api.waitForFences(device, 1, &fence, VK_TRUE, kWaitTimeoutNanoseconds);
  if (status != VK_SUCCESS) {
    result.error = failed("dispatch", manifest.name, "vkWaitForFences", status);
    return result;
  }

  const support::KernelBuffer& entry = manifest.buffers[*outputOrder];
  std::vector<float> values(entry.elementCount);
  result.error = downloadBuffer(
      context_, storage[*outputOrder].buffer, storage[*outputOrder].memory, values.data(),
      static_cast<std::uint64_t>(values.size()) * sizeof(float), entry.name);
  if (!result.error.empty()) {
    return result;
  }
  result.outputs.push_back(std::move(values));
  return result;
}

std::string uploadBuffer(const vulkan::Context& context, VkBuffer buffer, VkDeviceMemory memory,
                         const void* data, std::uint64_t sizeBytes, std::string_view bufferName) {
  if (buffer == VK_NULL_HANDLE) {
    return describe("upload", bufferName, "the buffer handle is null");
  }
  if (sizeBytes == 0) {
    return {};
  }
  const auto map = context.resolveDevice<PFN_vkMapMemory>("vkMapMemory");
  const auto unmap = context.resolveDevice<PFN_vkUnmapMemory>("vkUnmapMemory");
  const auto flush =
      context.resolveDevice<PFN_vkFlushMappedMemoryRanges>("vkFlushMappedMemoryRanges");
  if (map == nullptr || unmap == nullptr || flush == nullptr) {
    return describe("upload", bufferName,
                    "the device does not expose the memory mapping functions");
  }
  void* mapped = nullptr;
  VkResult status = map(context.device(), memory, 0, sizeBytes, 0, &mapped);
  if (status != VK_SUCCESS) {
    return failed("upload", bufferName, "vkMapMemory", status);
  }
  std::memcpy(mapped, data, static_cast<std::size_t>(sizeBytes));
  VkMappedMemoryRange range{};
  range.sType = VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE;
  range.memory = memory;
  range.offset = 0;
  range.size = VK_WHOLE_SIZE;
  status = flush(context.device(), 1, &range);
  unmap(context.device(), memory);
  if (status != VK_SUCCESS) {
    return failed("upload", bufferName, "vkFlushMappedMemoryRanges", status);
  }
  return {};
}

std::string downloadBuffer(const vulkan::Context& context, VkBuffer buffer, VkDeviceMemory memory,
                           void* data, std::uint64_t sizeBytes, std::string_view bufferName) {
  if (buffer == VK_NULL_HANDLE) {
    return describe("readback", bufferName, "the buffer handle is null");
  }
  if (sizeBytes == 0) {
    return {};
  }
  const auto map = context.resolveDevice<PFN_vkMapMemory>("vkMapMemory");
  const auto unmap = context.resolveDevice<PFN_vkUnmapMemory>("vkUnmapMemory");
  const auto invalidate =
      context.resolveDevice<PFN_vkInvalidateMappedMemoryRanges>("vkInvalidateMappedMemoryRanges");
  if (map == nullptr || unmap == nullptr || invalidate == nullptr) {
    return describe("readback", bufferName,
                    "the device does not expose the memory mapping functions");
  }
  void* mapped = nullptr;
  VkResult status = map(context.device(), memory, 0, sizeBytes, 0, &mapped);
  if (status != VK_SUCCESS) {
    return failed("readback", bufferName, "vkMapMemory", status);
  }
  VkMappedMemoryRange range{};
  range.sType = VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE;
  range.memory = memory;
  range.offset = 0;
  range.size = VK_WHOLE_SIZE;
  status = invalidate(context.device(), 1, &range);
  if (status == VK_SUCCESS) {
    std::memcpy(data, mapped, static_cast<std::size_t>(sizeBytes));
  }
  unmap(context.device(), memory);
  if (status != VK_SUCCESS) {
    return failed("readback", bufferName, "vkInvalidateMappedMemoryRanges", status);
  }
  return {};
}

} // namespace tgvc::runtime
