// Integration tests for the runtime foundation. They skip with an explicit
// reason when no driver or device is present: a machine without Vulkan must
// report "skipped, because ...", never a green suite that proves nothing.

#include "TGVC/Vulkan/Context.h"
#include "TGVC/Vulkan/Loader.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <string>

namespace tgvc::vulkan {
namespace {

// GTEST_SKIP only works inside a test body, so each case starts with these two
// checks rather than a helper: the reason matters more than the repetition.
#define TGVC_REQUIRE_DEVICE()                                                                      \
  if (!tgvc::vulkan::Loader::Instance().available()) {                                             \
    GTEST_SKIP() << tgvc::vulkan::unavailableMessage();                                            \
  }                                                                                                \
  const tgvc::vulkan::Context::Result tgvc_probe = tgvc::vulkan::Context::Create({});              \
  if (!tgvc_probe.context) {                                                                       \
    GTEST_SKIP() << "no device satisfies the requirements: " << tgvc_probe.error;                  \
  }

TEST(VulkanContextTest, ReportsTheSelectedDeviceCapabilities) {
  TGVC_REQUIRE_DEVICE();

  const Context::Result result = Context::Create({});
  ASSERT_TRUE(result.context) << result.error;

  const DeviceCapabilities& capabilities = result.context->capabilities();
  EXPECT_FALSE(capabilities.name.empty());
  EXPECT_EQ(capabilities.apiVersion >> 22, 1U);
  EXPECT_GE(capabilities.maxWorkgroupInvocations, 1U);
  EXPECT_GE(capabilities.maxWorkgroupSize[0], 1U);
  EXPECT_GE(capabilities.maxLocalMemoryBytes, 1024U);
  EXPECT_GE(capabilities.maxStorageBufferRange, 1024U);
}

TEST(VulkanContextTest, ReleasesEveryHandleOnTheNormalPath) {
  TGVC_REQUIRE_DEVICE();

  const int before = Context::liveContexts();
  {
    const Context::Result result = Context::Create({});
    ASSERT_TRUE(result.context) << result.error;
    EXPECT_EQ(Context::liveContexts(), before + 1);
  }
  EXPECT_EQ(Context::liveContexts(), before);
}

TEST(VulkanContextTest, ReleasesEveryHandleWhenConstructionFails) {
  TGVC_REQUIRE_DEVICE();

  const int before = Context::liveContexts();
  Requirements impossible;
  impossible.minLocalMemoryBytes = std::uint64_t{1} << 40;
  const Context::Result result = Context::Create(impossible);

  EXPECT_FALSE(result.context);
  EXPECT_FALSE(result.error.empty());
  EXPECT_EQ(Context::liveContexts(), before);
}

TEST(VulkanContextTest, TwoContextsAreIndependent) {
  TGVC_REQUIRE_DEVICE();

  const int before = Context::liveContexts();
  {
    const Context::Result first = Context::Create({});
    const Context::Result second = Context::Create({});
    ASSERT_TRUE(first.context) << first.error;
    ASSERT_TRUE(second.context) << second.error;
    EXPECT_EQ(Context::liveContexts(), before + 2);
  }
  EXPECT_EQ(Context::liveContexts(), before);
}

} // namespace
} // namespace tgvc::vulkan
