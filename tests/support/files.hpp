#ifndef TGVC_TESTS_SUPPORT_FILES_H
#define TGVC_TESTS_SUPPORT_FILES_H

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>

namespace tgvc::test {

// Repository root as seen by the tests. CMake defines TGVC_SOURCE_ROOT so a
// test executable runs from any build directory without guessing relative paths.
inline std::filesystem::path SourceRoot() {
#ifdef TGVC_SOURCE_ROOT
  return std::filesystem::path(TGVC_SOURCE_ROOT);
#else
  return std::filesystem::current_path();
#endif
}

inline std::string ReadFile(const std::filesystem::path& path) {
  std::ifstream stream(path, std::ios::binary);
  if (!stream) {
    throw std::runtime_error("cannot read " + path.string());
  }
  std::ostringstream buffer;
  buffer << stream.rdbuf();
  return buffer.str();
}

inline std::string ReadFileOr(const std::filesystem::path& path,
                              std::string_view fallback) {
  std::error_code error;
  if (!std::filesystem::exists(path, error)) {
    return std::string(fallback);
  }
  return ReadFile(path);
}

inline void WriteFile(const std::filesystem::path& path, std::string_view content) {
  std::error_code error;
  std::filesystem::create_directories(path.parent_path(), error);
  std::ofstream stream(path, std::ios::binary | std::ios::trunc);
  if (!stream) {
    throw std::runtime_error("cannot write " + path.string());
  }
  stream << content;
}

}  // namespace tgvc::test

#endif  // TGVC_TESTS_SUPPORT_FILES_H
