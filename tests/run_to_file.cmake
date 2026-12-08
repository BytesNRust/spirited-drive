# usage: cmake -DOUT=<file> -P run_to_file.cmake -- COMMAND [ARGS...]
# Runs COMMAND with its stdout in OUT (its stderr stays this script's), and exits 0 only when COMMAND exited 0. For tests that run several games
# side by side in one execute_process: its commands are a pipe, so a game writing to a stdout whose reader has gone gets an exit code that is not
# its own (rain_lamps_masked.cmake).
set(command "")
set(seen FALSE)
math(EXPR last "${CMAKE_ARGC} - 1")
foreach(i RANGE ${last})
    if(seen)
        list(APPEND command "${CMAKE_ARGV${i}}")
    elseif(CMAKE_ARGV${i} STREQUAL "--")
        set(seen TRUE)
    endif()
endforeach()
if(NOT OUT OR NOT command)
    message(FATAL_ERROR "usage: cmake -DOUT=<file> -P run_to_file.cmake -- COMMAND [ARGS...]")
endif()
execute_process(COMMAND ${command} OUTPUT_FILE "${OUT}" RESULT_VARIABLE rc)
if(NOT rc STREQUAL "0")
    message(FATAL_ERROR "${command}: exit ${rc}")
endif()
