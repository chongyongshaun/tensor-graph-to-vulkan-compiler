#include "TGVC/Target/DeviceProfile.h"

#include "nlohmann/json.hpp"

#include <algorithm>
#include <cctype>
#include <sstream>

namespace tgvc {
namespace {

constexpr double kDefaultDispatchOverheadMicros = 10.0;
constexpr double kDefaultBytesPerMicrosecond = 1000.0;
constexpr double kDefaultInvocationMicros = 0.001;
constexpr std::uint32_t kDefaultPreferredVectorWidth = 1;

template <typename T> T Clamp(T value, T minimum, T maximum) {
  return value < minimum ? minimum : (value > maximum ? maximum : value);
}

std::uint64_t FloorPowerOfTwo(std::uint64_t value, std::uint64_t minimum, std::uint64_t maximum) {
  if (value < minimum) {
    return minimum;
  }
  std::uint64_t power = minimum;
  while (power < maximum && power <= value / 2) {
    power *= 2;
  }
  return std::min(power, maximum);
}

std::string ProfileName(const std::string& deviceName) {
  std::string name;
  for (const char character : deviceName) {
    const auto byte = static_cast<unsigned char>(character);
    if (std::isalnum(byte) != 0 || character == '_' || character == '.' || character == '-') {
      name.push_back(character);
    } else if (!name.empty() && name.back() != ' ') {
      name.push_back(' ');
    }
  }
  while (!name.empty() && name.back() == ' ') {
    name.pop_back();
  }
  std::size_t start = 0;
  while (start < name.size() && std::isalnum(static_cast<unsigned char>(name[start])) == 0) {
    ++start;
  }
  name.erase(0, start);
  if (name.size() > 64) {
    name.resize(64);
    while (!name.empty() && name.back() == ' ') {
      name.pop_back();
    }
  }
  return name.empty() ? "generated-profile" : name;
}

} // namespace

std::string formatVersion(std::uint32_t version) {
  std::ostringstream text;
  text << ((version >> 22) & 0x3ffU) << '.' << ((version >> 12) & 0x3ffU) << '.'
       << (version & 0xfffU);
  return text.str();
}

TargetProfile profileFromDevice(const DeviceFacts& device) {
  TargetProfile profile;
  profile.name = ProfileName(device.name);
  std::ostringstream notes;
  notes << "Generated from a Vulkan device query. vendor_id=" << device.vendorId
        << ", device_id=" << device.deviceId << ", api_version=" << formatVersion(device.apiVersion)
        << ", driver_version=" << formatVersion(device.driverVersion)
        << ". Cost coefficients are documented conservative defaults; Vulkan cannot query them.";
  profile.notes = notes.str();

  profile.limits.maxInvocations =
      Clamp(device.limits.maxInvocations, std::uint32_t{1}, std::uint32_t{1024});
  for (std::size_t axis = 0; axis < profile.limits.maxSize.size(); ++axis) {
    profile.limits.maxSize[axis] =
        Clamp(device.limits.maxSize[axis], std::uint32_t{1}, std::uint32_t{1024});
  }
  profile.limits.maxLocalMemoryBytes =
      FloorPowerOfTwo(device.limits.maxLocalMemoryBytes, 1024, 1048576);
  profile.limits.maxStorageBufferRange =
      Clamp(device.limits.maxStorageBufferRange, std::uint64_t{1024}, std::uint64_t{4294967296ULL});

  profile.subgroup.supported = device.subgroup.supported && device.subgroup.maxSize > 0;
  if (profile.subgroup.supported) {
    const auto maxSize = static_cast<std::uint32_t>(
        FloorPowerOfTwo(device.subgroup.maxSize, std::uint64_t{1}, std::uint64_t{128}));
    const auto minSize = std::min(device.subgroup.minSize, maxSize);
    profile.subgroup.minSize = minSize;
    profile.subgroup.maxSize = maxSize;
  } else {
    profile.subgroup.minSize = 0;
    profile.subgroup.maxSize = 0;
  }

  profile.preferredVectorWidth = kDefaultPreferredVectorWidth;
  profile.costs.dispatchOverheadMicros = kDefaultDispatchOverheadMicros;
  profile.costs.bytesPerMicrosecond = kDefaultBytesPerMicrosecond;
  profile.costs.invocationMicros = kDefaultInvocationMicros;
  return profile;
}

std::string writeDeviceReport(const DeviceFacts& device) {
  const TargetProfile profile = profileFromDevice(device);
  nlohmann::ordered_json report;
  report["device"]["name"] = device.name;
  report["device"]["vendor_id"] = device.vendorId;
  report["device"]["device_id"] = device.deviceId;
  report["device"]["api_version"] = formatVersion(device.apiVersion);
  report["device"]["driver_version"] = formatVersion(device.driverVersion);
  report["device"]["limits"]["max_workgroup_invocations"] = device.limits.maxInvocations;
  report["device"]["limits"]["max_workgroup_size"] = nlohmann::ordered_json::array(
      {device.limits.maxSize[0], device.limits.maxSize[1], device.limits.maxSize[2]});
  report["device"]["limits"]["max_local_memory_bytes"] = device.limits.maxLocalMemoryBytes;
  report["device"]["limits"]["max_storage_buffer_range"] = device.limits.maxStorageBufferRange;
  report["device"]["subgroup"]["supported"] = device.subgroup.supported;
  report["device"]["subgroup"]["min_size"] = device.subgroup.minSize;
  report["device"]["subgroup"]["max_size"] = device.subgroup.maxSize;
  report["profile"] = nlohmann::ordered_json::parse(writeTargetProfile(profile));
  return report.dump(2) + "\n";
}

} // namespace tgvc
