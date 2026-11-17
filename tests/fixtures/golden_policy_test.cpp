#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

#include <cstdint>
#include <type_traits>
#include <vector>

#include "TGVC/Support/Version.h"
#include "support/files.hpp"
#include "support/fixtures.hpp"
#include "support/golden.hpp"

namespace {

using tgvc::test::LoadFixture;
using tgvc::test::LoadSeedManifest;
using tgvc::test::Random;

TEST(FixturePolicy, FixturesAreAddressableFromTheSourceTree) {
  const nlohmann::json graph = LoadFixture("add_2x2.json");
  ASSERT_TRUE(graph.contains("ops"));
  ASSERT_TRUE(graph["ops"].is_array());
  EXPECT_EQ(graph["ops"].size(), 1u);
  EXPECT_EQ(graph["ops"][0]["op"], "Add");
}

TEST(FixturePolicy, EveryRandomizedFixtureDeclaresItsSeed) {
  const nlohmann::json manifest = LoadSeedManifest();
  ASSERT_TRUE(manifest.contains("fixtures"));
  const auto& fixtures = manifest["fixtures"];
  ASSERT_TRUE(fixtures.is_object());
  ASSERT_FALSE(fixtures.empty()) << "the seed manifest must describe at least one fixture";

  for (const auto& [name, entry] : fixtures.items()) {
    const nlohmann::json fixture = LoadFixture(name);
    ASSERT_TRUE(entry.contains("seed")) << name << " has no seed in seed_manifest.json";
    ASSERT_TRUE(fixture.contains("seed")) << name << " does not carry its own seed";
    EXPECT_EQ(entry["seed"].get<std::uint64_t>(), fixture["seed"].get<std::uint64_t>())
        << name << ": the manifest and the fixture disagree about the seed";
    EXPECT_TRUE(entry.contains("randomized")) << name << " does not say whether it is randomized";
    EXPECT_TRUE(entry["randomized"].get<bool>()) << name << " is listed but is not randomized";
  }
}

TEST(FixturePolicy, RandomRequiresAnExplicitSeed) {
  static_assert(!std::is_default_constructible_v<Random>,
                "a randomized test must name its seed");
  static_assert(std::is_constructible_v<Random, std::uint64_t>,
                "the seed is an explicit constructor argument");
  SUCCEED();
}

TEST(FixturePolicy, TheSameSeedProducesTheSameSequence) {
  Random first(20260101);
  Random second(20260101);
  for (int index = 0; index < 8; ++index) {
    EXPECT_EQ(first.NextUint64(), second.NextUint64()) << "draw " << index;
  }
}

TEST(FixturePolicy, DifferentSeedsProduceDifferentSequences) {
  Random first(1);
  Random second(2);
  EXPECT_NE(first.NextUint64(), second.NextUint64());
}

TEST(FixturePolicy, UniformDrawsStayInsideTheRequestedRange) {
  Random random(7);
  const std::vector<float> values = random.Uniform(64, -1.0f, 1.0f);
  ASSERT_EQ(values.size(), 64u);
  for (const float value : values) {
    EXPECT_GE(value, -1.0f);
    EXPECT_LT(value, 1.0f);
  }
}

TEST(GoldenPolicy, UpdatesAreRequestedOnlyByTheExactValue) {
  EXPECT_TRUE(tgvc::test::golden::IsUpdateRequested("1"));
  EXPECT_FALSE(tgvc::test::golden::IsUpdateRequested("true"));
  EXPECT_FALSE(tgvc::test::golden::IsUpdateRequested("yes"));
  EXPECT_FALSE(tgvc::test::golden::IsUpdateRequested(""));
  EXPECT_FALSE(tgvc::test::golden::IsUpdateRequested(std::nullopt));
}

TEST(GoldenPolicy, GoldenPathsLiveUnderTheTestTree) {
  const auto path = tgvc::test::golden::GoldenPath("example");
  EXPECT_EQ(path.parent_path(), tgvc::test::SourceRoot() / "tests" / "golden");
  EXPECT_EQ(path.filename(), "example.golden");
}

TEST(GoldenPolicy, VersionReportMatchesItsGolden) {
  const nlohmann::json report = {{"project", tgvc::support::projectName()},
                                 {"version", tgvc::support::versionString()},
                                 {"schema_version", "1.0.0"}};
  tgvc::test::golden::ExpectGolden("version_report", report.dump(2) + "\n");
}

}  // namespace
