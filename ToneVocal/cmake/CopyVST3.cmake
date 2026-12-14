# Non-fatal copy of the built VST3 bundle. Invoked with -DSRC=... -DDST=...
if(NOT EXISTS "${SRC}")
    message(WARNING "ToneVocal: built bundle not found at ${SRC}")
    return()
endif()

execute_process(
    COMMAND ${CMAKE_COMMAND} -E remove_directory "${DST}"
    RESULT_VARIABLE _rm_result)
execute_process(
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${SRC}" "${DST}"
    RESULT_VARIABLE _cp_result
    ERROR_QUIET)

if(_cp_result EQUAL 0)
    message(STATUS "ToneVocal: installed to ${DST}")
else()
    message(WARNING "ToneVocal: could not copy to ${DST} (run the build from an Administrator prompt, or copy manually from ${SRC})")
endif()
