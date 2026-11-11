// Unit tests for the support library.
//
// These are the first tests in the repository that exercise a real interface rather
// than a document: they pin the version contract that `tgvc --version` and the
// installed libraries depend on.

#include "TGVC/Support/Version.h"

#include <gtest/gtest.h>

#include <optional>
#include <string>
#include <string_view>

namespace {

using tgvc::support::kVersion;
using tgvc::support::parseVersion;
using tgvc::support::projectName;
using tgvc::support::toString;
using tgvc::support::Version;
using tgvc::support::versionString;

std::string expectedVersion() {
  return TGVC_EXPECTED_VERSION;
}

TEST(VersionTest, HeaderVersionMatchesTheBuild) {
  // TGVC_EXPECTED_VERSION is defined by CMake from project(TGVC VERSION ...), so a
  // header edited without touching the project version fails here.
  EXPECT_EQ(toString(kVersion), expectedVersion());
}

TEST(VersionTest, ProjectNameIsStable) {
  EXPECT_EQ(projectName(), "TGVC");
}

TEST(VersionTest, VersionStringIsProductAndVersion) {
  EXPECT_EQ(versionString(), std::string{projectName()} + " " + expectedVersion());
}

TEST(VersionTest, ParseReadsAllThreeFields) {
  const auto parsed = parseVersion("12.34.56");
  ASSERT_TRUE(parsed.has_value());
  EXPECT_EQ(parsed->major, 12);
  EXPECT_EQ(parsed->minor, 34);
  EXPECT_EQ(parsed->patch, 56);
}

TEST(VersionTest, ParseRoundTripsThroughToString) {
  for (const std::string_view text : {"0.1.0", "1.2.3", "10.0.99"}) {
    const auto parsed = parseVersion(text);
    ASSERT_TRUE(parsed.has_value()) << text;
    EXPECT_EQ(toString(*parsed), text);
  }
}

TEST(VersionTest, ParseRejectsMalformedText) {
  for (const std::string_view text : {
           "",
           "1",
           "1.2",
           "1.2.3.4",
           "1.2.",
           ".1.2",
           "1..2",
           "1.2.x",
           "v1.2.3",
           " 1.2.3",
           "1.2.3 ",
           "1.2.3-rc1",
           "1.2.3+build",
           "-1.2.3",
       }) {
    SCOPED_TRACE(std::string{text});
    EXPECT_FALSE(parseVersion(text).has_value()) << "accepted '" << text << "'";
  }
}

TEST(VersionTest, ComparisonIsNumericPerField) {
  EXPECT_GT((Version{0, 2, 0}), (Version{0, 1, 99}));
  EXPECT_GT((Version{1, 0, 0}), (Version{0, 99, 99}));
  EXPECT_EQ((Version{1, 2, 3}), (Version{1, 2, 3}));
  EXPECT_LT((Version{1, 2, 3}), (Version{1, 2, 4}));
}

} // namespace
