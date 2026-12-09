#include "TGVC/Support/KernelManifest.h"

#include "nlohmann/json.hpp"

#include <algorithm>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace tgvc::support {
namespace {

using Json = nlohmann::ordered_json;

bool fail(std::string& error, std::string message) {
  error = std::move(message);
  return false;
}

bool readString(const nlohmann::json& object, const char* key, std::string& out,
                std::string& error) {
  if (!object.contains(key) || !object.at(key).is_string()) {
    return fail(error, std::string("manifest: ") + key + " must be a string");
  }
  out = object.at(key).get<std::string>();
  if (out.empty()) {
    return fail(error, std::string("manifest: ") + key + " must not be empty");
  }
  return true;
}

bool readInteger(const nlohmann::json& object, const char* key, int64_t minimum, int64_t maximum,
                 int64_t& out, std::string& error) {
  if (!object.contains(key) || !object.at(key).is_number_integer()) {
    return fail(error, std::string("manifest: ") + key + " must be an integer");
  }
  try {
    const int64_t number = object.at(key).get<int64_t>();
    if (number < minimum || number > maximum) {
      return fail(error, std::string("manifest: ") + key + " is out of range");
    }
    out = number;
  } catch (const nlohmann::json::exception&) {
    return fail(error, std::string("manifest: ") + key + " must be an integer");
  }
  return true;
}

} // namespace

std::string writeKernelManifest(const KernelManifest& manifest) {
  Json document;
  document["schema_version"] = manifest.schemaVersion;
  document["name"] = manifest.name;
  document["entry_point"] = manifest.entryPoint;
  document["spirv"] = Json{{"file", manifest.spirvFile}, {"version", manifest.spirvVersion}};
  document["workgroup_size"] = manifest.workgroupSize;
  document["workgroups"] = manifest.workgroups;
  document["element_count"] = manifest.elementCount;

  std::vector<KernelBuffer> buffers = manifest.buffers;
  std::stable_sort(buffers.begin(), buffers.end(),
                   [](const KernelBuffer& left, const KernelBuffer& right) {
                     if (left.descriptorSet != right.descriptorSet) {
                       return left.descriptorSet < right.descriptorSet;
                     }
                     return left.binding < right.binding;
                   });
  Json entries = Json::array();
  for (const KernelBuffer& buffer : buffers) {
    entries.push_back(Json{{"name", buffer.name},
                           {"role", buffer.role},
                           {"binding", buffer.binding},
                           {"descriptor_set", buffer.descriptorSet},
                           {"element_count", buffer.elementCount},
                           {"size_bytes", buffer.sizeBytes}});
  }
  document["buffers"] = std::move(entries);
  return document.dump(2) + "\n";
}

bool validateKernelManifest(std::string_view json, std::string& error) {
  error.clear();
  nlohmann::json document;
  try {
    document = nlohmann::json::parse(json.begin(), json.end());
  } catch (const nlohmann::json::exception&) {
    return fail(error, "manifest: invalid JSON");
  }
  if (!document.is_object()) {
    return fail(error, "manifest: expected a JSON object");
  }

  std::string schemaVersion;
  if (!readString(document, "schema_version", schemaVersion, error)) {
    return false;
  }
  if (schemaVersion != "1.0.0") {
    return fail(error, "manifest: schema_version must be 1.0.0");
  }

  std::string name;
  std::string entryPoint;
  if (!readString(document, "name", name, error) ||
      !readString(document, "entry_point", entryPoint, error)) {
    return false;
  }

  if (!document.contains("spirv") || !document.at("spirv").is_object()) {
    return fail(error, "manifest: spirv must be an object");
  }
  const nlohmann::json& spirv = document.at("spirv");
  std::string spirvFile;
  std::string spirvVersion;
  if (!readString(spirv, "file", spirvFile, error) ||
      !readString(spirv, "version", spirvVersion, error)) {
    return false;
  }
  if (spirvFile.size() < 4 || spirvFile.compare(spirvFile.size() - 4, 4, ".spv") != 0) {
    return fail(error, "manifest: spirv.file must end with .spv");
  }
  if (spirvVersion != "1.3") {
    return fail(error, "manifest: spirv.version must be 1.3");
  }

  const auto readTriple = [&](const char* key, uint32_t minimum, uint32_t maximum,
                              std::vector<uint32_t>& out) -> bool {
    if (!document.contains(key) || !document.at(key).is_array() || document.at(key).size() != 3) {
      return fail(error, std::string("manifest: ") + key + " must be an array of three integers");
    }
    out.clear();
    for (const auto& item : document.at(key)) {
      if (!item.is_number_integer()) {
        return fail(error, std::string("manifest: ") + key + " must contain integers");
      }
      const int64_t number = item.get<int64_t>();
      if (number < minimum || number > maximum) {
        return fail(error, std::string("manifest: ") + key + " is out of range");
      }
      out.push_back(static_cast<uint32_t>(number));
    }
    return true;
  };
  std::vector<uint32_t> workgroupSize;
  std::vector<uint32_t> workgroups;
  if (!readTriple("workgroup_size", 1, 1024, workgroupSize) ||
      !readTriple("workgroups", 1, 4294967295u, workgroups)) {
    return false;
  }

  int64_t elementCount = 0;
  if (!readInteger(document, "element_count", 1, 16777216, elementCount, error)) {
    return false;
  }

  if (!document.contains("buffers") || !document.at("buffers").is_array() ||
      document.at("buffers").size() < 2) {
    return fail(error, "manifest: buffers must contain at least an input and an output");
  }
  std::vector<std::pair<int64_t, int64_t>> bindings;
  int outputCount = 0;
  for (const auto& buffer : document.at("buffers")) {
    if (!buffer.is_object()) {
      return fail(error, "manifest: each buffer must be an object");
    }
    std::string bufferName;
    std::string role;
    if (!readString(buffer, "name", bufferName, error) ||
        !readString(buffer, "role", role, error)) {
      return false;
    }
    if (role != "input" && role != "output") {
      return fail(error, "manifest: buffer role must be input or output");
    }
    int64_t binding = 0;
    int64_t descriptorSet = 0;
    int64_t bufferElements = 0;
    int64_t sizeBytes = 0;
    if (!readInteger(buffer, "binding", 0, 65535, binding, error) ||
        !readInteger(buffer, "descriptor_set", 0, 65535, descriptorSet, error) ||
        !readInteger(buffer, "element_count", 1, 16777216, bufferElements, error) ||
        !readInteger(buffer, "size_bytes", 4, 67108864, sizeBytes, error)) {
      return false;
    }
    if (sizeBytes != bufferElements * 4) {
      return fail(error, "manifest: size_bytes must equal element_count * 4");
    }
    const std::pair<int64_t, int64_t> key{descriptorSet, binding};
    if (std::find(bindings.begin(), bindings.end(), key) != bindings.end()) {
      return fail(error, "manifest: duplicate descriptor binding");
    }
    bindings.push_back(key);
    if (role == "output") {
      ++outputCount;
    }
  }
  if (outputCount != 1) {
    return fail(error, "manifest: exactly one output buffer is required");
  }
  if (workgroupSize[1] != 1 || workgroupSize[2] != 1) {
    return fail(error, "manifest: v1 kernels use a one-dimensional workgroup");
  }
  const int64_t expectedGroups = (elementCount + workgroupSize[0] - 1) / workgroupSize[0];
  if (workgroups[0] != static_cast<uint32_t>(expectedGroups) || workgroups[1] != 1 ||
      workgroups[2] != 1) {
    return fail(error, "manifest: workgroups do not cover element_count");
  }
  return true;
}

std::optional<KernelManifest> readKernelManifest(std::string_view json, std::string& error) {
  if (!validateKernelManifest(json, error)) {
    return std::nullopt;
  }
  nlohmann::json document = nlohmann::json::parse(json.begin(), json.end());

  KernelManifest manifest;
  manifest.schemaVersion = document.at("schema_version").get<std::string>();
  manifest.name = document.at("name").get<std::string>();
  manifest.entryPoint = document.at("entry_point").get<std::string>();
  manifest.spirvFile = document.at("spirv").at("file").get<std::string>();
  manifest.spirvVersion = document.at("spirv").at("version").get<std::string>();
  for (const auto& value : document.at("workgroup_size")) {
    manifest.workgroupSize.push_back(value.get<std::uint32_t>());
  }
  for (const auto& value : document.at("workgroups")) {
    manifest.workgroups.push_back(value.get<std::uint32_t>());
  }
  manifest.elementCount = document.at("element_count").get<std::uint64_t>();
  for (const auto& entry : document.at("buffers")) {
    KernelBuffer buffer;
    buffer.name = entry.at("name").get<std::string>();
    buffer.role = entry.at("role").get<std::string>();
    buffer.binding = entry.at("binding").get<std::uint32_t>();
    buffer.descriptorSet = entry.at("descriptor_set").get<std::uint32_t>();
    buffer.elementCount = entry.at("element_count").get<std::uint64_t>();
    buffer.sizeBytes = entry.at("size_bytes").get<std::uint64_t>();
    manifest.buffers.push_back(std::move(buffer));
  }
  return manifest;
}

} // namespace tgvc::support
