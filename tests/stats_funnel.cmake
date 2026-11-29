# usage: cmake -DTNFS=<exe> -DREPO=<repository> -DWORK=<scratch dir> -DPART=wizard|data -P stats_funnel.cmake
# The funnel of the anonymous counters (game/sys/port_stats.h), on a development build counting as 0.9.0 that only logs what it would send (TNFS_STATS_DRYRUN).
# wizard (no game data): first_start goes once the wizard's start box has been seen, whatever is answered, and never before it or with the switch Off.
#   TNFS_FIRST_RUN_BOX (development builds) stands in for the message box alone: quit = shown and Quit pressed, none = it could not be shown.
# data (the repository's original/): data_ready each time the data is the player's own copy (<user>/gamedata), not with --data nor with original/.
include("${CMAKE_CURRENT_LIST_DIR}/unique_work.cmake")
file(REMOVE_RECURSE "${WORK}")

# one run in a user folder of its own; `rc` and `log` are left for the checks. ENV is a list of NAME=VALUE, ARGS what follows --user
function(run name cwd env args)
    set(dir "${WORK}/${name}")
    file(MAKE_DIRECTORY "${dir}/user" "${dir}/pref")
    execute_process(COMMAND ${CMAKE_COMMAND} -E env TNFS_PREF_DIR=${dir}/pref TNFS_STATS_DRYRUN=0.9.0 SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy ${env}
                            ${TNFS} --user ${dir}/user ${args}
                    WORKING_DIRECTORY "${cwd}" RESULT_VARIABLE result OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 60)
    set(text "")
    if(EXISTS "${dir}/user/spirited-drive.log")
        file(READ "${dir}/user/spirited-drive.log" text)
    endif()
    set(log "${text}" PARENT_SCOPE)
    set(rc "${result}" PARENT_SCOPE)
endfunction()

function(expect_sent name event)
    if(NOT log MATCHES "dry run, would send ${event} v=0.9.0")
        message(FATAL_ERROR "${name}: ${event} was not sent (rc=${rc}):\n${log}")
    endif()
endfunction()

function(expect_not_sent name event)
    if(log MATCHES "would send ${event}")
        message(FATAL_ERROR "${name}: ${event} was sent:\n${log}")
    endif()
endfunction()

if(PART STREQUAL "wizard")
    # the start box seen, then Quit: the one start of a player who gave up at the wizard
    file(MAKE_DIRECTORY "${WORK}/empty")
    run(seen "${WORK}/empty" "TNFS_FIRST_RUN_BOX=quit" "")
    expect_sent(seen first_start)
    expect_not_sent(seen data_ready)
    string(FIND "${log}" "first run: start box seen" box)
    string(FIND "${log}" "would send first_start" sent)
    if(box EQUAL -1 OR sent LESS box)
        message(FATAL_ERROR "seen: first_start was sent before the start box was seen:\n${log}")
    endif()
    if(rc EQUAL 0)
        message(FATAL_ERROR "seen: a run with no game data ended well")
    endif()
    # a box that cannot be shown: the option was never seen
    run(nobox "${WORK}/empty" "TNFS_FIRST_RUN_BOX=none" "")
    expect_not_sent(nobox first_start)
    # no display, so no box either
    run(unseen "${WORK}/empty" "" "")
    expect_not_sent(unseen first_start)
    if(EXISTS "${WORK}/unseen/user/stats.cfg")
        message(FATAL_ERROR "unseen: stats.cfg was written though nothing was shown")
    endif()
    # the switch Off (a reinstall that kept its settings)
    file(MAKE_DIRECTORY "${WORK}/off/user")
    file(WRITE "${WORK}/off/user/stock.cfg" "update_check=0\n")
    file(WRITE "${WORK}/off/user/restored.cfg" "update_check=0\n")
    run(off "${WORK}/empty" "TNFS_FIRST_RUN_BOX=quit" "")
    expect_not_sent(off first_start)
    # Off in the old files of an earlier version: they are moved before the switch is read
    file(MAKE_DIRECTORY "${WORK}/old/user")
    file(WRITE "${WORK}/old/user/port.cfg" "format=16:9\n")
    file(WRITE "${WORK}/old/user/extras.cfg" "update_check=0\n")
    run(old "${WORK}/empty" "TNFS_FIRST_RUN_BOX=quit" "")
    expect_not_sent(old first_start)
elseif(PART STREQUAL "data")
    # the menus end by themselves: the script waits one second for a line that never comes (exit 3)
    set(quit "TNFS_INPUT_SETTLE=1" "TNFS_INPUT_SCRIPT=1:WAIT:no-such-line:1")
    # the player's own copy, made by an earlier run
    file(MAKE_DIRECTORY "${WORK}/copy/user")
    file(CREATE_LINK "${REPO}/original" "${WORK}/copy/user/gamedata" SYMBOLIC)
    run(copy "${REPO}" "${quit}" "")
    expect_sent(copy first_start)
    expect_sent(copy data_ready)
    string(FIND "${log}" "would send first_start" first)
    string(FIND "${log}" "would send data_ready" second)
    if(second LESS first)
        message(FATAL_ERROR "copy: data_ready was sent before first_start:\n${log}")
    endif()
    # a development build's original/ is no copy of the player's
    run(dev "${REPO}" "${quit}" "")
    expect_sent(dev first_start)
    expect_not_sent(dev data_ready)
    # --data names a folder: not counted, even with a copy there
    file(MAKE_DIRECTORY "${WORK}/named/user")
    file(CREATE_LINK "${REPO}/original" "${WORK}/named/user/gamedata" SYMBOLIC)
    run(named "${REPO}" "${quit}" "--data;${REPO}/original")
    expect_sent(named first_start)
    expect_not_sent(named data_ready)
    # a mode that is not the game (here one headless frame of a race) counts nothing
    file(MAKE_DIRECTORY "${WORK}/frame/user")
    file(CREATE_LINK "${REPO}/original" "${WORK}/frame/user/gamedata" SYMBOLIC)
    run(frame "${REPO}" "" "--drive;AL1;--entry;20;--screenshot;${WORK}/frame/frame.ppm")
    if(NOT EXISTS "${WORK}/frame/frame.ppm")
        message(FATAL_ERROR "frame: no frame (rc=${rc}):\n${log}")
    endif()
    expect_not_sent(frame first_start)
    expect_not_sent(frame data_ready)
else()
    message(FATAL_ERROR "PART is wizard or data, not '${PART}'")
endif()
# the links first: REMOVE_RECURSE of WORK must never walk into the repository's data
file(REMOVE "${WORK}/copy/user/gamedata" "${WORK}/named/user/gamedata" "${WORK}/frame/user/gamedata")
file(REMOVE_RECURSE "${WORK}")
