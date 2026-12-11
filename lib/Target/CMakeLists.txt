add_library(tgvc_target STATIC
  Profile.cpp
  DeviceProfile.cpp
)

add_library(TGVC::Target ALIAS tgvc_target)

target_include_directories(tgvc_target
  PUBLIC
    ${PROJECT_SOURCE_DIR}/include
)

target_link_libraries(tgvc_target
  PUBLIC
    nlohmann_json::nlohmann_json
)
