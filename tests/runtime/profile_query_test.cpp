#include "TGVC/Target/DeviceProfile.h"
#include "TGVC/Target/Profile.h"
#include "TGVC/Vulkan/Context.h"

#include "nlohmann/json.hpp"
#include "gtest/gtest.h"

#include <string>

namespace tgvc::vulkan {
namespace {

TEST(DeviceQueryTest, EmitsAValidProfileForTheSelectedDevice) {
  const Context::Result created = Context::Create();
  if (created.context == nullptr) {
    GTEST_SKIP() << created.error;
  }
  const DeviceCapabilities& capabilities = created.context->capabilities();
  EXPECT_FALSE(capabilities.name.empty());
  EXPECT_GT(capabilities.apiVersion, 0U);
  EXPECT_GT(capabilities.maxWorkgroupInvocations, 0U);
  EXPECT_GT(capabilities.maxLocalMemoryBytes, 0U);
  EXPECT_GT(capabilities.maxStorageBufferRange, 0U);

  DeviceFacts facts;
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

  const nlohmann::json report = nlohmann::json::parse(writeDeviceReport(facts));
  const nlohmann::json& device = report.at("device");
  EXPECT_EQ(device.at("vendor_id").get<std::uint32_t>(), capabilities.vendorId);
  EXPECT_EQ(device.at("device_id").get<std::uint32_t>(), capabilities.deviceId);
  EXPECT_EQ(device.at("api_version").get<std::string>(), formatVersion(capabilities.apiVersion));
  EXPECT_EQ(device.at("driver_version").get<std::string>(),
            formatVersion(capabilities.driverVersion));
  EXPECT_EQ(device.at("limits").at("max_workgroup_invocations").get<std::uint32_t>(),
            capabilities.maxWorkgroupInvocations);

  const ProfileResult profile = parseTargetProfile(report.at("profile"));
  ASSERT_TRUE(profile) << profile.error;
  EXPECT_GT(profile.profile->limits.maxInvocations, 0U);
}

} // namespace
} // namespace tgvc::vulkan
