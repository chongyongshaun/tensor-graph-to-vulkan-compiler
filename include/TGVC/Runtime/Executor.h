#ifndef TGVC_RUNTIME_EXECUTOR_H
#define TGVC_RUNTIME_EXECUTOR_H

#include "TGVC/Support/KernelManifest.h"
#include "TGVC/Vulkan/Context.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace tgvc::runtime {

// Executes one compiled kernel: it uploads every input listed in the manifest,
// binds them as the manifest says, dispatches the compute pipeline, waits for
// it to finish and downloads the single output buffer.
class SingleKernelExecutor {
public:
  explicit SingleKernelExecutor(const vulkan::Context& context);

  struct Result {
    std::vector<std::vector<float>> outputs;
    std::string error;

    explicit operator bool() const {
      return error.empty();
    }
  };

  Result Run(const support::KernelManifest& manifest, const std::vector<std::uint32_t>& spirv,
             const std::vector<std::vector<float>>& inputs) const;

private:
  const vulkan::Context& context_;
};

// Copies host data into a host-visible storage buffer and makes the write
// visible to the device. Returns an empty string on success, otherwise a
// message of the form "stage: buffer name: detail".
std::string uploadBuffer(const vulkan::Context& context, VkBuffer buffer, VkDeviceMemory memory,
                         const void* data, std::uint64_t sizeBytes, std::string_view bufferName);

// Copies the contents of a host-visible storage buffer back into host memory.
std::string downloadBuffer(const vulkan::Context& context, VkBuffer buffer, VkDeviceMemory memory,
                           void* data, std::uint64_t sizeBytes, std::string_view bufferName);

} // namespace tgvc::runtime

#endif // TGVC_RUNTIME_EXECUTOR_H
