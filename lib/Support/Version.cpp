#include "TGVC/Support/Version.h"

#include <array>
#include <charconv>
#include <system_error>

namespace tgvc::support {
namespace {

constexpr bool isDigit(char character) {
  return character >= '0' && character <= '9';
}

} // namespace

std::optional<Version> parseVersion(std::string_view text) noexcept {
  std::array<int, 3> fields{};
  std::size_t fieldStart = 0;

  for (std::size_t index = 0; index < fields.size(); ++index) {
    if (fieldStart > text.size()) {
      return std::nullopt; // fewer than three fields, e.g. "1.2"
    }
    const bool isLastField = index + 1 == fields.size();
    const std::size_t dot = text.find('.', fieldStart);

    // Exactly three fields: a dot in the last field means trailing text such as
    // "1.2.3.4", and a missing dot before it means too few fields.
    if (isLastField ? dot != std::string_view::npos : dot == std::string_view::npos) {
      return std::nullopt;
    }

    const std::size_t fieldEnd = isLastField ? text.size() : dot;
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

    fields[index] = value;
    fieldStart = fieldEnd + 1;
  }

  return Version{fields[0], fields[1], fields[2]};
}

std::string toString(Version version) {
  return std::to_string(version.major) + "." + std::to_string(version.minor) + "." +
         std::to_string(version.patch);
}

std::string_view projectName() noexcept {
  return "TGVC";
}

std::string versionString() {
  return std::string{projectName()} + " " + toString(kVersion);
}

} // namespace tgvc::support
