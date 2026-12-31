#!/bin/sh
# M hides the map (Right panel Map and Clear) in the chase view at 21:9: every frame that shows the map shows it where the layout puts it, and then it is gone. The frame of the key
# used to keep the map's pixels of the 640 picture, which the wide layout drew at the 640's place: the map slid there for one frame while it hid.
# M is pressed only once the race is on screen (spray_v4 is logged by its first frames): at a fixed time it could arrive while a slow build was still loading, and be lost.
# usage: map_hide_frame.sh TNFS REPO WORK [DATA]   (needs the CD's data)
set -u
TNFS=$1 REPO=$2 WORK=$3 DATA=${4:-$2/original}
mkdir -p "$WORK"
WORK=$(mktemp -d "$WORK/run.XXXXXX")
# a failure says which check it was in GATE-LOG lines (tests/gate_note.sh)
. "$(dirname "$0")/gate_note.sh"
trap 'rc=$?; if [ "$rc" -ne 0 ] && [ "${TNFS_KEEP_RUN:-0}" = 1 ]; then echo "kept: $WORK" >&2; else find "$WORK" -delete; fi' EXIT
for box in map clear; do
    mkdir -p "$WORK/$box/user" "$WORK/$box/mods" "$WORK/$box/cap"
    printf 'profile=restomod\nlight_effects=1\n' > "$WORK/$box/user/port.cfg"
    printf 'format=21:9\ndash_box=%s\n' "$box" > "$WORK/$box/user/restomod.cfg"
    gate_start
    env TNFS_AUTOPILOT=1 TNFS_WEATHER=clear TNFS_VIEW=2 TNFS_LIGHT_TIME=day TNFS_START_NODE=5 TNFS_NO_SEND=1 TNFS_BANDS=0 TNFS_INPUT_SETTLE=300 \
        TNFS_CAPTURE_DIR="$WORK/$box/cap" TNFS_CAPTURE_EVERY=1 TNFS_PREF_DIR="$WORK/$box/pref" \
        SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy SDL_AUDIODRIVER=dummy ASAN_OPTIONS=detect_leaks=0 \
        "TNFS_INPUT_SCRIPT=0:WAIT:mark:spray_v4=1:120,2000:M,0:WAIT:mark:never:2" \
        "$TNFS" --data "$DATA" --user "$WORK/$box/user" --mods "$WORK/$box/mods" --drive TR5 --node 200 > "$WORK/$box.out" 2>&1
    rc=$?
    [ $rc -eq 3 ] || { cat "$WORK/$box.out" >&2; echo "FAIL: the game did not end at the script's last WAIT" >&2; gate_note map_hide_frame "the game did not end at the script's last WAIT" $rc "$WORK/$box.out"; exit 1; }
    python3 -I - "$WORK/$box/cap" "$box" 2> "$WORK/$box.check" <<'PY' || { cat "$WORK/$box.check" >&2; gate_note map_hide_frame "the frames" 1 "$WORK/$box.check"; exit 1; }
import glob, sys
seen, gone = [], False
for f in sorted(glob.glob(sys.argv[1] + "/*.ppm")):
    d = open(f, "rb").read()
    head = d.split(b"\n", 3)
    w, h = map(int, head[1].split())
    px = head[3]
    left = int(w * 0.7)
    xs = [x for y in range(h // 2, h) for x in range(left, w)
          if px[(y * w + x) * 3] > 230 and px[(y * w + x) * 3 + 1] > 230 and px[(y * w + x) * 3 + 2] > 230]
    if xs and not gone: seen.append(min(xs))
    elif seen: gone = True
assert seen, "no frame shows the map before the key (%s)" % sys.argv[2]
assert gone, "the map is still on screen after M (%s)" % sys.argv[2]
# the leftmost white pixel is the road drawn inside the map, which scrolls with the car by some pixels; a map drawn at the 640 picture's place is hundreds away
assert max(seen) - min(seen) < w // 8, "the map moved while it hid (%s): its left edge at %s" % (sys.argv[2], seen)
PY
done
