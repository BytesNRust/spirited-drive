#!/bin/bash
# port: a paused Restomod replay is still: the smoke off the tyres at the start and the rain stay as they were, so two
# frames taken one after the other are the same. Then the replay is wound to its start (|<): on release the picture is that
# moment's, still again, and the play button plays on from it.
# usage: replay_still.sh TNFS REPO WORK [DATA]
set -u
TNFS=$1 REPO=$2 WORK=$3 DATA=${4:-$2/original}
[ -f "$DATA/SIMDATA/MISC/CL1.TRI" ] || { echo "skip (no CL1.TRI in $DATA)"; exit 77; }
mkdir -p "$WORK"
WORK=$(mktemp -d "$WORK/run.XXXXXX")
trap 'rc=$?; if [ "$rc" -ne 0 ] && [ "${TNFS_KEEP_RUN:-0}" = 1 ]; then echo "kept: $WORK" >&2; else find "$WORK" -delete; fi' EXIT
mkdir -p "$WORK/user" "$WORK/mods" "$WORK/shots"
fail() { echo "FAIL: $1"; exit 1; }

printf 'profile=restomod\nlight_effects=1\nweather=rain\n' > "$WORK/user/port.cfg"
# a race off the line, then the pause menu's Replay; the replay is paused while the tyres still smoke (the panel's pause button, 419,462)
S="0:WAIT:mark:trace=30:120,0:WAIT:mark:trace=600:200,0:ESC,0:WAIT:mark:race_menu:60,300:DOWN,300:ENTER,0:WAIT:mark:replay_begin:60"
S="$S,16000:CLICK:419:462,1500:SHOT:a,700:SHOT:b,300:SHOT:c,300:CLICK:166:459,2000:SHOT:d,700:SHOT:e,300:CLICK:345:462,4000:SHOT:f,500:ESC,0:WAIT:mark:walk_end:2"
env TNFS_NO_SEND=1 TNFS_BANDS=0 TNFS_VERBOSE=1 TNFS_RENDER_SCALE=1 TNFS_AUTOPILOT=1 TNFS_TRACE_PLAYER=30 TNFS_INPUT_SETTLE=300 \
    TNFS_INPUT_CLICK_HOLD_MS=300 TNFS_INPUT_SCRIPT="$S" TNFS_SHOT_DIR="$WORK/shots" SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy SDL_AUDIODRIVER=dummy \
    timeout -k 5 220 "$TNFS" --data "$DATA" --user "$WORK/user" --mods "$WORK/mods" --drive CL1 --car 5 --racers 4 > "$WORK/run.out" 2>&1
LOG=$WORK/user/logs/spirited-drive.log
grep -a 'bad TNFS_INPUT_SCRIPT item' "$LOG" "$WORK/run.out" && fail "the script has a bad item"
for shot in a b c d e f; do [ -f "$WORK/shots/$shot.ppm" ] || fail "no picture $shot: $(grep -a 'input script' "$LOG" | tail -2) $(tail -2 "$WORK/run.out")"; done
cmp -s "$WORK/shots/a.ppm" "$WORK/shots/b.ppm" && cmp -s "$WORK/shots/a.ppm" "$WORK/shots/c.ppm" || fail "the paused replay's picture moves"
python3 - "$WORK/shots" <<'P' || fail "winding the paused replay did not bring its new picture, still"
import sys
def view(name, x0, y0, x1, y1):
    d = open(f"{sys.argv[1]}/{name}.ppm", "rb").read().split(b"\n", 3)
    w = int(d[1].split()[0])
    return b"".join(d[3][(y * w + x0) * 3:(y * w + x1) * 3] for y in range(y0, y1))
# the speedometer's dial: the paused car is at speed, the wound one stands on the grid
assert view("c", 10, 290, 170, 440) != view("d", 10, 290, 170, 440), "the dial still shows the old moment"
d, e = view("d", 0, 40, 640, 400), view("e", 0, 40, 640, 400)
assert d == e, "the picture moves after winding"
assert view("f", 10, 290, 170, 440) != view("e", 10, 290, 170, 440), "the wound replay does not play on"
P
echo "replay_still: ok"
