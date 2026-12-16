# usage: cmake -DTNFS=<exe> -DREPO=<repository> -DWORK=<scratch dir> -DPART=wizard|data -P stats_funnel.cmake
# The funnel of the anonymous counters (game/sys/port_stats.h), on a development build counting as 0.9.0 that only logs what it would send (TNFS_STATS_DRYRUN).
# wizard (no game data): first_start goes once the wizard's start box has been seen, whatever is answered, and never before it or with the switch Off.
#   TNFS_FIRST_RUN_BOX (development builds) stands in for the message box alone: quit = shown and Quit pressed, none = it could not be shown,
#   pick-none = "choose the CD" pressed and the chooser then cancelled. A wizard the player gives up ends with 0; one that could not run does not.
# The usage statistics' question (game/sys/port_usage.h) comes once the game is installed, on a new install alone; only a Yes keeps anything.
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
    if(EXISTS "${dir}/user/logs/spirited-drive.log")
        file(READ "${dir}/user/logs/spirited-drive.log" text)
    endif()
    set(log "${text}" PARENT_SCOPE)
    set(rc "${result}" PARENT_SCOPE)
endfunction()

# the player's own choice to leave: exit 0 (a launcher takes anything else for a crash) and the log says so, with no FATAL line
function(expect_cancelled name)
    if(NOT rc EQUAL 0 OR NOT log MATCHES "first run: setup cancelled" OR log MATCHES "no game data: run it once")
        message(FATAL_ERROR "${name}: a cancelled setup ended with ${rc}:\n${log}")
    endif()
endfunction()

# a wizard that could not run is a failure
function(expect_failed name)
    if(rc EQUAL 0 OR log MATCHES "setup cancelled")
        message(FATAL_ERROR "${name}: a setup that could not run ended with ${rc}:\n${log}")
    endif()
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
    expect_sent(seen wizard_left)   # the start box closed with Quit: the player who gave up there
    string(FIND "${log}" "first run: start box seen" box)
    string(FIND "${log}" "would send first_start" sent)
    if(box EQUAL -1 OR sent LESS box)
        message(FATAL_ERROR "seen: first_start was sent before the start box was seen:\n${log}")
    endif()
    expect_cancelled(seen)
    # a wizard given up is never asked about usage data, and keeps nothing
    expect_not_sent(seen usage_no)
    expect_not_sent(seen usage_yes)
    file(GLOB kept "${WORK}/seen/user/usage*" "${WORK}/seen/user/running.cfg")
    if(log MATCHES "usage box seen" OR kept)
        message(FATAL_ERROR "seen: asked or kept before the game was installed: ${kept}\n${log}")
    endif()
    # the game installed (the stand-in copies nothing, so the run then ends with no data), Yes: the question comes after the start box, the wizard's
    # event waits in the queue
    run(yes "${WORK}/empty" "TNFS_FIRST_RUN_BOX=done-yes" "")
    expect_sent(yes usage_yes)
    expect_not_sent(yes usage_no)
    expect_not_sent(yes wizard_left)   # went on past the start box
    string(FIND "${log}" "first run: start box seen" box)
    string(FIND "${log}" "first run: usage box seen" asked)
    if(box EQUAL -1 OR asked LESS box)
        message(FATAL_ERROR "yes: the usage question did not come after the start box:\n${log}")
    endif()
    file(READ "${WORK}/yes/user/usage.cfg" consent)
    file(READ "${WORK}/yes/user/usage_queue.cfg" queue)
    if(NOT consent MATCHES "share=1" OR NOT queue MATCHES "\"type\":\"wizard\".*\"result\":\"done\"" OR log MATCHES "usage: dry run")
        message(FATAL_ERROR "yes: ${consent}\n${queue}\n${log}")
    endif()
    # No: counted, nothing kept
    run(no "${WORK}/empty" "TNFS_FIRST_RUN_BOX=done-no" "")
    expect_sent(no usage_no)
    file(GLOB kept "${WORK}/no/user/usage*" "${WORK}/no/user/running.cfg")
    if(kept)
        message(FATAL_ERROR "no: No, and yet ${kept}")
    endif()
    # an existing install is neither asked nor sends
    file(MAKE_DIRECTORY "${WORK}/existing/user")
    file(WRITE "${WORK}/existing/user/stock.cfg" "update_check=1\n")
    run(existing "${WORK}/empty" "TNFS_FIRST_RUN_BOX=done-yes" "")
    expect_sent(existing first_start)
    expect_not_sent(existing usage_yes)
    expect_not_sent(existing usage_no)
    expect_not_sent(existing wizard_left)
    if(log MATCHES "usage box seen" OR EXISTS "${WORK}/existing/user/usage.cfg")
        message(FATAL_ERROR "existing: asked, or consent written:\n${log}")
    endif()
    # a box that cannot be shown: the option was never seen
    run(nobox "${WORK}/empty" "TNFS_FIRST_RUN_BOX=none" "")
    expect_not_sent(nobox first_start)
    expect_not_sent(nobox usage_no)
    expect_not_sent(nobox wizard_left)
    expect_failed(nobox)
    # the chooser cancelled: the same choice as Quit
    run(pick "${WORK}/empty" "TNFS_FIRST_RUN_BOX=pick-none" "")
    expect_cancelled(pick)
    expect_sent(pick wizard_left)
    # no display, so no box either
    run(unseen "${WORK}/empty" "" "")
    expect_not_sent(unseen first_start)
    expect_failed(unseen)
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
    expect_not_sent(copy start)   # a plain start asks the update question instead
    # --managed-updates: the start is counted with no question, behind the same switch
    run(managed "${REPO}" "${quit}" "--managed-updates")
    expect_sent(managed start)
    file(MAKE_DIRECTORY "${WORK}/managed_off/user")
    file(WRITE "${WORK}/managed_off/user/port.cfg" "format=16:9\n")
    file(WRITE "${WORK}/managed_off/user/extras.cfg" "update_check=0\n")
    run(managed_off "${REPO}" "${quit}" "--managed-updates")
    expect_not_sent(managed_off start)
    # with consent: the session's start goes at the menus, its end (and no crash) at the quit
    file(MAKE_DIRECTORY "${WORK}/shares/user")
    file(WRITE "${WORK}/shares/user/usage.cfg" "share=1\n")
    file(WRITE "${WORK}/shares/user/stock.cfg" "units=kmh\n")
    run(shares "${REPO}" "${quit}" "")
    if(NOT log MATCHES "usage: dry run, would send [^\n]*\"type\":\"session_start\"[^\n]*\"data\":\"original\"" OR
       NOT log MATCHES "usage: dry run, would send [^\n]*\"type\":\"session_end\"" OR log MATCHES "\"type\":\"crash\"" OR EXISTS "${WORK}/shares/user/running.cfg")
        message(FATAL_ERROR "shares: (rc=${rc}):\n${log}")
    endif()
    # the settings' names alone, once, at the end
    if(NOT log MATCHES "\"type\":\"settings\"[^\n]*\"units\"" OR log MATCHES "kmh\"")
        message(FATAL_ERROR "shares: the settings:\n${log}")
    endif()
    # no consent, no usage data: the copy run above
    file(READ "${WORK}/copy/user/logs/spirited-drive.log" copied)
    if(copied MATCHES "usage: dry run" OR EXISTS "${WORK}/copy/user/usage.cfg")
        message(FATAL_ERROR "copy: usage data without consent:\n${copied}")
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
