#ifndef TGVC_TARGET_PROFILE_H
#define TGVC_TARGET_PROFILE_H

#include <array>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>

#include <nlohmann/json.hpp>

#include <string>

namespace tgvc {

// The public constraints a schedule is allowed to depend on. Deliberately
// vendor-neutral: a profile describes what a device can do, never who made it.
struct WorkgroupLimits {
  std::uint32_t maxInvocations = 0;
  std::array<std::uint32_t, 3> maxSize{0, 0, 0};
  std::uint64_t maxLocalMemoryBytes = 0;
  std::uint64_t maxStorageBufferRange = 0;
};

struct SubgroupInfo {
  bool supported = false;
  std::uint32_t minSize = 0;
  std::uint32_t maxSize = 0;
};

struct CostModel {
  double dispatchOverheadMicros = 0.0;
  double bytesPerMicrosecond = 0.0;
  double invocationMicros = 0.0;
};

struct TargetProfile {
  std::string name;
  std::string notes;
  WorkgroupLimits limits;
  SubgroupInfo subgroup;
  std::uint32_t preferredVectorWidth = 1;
  CostModel costs;
};

// A parsed profile, or the reason it was refused. Errors name the field, so a
// hand-written profile can be fixed without consulting the schema.
struct ProfileResult {
  std::optional<TargetProfile> profile;
  std::string error;

  explicit operator bool() const {
    return profile.has_value();
  }
};

ProfileResult parseTargetProfile(const nlohmann::json& document);
ProfileResult loadTargetProfile(const std::filesystem::path& path);

// Serializes a profile in the schema's own field order. Reading it back must
// reproduce the same profile; tests pin that round trip.
std::string writeTargetProfile(const TargetProfile& profile);

// The widths the code generator is allowed to prefer.
bool isSupportedVectorWidth(std::uint32_t width);

} // namespace tgvc

#endif // TGVC_TARGET_PROFILE_H
