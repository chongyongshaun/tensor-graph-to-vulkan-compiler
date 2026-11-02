# The tgvc driver: argument handling and, later, the four verbs from
# docs/ARCHITECTURE.md section 11.

add_executable(tgvc
  main.cpp
)
target_link_libraries(tgvc PRIVATE
  TGVC::Support
  tgvc_warnings
  tgvc_sanitizers
)
