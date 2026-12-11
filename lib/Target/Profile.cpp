#include "TGVC/Target/Profile.h"

#include <fstream>
#include <sstream>

namespace tgvc {
namespace {

constexpr std::string_view kSchemaVersion = "1.0.0";
constexpr std::uint32_t kMaxInvocations = 1024;
constexpr std::uint64_t kMinLocalMemory = 1024;
constexpr std::uint64_t kMaxLocalMemory = 1048576;
constexpr std::uint64_t kMinStorageRange = 1024;
constexpr std::uint64_t kMaxStorageRange = 4294967296ULL;

bool isPowerOfTwo(std::uint64_t value) {
  return value != 0 && (value & (value - 1)) == 0;
}

// Every failure carries the field path, because a profile is edited by hand.
// Helpers return a result with `error` set on failure and empty on success.
// Callers test `error.empty()`, never the bool conversion: a ProfileResult with
// an error has no profile, so the bool means success for users of the API.
[[nodiscard]] ProfileResult Fail(std::string field, std::string_view reason) {
  ProfileResult result;
  result.error = field + ": " + std::string(reason);
  return result;
}

const nlohmann::json* Member(const nlohmann::json& object, std::string_view key) {
  const auto found = object.find(std::string(key));
  return found == object.end() ? nullptr : &*found;
}

ProfileResult ExpectObject(const nlohmann::json& parent, std::string_view key,
                           const nlohmann::json*& out) {
  const nlohmann::json* const member = Member(parent, key);
  if (member == nullptr) {
    return Fail(std::string(key), "missing required field");
  }
  if (!member->is_object()) {
    return Fail(std::string(key), "must be an object");
  }
  out = member;
  return {};
}

ProfileResult ExpectRange(std::string field, std::uint64_t value, std::uint64_t minimum,
                          std::uint64_t maximum) {
  if (value < minimum || value > maximum) {
    return Fail(std::move(field),
                "must be between " + std::to_string(minimum) + " and " + std::to_string(maximum));
  }
  ProfileResult result;
  result.error = {};
  return result;
}

} // namespace

bool isSupportedVectorWidth(std::uint32_t width) {
  return width == 1 || width == 2 || width == 4 || width == 8 || width == 16;
}

ProfileResult parseTargetProfile(const nlohmann::json& document) {
  if (!document.is_object()) {
    return Fail("profile", "must be a JSON object");
  }

  for (const auto& [key, value] : document.items()) {
    const bool known = key == "schema_version" || key == "name" || key == "notes" ||
                       key == "limits" || key == "subgroup" || key == "vectorization" ||
                       key == "costs";
    if (!known) {
      return Fail(key, "unknown field; the profile is versioned, so new fields "
                       "need a new schema version");
    }
  }

  const nlohmann::json* version = Member(document, "schema_version");
  if (version == nullptr) {
    return Fail("schema_version", "missing required field");
  }
  if (!version->is_string() || version->get<std::string>() != kSchemaVersion) {
    return Fail("schema_version", "this reader implements " + std::string(kSchemaVersion));
  }

  TargetProfile profile;

  const nlohmann::json* name = Member(document, "name");
  if (name == nullptr || !name->is_string() || name->get<std::string>().empty()) {
    return Fail("name", "must be a non-empty string");
  }
  profile.name = name->get<std::string>();

  if (const nlohmann::json* notes = Member(document, "notes")) {
    if (!notes->is_string()) {
      return Fail("notes", "must be a string");
    }
    profile.notes = notes->get<std::string>();
  }

  const nlohmann::json* limits = nullptr;
  if (auto failure = ExpectObject(document, "limits", limits); !failure.error.empty()) {
    return failure;
  }

  {
    std::uint64_t invocations = 0;
    if (const nlohmann::json* member = Member(*limits, "max_workgroup_invocations");
        member == nullptr) {
      return Fail("limits.max_workgroup_invocations", "missing required field");
    } else if (!member->is_number_integer()) {
      return Fail("limits.max_workgroup_invocations", "must be a non-negative integer");
    } else {
      invocations = member->get<std::uint64_t>();
    }
    if (const auto range =
            ExpectRange("limits.max_workgroup_invocations", invocations, 1, kMaxInvocations);
        !range.error.empty()) {
      return range;
    }
    profile.limits.maxInvocations = static_cast<std::uint32_t>(invocations);
  }

  {
    const nlohmann::json* size = Member(*limits, "max_workgroup_size");
    if (size == nullptr) {
      return Fail("limits.max_workgroup_size", "missing required field");
    }
    if (!size->is_array() || size->size() != 3) {
      return Fail("limits.max_workgroup_size", "must be an array of three integers");
    }
    for (std::size_t index = 0; index < 3; ++index) {
      const auto& entry = (*size)[index];
      if (!entry.is_number_integer()) {
        return Fail("limits.max_workgroup_size[" + std::to_string(index) + "]",
                    "must be a non-negative integer");
      }
      const auto value = entry.get<std::uint64_t>();
      if (const auto range = ExpectRange("limits.max_workgroup_size[" + std::to_string(index) + "]",
                                         value, 1, kMaxInvocations);
          !range.error.empty()) {
        return range;
      }
      profile.limits.maxSize[index] = static_cast<std::uint32_t>(value);
    }
  }

  {
    const nlohmann::json* local = Member(*limits, "max_local_memory_bytes");
    if (local == nullptr) {
      return Fail("limits.max_local_memory_bytes", "missing required field");
    }
    if (!local->is_number_integer()) {
      return Fail("limits.max_local_memory_bytes", "must be a non-negative integer");
    }
    const auto value = local->get<std::uint64_t>();
    if (const auto range =
            ExpectRange("limits.max_local_memory_bytes", value, kMinLocalMemory, kMaxLocalMemory);
        !range.error.empty()) {
      return range;
    }
    if (!isPowerOfTwo(value)) {
      return Fail("limits.max_local_memory_bytes", "must be a power of two");
    }
    profile.limits.maxLocalMemoryBytes = value;
  }

  {
    const nlohmann::json* storage = Member(*limits, "max_storage_buffer_range");
    if (storage == nullptr) {
      return Fail("limits.max_storage_buffer_range", "missing required field");
    }
    if (!storage->is_number_integer()) {
      return Fail("limits.max_storage_buffer_range", "must be a non-negative integer");
    }
    const auto value = storage->get<std::uint64_t>();
    if (const auto range = ExpectRange("limits.max_storage_buffer_range", value, kMinStorageRange,
                                       kMaxStorageRange);
        !range.error.empty()) {
      return range;
    }
    profile.limits.maxStorageBufferRange = value;
  }

  const nlohmann::json* subgroup = nullptr;
  if (auto failure = ExpectObject(document, "subgroup", subgroup); !failure.error.empty()) {
    return failure;
  }
  {
    const nlohmann::json* supported = Member(*subgroup, "supported");
    if (supported == nullptr || !supported->is_boolean()) {
      return Fail("subgroup.supported", "must be true or false");
    }
    profile.subgroup.supported = supported->get<bool>();

    for (const std::string_view key : {"min_size", "max_size"}) {
      const nlohmann::json* member = Member(*subgroup, key);
      const std::string field = "subgroup." + std::string(key);
      if (member == nullptr) {
        return Fail(field, "missing required field");
      }
      if (!member->is_number_integer()) {
        return Fail(field, "must be a non-negative integer");
      }
      const auto value = member->get<std::uint64_t>();
      if (const auto range = ExpectRange(field, value, 0, 128); !range.error.empty()) {
        return range;
      }
      if (key == "min_size") {
        profile.subgroup.minSize = static_cast<std::uint32_t>(value);
      } else {
        profile.subgroup.maxSize = static_cast<std::uint32_t>(value);
      }
    }

    if (!profile.subgroup.supported) {
      if (profile.subgroup.minSize != 0 || profile.subgroup.maxSize != 0) {
        return Fail("subgroup", "an unsupported subgroup must report zero sizes, because a "
                                "schedule cannot depend on a width the device does not have");
      }
    } else if (profile.subgroup.minSize > profile.subgroup.maxSize ||
               !isPowerOfTwo(profile.subgroup.maxSize)) {
      return Fail("subgroup.max_size", "must be a power of two and at least min_size");
    }
  }

  if (const nlohmann::json* vectorization = Member(document, "vectorization")) {
    if (!vectorization->is_object()) {
      return Fail("vectorization", "must be an object");
    }
    const nlohmann::json* width = Member(*vectorization, "preferred_width");
    if (width == nullptr) {
      return Fail("vectorization.preferred_width", "missing required field");
    }
    if (!width->is_number_integer()) {
      return Fail("vectorization.preferred_width", "must be a non-negative integer");
    }
    const auto value = width->get<std::uint32_t>();
    if (!isSupportedVectorWidth(value)) {
      return Fail("vectorization.preferred_width", "must be one of 1, 2, 4, 8 or 16");
    }
    profile.preferredVectorWidth = value;
  }

  const nlohmann::json* costs = nullptr;
  if (auto failure = ExpectObject(document, "costs", costs); !failure.error.empty()) {
    return failure;
  }
  for (const std::string_view key :
       {"dispatch_overhead_micros", "bytes_per_microsecond", "invocation_micros"}) {
    const nlohmann::json* member = Member(*costs, key);
    const std::string field = "costs." + std::string(key);
    if (member == nullptr) {
      return Fail(field, "missing required field");
    }
    if (!member->is_number()) {
      return Fail(field, "must be a number");
    }
    const auto value = member->get<double>();
    if (value < 0.0) {
      return Fail(field, "must not be negative");
    }
    if (key == "dispatch_overhead_micros") {
      profile.costs.dispatchOverheadMicros = value;
    } else if (key == "bytes_per_microsecond") {
      profile.costs.bytesPerMicrosecond = value;
    } else {
      profile.costs.invocationMicros = value;
    }
  }

  ProfileResult result;
  result.profile = std::move(profile);
  return result;
}

ProfileResult loadTargetProfile(const std::filesystem::path& path) {
  std::ifstream stream(path);
  if (!stream.good()) {
    ProfileResult result;
    result.error = path.string() + ": cannot be read";
    return result;
  }
  nlohmann::json document;
  try {
    stream >> document;
  } catch (const nlohmann::json::exception& error) {
    ProfileResult result;
    result.error = path.string() + ": " + error.what();
    return result;
  }
  ProfileResult result = parseTargetProfile(document);
  if (!result.error.empty()) {
    result.error = path.string() + ": " + result.error;
  }
  return result;
}

std::string writeTargetProfile(const TargetProfile& profile) {
  nlohmann::ordered_json document;
  document["schema_version"] = "1.0.0";
  document["name"] = profile.name;
  if (!profile.notes.empty()) {
    document["notes"] = profile.notes;
  }
  document["limits"]["max_workgroup_invocations"] = profile.limits.maxInvocations;
  document["limits"]["max_workgroup_size"] = nlohmann::ordered_json::array(
      {profile.limits.maxSize[0], profile.limits.maxSize[1], profile.limits.maxSize[2]});
  document["limits"]["max_local_memory_bytes"] = profile.limits.maxLocalMemoryBytes;
  document["limits"]["max_storage_buffer_range"] = profile.limits.maxStorageBufferRange;
  document["subgroup"]["supported"] = profile.subgroup.supported;
  document["subgroup"]["min_size"] = profile.subgroup.minSize;
  document["subgroup"]["max_size"] = profile.subgroup.maxSize;
  document["vectorization"]["preferred_width"] = profile.preferredVectorWidth;
  document["costs"]["dispatch_overhead_micros"] = profile.costs.dispatchOverheadMicros;
  document["costs"]["bytes_per_microsecond"] = profile.costs.bytesPerMicrosecond;
  document["costs"]["invocation_micros"] = profile.costs.invocationMicros;
  return document.dump(2) + "\n";
}

} // namespace tgvc
