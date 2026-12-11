# Command-line tools. Each tool is one executable target; they link the compiler
# libraries but nothing links them, so a broken tool cannot break the runtime.

add_subdirectory(tgvc)

if(TGVC_HAVE_VULKAN_HEADERS)
  add_subdirectory(tgvc-target-info)
endif()

if(TGVC_HAVE_MLIR)
  # tgvc-opt loads, verifies and prints TGVC IR. It exists only with MLIR, like
  # the dialect it exercises.
  add_subdirectory(tgvc-opt)
  add_subdirectory(tgvc-reference)
  if(TGVC_HAVE_VULKAN_HEADERS)
    add_subdirectory(tgvc-run)
  endif()
endif()
