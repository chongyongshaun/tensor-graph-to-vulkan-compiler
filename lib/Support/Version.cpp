#include "TGVC/Support/Version.h"

#include <array>
#include <charconv>
#include <system_error>

namespace tgvc::support {
namespace {

constexpr bool isDigit(char character) { return character >= '0' && character <= '9'; }

} // namespace

std::optional<Version> parseVersion(std::string_view text) noexcept {
  std::array<int, 3> fields{};
  std::size_t field = 0;
  std::size_t fieldStart = 0;

  while (field < fields.size()) {
    const std::size_t dot = text.find('.', fieldStart);
    const std::size_t fieldEnd = dot == std::string_view::npos ? text.size() : dot;
    if (fieldEnd == fieldStart) {
      return std::nullopt; // empty field, e.g. "1..2" or a trailing dot
    }

    const std::string_view piece = text.substr(fieldStart, fieldEnd - fieldStart);
    for (const char character : piece) {
      if (!isDigit(character)) {
        return std::nullopt;
      }
    }

    int value = 0;
    const char* const first = piece.data();
    const char* const last = piece.data() + piece.size();
    const auto [stop, error] = std::from_chars(first, last, value);
    if (error != std::errc{} || stop != last) {
      return std::nullopt;
    }
    fields[field++] = value;

    if (dot == std::string_view::npos) {
      break;
    }
    fieldStart = dot + 1;
  }

  if (field != fields.size()) {
    return std::nullopt;
  }
  return Version{fields[0], fields[1], fields[2]};
}

std::string toString(Version version) {
  return std::to_string(version.major) + "." + std::to_string(version.minor) + "." +
         std::to_string(version.patch);
}

std::string_view projectName() noexcept { return "TGVC"; }

std::string versionString() { return std::string{projectName()} + " " + toString(kVersion); }

} // namespace tgvc::support
