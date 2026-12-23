# usage: cmake -DTNFS=<exe> -DREPO=<repository> -DWORK=<scratch dir> [-DLAPS_FILE=1] -P tournament_cup_race.cmake
# A race of a tournament of our own from the menus, in Restomod: Control Central's race type on to Tournament, the tournament card's
# arrow from Class B (the starting track's) and C on to Circuit Masters, its first race (Rusty Springs, one lap by TNFS_LAPS, the autopilot driving), its
# results screens and Control Central again. The cup's progress file holds the race, and no other tournament's has been made. With
# LAPS_FILE the cup raced is a player's own file with laps=13, after Midnight Cup: the player's lap setting is as it was afterwards.
include("${CMAKE_CURRENT_LIST_DIR}/unique_work.cmake")
set(cup circuit-masters)
set(arrow ",300:CLICK:615:156,300:CLICK:615:156")
if(LAPS_FILE)
    set(cup long-cup)
    string(APPEND arrow ",300:CLICK:615:156,300:CLICK:615:156,300:CLICK:615:156")
endif()
set(script "0:ELSE:LEFT:1,0:WAIT:mark:movie=:60,300:ESC,0:WAIT:mark:screen=title:60,0:ELSE:LEFT:1,0:WAIT:mark:screen=game_mode:60")
string(APPEND script ",300:CLICK:310:215,0:WAIT:mark:screen=name_box:60,300:TEXT:R,300:ENTER,0:WAIT:mark:screen=central:60")
# head to head, single race, tournament; then the card's arrow two on
string(APPEND script ",300:CLICK:317:352,300:CLICK:317:352${arrow},0:WAIT:mark:cup=${cup}:60,1000:SHOT:card")
# RACE, then the results screens back to Control Central
string(APPEND script ",300:CLICK:56:453,0:WAIT:mark:race_over:300,0:ELSE:ESC:3,0:WAIT:mark:results=circuit:300,300:ENTER,0:ELSE:ENTER:5")
string(APPEND script ",0:WAIT:mark:results=best_totals:60,300:ENTER,0:ELSE:ENTER:5,0:WAIT:mark:results=standings:60,1000:SHOT:standings,300:ENTER,0:ELSE:ENTER:5")
string(APPEND script ",0:WAIT:mark:screen=after_race:60,300:ENTER,0:ELSE:ENTER:5")
string(APPEND script ",0:WAIT:mark:cup_scored=${cup}:60,1000:SHOT:after,0:WAIT:mark:walk_end:1")
file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}/user" "${WORK}/pref" "${WORK}/mods")
file(WRITE "${WORK}/user/port.cfg" "profile=restomod\n")
if(LAPS_FILE)
    file(WRITE "${WORK}/user/tournaments/long-cup.ini" "name=Long Cup\nrace=rusty laps=13\n")
endif()
execute_process(COMMAND ${CMAKE_COMMAND} -E env TNFS_PREF_DIR=${WORK}/pref SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy ASAN_OPTIONS=detect_leaks=0
                        TNFS_INPUT_SETTLE=500 TNFS_AUTOPILOT=1 TNFS_LAPS=1 TNFS_CLOCK_RATE=8 TNFS_VERBOSE=1 TNFS_SHOT_DIR=${WORK} "TNFS_INPUT_SCRIPT=${script}"
                        ${TNFS} --data ${REPO}/original --mods ${WORK}/mods --user ${WORK}/user
                WORKING_DIRECTORY "${REPO}" RESULT_VARIABLE rc OUTPUT_QUIET ERROR_VARIABLE err TIMEOUT 400)
if(err MATCHES "AddressSanitizer|runtime error")
    message(FATAL_ERROR "sanitizer error: ${err}")
endif()
file(READ "${WORK}/user/logs/spirited-drive.log" log)
string(FIND "${err}" "WAIT mark:walk_end timed out" reached)
if(NOT rc EQUAL 3 OR reached EQUAL -1)
    string(REGEX MATCHALL "(mark:screen|mark:cup|input script)[^\n]*" seen "${log}")
    message(FATAL_ERROR "the walk did not come to its end (status ${rc}): ${err}\n${seen}")
endif()
file(GLOB_RECURSE progress "${WORK}/*.ini")
list(FILTER progress INCLUDE REGEX "tournaments/progress/")
string(REGEX MATCH "mark:cup_laps before=([0-9]+)" _ "${log}")
set(before "${CMAKE_MATCH_1}")
string(REGEX MATCH "mark:cup_laps after=([0-9]+)" _ "${log}")
if(before STREQUAL "" OR NOT before STREQUAL "${CMAKE_MATCH_1}")
    message(FATAL_ERROR "the player's lap setting was ${before} before the cup race and ${CMAKE_MATCH_1} after it")
endif()
if(NOT progress MATCHES "/${cup}\\.ini$")
    message(FATAL_ERROR "${cup}'s progress should be the only one written: '${progress}'")
endif()
file(REMOVE_RECURSE "${WORK}")
