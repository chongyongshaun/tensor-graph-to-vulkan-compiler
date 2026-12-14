if(NOT DEFINED TGVC_RUN OR NOT DEFINED NEGATIVE_DIR OR NOT DEFINED WORK_DIR)
  message(FATAL_ERROR "expect_no_artifacts.cmake requires TGVC_RUN, NEGATIVE_DIR and WORK_DIR")
endif()

file(REMOVE_RECURSE "${WORK_DIR}")
file(MAKE_DIRECTORY "${WORK_DIR}")

foreach(case unsupported_operator unsupported_dtype unsupported_rank
             dynamic_dimension unsupported_attribute malformed_graph)
  set(artifacts "${WORK_DIR}/${case}")
  set(inputs "${WORK_DIR}/${case}-inputs.json")
  file(WRITE "${inputs}" "{}")
  execute_process(
    COMMAND "${TGVC_RUN}" --graph "${NEGATIVE_DIR}/${case}.json"
            --inputs "${inputs}" --artifacts "${artifacts}"
    RESULT_VARIABLE result
    OUTPUT_VARIABLE output
    ERROR_VARIABLE error
  )
  if(result EQUAL 0)
    message(FATAL_ERROR "${case}: tgvc-run accepted a graph the frontend must reject")
  endif()
  if(EXISTS "${artifacts}")
    message(FATAL_ERROR "${case}: artifacts were written before the graph was rejected")
  endif()
endforeach()
