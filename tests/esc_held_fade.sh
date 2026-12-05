#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# A key held down through the fade of the screen it leaves is not taken by the screen that comes next: Escape held on Graphics (or on Best Times) goes back one screen, to Options
# (to the track card), and stays there. The key is the script's last (TNFS_INPUT_KEY_HOLD_MS holds it 1.5 s, as a player's finger does); then a click on the row that opens the screen again
# must find that screen where it was: a game whose Options had closed on the same Escape has Control Central there, and the click opens nothing.
# usage: esc_held_fade.sh TNFS REPO ORIGINAL_DIR      Exit 77 = skipped (no CD data).
set -u
abs() { case $1 in /* | [A-Za-z]:/*) echo "$1" ;; *) echo "$PWD/$1" ;; esac; }
tnfs=$(abs "$1")
orig=$(abs "$3")
[ -f "$orig/SIMDATA/CARSPECS/DVIPER.PBS" ] || { echo "skip: no CD in $orig"; exit 77; }
work=$(mktemp -d)
trap 'find "$work" -delete' EXIT
export SDL_VIDEO_DRIVER=dummy SDL_RENDER_DRIVER=software SDL_AUDIO_DRIVER=dummy SDL_AUDIODRIVER=dummy ASAN_OPTIONS=detect_leaks=0 TNFS_NO_SEND=1
failures=0
fail() { echo "FAIL: $*" >&2; failures=$((failures + 1)); echo "GATE-LOG: esc_held_fade: ${*%%:*}"; }

step=60
wait_for() { printf '0:WAIT:mark:screen=%s:%s' "$1" "$step"; }
click() { printf '300:CLICK:%s:%s' "$1" "$2"; }
to_central="0:WAIT:mark:movie=:$step,500:ESC,$(wait_for game_mode),500:ENTER,$(wait_for name_box),500:TEXT:R,500:ENTER,$(wait_for central)"

# walk NAME SCRIPT: the game runs the script (the last key held), which ends on a click that must open the screen again: the screen's mark a second time
walk() {
    name=$1 script="$2,0:WAIT:mark:walk_end:1" mark=$3   # the walk ends on a wait that never comes: status 3, and the log names the step it stopped at
    mkdir -p "$work/$name/user" && printf 'profile=restomod\n' > "$work/$name/user/port.cfg"
    (cd "$work/$name" && env TNFS_VERBOSE=1 TNFS_INPUT_SETTLE=500 TNFS_INPUT_KEY_HOLD_MS=1500 TNFS_INPUT_SCRIPT="$script" \
        timeout -k 5 600 "$tnfs" --data "$orig" --user "$work/$name/user" > "$work/$name/out" 2>&1)
    rc=$?
    log="$work/$name/user/logs/spirited-drive.log"
    [ $rc -eq 3 ] || fail "$name: the game ended with status $rc, not on the end of the walk"
    if grep -q "WAIT mark:walk_end timed out" "$log"; then
        :
    elif grep -q "WAIT mark:screen=$mark timed out" "$log"; then
        fail "$name: after the held Escape the screen before was not there (the click did not open $mark again)"
    else
        fail "$name: the walk did not reach its end: $(grep 'input script: step.*timed out' "$log" | head -1)"
    fi
}

# Options > Graphics, Escape held: back on Options; a click on Graphics opens it again
walk graphics "$to_central,$(click 215 450),$(wait_for options),$(click 80 250),$(wait_for graphics),300:MOUSE:330:405,1000:ESC,$(click 80 250),$(wait_for graphics)" graphics
# Track card > Best Times, Escape held: back on the card; a click on Best Times opens it again
walk best "$to_central,$(click 400 320),$(wait_for track_select),$(click 560 460),$(wait_for best_times),300:MOUSE:330:405,1000:ESC,$(click 560 460),$(wait_for best_times)" best_times

[ $failures -eq 0 ] || exit 1
echo "ok: a key held through a fade does not leave the next screen too"
