#ifndef TGVC_TARGET_DEVICE_PROFILE_H
#define TGVC_TARGET_DEVICE_PROFILE_H

#include "TGVC/Target/Profile.h"

#include <cstdint>
#include <string>

namespace tgvc {

struct DeviceFacts {
  std::string name;
  std::uint32_t vendorId = 0;
  std::uint32_t deviceId = 0;
  std::uint32_t apiVersion = 0;
  std::uint32_t driverVersion = 0;
  WorkgroupLimits limits;
  SubgroupInfo subgroup;
};

TargetProfile profileFromDevice(const DeviceFacts& device);

std::string writeDeviceReport(const DeviceFacts& device);

std::string formatVersion(std::uint32_t version);

} // namespace tgvc

#endif // TGVC_TARGET_DEVICE_PROFILE_H
