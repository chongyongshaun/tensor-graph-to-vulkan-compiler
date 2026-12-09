#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace tgvc::support {

/// One storage buffer a kernel binds. Buffers are flat arrays of float32; the
/// graph-level shape lives in the graph, not here.
struct KernelBuffer {
  std::string name;
  std::string role;
  std::uint32_t binding = 0;
  std::uint32_t descriptorSet = 0;
  std::uint64_t elementCount = 0;
  std::uint64_t sizeBytes = 0;

  bool operator==(const KernelBuffer&) const = default;
};

/// The runtime-facing ABI description of one compiled kernel. Plain data: no
/// compiler classes, no MLIR types.
struct KernelManifest {
  std::string schemaVersion = "1.0.0";
  std::string name;
  std::string entryPoint;
  std::string spirvFile = "main.spv";
  std::string spirvVersion = "1.3";
  std::vector<std::uint32_t> workgroupSize;
  std::vector<std::uint32_t> workgroups;
  std::uint64_t elementCount = 0;
  std::vector<KernelBuffer> buffers;

  bool operator==(const KernelManifest&) const = default;
};

/// Renders the manifest as canonical JSON: fixed field order, buffers sorted by
/// descriptor set and binding, two-space indentation, trailing newline.
std::string writeKernelManifest(const KernelManifest& manifest);

/// Checks a manifest against the v1 contract. Returns false and fills error with
/// the first problem found; never throws on malformed input.
bool validateKernelManifest(std::string_view json, std::string& error);

/// Validates and parses a manifest. Returns std::nullopt with error set when
/// the document is malformed.
std::optional<KernelManifest> readKernelManifest(std::string_view json, std::string& error);

} // namespace tgvc::support
