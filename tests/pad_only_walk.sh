#!/usr/bin/env bash
# The game played with a gamepad alone, no key and no mouse: boot, Game Mode, Control Central, a race, its Pause menu, quit, the results,
# Control Central again, Game Mode, out of the game.
# The pad is a virtual SDL gamepad the input script attaches (ms:PAD:NAME), so the whole way is the real one: the device list, the menus'
# pad keys, the control map and the Race menu action on Start.
#   A accepts, B cancels (menu_pad_cancel 1), Start opens the Pause menu in the race, the D-pad moves.
# With PAD_ONLY_SHOTS=DIR the screens are kept there as PPM pictures.
# usage: tests/pad_only_walk.sh BUILD_DIR   (the folder holding tnfs; run from anywhere)
set -u
build=${1:?usage: pad_only_walk.sh BUILD_DIR}
exe=$(cd "$build" && pwd)/tnfs
repo=$(cd "$(dirname "$0")/.." && pwd)
shots=${PAD_ONLY_SHOTS:-}
work=$(mktemp -d)
trap 'find "${work:?}" -delete 2>/dev/null' EXIT
failures=0
# a failure also says which check it was, in a GATE-LOG line (tools/ci_gate_notes.sh prints it in the Gate's public log): our own words up to the first colon, never the output after it
fail() { echo "FAIL: $*" >&2; failures=$((failures + 1)); echo "GATE-LOG: pad_only_walk: ${1%%:*}"; }

[ -f "$repo/original/SIMDATA/MISC/AL1.TRI" ] || { echo "skip: no original/"; exit 77; }
[ -x "$exe" ] || { echo "FAIL: no $exe" >&2; exit 1; }
[ -n "$shots" ] && mkdir -p "$shots"

shot() { [ -n "$shots" ] && printf ',0:SHOT:%s' "$1"; }
wf() { printf ',0:WAIT:mark:%s:%s' "$1" "${2:-60}"; }   # wait for a mark (the pad events after it are sent once the screen is still)

# the boot movie is cut by A once it lets go (mark:let_go); Game Mode takes an A; the name box (the player's name is in it) opens the pad keyboard on its OK cell (picture), Left reaches 123, A shows the symbols (picture), Up and A type a symbol and Start takes the name; Control Central an A
s="0:WAIT:mark:let_go:60,0:PAD:A$(wf screen=game_mode),0:PAD:A$(wf screen=name_box)$(shot name_box),0:PAD:LEFT,0:PAD:A$(shot name_symbols),0:PAD:UP,0:PAD:A,0:PAD:START$(wf screen=central 30)$(shot central)"
# Control Central: Down three times from the player's card reaches RACE
s="$s,0:PAD:DOWN,0:PAD:DOWN,0:PAD:DOWN,0:PAD:A$(wf race_keys 90)"
# the race's hotkeys have no button by default: the walk binds Next and Previous car (RB 10, LB 9) in controls.cfg; RB takes the view to the next car and LB back (no wait between: the race is short; the mark is looked for after)
s="$s,0:PAD:RB$(wf car_view=1 30),0:PAD:LB"
# the race: Start opens the Pause menu; Up from Continue wraps to Quit current game, A asks, Left chooses Yes (the box opens on No), A ends it
s="$s,0:PAD:START$(wf race_menu 30)$(shot pause),0:PAD:UP,0:PAD:A$(wf yes_no 30)$(shot end_game),0:PAD:LEFT,0:PAD:A"
# the results, the after race screen, Control Central again (its car mark comes again), B to Game Mode, B and the box, Yes
s="$s$(wf results=segment 60),0:PAD:A$(wf screen=after_race 30),0:PAD:A$(wf car=6 30),0:PAD:B$(wf screen=game_mode 30)"
# Game Mode: Down to Multiplayer, A (the name box again: it opens on OK, A takes the name), Right to Join a race, A; the form's type goes to Internet (Right), Down to its Key row, A opens the key box with the letters keyboard: A types, Up and Right reach the Cancel cell, A cancels; B leaves the form, B the network screen
s="$s,0:PAD:DOWN,0:PAD:A$(wf screen=name_box 30),0:PAD:A$(wf screen=network 30),0:PAD:RIGHT,0:PAD:A$(wf screen=join 30)"
s="$s,0:PAD:RIGHT,0:PAD:DOWN,0:PAD:DOWN,0:PAD:DOWN,0:PAD:A$(wf dialog=key 30),0:PAD:A$(shot key_box),0:PAD:UP,0:PAD:RIGHT,0:PAD:A$(wf join_edit_done 30),0:PAD:B$(wf screen=network 30)$(wf "keys_up screen=network" 30),0:PAD:B"
# Game Mode goes on in the same call: it takes keys again at its armed mark, then B and the box, Yes
s="$s$(wf game_mode=armed 30),0:PAD:B$(wf yes_no 30),0:PAD:LEFT,0:PAD:A"

# the name box's cursor and the race never still: a pad press there waits the cap, 3 s here (the screens themselves are gated by their marks)
mkdir -p "$work/user"
printf 'profile=restomod\n' >"$work/user/port.cfg"
printf 'custom=1\nrace_menu=button6\nnext_car=button10\nprev_car=button9\n' >"$work/user/controls.cfg"
(cd "$repo" && env SDL_VIDEO_DRIVER=dummy SDL_RENDER_DRIVER=software SDL_AUDIO_DRIVER=dummy \
    TNFS_CLOCK_RATE=4 TNFS_AUTOPILOT=1 TNFS_LAPS=1 TNFS_NO_SEND=1 TNFS_VERBOSE=1 TNFS_INPUT_SETTLE=300 TNFS_INPUT_SETTLE_CAP_MS=3000 \
    TNFS_SHOT_DIR="$shots" TNFS_INPUT_SCRIPT="$s" timeout -k 5 300 "$exe" --data "$repo/original" --user "$work/user" >"$work/run.log" 2>&1)
rc=$?
log=$work/user/logs/spirited-drive.log
[ -f "$log" ] || log=$work/run.log

grep -qaE "AddressSanitizer|runtime error:|SEGV" "$work/run.log" "$log" && fail "the game crashed"
grep -qa "bad TNFS_INPUT_SCRIPT item" "$log" && fail "a script item was dropped"
grep -qa "WAIT .* timed out" "$log" && fail "a wait timed out: $(grep -a 'timed out' "$log" | head -1)"
[ "$rc" = 0 ] || fail "status $rc"
grep -qa "input script: pad attached" "$log" || fail "the virtual pad was not attached"
for m in screen=game_mode screen=name_box screen=central race_keys car_view=1 car_view=0 race_menu yes_no race_over results=segment screen=after_race screen=network screen=join dialog=key; do
    grep -qa "mark:$m" "$log" || fail "no mark $m: not in the log"
done
grep -qa "input script: done" "$log" || fail "the script did not finish"
[ "$failures" != 0 ] && grep -aE 'mark:|input script' "$log" | tail -20 >&2
if [ "$failures" != 0 ]; then
    # the public line: the step the script stopped at, the mark it waited for (our own name), the status, and the last of OUR marks the game logged (not the others: a mark can carry the game's text or a path)
    stopped=$(grep -am1 "^input script: step.*\(timed out\|not written\)" "$log")
    at=$(printf '%s' "$stopped" | sed -n 's/^input script: step \([0-9]*\):.*/\1/p')
    last=$(grep -aoE '^mark:(screen=[a-z_]+|race_keys|race_start|race_menu|race_over|car_view=[01]|yes_no|results=segment|dialog=key|join_edit_done|game_mode=armed|let_go)' "$log" | tail -1)
    echo "GATE-LOG: pad_only_walk: status $rc, stopped at step ${at:-none} (waiting for mark:$(printf '%s' "$stopped" | sed -n 's/.*WAIT mark:\([a-z_=]*\).*/\1/p')), last mark ${last#mark:}, script steps $(grep -ac '^input script: step [0-9]*: mark:.* came' "$log")"
fi

[ "$failures" = 0 ] && echo "ok: the game is played from boot to exit with a gamepad alone"
exit "$failures"
