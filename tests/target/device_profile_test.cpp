#include "TGVC/Target/DeviceProfile.h"
#include "TGVC/Target/Profile.h"

#include "nlohmann/json.hpp"
#include "gtest/gtest.h"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>

namespace tgvc {
namespace {

using Json = nlohmann::json;

std::uint32_t ParseVersion(const std::string& text) {
  unsigned major = 0;
  unsigned minor = 0;
  unsigned patch = 0;
  std::sscanf(text.c_str(), "%u.%u.%u", &major, &minor, &patch);
  return (major << 22) | (minor << 12) | patch;
}

DeviceFacts MockDevice() {
  DeviceFacts device;
  device.name = "Mock Compute Device (revision 1)";
  device.vendorId = 0x1234;
  device.deviceId = 0x5678;
  device.apiVersion = (1U << 22) | (3U << 12) | 275U;
  device.driverVersion = (25U << 22) | (2U << 12) | 8U;
  device.limits.maxInvocations = 1024;
  device.limits.maxSize = {1024, 1024, 64};
  device.limits.maxLocalMemoryBytes = 32768;
  device.limits.maxStorageBufferRange = 2147483647;
  device.subgroup = {true, 32, 32};
  return device;
}

DeviceFacts FactsFromReport(const Json& report) {
  const Json& device = report.at("device");
  DeviceFacts facts;
  facts.name = device.at("name").get<std::string>();
  facts.vendorId = device.at("vendor_id").get<std::uint32_t>();
  facts.deviceId = device.at("device_id").get<std::uint32_t>();
  facts.apiVersion = ParseVersion(device.at("api_version").get<std::string>());
  facts.driverVersion = ParseVersion(device.at("driver_version").get<std::string>());
  const Json& limits = device.at("limits");
  facts.limits.maxInvocations = limits.at("max_workgroup_invocations").get<std::uint32_t>();
  facts.limits.maxSize = limits.at("max_workgroup_size").get<std::array<std::uint32_t, 3>>();
  facts.limits.maxLocalMemoryBytes = limits.at("max_local_memory_bytes").get<std::uint64_t>();
  facts.limits.maxStorageBufferRange = limits.at("max_storage_buffer_range").get<std::uint64_t>();
  const Json& subgroup = device.at("subgroup");
  facts.subgroup.supported = subgroup.at("supported").get<bool>();
  facts.subgroup.minSize = subgroup.at("min_size").get<std::uint32_t>();
  facts.subgroup.maxSize = subgroup.at("max_size").get<std::uint32_t>();
  return facts;
}

TEST(DeviceProfileTest, GeneratesAValidPortableProfile) {
  const TargetProfile profile = profileFromDevice(MockDevice());
  const ProfileResult parsed = parseTargetProfile(Json::parse(writeTargetProfile(profile)));
  ASSERT_TRUE(parsed) << parsed.error;
  EXPECT_EQ(parsed.profile->limits.maxInvocations, 1024U);
  EXPECT_EQ(parsed.profile->limits.maxSize[2], 64U);
  EXPECT_EQ(parsed.profile->subgroup.maxSize, 32U);
  EXPECT_EQ(parsed.profile->preferredVectorWidth, 1U);
  EXPECT_DOUBLE_EQ(parsed.profile->costs.dispatchOverheadMicros, 10.0);
  EXPECT_DOUBLE_EQ(parsed.profile->costs.bytesPerMicrosecond, 1000.0);
  EXPECT_DOUBLE_EQ(parsed.profile->costs.invocationMicros, 0.001);
}

TEST(DeviceProfileTest, ClampsLocalMemoryToAPowerOfTwoInRange) {
  DeviceFacts device = MockDevice();
  device.limits.maxLocalMemoryBytes = 20000;
  EXPECT_EQ(profileFromDevice(device).limits.maxLocalMemoryBytes, 16384ULL);
  device.limits.maxLocalMemoryBytes = 128;
  EXPECT_EQ(profileFromDevice(device).limits.maxLocalMemoryBytes, 1024ULL);
  device.limits.maxLocalMemoryBytes = 9999999;
  EXPECT_EQ(profileFromDevice(device).limits.maxLocalMemoryBytes, 1048576ULL);
}

TEST(DeviceProfileTest, ClampsComputeLimitsIntoTheSchemaRanges) {
  DeviceFacts device = MockDevice();
  device.limits.maxInvocations = 4096;
  device.limits.maxSize = {0, 2048, 1024};
  device.limits.maxStorageBufferRange = 8;
  const TargetProfile profile = profileFromDevice(device);
  EXPECT_EQ(profile.limits.maxInvocations, 1024U);
  EXPECT_EQ(profile.limits.maxSize[0], 1U);
  EXPECT_EQ(profile.limits.maxSize[1], 1024U);
  EXPECT_EQ(profile.limits.maxStorageBufferRange, 1024ULL);
}

TEST(DeviceProfileTest, ReportsNoSubgroupWhenUnsupported) {
  DeviceFacts device = MockDevice();
  device.subgroup = {false, 32, 32};
  const TargetProfile profile = profileFromDevice(device);
  EXPECT_FALSE(profile.subgroup.supported);
  EXPECT_EQ(profile.subgroup.minSize, 0U);
  EXPECT_EQ(profile.subgroup.maxSize, 0U);
}

TEST(DeviceProfileTest, WritesTheDeviceReport) {
  const Json report = Json::parse(writeDeviceReport(MockDevice()));
  const Json& device = report.at("device");
  EXPECT_EQ(device.at("name"), "Mock Compute Device (revision 1)");
  EXPECT_EQ(device.at("vendor_id"), 0x1234);
  EXPECT_EQ(device.at("device_id"), 0x5678);
  EXPECT_EQ(device.at("api_version"), "1.3.275");
  EXPECT_EQ(device.at("driver_version"), "25.2.8");
  EXPECT_EQ(device.at("limits").at("max_workgroup_invocations"), 1024);
  EXPECT_EQ(device.at("limits").at("max_local_memory_bytes"), 32768);
  EXPECT_EQ(device.at("subgroup").at("max_size"), 32);
  const ProfileResult parsed = parseTargetProfile(report.at("profile"));
  ASSERT_TRUE(parsed) << parsed.error;
  EXPECT_EQ(parsed.profile->name, "Mock Compute Device revision 1");
}

TEST(DeviceProfileTest, SanitizesGeneratedProfileNames) {
  DeviceFacts device = MockDevice();
  device.name = "  (( odd name! ))  ";
  const ProfileResult parsed =
      parseTargetProfile(Json::parse(writeTargetProfile(profileFromDevice(device))));
  ASSERT_TRUE(parsed) << parsed.error;
  EXPECT_EQ(parsed.profile->name, "odd name");
}

TEST(DeviceProfileTest, ExampleReportMatchesTheGenerator) {
  const std::filesystem::path path =
      std::filesystem::path(TGVC_SOURCE_ROOT) / "targets" / "example-device-report-v1.json";
  std::ifstream stream(path);
  ASSERT_TRUE(stream.good()) << "cannot read " << path;
  Json example;
  stream >> example;

  const DeviceFacts facts = FactsFromReport(example);
  const Json generated = Json::parse(writeDeviceReport(facts));
  EXPECT_EQ(example, generated);

  const ProfileResult parsed = parseTargetProfile(example.at("profile"));
  ASSERT_TRUE(parsed) << parsed.error;
  EXPECT_EQ(parsed.profile->name, "example compute device");
}

} // namespace
} // namespace tgvc
