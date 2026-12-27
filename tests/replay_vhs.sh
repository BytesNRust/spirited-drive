#!/bin/sh
# Customize's VHS replay (replay_vhs) changes a Restomod replay's picture and nothing else: not the race, not a Stock replay.
set -eu
tnfs=$1 orig=$2
[ -f "$orig/SIMDATA/MISC/CL1.TRI" ] || { echo "skip: no CL1.TRI"; exit 77; }
work=$(mktemp -d); trap 'rm -rf "${work:?}"' EXIT

shot() {   # NAME MODE VHS REPLAY_AT
    mkdir -p "$work/$1"
    echo "profile=$2" > "$work/$1/port.cfg"
    echo "replay_vhs=$3" > "$work/$1/$2.cfg"
    TNFS_REPLAY_AT=$4 TNFS_AUTOPILOT=1 TNFS_FRAMES=1 TNFS_NO_SEND=1 TNFS_WEATHER=clear SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy \
        "$tnfs" --data "$orig" --user "$work/$1" --drive CL1 --car 3 --node 300 --screenshot "$work/$1.ppm" >"$work/out" 2>"$work/err" ||
        { echo "FAIL: $1 did not race: $(tail -3 "$work/err")" >&2; exit 1; }
}

shot replay_off restomod 0 100
shot replay_on restomod 2 100
! cmp -s "$work/replay_off.ppm" "$work/replay_on.ppm" || { echo "FAIL: the Restomod replay has no tape" >&2; exit 1; }
# the controls strip, the bottom 32 of 480 lines, is the same with the tape as without
strip() { python3 -I -c '
import sys
d = open(sys.argv[1], "rb").read()
h = d.split(b"\n", 3)
w, lines = map(int, h[1].split())
sys.stdout.buffer.write(h[3][-3 * w * (lines - lines * 448 // 480):])' "$1"; }
strip "$work/replay_off.ppm" >"$work/off.strip"; strip "$work/replay_on.ppm" >"$work/on.strip"
[ -s "$work/off.strip" ] && cmp -s "$work/off.strip" "$work/on.strip" || { echo "FAIL: the tape is over the controls strip" >&2; exit 1; }
shot race_off restomod 0 -1
shot race_on restomod 2 -1
cmp -s "$work/race_off.ppm" "$work/race_on.ppm" || { echo "FAIL: the race changed" >&2; exit 1; }
shot stock_off stock 0 100
shot stock_on stock 2 100
cmp -s "$work/stock_off.ppm" "$work/stock_on.ppm" || { echo "FAIL: the Stock replay changed" >&2; exit 1; }
echo ok
