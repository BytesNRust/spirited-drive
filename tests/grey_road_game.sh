#!/bin/sh
# With the second light engine a track's grey asphalt is grey whatever car is driven: Autumn Valley by day in the Diablo, whose colours on the screen palette had no grey near the road's darker one, so the road was drawn in a bluish one.
# usage: tests/grey_road_game.sh <tnfs binary> <original/ dir>      (run from the repo's root)  Exit 77 (skipped) without the CD's data.
set -u
bin=$1
original=$2
[ -d "$original" ] || { echo "skipped: no $original"; exit 77; }
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_grey_road.XXXXXX")
. tools/capture_preset.sh
capture_preset_files "$work/user" || exit 1
mkdir -p "$work/mods"
TNFS_NO_SEND=1 TNFS_LIGHT_ENGINE=2 TNFS_LIGHT_TIME=day TNFS_WEATHER=clear TNFS_AUTOPILOT=1 TNFS_FRAMES=1 TNFS_VIEW=3 TNFS_NO_HUD=1 TNFS_START_NODE=320 SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy TNFS_PREF_DIR="$work/pref" \
  timeout -k 5 250 "$bin" --data "$original" --user "$work/user" --mods "$work/mods" --drive TR2 --car 1 --node 40 --screenshot "$work/day.ppm" </dev/null > /dev/null 2>&1
python3 -I - "$work/day.ppm" << 'PY'
import sys
try:
    d = open(sys.argv[1], "rb").read().split(b"\n", 3)
    w, h = map(int, d[1].split())
    px = d[3]
except Exception:
    sys.exit("FAIL: no screenshot")
# the road on both sides of the car: the share of its pixels with more green and blue than red
road = bluish = 0
for y in range(h * 62 // 100, h * 95 // 100):
    for x in list(range(w * 33 // 100, w * 42 // 100)) + list(range(w * 60 // 100, w * 80 // 100)):
        r, g, b = px[(y * w + x) * 3:(y * w + x) * 3 + 3]
        road += 1
        bluish += g - r >= 6 and b - r >= 6
print("bluish road: %.1f %%" % (100.0 * bluish / road))
if sum(px[::997]) == 0: sys.exit("FAIL: a black picture: nothing was measured")
sys.exit("FAIL: the grey asphalt is drawn bluish" if bluish * 20 > road else 0)
PY
status=$?
[ $status -eq 0 ] && echo "grey_road_game: ok" && rm -rf "${work:?}"
exit $status
