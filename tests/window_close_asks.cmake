# usage: cmake -DTNFS=<exe> -DREPO=<repository> -DWORK=<scratch dir> -P window_close_asks.cmake
# The window's close button (or Cmd-Q) asks the game's own Exit question, "Exit to system ?", on the screen the player is on, before it ends anything.
#  1. Game Mode, close, No: the game goes on on Game Mode (the walk's last wait for a mark that never comes is what ends it).
#  2. the same, close twice (the second while the box is open): one question only.
#  3. Game Mode, close, Yes: the process ends by the normal exit path: "exit: clean" in the log, and the usage mark of a running game
#     (running.cfg) is gone with the session end queued, so the next start does not tell the session as a crash.
include("${CMAKE_CURRENT_LIST_DIR}/unique_work.cmake")
set(step 60)
# to Game Mode (see menu_music_kept.cmake for why each key is an ELSE)
set(to_game_mode "0:ELSE:LEFT:1,0:WAIT:mark:screen=eatitle.qfs:150,0:ELSE:SPACE:1,0:WAIT:mark:screen=title:150,0:ELSE:LEFT:1,0:WAIT:mark:screen=game_mode:60")

function(walk name script)   # sets walk_rc, walk_err, walk_log
    file(REMOVE_RECURSE "${WORK}/${name}")
    file(MAKE_DIRECTORY "${WORK}/${name}/user" "${WORK}/${name}/pref" "${WORK}/${name}/mods")
    file(WRITE "${WORK}/${name}/user/port.cfg" "profile=restomod\n")
    file(WRITE "${WORK}/${name}/user/restomod.cfg" "no_movies=1\n")
    file(WRITE "${WORK}/${name}/user/usage.cfg" "share=1\n")   # usage data on: the running mark is kept (nothing is sent: a dry run)
    execute_process(COMMAND ${CMAKE_COMMAND} -E env TNFS_PREF_DIR=${WORK}/${name}/pref SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy ASAN_OPTIONS=detect_leaks=0
                            TNFS_INPUT_SETTLE=1500 TNFS_NO_SEND=1 TNFS_STATS_DRYRUN=9.9.9 "TNFS_INPUT_SCRIPT=${script}"
                            ${TNFS} --data ${REPO}/original --mods ${WORK}/${name}/mods --user ${WORK}/${name}/user
                    WORKING_DIRECTORY "${REPO}" RESULT_VARIABLE rc OUTPUT_QUIET ERROR_VARIABLE err TIMEOUT 280)
    if(err MATCHES "AddressSanitizer|runtime error")
        message(FATAL_ERROR "${name}: sanitizer error: ${err}")
    endif()
    file(READ "${WORK}/${name}/user/logs/spirited-drive.log" log)
    set(walk_rc "${rc}" PARENT_SCOPE)
    set(walk_err "${err}" PARENT_SCOPE)
    set(walk_log "${log}" PARENT_SCOPE)
    set(walk_name "${name}" PARENT_SCOPE)
endfunction()

# a red walk's note for CI's public log (tools/ci_gate_notes.sh): which walk, its status, the WAIT that timed out and its last marks
function(red what)
    string(REGEX MATCH "step [0-9]+: WAIT [^\n]* timed out after [0-9]+ s" waited "${walk_err}")
    string(REGEX MATCHALL "\nmark:[^\n]*" marks "${walk_log}")
    list(LENGTH marks n)
    set(last "")
    if(n GREATER 0)
        math(EXPR from "${n} - 4")
        if(from LESS 0)
            set(from 0)
        endif()
        list(SUBLIST marks ${from} -1 tail)
        string(REPLACE "\nmark:" " " last "${tail}")
        string(REPLACE ";" "," last "${last}")
    endif()
    message("GATE-LOG: window_close_asks: walk ${walk_name}, status ${walk_rc}, ${waited}, last marks${last}")
    message(FATAL_ERROR "${what}")
endfunction()

function(count_of text what out)
    string(REGEX MATCHALL "${what}" found "${text}")
    list(LENGTH found n)
    set(${out} ${n} PARENT_SCOPE)
endfunction()

# 1 and 2: No keeps the game, two closes ask once
walk(no "${to_game_mode},0:CLOSE,0:CLOSE,0:WAIT:mark:yes_no:30,500:N,0:WAIT:mark:never:3")
string(FIND "${walk_err}" "WAIT mark:never timed out" reached)
if(NOT walk_rc EQUAL 3 OR reached EQUAL -1)
    red("No: the game did not go on after the close (status ${walk_rc}): ${walk_err}")
endif()
count_of("${walk_log}" "\nmark:yes_no\n" asked)   # the box's own line, not the walk's "came" line
if(NOT asked EQUAL 1)
    red("two closes asked ${asked} times, not once")
endif()

# 3: Yes leaves by the normal path
walk(yes "${to_game_mode},0:CLOSE,0:WAIT:mark:yes_no:30,500:Y,0:WAIT:mark:never:20")
if(NOT walk_rc EQUAL 0)
    red("Yes: the game did not end by itself with status 0 (status ${walk_rc}): ${walk_err}")
endif()
string(FIND "${walk_log}" "exit: clean" clean)
if(clean EQUAL -1)
    red("Yes: the log does not end with 'exit: clean'")
endif()
if(EXISTS "${WORK}/yes/user/running.cfg")
    file(READ "${WORK}/yes/user/running.cfg" mark)
    if(NOT mark STREQUAL "")
        red("Yes: the running mark is still there, the session would be told as a crash: ${mark}")
    endif()
endif()

# half-typed input: in the name box, "R" typed, close, No, "A" and Enter: the box was not left, and its text is as it was (Control Central opens, the
# close having neither ended the game nor closed the box)
walk(name_box "${to_game_mode},300:CLICK:310:215,0:WAIT:mark:screen=name_box:${step},500:TEXT:R,500:CLOSE,0:WAIT:mark:yes_no:30,500:N,500:TEXT:A,500:ENTER,0:WAIT:mark:screen=central:${step},0:WAIT:mark:never:3")
string(FIND "${walk_err}" "WAIT mark:never timed out" reached)
if(NOT walk_rc EQUAL 3 OR reached EQUAL -1)
    red("name box: No did not give the box back (status ${walk_rc}): ${walk_err}")
endif()

# a single-player race: the question comes over the race, No goes on with it (the race's menu opens after, by Escape), Yes leaves by the normal exit
set(to_race "${to_game_mode},300:CLICK:310:215,0:WAIT:mark:screen=name_box:${step},500:TEXT:R,500:ENTER,0:WAIT:mark:screen=central:${step},0:PAD:DOWN,0:PAD:DOWN,0:PAD:DOWN,0:PAD:A,0:WAIT:mark:race_keys:90")
walk(race_no "${to_race},0:CLOSE,0:CLOSE,0:WAIT:mark:yes_no:30,500:N,1500:ESC,0:WAIT:mark:race_menu:30,0:WAIT:mark:never:3")
string(FIND "${walk_err}" "WAIT mark:never timed out" reached)
if(NOT walk_rc EQUAL 3 OR reached EQUAL -1)
    red("race: No did not give the race back (status ${walk_rc}): ${walk_err}")
endif()
count_of("${walk_log}" "\nmark:yes_no\n" asked)
if(NOT asked EQUAL 1)
    red("race: two closes asked ${asked} times, not once")
endif()
walk(race_yes "${to_race},0:CLOSE,0:WAIT:mark:yes_no:30,500:Y,0:WAIT:mark:never:20")
string(FIND "${walk_log}" "exit: clean" clean)
if(NOT walk_rc EQUAL 0 OR clean EQUAL -1)
    red("race: Yes did not leave by the normal exit (status ${walk_rc}): ${walk_err}")
endif()
if(EXISTS "${WORK}/race_yes/user/running.cfg")
    file(READ "${WORK}/race_yes/user/running.cfg" mark)
    if(NOT mark STREQUAL "")
        red("race: the running mark is still there, the race would be told as a crash: ${mark}")
    endif()
endif()
# unsaved changes: Customize Spirited Drive, a Cheats row flipped (nothing saved yet), close: the question adds the note on lost changes; No keeps the
# row as it was; the hub as it opened (nothing changed) asks the plain question
set(to_customize "${to_game_mode},300:CLICK:310:215,0:WAIT:mark:screen=name_box:${step},500:TEXT:R,500:ENTER,0:WAIT:mark:screen=central:${step},500:CLICK:215:450,0:WAIT:mark:screen=options:${step},500:CLICK:100:392,0:WAIT:mark:screen=extras:${step}")
walk(customize_plain "${to_customize},0:CLOSE,0:WAIT:mark:yes_no:30,500:N,0:WAIT:mark:never:3")
string(FIND "${walk_log}" "mark:close_unsaved" noted)
if(NOT noted EQUAL -1)
    red("Customize hub, nothing changed: the question carries the lost-changes note")
endif()
walk(customize_edit "${to_customize},500:CLICK:100:118,0:WAIT:mark:screen=extras_cheats:${step},500:DOWN,500:SPACE,500:CLOSE,0:WAIT:mark:yes_no:30,500:N,0:WAIT:mark:never:3")
string(FIND "${walk_log}" "mark:close_unsaved" noted)
if(noted EQUAL -1)
    red("Customize with a changed row: the question does not carry the lost-changes note: ${walk_err}")
endif()
# Controls Setup, a Game controller row changed (saved at Done only): the same note
# the close waits for the change's own sound: a slow page can lose a key pressed while it comes in (the script counts it done anyway), so the RIGHT is
# pressed again when its sound has not come
walk(controls_edit "${to_game_mode},300:CLICK:310:215,0:WAIT:mark:screen=name_box:${step},500:TEXT:R,500:ENTER,0:WAIT:mark:screen=central:${step},500:CLICK:215:450,0:WAIT:mark:screen=options:${step},500:CLICK:80:285,0:WAIT:mark:screen=controls_hub:${step},500:CLICK:100:315,0:WAIT:mark:screen=controls_tune:${step},500:DOWN,500:RIGHT,0:ELSE:RIGHT:3,0:WAIT:mark:menu_sound=48:${step},500:CLOSE,0:WAIT:mark:yes_no:30,500:N,0:WAIT:mark:never:3")
string(FIND "${walk_log}" "mark:close_unsaved" noted)
if(noted EQUAL -1)
    red("Controls Setup with a changed row: the question does not carry the lost-changes note: ${walk_err}")
endif()
file(REMOVE_RECURSE "${WORK}")
