# Runtime: the execution side of the package. Separate from the compiler targets
# because a shipped package must run without any compiler code present.

set(TGVC_RUNTIME_SOURCES src/Runtime.cpp)
set(TGVC_RUNTIME_HEADERS ${PROJECT_SOURCE_DIR}/include/TGVC/Runtime/Runtime.h)

if(TGVC_HAVE_VULKAN_HEADERS)
  list(APPEND TGVC_RUNTIME_SOURCES src/Executor.cpp)
  list(APPEND TGVC_RUNTIME_HEADERS ${PROJECT_SOURCE_DIR}/include/TGVC/Runtime/Executor.h)
endif()

add_library(tgvc_runtime STATIC ${TGVC_RUNTIME_SOURCES})
add_library(TGVC::Runtime ALIAS tgvc_runtime)

target_include_directories(tgvc_runtime PUBLIC
  $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
  $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)
target_sources(tgvc_runtime PUBLIC
  FILE_SET HEADERS
  BASE_DIRS ${PROJECT_SOURCE_DIR}/include
  FILES ${TGVC_RUNTIME_HEADERS}
)
target_link_libraries(tgvc_runtime PRIVATE tgvc_warnings tgvc_sanitizers)
if(TGVC_HAVE_VULKAN_HEADERS)
  target_link_libraries(tgvc_runtime PUBLIC TGVC::Vulkan TGVC::Support)
endif()
