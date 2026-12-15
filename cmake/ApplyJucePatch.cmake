# Applies a patch to the fetched JUCE checkout once (idempotent). Usage:
#   cmake -DPATCH=<file> -P ApplyJucePatch.cmake   (working directory = JUCE source dir)
find_package(Git REQUIRED)
execute_process(COMMAND "${GIT_EXECUTABLE}" apply --check --ignore-whitespace "${PATCH}"
                RESULT_VARIABLE can_apply OUTPUT_QUIET ERROR_QUIET)
if(can_apply EQUAL 0)
    execute_process(COMMAND "${GIT_EXECUTABLE}" apply --ignore-whitespace "${PATCH}" RESULT_VARIABLE r)
    if(NOT r EQUAL 0)
        message(FATAL_ERROR "Could not apply ${PATCH}")
    endif()
    message(STATUS "Applied ${PATCH}")
else()
    execute_process(COMMAND "${GIT_EXECUTABLE}" apply --check --reverse --ignore-whitespace "${PATCH}"
                    RESULT_VARIABLE already OUTPUT_QUIET ERROR_QUIET)
    if(NOT already EQUAL 0)
        message(FATAL_ERROR "${PATCH} does not apply to this JUCE version")
    endif()
    message(STATUS "Already applied: ${PATCH}")
endif()
