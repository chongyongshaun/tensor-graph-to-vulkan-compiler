#pragma once

#include <cstdint>

namespace tgvc::runtime {

/// The graphics backend this build targets, and the API level it assumes.
///
/// This is a placeholder with a real interface: the Vulkan runtime epic (TF-E11)
/// replaces the body with a device query, but the header stays, because codegen
/// and the package manifest need a name and a minimum API version to record.
struct BackendInfo {
  const char* name;
  std::uint32_t apiMajor;
  std::uint32_t apiMinor;
};

BackendInfo backendInfo();

} // namespace tgvc::runtime
