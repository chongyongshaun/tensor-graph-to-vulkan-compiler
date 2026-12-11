add_executable(tgvc-target-info main.cpp)

target_link_libraries(tgvc-target-info
  PRIVATE
    tgvc_warnings
    tgvc_sanitizers
    TGVC::Vulkan
    TGVC::Target
)
