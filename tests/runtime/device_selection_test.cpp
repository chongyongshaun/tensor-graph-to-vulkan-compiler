// Device selection is the part of the runtime that decides which machine to
// use. It is pure logic over candidate records, so it is tested without a
// driver: a selection bug must not need a GPU to reproduce.

#include "TGVC/Vulkan/Context.h"

#include <gtest/gtest.h>

#include <vector>

namespace tgvc::vulkan {
namespace {

DeviceRecord Generic(std::string name, std::uint32_t invocations, std::uint64_t localMemory,
                     std::uint64_t storageRange) {
  DeviceRecord record;
  record.name = std::move(name);
  record.apiVersion = VK_API_VERSION_1_2;
  record.hasComputeQueue = true;
  record.hasStorageBuffers = true;
  record.capabilities.name = record.name;
  record.capabilities.apiVersion = record.apiVersion;
  record.capabilities.maxWorkgroupInvocations = invocations;
  record.capabilities.maxWorkgroupSize = {invocations, 1, 1};
  record.capabilities.maxLocalMemoryBytes = localMemory;
  record.capabilities.maxStorageBufferRange = storageRange;
  return record;
}

TEST(DeviceSelectionTest, PicksTheFirstDeviceThatSatisfiesEveryRequirement) {
  const std::vector<DeviceRecord> candidates{
      Generic("first", 64, 16384, 1U << 27),
      Generic("second", 128, 32768, 1U << 28),
  };

  const Selection selection = selectDevice(candidates, Requirements{});

  ASSERT_TRUE(selection.found);
  EXPECT_EQ(selection.index, 0U);
}

TEST(DeviceSelectionTest, SkipsADeviceWithoutAComputeQueue) {
  DeviceRecord computeLess = Generic("no-compute", 128, 16384, 1U << 27);
  computeLess.hasComputeQueue = false;

  const std::vector<DeviceRecord> candidates{computeLess, Generic("usable", 128, 16384, 1U << 27)};

  const Selection selection = selectDevice(candidates, Requirements{});

  ASSERT_TRUE(selection.found);
  EXPECT_EQ(selection.index, 1U);
}

TEST(DeviceSelectionTest, SkipsADeviceWithoutStorageBuffers) {
  DeviceRecord storageLess = Generic("no-storage", 128, 16384, 1U << 27);
  storageLess.hasStorageBuffers = false;

  const std::vector<DeviceRecord> candidates{storageLess, Generic("usable", 128, 16384, 1U << 27)};

  ASSERT_TRUE(selectDevice(candidates, Requirements{}).found);
  EXPECT_EQ(selectDevice(candidates, Requirements{}).index, 1U);
}

TEST(DeviceSelectionTest, SkipsADeviceBelowARequirement) {
  const std::vector<DeviceRecord> candidates{
      Generic("small", 64, 16384, 1U << 27),
      Generic("large", 256, 65536, 1U << 28),
  };
  Requirements requirements;
  requirements.minWorkgroupInvocations = 128;

  const Selection selection = selectDevice(candidates, requirements);

  ASSERT_TRUE(selection.found);
  EXPECT_EQ(selection.index, 1U);
}

TEST(DeviceSelectionTest, ExplainsWhyNothingMatched) {
  const std::vector<DeviceRecord> candidates{Generic("tiny", 32, 16384, 1U << 27)};
  Requirements requirements;
  requirements.minWorkgroupInvocations = 256;

  const Selection selection = selectDevice(candidates, requirements);

  EXPECT_FALSE(selection.found);
  EXPECT_NE(selection.reason.find("tiny"), std::string::npos);
  EXPECT_NE(selection.reason.find("workgroup invocations >="), std::string::npos);
  EXPECT_NE(selection.reason.find("256"), std::string::npos);
}

TEST(DeviceSelectionTest, ReportsAnEmptyCandidateListPlainly) {
  const Selection selection = selectDevice({}, Requirements{});

  EXPECT_FALSE(selection.found);
  EXPECT_FALSE(selection.reason.empty());
}

} // namespace
} // namespace tgvc::vulkan
