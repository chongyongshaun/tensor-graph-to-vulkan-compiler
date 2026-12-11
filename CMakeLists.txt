# TGVC top-level build.
#
# Layout: include/TGVC holds public headers, lib/ the compiler libraries, runtime/
# the execution side that ships with a package, tools/ the command-line driver, and
# tests/ every suite CTest runs. Compiler, runtime, tool and test targets stay
# separate on purpose: a package must be executable with no compiler present.
cmake_minimum_required(VERSION 3.28)

project(TGVC
  VERSION 0.1.0
  DESCRIPTION "Tensor graph to Vulkan compiler"
  LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Editors and clang-tidy read this file; it is git-ignored and never installed.
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

include(GNUInstallDirs)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

option(TGVC_WARNINGS_AS_ERRORS "Treat warnings in TGVC code as errors" ON)
option(TGVC_ENABLE_SANITIZERS "Build with address and undefined-behaviour sanitizers" OFF)

# Warnings are opt-in per target so third-party headers stay out of the way.
add_library(tgvc_warnings INTERFACE)
target_compile_options(tgvc_warnings INTERFACE
  $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall;-Wextra;-Wpedantic;-Wshadow>
)
if(TGVC_WARNINGS_AS_ERRORS)
  target_compile_options(tgvc_warnings INTERFACE
    $<$<CXX_COMPILER_ID:GNU,Clang>:-Werror>
  )
endif()

# Sanitizers are wired but off by default; TF-009 turns them on in CI.
add_library(tgvc_sanitizers INTERFACE)
if(TGVC_ENABLE_SANITIZERS)
  target_compile_options(tgvc_sanitizers INTERFACE
    $<$<CXX_COMPILER_ID:GNU,Clang>:-fsanitize=address,undefined;-fno-omit-frame-pointer>
  )
  target_link_options(tgvc_sanitizers INTERFACE
    $<$<CXX_COMPILER_ID:GNU,Clang>:-fsanitize=address,undefined>
  )
endif()

# Pinned third-party dependencies are needed by the libraries, not only the
# tests, so they are fetched before anything links them.
include(cmake/Dependencies.cmake)

add_subdirectory(lib/Support)
add_subdirectory(lib/Target)

# The Vulkan runtime is compiled only when its headers were fetched, matching
# the MLIR and lit availability guards: a missing dependency skips work rather
# than breaking the build.
if(TGVC_HAVE_VULKAN_HEADERS)
  add_subdirectory(lib/Vulkan)
endif()

include(cmake/MLIR.cmake)
if(TGVC_HAVE_MLIR)
  add_subdirectory(lib/Dialect)
  add_subdirectory(lib/Frontend)
  add_subdirectory(lib/Conversion)
  add_subdirectory(lib/Reference)
endif()

add_subdirectory(runtime)
add_subdirectory(tools)

include(CTest) # defines BUILD_TESTING and enables `ctest`
if(BUILD_TESTING)
  add_subdirectory(tests)
endif()

# Installing to a staging prefix is part of the build contract: `cmake --install
# build --prefix /tmp/stage` has to produce a runnable tgvc plus the public headers.
install(TARGETS tgvc
  RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
if(TGVC_HAVE_VULKAN_HEADERS)
  install(TARGETS tgvc-target-info
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
  )
endif()
if(TGVC_HAVE_MLIR)
  install(TARGETS tgvc-opt tgvc-reference
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
  )
  if(TGVC_HAVE_VULKAN_HEADERS)
    install(TARGETS tgvc-run
      RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    )
  endif()
endif()
install(TARGETS tgvc_support tgvc_target tgvc_runtime
  ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
  FILE_SET HEADERS DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)
if(TGVC_HAVE_VULKAN_HEADERS)
  install(TARGETS tgvc_vulkan
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
  )
endif()
