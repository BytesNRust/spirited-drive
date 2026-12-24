#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# TNFS_OPEN_SETTINGS=1 (what Studio's "Change in the game..." sets): the game opens Control Central's Options by itself, once; without it
# the start is as ever (Game Mode). First run without a saved name: the name box comes first. Second run: straight to Options.
# usage: start_settings.sh TNFS ORIGINAL_DIR
set -u
abs() { case $1 in /* | [A-Za-z]:/*) echo "$1" ;; *) echo "$PWD/$1" ;; esac; }
tnfs=$(abs "$1")
orig=$(abs "$2")
[ -f "$orig/SIMDATA/CARSPECS/DVIPER.PBS" ] || { echo "skip: no CD in $orig"; exit 77; }
work=$(mktemp -d)
trap '[ -n "${KEEP:-}" ] || find "$work" -delete' EXIT
export SDL_VIDEO_DRIVER=dummy SDL_RENDER_DRIVER=software SDL_AUDIO_DRIVER=dummy SDL_AUDIODRIVER=dummy ASAN_OPTIONS=detect_leaks=0
step=60
user=$work/user
mkdir -p "$user/logs"
wait_for() { printf '0:WAIT:mark:%s:%s' "$1" "$step"; }
boot="0:ELSE:LEFT:1,$(wait_for movie=),300:ESC,$(wait_for screen=title),0:ELSE:LEFT:1"
log() { grep -v "^input script" "$user/logs/spirited-drive.log" 2>/dev/null; }
run() {   # run SCRIPT: one game session, the log its own
    rm -f "$user/logs/spirited-drive.log"
    (cd "$work" && TNFS_NO_SEND=1 TNFS_VERBOSE=1 TNFS_INPUT_SETTLE=300 TNFS_INPUT_SCRIPT="$1" \
        timeout -k 5 600 "$tnfs" --data "$orig" --user "$user" >"$user.out" 2>&1)
}
fail() { echo "FAIL: $1: $(grep "^input script: step.*\(timed out\|not written\)" "$user/logs/spirited-drive.log" | head -1); $(tail -2 "$user.out")" >&2; exit 1; }

export TNFS_OPEN_SETTINGS=1
# Esc out of Options back to Control Central (which logs nothing again; Options does not open again), then Esc to Game Mode, which saves the name
leave="1000:ESC,3000:ESC,$(wait_for screen=game_mode),0:WAIT:mark:walk_end:1"
run "$boot,$(wait_for screen=name_box),300:TEXT:R,300:ENTER,$(wait_for screen=options),$leave"
log | grep -qx "mark:screen=game_mode" || fail "a first run did not reach Options and come back"
[ "$(log | grep -cx "mark:screen=options")" = 1 ] || fail "Options opened more than once"
run "$boot,$(wait_for screen=options),0:WAIT:mark:walk_end:1"
log | grep -qx "mark:screen=options" || fail "with a saved name, Options did not open by itself"
log | grep -qx "mark:screen=name_box" && fail "a saved name was asked again"
unset TNFS_OPEN_SETTINGS
run "$boot,$(wait_for screen=game_mode),0:WAIT:mark:walk_end:1"
log | grep -qx "mark:screen=game_mode" || fail "without the variable the start changed"
log | grep -qx "mark:screen=options" && fail "Options opened without the variable"
echo ok
