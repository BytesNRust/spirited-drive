#!/bin/sh
# Restomod '26's F7 cycles the HUD (hud_cycle.h): in a chase view of a Vertigo Ridge race the top row is on at the steps 0 to 2 and gone at 3 (the band above the 3D black),
# back at the fifth press (step 0); in Stock '96 F7 is the exe's: the top row's redraw flips, so it is blank at every other press.
# The police radar (the small box of red dots under the top row at the left) goes with the rev counter at step 2.
# usage: tests/hud_cycle_walk.sh <tnfs binary> <original/ dir>      (run from the repo's root)  Exit 77 (skipped) without the CD's data.
set -u
. "$(dirname "$0")/../tools/pids.sh"
bin=$(cd "$(dirname "$1")" && pwd)/$(basename "$1")
original=$(cd "$2" 2> /dev/null && pwd) || original=$2
[ -d "$original" ] || { echo "skipped: no $original"; exit 77; }
command -v python3 > /dev/null 2>&1 || { echo "skipped: no python3"; exit 77; }
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_hudcycle.XXXXXX")
# The first picture used to be a fixed 16 s after the start, and the unparsed "WAIT mark:race_keys" item before it waited for nothing: on a loaded ASan runner the race
# is not up by then. Now the race's own mark says it is (60 s at most), and Restomod's F7 logs mark:hud_press=N once the HUD took it, so each press waits for its own mark and
# then one second for the frame it draws. Stock's F7 is the exe's: the same mark says its top-row redraw flipped. The start lights hold the top row up to tick
# 361 whatever the redraw says, so the first F7 waits for tick 420 (the player's trace, every 60 ticks).
script="0:WAIT:mark:race_keys:60,1000:SHOT:c0,0:WAIT:mark:trace=420:60,1000:F7,0:WAIT:mark:hud_press=1:30,1000:SHOT:c1,1000:F7,0:WAIT:mark:hud_press=2:30,1000:SHOT:c2,1000:F7,0:WAIT:mark:hud_press=3:30,1000:SHOT:c3,1000:F7,0:WAIT:mark:hud_press=4:30,1000:SHOT:c4"
# The game stays up in the drive when the script is done: it used to be stopped by `timeout 100` (so every run took 200 s, and a runner slower than that lost the last pictures).
# Now it is stopped once its log says the script is done (the script's own waits bound it: 60 s + 30 s a press), with 600 s as the last resort.
# The two modes run side by side (each has its own folders): one after the other, the test took twice the one run.
ended=0
fail_note() { echo "FAIL: $*"; echo "GATE-LOG: hud_cycle_walk: $*"; ended=1; }
start() {
  mkdir -p "$work/$1/user" "$work/$1/shots"
  printf 'profile=%s\npsx_dir=\n' "$1" > "$work/$1/user/port.cfg"
  (cd "$work/$1" && exec env TNFS_VERBOSE=1 TNFS_TRACE_PLAYER=60 TNFS_VIEW=2 TNFS_SHOT_DIR="$work/$1/shots" TNFS_INPUT_SETTLE=1 TNFS_INPUT_KEYS_APART=1 TNFS_NO_SEND=1 TNFS_AUTOPILOT=1 \
    TNFS_INPUT_SCRIPT="$script" \
    SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy TNFS_PREF_DIR="$work/$1/pref" timeout -k 5 600 "$bin" --data "$original" --user "$work/$1/user" --drive TR3 --node 300 > "$work/$1/log" 2>&1) &
}
running() { kill -0 "$1" 2> /dev/null && ! grep -aq "input script: done\|timed out" "$work/$2/log" 2> /dev/null; }
stop() {
  pids_signal_children TERM "$1"; kill "$1" 2> /dev/null; wait "$1" 2> /dev/null
  grep -aq "input script: done" "$work/$2/log" || fail_note "$2: the script did not run to its end after $n s: $(grep -a 'input script' "$work/$2/log" | tail -2 | tr '\n' ' ')"
}
start restomod; pid_r=$!
start stock; pid_s=$!
n=0 left_r=1 left_s=1
while [ "$left_r$left_s" != 00 ] && [ "$n" -lt 600 ]; do
  [ "$left_r" = 1 ] && ! running "$pid_r" restomod && { stop "$pid_r" restomod; left_r=0; }
  [ "$left_s" = 1 ] && ! running "$pid_s" stock && { stop "$pid_s" stock; left_s=0; }
  [ "$left_r$left_s" = 00 ] || { sleep 1; n=$((n + 1)); }
done
[ "$left_r" = 1 ] && stop "$pid_r" restomod
[ "$left_s" = 1 ] && stop "$pid_s" stock
python3 -I - "$work" << 'PY'
import os, sys
def load(p):
    d = open(p, 'rb').read()
    parts = d.split(None, 4)
    return int(parts[1]), int(parts[2]), parts[4]
def band_lit(path):
    w, h, px = load(path)
    y0, y1 = int(h * 8 / 960), int(h * 54 / 960)   # the top row's band, inside the bar's rows
    return sum(1 for y in range(y0, y1) for x in range(w) if px[(y * w + x) * 3:(y * w + x) * 3 + 3] != b'\0\0\0')
def radar_dots(path):
    w, h, px = load(path)
    x0, x1, y0, y1 = int(w * 12 / 1280), int(w * 148 / 1280), int(h * 76 / 960), int(h * 110 / 960)   # the radar's box
    n = 0
    for y in range(y0, y1):
        for x in range(x0, x1):
            r, g, b = px[(y * w + x) * 3:(y * w + x) * 3 + 3]
            if r > 90 and g < 30 and b < 30: n += 1
    return n
fails = 0
def want(mode, name, lit):
    global fails
    try:
        n = band_lit(os.path.join(sys.argv[1], mode, 'shots', name + '.ppm'))
    except OSError:
        print("FAIL: %s: no picture %s" % (mode, name)); fails = 1; return
    if (n > 0) != lit:
        print("FAIL: %s %s: the top row's band holds %d lit pixels, expected %s" % (mode, name, n, 'some' if lit else 'none')); fails = 1
for name, lit in (('c0', 1), ('c1', 1), ('c2', 1), ('c3', 0), ('c4', 1)):
    want('restomod', name, lit)
for name, lit in (('c0', 1), ('c1', 0), ('c2', 1), ('c3', 0), ('c4', 1)):   # the exe's F7 flips the top row's redraw: it is blank at every other press
    want('stock', name, lit)
for mode, name, lit in (('restomod', 'c0', 1), ('restomod', 'c1', 1), ('restomod', 'c2', 0), ('restomod', 'c3', 0), ('restomod', 'c4', 1)):
    try:
        n = radar_dots(os.path.join(sys.argv[1], mode, 'shots', name + '.ppm'))
    except OSError:
        print("FAIL: %s: no picture %s" % (mode, name)); fails = 1; continue
    if (n > 0) != lit:
        print("FAIL: %s %s: the radar's box holds %d red dots, expected %s" % (mode, name, n, 'some' if lit else 'none')); fails = 1
if not fails:
    print("hud_cycle_walk: ok")
sys.exit(fails)
PY
rc=$?
find "$work" -delete
[ "$ended" = 0 ] || rc=1
exit $rc
