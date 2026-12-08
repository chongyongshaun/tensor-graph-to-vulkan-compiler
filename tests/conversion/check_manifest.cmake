if(NOT EXISTS "${MANIFEST_FILE}")
  message(FATAL_ERROR "manifest file was not written: ${MANIFEST_FILE}")
endif()

file(READ "${MANIFEST_FILE}" manifest)

foreach(expected
    "\"schema_version\": \"1.0.0\""
    "\"name\": \"add_2x2\""
    "\"entry_point\": \"main\""
    "\"file\": \"main.spv\""
    "\"version\": \"1.3\""
    "\"role\": \"output\""
    "\"binding\": 0"
    "\"binding\": 1"
    "\"binding\": 2"
    "\"element_count\": 4")
  string(FIND "${manifest}" "${expected}" position)
  if(position EQUAL -1)
    message(FATAL_ERROR "manifest is missing ${expected}:\n${manifest}")
  endif()
endforeach()
