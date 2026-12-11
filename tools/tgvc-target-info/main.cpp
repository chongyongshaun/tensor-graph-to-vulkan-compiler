#include "TGVC/Target/DeviceProfile.h"
#include "TGVC/Vulkan/Context.h"

#include <fstream>
#include <iostream>
#include <string>

namespace {

void Usage(std::ostream& out) {
  out << "Usage: tgvc-target-info [--output <file>]\n"
         "\n"
         "Queries the selected Vulkan device and prints its profile report as JSON:\n"
         "the device record (identity, versions, queried limits) beside the generated\n"
         "portable target profile.\n"
         "\n"
         "Options:\n"
         "  --output <file>  write the report to a file instead of standard output\n"
         "  -h, --help       show this help\n";
}

} // namespace

int main(int argc, char** argv) {
  std::string output;
  for (int index = 1; index < argc; ++index) {
    const std::string option = argv[index];
    if (option == "--help" || option == "-h") {
      Usage(std::cout);
      return 0;
    }
    if (option == "--output") {
      if (index + 1 >= argc) {
        std::cerr << "tgvc-target-info: --output needs a path\n";
        return 2;
      }
      output = argv[++index];
      continue;
    }
    std::cerr << "tgvc-target-info: unknown option '" << option << "'\n";
    Usage(std::cerr);
    return 2;
  }

  const tgvc::vulkan::Context::Result created = tgvc::vulkan::Context::Create();
  if (created.context == nullptr) {
    std::cerr << "tgvc-target-info: " << created.error << "\n";
    return 1;
  }

  const tgvc::vulkan::DeviceCapabilities& capabilities = created.context->capabilities();
  tgvc::DeviceFacts facts;
  facts.name = capabilities.name;
  facts.vendorId = capabilities.vendorId;
  facts.deviceId = capabilities.deviceId;
  facts.apiVersion = capabilities.apiVersion;
  facts.driverVersion = capabilities.driverVersion;
  facts.limits.maxInvocations = capabilities.maxWorkgroupInvocations;
  facts.limits.maxSize = capabilities.maxWorkgroupSize;
  facts.limits.maxLocalMemoryBytes = capabilities.maxLocalMemoryBytes;
  facts.limits.maxStorageBufferRange = capabilities.maxStorageBufferRange;
  facts.subgroup.supported = capabilities.subgroupSupported;
  facts.subgroup.minSize = capabilities.subgroupSupported ? capabilities.subgroupSize : 0;
  facts.subgroup.maxSize = capabilities.subgroupSupported ? capabilities.subgroupSize : 0;

  const std::string report = tgvc::writeDeviceReport(facts);
  if (output.empty()) {
    std::cout << report;
    return 0;
  }

  std::ofstream stream(output, std::ios::binary);
  if (!stream) {
    std::cerr << "tgvc-target-info: cannot write '" << output << "'\n";
    return 1;
  }
  stream << report;
  if (!stream) {
    std::cerr << "tgvc-target-info: cannot write '" << output << "'\n";
    return 1;
  }
  return 0;
}
