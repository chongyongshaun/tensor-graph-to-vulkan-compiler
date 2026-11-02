# Runtime: the execution side of the package. Separate from the compiler targets
# because a shipped package must run without any compiler code present.

add_library(tgvc_runtime STATIC
  src/Runtime.cpp
)
add_library(TGVC::Runtime ALIAS tgvc_runtime)

target_include_directories(tgvc_runtime PUBLIC
  $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
  $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)
target_sources(tgvc_runtime PUBLIC
  FILE_SET HEADERS
  BASE_DIRS ${PROJECT_SOURCE_DIR}/include
  FILES ${PROJECT_SOURCE_DIR}/include/TGVC/Runtime/Runtime.h
)
target_link_libraries(tgvc_runtime PRIVATE tgvc_warnings tgvc_sanitizers)
