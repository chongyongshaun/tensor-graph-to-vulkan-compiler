# Support: small utilities shared by every other target.

add_library(tgvc_support STATIC
  Version.cpp
  KernelManifest.cpp
)
add_library(TGVC::Support ALIAS tgvc_support)

target_include_directories(tgvc_support PUBLIC
  $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
  $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)
target_sources(tgvc_support PUBLIC
  FILE_SET HEADERS
  BASE_DIRS ${PROJECT_SOURCE_DIR}/include
  FILES
    ${PROJECT_SOURCE_DIR}/include/TGVC/Support/Version.h
    ${PROJECT_SOURCE_DIR}/include/TGVC/Support/KernelManifest.h
)
target_link_libraries(tgvc_support PRIVATE tgvc_warnings tgvc_sanitizers)
target_link_libraries(tgvc_support PRIVATE nlohmann_json::nlohmann_json)
