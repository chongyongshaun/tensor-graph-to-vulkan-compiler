#ifndef TGVC_TESTS_SUPPORT_FIXTURES_H
#define TGVC_TESTS_SUPPORT_FIXTURES_H

#include <nlohmann/json.hpp>

#include <cstdint>
#include <filesystem>
#include <random>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "support/files.hpp"

namespace tgvc::test {

inline std::filesystem::path FixturesDirectory() {
  return SourceRoot() / "tests" / "fixtures";
}

inline std::filesystem::path FixturePath(std::string_view name) {
  return FixturesDirectory() / std::string(name);
}

inline nlohmann::json LoadFixture(std::string_view name) {
  const std::filesystem::path path = FixturePath(name);
  std::string text;
  try {
    text = ReadFile(path);
  } catch (const std::runtime_error&) {
    throw std::runtime_error("fixture not found: " + path.string());
  }
  try {
    return nlohmann::json::parse(text);
  } catch (const nlohmann::json::parse_error& error) {
    throw std::runtime_error("fixture is not valid JSON: " + path.string() + ": " +
                             error.what());
  }
}

inline nlohmann::json LoadSeedManifest() {
  return LoadFixture("seed_manifest.json");
}

// Deterministic generator with no default constructor: a randomized test has to
// name its seed, so a failure can always be replayed from the test source.
class Random {
 public:
  explicit Random(std::uint64_t seed) : engine_(seed) {}

  std::uint64_t NextUint64() { return engine_(); }

  double NextUnit() {
    return static_cast<double>(engine_()) / static_cast<double>(std::mt19937_64::max());
  }

  float NextFloat(float low, float high) {
    return low + static_cast<float>(NextUnit()) * (high - low);
  }

  std::vector<float> Uniform(std::size_t count, float low, float high) {
    std::vector<float> values;
    values.reserve(count);
    for (std::size_t index = 0; index < count; ++index) {
      values.push_back(NextFloat(low, high));
    }
    return values;
  }

 private:
  std::mt19937_64 engine_;
};

}  // namespace tgvc::test

#endif  // TGVC_TESTS_SUPPORT_FIXTURES_H
