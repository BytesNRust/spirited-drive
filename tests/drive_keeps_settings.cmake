# usage: cmake -DTNFS=<exe> -DREPO=<repository> -DWORK=<scratch dir> -P drive_keeps_settings.cmake
# --drive saves config.dat (music, volumes, units...) only when asked with TNFS_DRIVE_SAVE (Studio's drives, which keep the file for the next one):
# on the window's close in a race (what Stop does too), with the pause menu open, and at the race's end. Without it, nothing is written.
include("${CMAKE_CURRENT_LIST_DIR}/unique_work.cmake")
set(closed "0:WAIT:mark:race_keys:90,0:WAIT:mark:trace=60:90,0:CLOSE")
set(ended "0:WAIT:mark:race_keys:90,0:WAIT:mark:trace=60:90,0:ESC,0:WAIT:mark:race_menu:60,300:UP,300:ENTER,0:WAIT:mark:yes_no:60,300:Y,0:WAIT:mark:results=circuit:120,300:ENTER,1000:ENTER,0:ELSE:ENTER:5")
set(paused "0:WAIT:mark:race_keys:90,0:WAIT:mark:trace=60:90,0:ESC,0:WAIT:mark:race_menu:60,500:SHOT:pause,0:CLOSE")   # once the menu is on screen: its own wait reads the close
foreach(case closed_saved paused_saved ended_saved closed_not_asked)
    set(save 1)
    if(case STREQUAL "closed_not_asked")
        set(save "")
    endif()
    if(case STREQUAL "ended_saved")
        set(script "${ended}")
    elseif(case STREQUAL "paused_saved")
        set(script "${paused}")
    else()
        set(script "${closed}")
    endif()
    file(REMOVE_RECURSE "${WORK}")
    file(MAKE_DIRECTORY "${WORK}/user" "${WORK}/pref")
    execute_process(COMMAND ${CMAKE_COMMAND} -E env TNFS_PREF_DIR=${WORK}/pref SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy ASAN_OPTIONS=detect_leaks=0 TNFS_BANDS=0 TNFS_VERBOSE=1
                            TNFS_INPUT_SETTLE=300 TNFS_CLOCK_RATE=8 TNFS_TRACE_PLAYER=60 TNFS_DRIVE_SAVE=${save} TNFS_SHOT_DIR=${WORK} "TNFS_INPUT_SCRIPT=${script}"
                            ${TNFS} --data ${REPO}/original --mods ${WORK} --user ${WORK}/user --drive TR1r --type 0
                    RESULT_VARIABLE rc OUTPUT_QUIET ERROR_VARIABLE err TIMEOUT 300)
    file(READ "${WORK}/user/logs/spirited-drive.log" log)
    string(FIND "${log}" "\nmark:trace=60\n" raced)
    if(raced EQUAL -1)
        message(FATAL_ERROR "${case}: the race did not run (status ${rc}): ${err}")
    endif()
    if(case STREQUAL "closed_not_asked")
        if(EXISTS "${WORK}/user/config.dat")
            message(FATAL_ERROR "${case}: config.dat was written by a --drive that did not ask for it")
        endif()
    elseif(NOT EXISTS "${WORK}/user/config.dat")
        message(FATAL_ERROR "${case}: no config.dat after the drive (status ${rc}): ${err}")
    endif()
endforeach()
file(REMOVE_RECURSE "${WORK}")
