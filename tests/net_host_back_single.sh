#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# A host that cancels its game's Control Central lands on the Multiplayer screen (net_return.h); its Back goes on to Game Mode, and a single player race from there must be
# a single player race: no link game, so Control Central's Esc leaves it with no question and Game Mode comes back (0.13.0: the link game's word stayed set, Control Central
# asked "Exit game ?" and every leave went to Multiplayer again, the Race button waited for guests).
# One machine, no guest: Multiplayer, Host a race, Esc + Yes, (Multiplayer) Esc, Game Mode, Enter (Single player), the name box, Control Central, Esc.
# usage: net_host_back_single.sh <tnfs binary> <original/ dir>      Exit 77 (skipped) without the CD's data.
set -u
. "$(dirname "$0")/../tools/pids.sh"
bin=$(cd "$(dirname "$1")" && pwd)/$(basename "$1")
original=$(cd "$2" 2> /dev/null && pwd) || original=$2
[ -d "$original" ] || { echo "skipped: no $original"; exit 77; }
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_hostback.XXXXXX")
trap 'rm -rf "${work:?}"' EXIT
mkdir -p "$work/user" "$work/shots"
w() { printf '0:WAIT:%s:%s' "$1" "${2:-300}"; }   # 120 s timed out once on the gate's macOS ASan shard (169 s: the run's 49 s and one step sat out), a loaded Mac (305 ctests, -j); a step that is met leaves at once, so a quiet machine loses nothing
nav="$(w mark:movie=),500:ESC,$(w mark:screen=game_mode),1500:DOWN,1000:ENTER,$(w mark:screen=name_box),500:ENTER,$(w mark:screen=network)"
script="$nav,1000:ENTER,$(w mark:screen=host),1000:CLICK:80:448,$(w mark:screen=central),3000:ESC,0:ELSE:ESC:20,$(w mark:yes_no),500:Y,$(w mark:net_back=exit),2000:ESC,$(w mark:screen=game_mode),1000:ENTER,$(w mark:screen=name_box),500:ENTER,$(w mark:screen=central),4000:ESC,$(w mark:screen=game_mode)"
# the Esc is sent again when the box is not up 20 s on (ELSE): on a slow runner the screen had not taken the first one (the nightly's macOS ASan shard, 2026-12-06: 300 s of waiting for the box); the Y waits for the box (mark:yes_no: the box drains a key sent before it opens, which a fixed 3 s could lose on a loaded Mac)
# the game stays in Game Mode when the script is done: it is stopped once the script says so (or after 600 s)
(cd "$work" && exec env SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy TNFS_NET_LOOPBACK=1 TNFS_NO_SEND=1 TNFS_VERBOSE=1 TNFS_INPUT_SETTLE=1500 TNFS_INPUT_SCRIPT="$script" \
    timeout -k 5 600 "$bin" --data "$original" --user "$work/user" --net-port "${NET_PORT:-15590}" > "$work/log" 2>&1) &
pid=$!
n=0
while kill -0 "$pid" 2> /dev/null && ! grep -aq "input script: done\|timed out" "$work/log" 2> /dev/null && [ "$n" -lt 600 ]; do sleep 1; n=$((n + 1)); done
pids_signal_children TERM "$pid"; kill "$pid" 2> /dev/null; wait "$pid" 2> /dev/null
secs=$n   # how long the run took, for a failure's note
failures=0
# GATE-LOG: lines are what the gate prints of a failed run in its public log (tools/ci_gate_notes.sh, letters, digits and punctuation only): the reason and how long the run took, no log of the game
fail() { echo "FAIL: $*"; echo "GATE-LOG: net_host_back_single: ran ${secs:-?} s: $*"; failures=$((failures + 1)); }
grep -aq "input script: done" "$work/log" || fail "the script did not run to its end: $(grep -a 'input script' "$work/log" | tail -2 | tr '\n' ' ')"
n=$(grep -ac '^mark:net_back=exit' "$work/log")
[ "$n" -eq 1 ] || fail "Multiplayer was reached $n times by leaving, expected once (the single player's Control Central left to Multiplayer again)"
# only up to the script's end: the stop below is a SIGTERM, which SDL turns into a window close, and a close asks the Exit question on any screen (6749ec948)
asked=$(sed '/input script: done/q' "$work/log" | grep -ac '^mark:yes_no')
[ "$asked" -eq 1 ] || fail "$asked questions asked, expected one (the host's Exit game ?; a single player race's Control Central asks none)"
[ "$(grep -ac '^mark:screen=game_mode' "$work/log")" -ge 3 ] || fail "Game Mode did not come back after the single player's Control Central"
[ "$failures" -eq 0 ] && echo "net_host_back_single: ok"
exit "$failures"
