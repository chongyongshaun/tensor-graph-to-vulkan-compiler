# The loader is opened with dlopen at run time, so this library links the
# headers and libdl but never libvulkan: building it needs no SDK and no GPU.
add_library(tgvc_vulkan STATIC
  Context.cpp
  Loader.cpp
)

add_library(TGVC::Vulkan ALIAS tgvc_vulkan)

target_include_directories(tgvc_vulkan
  PUBLIC
    ${PROJECT_SOURCE_DIR}/include
)

target_link_libraries(tgvc_vulkan
  PUBLIC
    Vulkan::Headers
  PRIVATE
    ${CMAKE_DL_LIBS}
)
