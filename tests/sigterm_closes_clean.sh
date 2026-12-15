#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# usage: sigterm_closes_clean.sh <tnfs binary> <original/ dir>      Exit 77 (skipped) without the CD's data.
# SIGTERM (kill, logout, a system shutdown) closes the game cleanly WITHOUT the Exit question: it leaves by the normal exit ("exit: clean" in the log, the config saved).
# The window's close button and Cmd-Q do ask (window_close_asks); SDL turns SIGTERM into the same quit event, so the game tells the two apart itself.
set -u
. "$(dirname "$0")/../tools/pids.sh"
bin=$(cd "$(dirname "$1")" && pwd)/$(basename "$1")
original=$(cd "$2" 2> /dev/null && pwd) || original=$2
[ -d "$original" ] || { echo "skipped: no $original"; exit 77; }
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_sigterm.XXXXXX")
trap 'rm -rf "${work:?}"' EXIT
mkdir -p "$work/user" "$work/pref" "$work/mods"
printf 'profile=restomod\n' > "$work/user/port.cfg"
printf 'no_movies=1\n' > "$work/user/restomod.cfg"
# to Game Mode (see menu_music_kept.cmake for why each key is an ELSE), then it waits for a mark that never comes: the game stays up until the signal
script="0:ELSE:LEFT:1,0:WAIT:mark:screen=eatitle.qfs:150,0:ELSE:SPACE:1,0:WAIT:mark:screen=title:150,0:ELSE:LEFT:1,0:WAIT:mark:screen=game_mode:60,0:WAIT:mark:never:120"
env TNFS_PREF_DIR="$work/pref" SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy ASAN_OPTIONS=detect_leaks=0 TNFS_INPUT_SETTLE=1500 TNFS_NO_SEND=1 TNFS_VERBOSE=1 \
    TNFS_INPUT_SCRIPT="$script" "$bin" --data "$original" --mods "$work/mods" --user "$work/user" > "$work/log" 2>&1 &
pid=$!
failures=0
fail() { echo "FAIL: $*"; echo "GATE-LOG: sigterm_closes_clean: $*"; failures=$((failures + 1)); }
n=0
while kill -0 "$pid" 2> /dev/null && ! grep -aq '^mark:screen=game_mode' "$work/log" 2> /dev/null && [ "$n" -lt 200 ]; do sleep 1; n=$((n + 1)); done
grep -aq '^mark:screen=game_mode' "$work/log" || fail "Game Mode was not reached"
sleep 2
pids_signal TERM "$pid"
n=0
while kill -0 "$pid" 2> /dev/null && [ "$n" -lt 20 ]; do sleep 1; n=$((n + 1)); done
if kill -0 "$pid" 2> /dev/null; then
    fail "the game was still running 20 s after SIGTERM"
    pids_signal KILL "$pid"
fi
wait "$pid" 2> /dev/null
[ "$(grep -ac '^mark:yes_no' "$work/log")" -eq 0 ] || fail "SIGTERM asked the Exit question"
grep -aq 'exit: clean' "$work/user/logs/spirited-drive.log" 2> /dev/null || fail "the log does not end with 'exit: clean'"
[ "$failures" -eq 0 ] || exit 1
echo "ok"
