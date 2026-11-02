#pragma once

#include <compare>
#include <optional>
#include <string>
#include <string_view>

namespace tgvc::support {

/// A semantic version triple. Comparison is lexicographic by field.
struct Version {
  int major = 0;
  int minor = 0;
  int patch = 0;

  auto operator<=>(const Version&) const = default;
};

/// The version this build reports. Kept in sync with project(TGVC VERSION ...) by
/// tests/unit, which fails if the two drift apart.
inline constexpr Version kVersion{0, 1, 0};

/// Parses "major.minor.patch". Returns nullopt for anything else, including
/// pre-release suffixes and leading/trailing whitespace, so callers can report a
/// precise diagnostic instead of silently accepting a malformed version.
std::optional<Version> parseVersion(std::string_view text) noexcept;

/// Renders "major.minor.patch".
std::string toString(Version version);

/// The product name used in user-facing output.
std::string_view projectName() noexcept;

/// Renders the single line printed by `tgvc --version`.
std::string versionString();

} // namespace tgvc::support
