# usage: cmake -DTNFS=<exe> -DWORK=<scratch dir> -P exe_problem_box.cmake
# Issue #7: a --data folder whose NFS_WIN.EXE is not the PC SE's stops the game; the player must see why (a message box), not only a window that vanishes.
# TNFS_FIRST_RUN_BOX=quit (development builds) stands in for the box: the log says it was shown; "none" is a box that cannot be shown; a headless run shows nothing.
include("${CMAKE_CURRENT_LIST_DIR}/unique_work.cmake")
file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}/data" "${WORK}/user" "${WORK}/pref")
file(WRITE "${WORK}/data/NFS_WIN.EXE" "not the PC Special Edition's exe")

function(run name env)
    execute_process(COMMAND ${CMAKE_COMMAND} -E env TNFS_PREF_DIR=${WORK}/pref SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy TNFS_NO_SEND=1 ${env}
                            ${TNFS} --user ${WORK}/user --data ${WORK}/data
                    RESULT_VARIABLE result OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 60)
    set(text "")
    if(EXISTS "${WORK}/user/logs/spirited-drive.log")
        file(READ "${WORK}/user/logs/spirited-drive.log" text)
        file(REMOVE "${WORK}/user/logs/spirited-drive.log")
    endif()
    set(log "${text}" PARENT_SCOPE)
    set(rc "${result}" PARENT_SCOPE)
endfunction()

run(shown "TNFS_FIRST_RUN_BOX=quit")
if(rc EQUAL 0)
    message(FATAL_ERROR "a different NFS_WIN.EXE ended well")
endif()
if(NOT log MATCHES "not the PC Special Edition build")
    message(FATAL_ERROR "the log does not say why:\n${log}")
endif()
if(NOT log MATCHES "first run: start box seen \\(The game's files\\)")
    message(FATAL_ERROR "the player was shown nothing:\n${log}")
endif()
string(FIND "${log}" "not the PC Special Edition build" said)
string(FIND "${log}" "start box seen (The game's files)" boxed)
string(FIND "${log}" "exit: after a fatal error" ended)
if(boxed LESS said OR ended LESS boxed)
    message(FATAL_ERROR "order: the reason, the box, then the exit:\n${log}")
endif()

run(nobox "TNFS_FIRST_RUN_BOX=none")
if(rc EQUAL 0 OR NOT log MATCHES "first run: no message box \\(The game's files\\)")
    message(FATAL_ERROR "a box that cannot be shown is told in the log:\n${log}")
endif()

run(headless "")
if(rc EQUAL 0 OR log MATCHES "message box")
    message(FATAL_ERROR "a headless run shows no box:\n${log}")
endif()
