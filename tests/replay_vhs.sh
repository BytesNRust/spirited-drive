#!/bin/sh
# Customize's VHS replay (replay_vhs) changes a Restomod replay's picture and nothing else: not the race, not a Stock replay.
set -eu
tnfs=$1 orig=$2
[ -f "$orig/SIMDATA/MISC/CL1.TRI" ] || { echo "skip: no CL1.TRI"; exit 77; }
work=$(mktemp -d); trap 'rm -rf "${work:?}"' EXIT

shot() {   # NAME MODE VHS REPLAY_AT [REPLAY_BACK [REPLAY_BUTTONS]]
    mkdir -p "$work/$1"
    echo "profile=$2" > "$work/$1/port.cfg"
    echo "replay_vhs=$3" > "$work/$1/$2.cfg"
    TNFS_REPLAY_AT=$4 TNFS_REPLAY_BACK=${5:--1} TNFS_REPLAY_BUTTONS=${6:-} TNFS_AUDIO_DUMP="$work/$1.wav" TNFS_AUTOPILOT=1 TNFS_FRAMES=1 TNFS_NO_SEND=1 TNFS_WEATHER=clear SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy \
        "$tnfs" --data "$orig" --user "$work/$1" --drive CL1 --car 3 --node 300 --screenshot "$work/$1.ppm" >"$work/out" 2>"$work/err" ||
        { echo "FAIL: $1 did not race: $(tail -3 "$work/err")" >&2; exit 1; }
}

shot replay_off restomod 0 100
shot replay_on restomod 2 100
! cmp -s "$work/replay_off.ppm" "$work/replay_on.ppm" || { echo "FAIL: the Restomod replay has no tape" >&2; exit 1; }
# the deck's label: its own white in the top left quarter, none without the tape
label() { python3 -I -c '
import sys
d = open(sys.argv[1], "rb").read()
h = d.split(b"\n", 3)
w, lines = map(int, h[1].split())
print(sum(h[3][3 * (y * w + x):3 * (y * w + x) + 3] == b"\xf0\xf0\xf0" for y in range(lines // 4) for x in range(w // 3)))' "$1"; }
[ "$(label "$work/replay_on.ppm")" -gt 100 ] || { echo "FAIL: no label on the tape" >&2; exit 1; }
[ "$(label "$work/replay_off.ppm")" -lt 20 ] || { echo "FAIL: the label check counts the picture itself" >&2; exit 1; }
# the pause button: the label says PAUSE and its two bars, longer than PLAY >
right() { python3 -I -c '
import sys
d = open(sys.argv[1], "rb").read()
h = d.split(b"\n", 3)
w, lines = map(int, h[1].split())
print(max([x for y in range(lines // 8, lines // 5) for x in range(w // 3) if h[3][3 * (y * w + x):3 * (y * w + x) + 3] == b"\xf0\xf0\xf0"], default=0))' "$1"; }
shot replay_pause restomod 2 100 -1 130:5
[ "$(right "$work/replay_pause.ppm")" -gt "$(right "$work/replay_on.ppm")" ] || { echo "FAIL: no PAUSE on a paused replay" >&2; exit 1; }
# the two strengths are two pictures
shot replay_soft restomod 1 100
! cmp -s "$work/replay_soft.ppm" "$work/replay_on.ppm" || { echo "FAIL: Soft looks like Full" >&2; exit 1; }
# the sound goes with the picture
[ -s "$work/replay_off.wav" ] || { echo "FAIL: no sound was written" >&2; exit 1; }
! cmp -s "$work/replay_off.wav" "$work/replay_on.wav" || { echo "FAIL: the replay's sound is not on the tape" >&2; exit 1; }
# back from the replay to the race: the tape is gone
shot back_off restomod 0 60 90
shot back_on restomod 2 60 90
cmp -s "$work/back_off.ppm" "$work/back_on.ppm" || { echo "FAIL: the tape stays after the replay" >&2; exit 1; }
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
cmp -s "$work/race_off.wav" "$work/race_on.wav" || { echo "FAIL: the race's sound changed" >&2; exit 1; }
shot stock_off stock 0 100
shot stock_on stock 2 100
cmp -s "$work/stock_off.ppm" "$work/stock_on.ppm" || { echo "FAIL: the Stock replay changed" >&2; exit 1; }
echo ok
# VHS replay display set to Fades: the label is there as the replay starts and gone a few seconds in; the tape stays
fade() {   # NAME FADES REPLAY_AT STEPS (--node: STEPS frames of 2 race ticks, so the picture is 2 x (STEPS - REPLAY_AT) ticks into the replay; 5 s are 300)
    mkdir -p "$work/$1"
    . "$(dirname "$0")/../tools/capture_preset.sh" && capture_preset_files "$work/$1"
    printf 'replay_vhs=2\nreplay_vhs_display=%s\n' "$2" >> "$work/$1/restomod.cfg"
    TNFS_REPLAY_AT=$3 TNFS_AUDIO_DUMP="$work/$1.wav" TNFS_AUTOPILOT=1 TNFS_FRAMES=1 TNFS_NO_SEND=1 TNFS_WEATHER=clear SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy \
        "$tnfs" --data "$orig" --user "$work/$1" --drive CL1 --car 3 --node "$4" --screenshot "$work/$1.ppm" >"$work/out" 2>"$work/err" ||
        { echo "FAIL: $1 did not race: $(tail -3 "$work/err")" >&2; exit 1; }
}
fade keeps 0 200 380
fade starts 1 280 300
fade fades 1 200 380
[ "$(label "$work/starts.ppm")" -gt 100 ] || { echo "FAIL: no label as the replay starts" >&2; exit 1; }
[ "$(label "$work/keeps.ppm")" -gt 100 ] || { echo "FAIL: Always lost the label" >&2; exit 1; }
[ "$(label "$work/fades.ppm")" -lt 20 ] || { echo "FAIL: the label stays with Fades" >&2; exit 1; }
! cmp -s "$work/keeps.ppm" "$work/fades.ppm" || { echo "FAIL: the two settings draw the same" >&2; exit 1; }
