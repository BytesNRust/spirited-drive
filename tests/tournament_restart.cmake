# usage: cmake -DTNFS=<exe> -DREPO=<repository> -DWORK=<scratch dir> [-DFINISHED=1] -P tournament_restart.cmake
# Circuit Masters with a progress file, in Restomod's Control Central: its first two races run (or, FINISHED, all of them), its best place 2nd. The card
# says so; RACE asks. Left alone (Escape) no race is run and the file is as it was; answered to start again, the file has no race
# run and its best place still, and the next RACE runs the first race and asks nothing.
include("${CMAKE_CURRENT_LIST_DIR}/unique_work.cmake")
set(done "rusty,autumn")
set(says "circuit-masters Best: 2nd|Race 3 of 5")
set(again "RIGHT")   # Continue is lit first
if(FINISHED)
    set(done "rusty,autumn,burnt,vertigo,transtropolis")
    set(says "circuit-masters Best: 2nd|")
    set(again "LEFT")   # No is
endif()
set(script "0:ELSE:LEFT:1,0:WAIT:mark:movie=:60,300:ESC,0:WAIT:mark:screen=title:60,0:ELSE:LEFT:1,0:WAIT:mark:screen=game_mode:60")
string(APPEND script ",300:CLICK:310:215,0:WAIT:mark:screen=name_box:60,300:TEXT:R,300:ENTER,0:WAIT:mark:screen=central:60")
string(APPEND script ",300:CLICK:317:352,300:CLICK:317:352,300:CLICK:615:156,300:CLICK:615:156,0:WAIT:mark:cup=circuit-masters:60,1000:SHOT:card")
string(APPEND script ",300:CLICK:56:453,0:WAIT:mark:yes_no:60,500:SHOT:question,300:ESC,1000:SHOT:left_alone")
string(APPEND script ",300:CLICK:56:453,0:WAIT:mark:yes_no:60,500:${again},500:ENTER,1000:SHOT:again")
string(APPEND script ",300:CLICK:56:453,0:WAIT:mark:cup_round=:60,0:WAIT:mark:walk_end:1")
file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}/user/tournaments/progress" "${WORK}/pref" "${WORK}/mods")
file(WRITE "${WORK}/user/port.cfg" "profile=restomod\nweather=rain\n")   # the player's own weather: the card of a tournament's race says the race's
set(saved "${WORK}/user/tournaments/progress/circuit-masters.ini")
file(WRITE "${saved}" "done=${done}\npoints=9,20,15,12,8,6,4,2\ncar=nsx\nbest=2\n")
execute_process(COMMAND ${CMAKE_COMMAND} -E env TNFS_PREF_DIR=${WORK}/pref SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy ASAN_OPTIONS=detect_leaks=0
                        TNFS_INPUT_SETTLE=500 TNFS_AUTOPILOT=1 TNFS_LAPS=1 TNFS_VERBOSE=1 TNFS_SHOT_DIR=${WORK} "TNFS_INPUT_SCRIPT=${script}"
                        ${TNFS} --data ${REPO}/original --mods ${WORK}/mods --user ${WORK}/user
                WORKING_DIRECTORY "${REPO}" RESULT_VARIABLE rc OUTPUT_QUIET ERROR_VARIABLE err TIMEOUT 300)
if(err MATCHES "AddressSanitizer|runtime error")
    message(FATAL_ERROR "sanitizer error: ${err}")
endif()
file(READ "${WORK}/user/logs/spirited-drive.log" log)
string(REGEX MATCHALL "mark:(cup|yes_no|screen)[^\n]*" seen "${log}")
string(FIND "${err}" "WAIT mark:walk_end timed out" reached)
if(NOT rc EQUAL 3 OR reached EQUAL -1)
    message(FATAL_ERROR "the walk did not come to its end (status ${rc}): ${err}\n${seen}")
endif()
string(FIND "${log}" "mark:cup_card=${says}\n" card)
string(FIND "${log}" "mark:cup_card=circuit-masters Best: 2nd|\n" card_again REVERSE)
if(card EQUAL -1 OR card_again EQUAL -1)
    message(FATAL_ERROR "the card should say '${says}', then its best place alone: ${seen}")
endif()
# the card under the tournament is its race's: burnt, mirrored, in clear weather
string(FIND "${log}" "mark:cup=circuit-masters" at_cup)
string(SUBSTRING "${log}" ${at_cup} -1 under_cup)
string(REGEX MATCHALL "mark:card=[^\n]*" cards "${under_cup}")
if(NOT FINISHED AND (cards STREQUAL "" OR cards MATCHES "RAIN"))
    message(FATAL_ERROR "the tournament's card should say its race's conditions, not the player's rain: ${cards}")
endif()
string(REGEX MATCHALL "mark:yes_no\n" questions "${log}")
list(LENGTH questions asked)
if(NOT asked EQUAL 2 OR NOT log MATCHES "mark:cup_round=circuit-masters rusty ")
    message(FATAL_ERROR "two questions, then the first race, not ${asked}: ${seen}")
endif()
file(READ "${saved}" now)
if(NOT now MATCHES "best=2" OR now MATCHES "done=[a-z]")
    message(FATAL_ERROR "started again, no race is run and the best place stays: ${now}")
endif()
file(REMOVE_RECURSE "${WORK}")
