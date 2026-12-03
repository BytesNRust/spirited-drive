#!/bin/bash
# port: on a wide screen the pointer of the replay controls (and of the same controls while watching the others after your finish
# in a network race) goes over the whole screen, not only the 640 picture in the middle, and is drawn where the mouse is: it is
# not carried off with the HUD's pieces (the gauge, the map) that the 640 frame is cut into. The CD's demo replay is played 854
# wide and paused, the mouse is put at four places one after another, and each picture is compared with the next: the pointer's
# box changes where the mouse was and where it went.
# TNFS_RENDER_SCALE=1: the script's x and y are the frame's (854x480). TNFS_INPUT_SETTLE=1: the screen never stands still here.
# usage: replay_pointer_wide.sh TNFS REPO WORK [DATA]
set -u
TNFS=$1 REPO=$2 WORK=$3 DATA=${4:-$2/original}
RPL=$DATA/GAMEDATA/REPLAY/REPLAY1.RPL
[ -f "$RPL" ] || { echo "skip (no $RPL)"; exit 77; }
mkdir -p "$WORK"
WORK=$(mktemp -d "$WORK/run.XXXXXX")
trap 'rc=$?; if [ "$rc" -ne 0 ] && [ "${TNFS_KEEP_RUN:-0}" = 1 ]; then echo "kept: $WORK" >&2; else find "$WORK" -delete; fi' EXIT
mkdir -p "$WORK/mods" "$WORK/user" "$WORK/shots"
fail() { echo "FAIL: $1"; exit 1; }

printf 'profile=restomod\n' > "$WORK/user/port.cfg"
printf 'format=16:9\n' > "$WORK/user/restomod.cfg"
# the pause button of the controls is at (526,462) of the 854 wide frame
SCRIPT="0:WAIT:mark:spray_v4=1:40,1000:CLICK:526:462,2000:MOUSE:50:240,3000:SHOT:left,100:MOUSE:800:240,3000:SHOT:right"
SCRIPT="$SCRIPT,100:MOUSE:200:400,3000:SHOT:gauge,100:MOUSE:427:240,3000:SHOT:middle,500:ESC"
env TNFS_REPLAY_EXIT=1 TNFS_RENDER_SCALE=1 TNFS_INPUT_CLICK_HOLD_MS=1500 TNFS_INPUT_SETTLE=1 TNFS_INPUT_SCRIPT="$SCRIPT" TNFS_SHOT_DIR="$WORK/shots" \
    SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy SDL_AUDIODRIVER=dummy \
    timeout -k 5 170 "$TNFS" --data "$DATA" --user "$WORK/user" --mods "$WORK/mods" --replay "$RPL" > "$WORK/run.out" 2>&1
rc=$?
LOG=$WORK/user/logs/spirited-drive.log
grep -a 'bad TNFS_INPUT_SCRIPT item' "$LOG" "$WORK/run.out" && fail "the script has a bad item"
[ "$rc" -eq 0 ] || fail "the replay did not end (status $rc): $(grep -a 'input script' "$LOG" | tail -2) $(tail -2 "$WORK/run.out")"

python3 - "$WORK/shots" <<'P' || fail "the pointer"
import sys
def picture(name):
    d = open(f"{sys.argv[1]}/{name}.ppm", "rb").read()
    head = d.split(b"\n", 3)
    assert head[0] == b"P6", head[0]
    w, h = map(int, head[1].split())
    assert (w, h) == (854, 480), (w, h)
    return head[3]
def changed(a, b, x, y):   # pixels that differ in the 12 x 16 box under the pointer's tip at x, y
    return sum(a[(j * 854 + i) * 3:(j * 854 + i) * 3 + 3] != b[(j * 854 + i) * 3:(j * 854 + i) * 3 + 3]
               for j in range(y, y + 16) for i in range(x, x + 12))
left, right, gauge, middle = (picture(n) for n in ("left", "right", "gauge", "middle"))
bad = 0
for what, a, b, x, y in (("left side", left, right, 50, 240), ("right side", right, gauge, 800, 240),
                         ("over the gauge", gauge, middle, 200, 400), ("middle", middle, gauge, 427, 240)):
    n = changed(a, b, x, y)
    print(f"{what} ({x},{y}): {n} pixels of 192 are the pointer's")
    if n < 25: bad += 1
sys.exit(1 if bad else 0)
P
echo "ok"
