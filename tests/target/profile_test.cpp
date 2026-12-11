// The target profile contract: a valid fictional device, and one rejection per
// rule a hand-written profile can break.
#include "TGVC/Target/Profile.h"

#include "nlohmann/json.hpp"
#include "gtest/gtest.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <string>

namespace tgvc {
namespace {

using Json = nlohmann::json;

std::filesystem::path Fixture() {
  return std::filesystem::path(TGVC_SOURCE_ROOT) / "targets" / "fictional-generic-v1.json";
}

Json ValidDocument() {
  std::ifstream stream(Fixture());
  EXPECT_TRUE(stream.good()) << "cannot read " << Fixture();
  Json document;
  stream >> document;
  return document;
}

class ProfileTest : public ::testing::Test {
protected:
  void ExpectRejected(const Json& document, const std::string& expected) {
    const ProfileResult result = parseTargetProfile(document);
    EXPECT_FALSE(result) << "expected a rejection containing '" << expected
                         << "', but the profile was accepted";
    EXPECT_NE(result.error.find(expected), std::string::npos) << result.error;
  }
};

TEST_F(ProfileTest, LoadsTheFictionalProfile) {
  const ProfileResult result = loadTargetProfile(Fixture());
  ASSERT_TRUE(result) << result.error;
  const TargetProfile& profile = *result.profile;
  EXPECT_EQ(profile.name, "fictional-generic-vulkan");
  EXPECT_EQ(profile.limits.maxInvocations, 128);
  EXPECT_EQ(profile.limits.maxSize[0], 128);
  EXPECT_EQ(profile.limits.maxLocalMemoryBytes, 16384ULL);
  EXPECT_TRUE(profile.subgroup.supported);
  EXPECT_EQ(profile.subgroup.maxSize, 32U);
  EXPECT_EQ(profile.preferredVectorWidth, 4U);
  EXPECT_GT(profile.costs.dispatchOverheadMicros, 0.0);
}

TEST_F(ProfileTest, RejectsAMissingLimit) {
  Json document = ValidDocument();
  document["limits"].erase("max_local_memory_bytes");
  ExpectRejected(document, "limits.max_local_memory_bytes");
}

TEST_F(ProfileTest, RejectsAMissingSection) {
  Json document = ValidDocument();
  document.erase("costs");
  ExpectRejected(document, "costs");
}

TEST_F(ProfileTest, RejectsALocalMemoryBudgetThatIsNotAPowerOfTwo) {
  Json document = ValidDocument();
  document["limits"]["max_local_memory_bytes"] = 20000;
  ExpectRejected(document, "power of two");
}

TEST_F(ProfileTest, RejectsAnOutOfRangeWorkgroupInvocationLimit) {
  Json document = ValidDocument();
  document["limits"]["max_workgroup_invocations"] = 4096;
  ExpectRejected(document, "must be between");
}

TEST_F(ProfileTest, RejectsANegativeWorkgroupSize) {
  Json document = ValidDocument();
  document["limits"]["max_workgroup_size"] = {128, -8, 1};
  ExpectRejected(document, "max_workgroup_size[1]");
}

TEST_F(ProfileTest, RejectsAnUnsupportedVectorWidth) {
  Json document = ValidDocument();
  document["vectorization"]["preferred_width"] = 3;
  ExpectRejected(document, "1, 2, 4, 8 or 16");
}

TEST_F(ProfileTest, RejectsANegativeCost) {
  Json document = ValidDocument();
  document["costs"]["dispatch_overhead_micros"] = -1.0;
  ExpectRejected(document, "must not be negative");
}

TEST_F(ProfileTest, RejectsAnUnknownFieldBecauseTheProfileIsVersioned) {
  Json document = ValidDocument();
  document["vendor"] = "example";
  ExpectRejected(document, "unknown field");
}

TEST_F(ProfileTest, RejectsAnUnknownSchemaVersion) {
  Json document = ValidDocument();
  document["schema_version"] = "2.0.0";
  ExpectRejected(document, "this reader implements 1.0.0");
}

TEST_F(ProfileTest, RejectsASubgroupWithoutSizesEvenWhenUnsupported) {
  Json document = ValidDocument();
  document["subgroup"]["supported"] = false;
  ExpectRejected(document, "must report zero sizes");
}

TEST_F(ProfileTest, RejectsASubgroupWhoseMaximumIsNotAPowerOfTwo) {
  Json document = ValidDocument();
  document["subgroup"]["max_size"] = 24;
  ExpectRejected(document, "power of two");
}

TEST_F(ProfileTest, ReportsTheFilePathWhenTheFileCannotBeRead) {
  const ProfileResult result = loadTargetProfile(std::filesystem::path("/nonexistent/target.json"));
  EXPECT_FALSE(result);
  EXPECT_NE(result.error.find("/nonexistent/target.json"), std::string::npos) << result.error;
}

TEST_F(ProfileTest, NamesNoVendorOrArchitecture) {
  std::ifstream stream(Fixture());
  std::string text((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
  // A plain substring search rather than std::regex: the check must be the
  // same on every toolchain, and libstdc++'s regex interacts badly with
  // AddressSanitizer on GCC 13.
  std::string lower = text;
  std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char character) {
    return static_cast<char>(std::tolower(character));
  });
  for (const char* vendor : {"arm", "mali", "adreno", "qualcomm", "nvidia", "amd", "apple",
                             "powervr", "immortalis", "xclipse", "intel"}) {
    const auto hit = lower.find(vendor);
    EXPECT_EQ(hit, std::string::npos)
        << "the fictional profile names '" << vendor << "' at offset " << hit;
  }
}

TEST_F(ProfileTest, EverySupportedVectorWidthIsAccepted) {
  for (const std::uint32_t width : {1U, 2U, 4U, 8U, 16U}) {
    Json document = ValidDocument();
    document["vectorization"]["preferred_width"] = width;
    const ProfileResult result = parseTargetProfile(document);
    EXPECT_TRUE(result) << width << ": " << result.error;
  }
}

TEST_F(ProfileTest, RoundTripsThroughSerialization) {
  const ProfileResult loaded = loadTargetProfile(Fixture());
  ASSERT_TRUE(loaded) << loaded.error;
  const ProfileResult reparsed =
      parseTargetProfile(Json::parse(writeTargetProfile(*loaded.profile)));
  ASSERT_TRUE(reparsed) << reparsed.error;
  const TargetProfile& before = *loaded.profile;
  const TargetProfile& after = *reparsed.profile;
  EXPECT_EQ(after.name, before.name);
  EXPECT_EQ(after.notes, before.notes);
  EXPECT_EQ(after.limits.maxInvocations, before.limits.maxInvocations);
  EXPECT_EQ(after.limits.maxSize, before.limits.maxSize);
  EXPECT_EQ(after.limits.maxLocalMemoryBytes, before.limits.maxLocalMemoryBytes);
  EXPECT_EQ(after.limits.maxStorageBufferRange, before.limits.maxStorageBufferRange);
  EXPECT_EQ(after.subgroup.supported, before.subgroup.supported);
  EXPECT_EQ(after.subgroup.minSize, before.subgroup.minSize);
  EXPECT_EQ(after.subgroup.maxSize, before.subgroup.maxSize);
  EXPECT_EQ(after.preferredVectorWidth, before.preferredVectorWidth);
  EXPECT_DOUBLE_EQ(after.costs.dispatchOverheadMicros, before.costs.dispatchOverheadMicros);
  EXPECT_DOUBLE_EQ(after.costs.bytesPerMicrosecond, before.costs.bytesPerMicrosecond);
  EXPECT_DOUBLE_EQ(after.costs.invocationMicros, before.costs.invocationMicros);
}

} // namespace
} // namespace tgvc
