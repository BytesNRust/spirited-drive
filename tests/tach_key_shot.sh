#!/bin/sh
# Restomod '26's T: the chase view's rev counter goes with one press and comes back with the next (shots of the frame on screen, the race running); the dial is dark
# and fills its square, the 3D's road does not. usage: tach_key_shot.sh TNFS REPO WORK [DATA]   (needs the CD's data)
set -u
TNFS=$1 REPO=$2 WORK=$3 DATA=${4:-$2/original}
mkdir -p "$WORK"
WORK=$(mktemp -d "$WORK/run.XXXXXX")
trap 'rc=$?; if [ "$rc" -ne 0 ] && [ "${TNFS_KEEP_RUN:-0}" = 1 ]; then echo "kept: $WORK" >&2; else find "$WORK" -delete; fi' EXIT
mkdir -p "$WORK/user" "$WORK/mods" "$WORK/shots"
printf 'profile=restomod\nlight_effects=1\n' > "$WORK/user/port.cfg"
env TNFS_AUTOPILOT=1 TNFS_WEATHER=clear TNFS_VIEW=3 TNFS_LIGHT_TIME=day TNFS_START_NODE=5 TNFS_NO_SEND=1 TNFS_BANDS=0 TNFS_INPUT_SETTLE=300 \
    TNFS_SHOT_DIR="$WORK/shots" TNFS_PREF_DIR="$WORK/pref" \
    SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy SDL_AUDIODRIVER=dummy ASAN_OPTIONS=detect_leaks=0 \
    "TNFS_INPUT_SCRIPT=3000:SHOT:before,0:T,0:SHOT:hidden,300:T,0:SHOT:back,0:WAIT:mark:never:1" \
    "$TNFS" --data "$DATA" --user "$WORK/user" --mods "$WORK/mods" --drive TR5 --node 200 > "$WORK/out.txt" 2>&1
[ $? -eq 3 ] || { cat "$WORK/out.txt" >&2; echo "FAIL: the game did not end at the script's last WAIT" >&2; exit 1; }
python3 -I - "$WORK/shots" <<'PY' || exit 1
import sys
def dark(name):   # the share of near-black pixels in the rev counter's square (bottom left)
    d = open(sys.argv[1] + "/" + name + ".ppm", "rb").read()
    head = d.split(b"\n", 3)
    w, h = map(int, head[1].split())
    px = head[3]
    x0, y0, x1, y1 = int(0.015 * w), int(0.6 * h), int(0.27 * w), int(0.92 * h)
    n = t = 0
    for y in range(y0, y1):
        for x in range(x0, x1):
            t += 1
            n += max(px[(y * w + x) * 3:(y * w + x) * 3 + 3]) < 60
    return n / t
before, hidden, back = dark("before"), dark("hidden"), dark("back")
assert before > 0.15, "no rev counter before the key (%.2f dark)" % before
assert hidden < 0.03, "T left the rev counter on screen (%.2f dark)" % hidden
assert back > 0.15, "the second T did not bring the rev counter back (%.2f dark)" % back
PY
