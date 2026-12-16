# usage: cmake -DTNFS=<exe> -DREPO=<repository> -DWORK=<scratch dir> -P audio_slider_stall.cmake
# The audio screen's music goes on while the focus stays on a slider: its stream is fed there too. The walk goes to Options, Audio, down to the Race music
# slider, waits there 35 s (longer than the stream holds queued) and leaves the screen: the stream never ran out meanwhile (it would repeat its last block, which the player hears as the music stalling).
include("${CMAKE_CURRENT_LIST_DIR}/unique_work.cmake")
# the boot screen and the title cut by an ELSE press, as menu_music_kept.cmake does; Options by its button, Audio by its row
set(step 60)
set(script "0:ELSE:LEFT:1,0:WAIT:mark:screen=eatitle.qfs:150,0:ELSE:SPACE:1,0:WAIT:mark:screen=title:150,0:ELSE:LEFT:1,0:WAIT:mark:screen=game_mode:60,300:CLICK:310:215,0:WAIT:mark:screen=name_box:${step}")
set(script "${script},500:TEXT:R,500:ENTER,0:WAIT:mark:screen=central:${step},500:CLICK:215:450,0:WAIT:mark:screen=options:${step},500:CLICK:215:220,0:WAIT:mark:screen=audio:${step}")
set(script "${script},500:DOWN,35000:ESC,5000:ELSE:LEFT:1,0:WAIT:mark:never:3")
file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}/user" "${WORK}/pref" "${WORK}/mods")
file(WRITE "${WORK}/user/port.cfg" "profile=restomod\n")
file(WRITE "${WORK}/user/restomod.cfg" "no_movies=1\n")
execute_process(COMMAND ${CMAKE_COMMAND} -E env TNFS_PREF_DIR=${WORK}/pref SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy ASAN_OPTIONS=detect_leaks=0
                        TNFS_INPUT_SETTLE=1500 TNFS_NO_SEND=1 "TNFS_INPUT_SCRIPT=${script}"
                        ${TNFS} --data ${REPO}/original --mods ${WORK}/mods --user ${WORK}/user
                WORKING_DIRECTORY "${REPO}" RESULT_VARIABLE rc OUTPUT_QUIET ERROR_VARIABLE err TIMEOUT 280)
if(err MATCHES "AddressSanitizer|runtime error")
    message(FATAL_ERROR "sanitizer error: ${err}")
endif()
string(FIND "${err}" "WAIT mark:never timed out" reached)
if(NOT rc EQUAL 3 OR reached EQUAL -1)
    message(FATAL_ERROR "the walk did not reach the audio screen and finish there (status ${rc}): ${err}")
endif()
file(READ "${WORK}/user/logs/spirited-drive.log" log)
string(FIND "${log}" "mark:screen=audio" at)
string(SUBSTRING "${log}" ${at} -1 log)
if(log MATCHES "mark:music starved")
    message(FATAL_ERROR "the music's stream ran out while the focus was on the Race music slider")
endif()
file(REMOVE_RECURSE "${WORK}")
