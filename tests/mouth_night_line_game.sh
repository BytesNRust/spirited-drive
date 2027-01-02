#!/bin/sh
# With the second light engine the road's light does not change on one line at a tunnel mouth by night, headlights on: the open road's pieces take the mouth's gradient too. City 1's underpass ends at 1172, the car at 1169.
# usage: tests/mouth_night_line_game.sh <tnfs binary> <original/ dir>      (run from the repo's root)  Exit 77 (skipped) without the CD's data.
set -u
bin=$1
original=$2
[ -d "$original" ] || { echo "skipped: no $original"; exit 77; }
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_night_line.XXXXXX")
. tools/capture_preset.sh
capture_preset_files "$work/user" || exit 1
mkdir -p "$work/mods/track_light"
cp tests/fixtures/track_light/CY1_engine2_mouth.txt "$work/mods/track_light/CY1.engine2.txt"   # a copy of the shipped file: the test checks the code, not our tuning of CY1
TNFS_NO_SEND=1 TNFS_LIGHT_ENGINE=2 TNFS_LIGHT_TIME=night TNFS_WEATHER=clear TNFS_AUTOPILOT=1 TNFS_FRAMES=1 TNFS_VIEW=3 TNFS_NO_HUD=1 TNFS_START_NODE=1169 SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy TNFS_PREF_DIR="$work/pref" \
  timeout -k 5 250 "$bin" --data "$original" --user "$work/user" --mods "$work/mods" --drive CY1 --car 1 --node 40 --screenshot "$work/night.ppm" </dev/null > /dev/null 2>&1
python3 -I - "$work/night.ppm" << 'PY'
import sys
try:
    d = open(sys.argv[1], "rb").read().split(b"\n", 3)
    w, h = map(int, d[1].split())
    px = d[3]
except Exception:
    sys.exit("FAIL: no screenshot")
# the road beside the car: the largest ratio between the means of the four rows above and the four below (4 added to both: near black a ratio says nothing)
x0, x1 = w * 1010 // 1708, w * 1110 // 1708
row = {y: sum(px[(y * w + x0) * 3:(y * w + x1) * 3]) / (3.0 * (x1 - x0)) for y in range(h * 470 // 960, h * 560 // 960)}
ys = sorted(row)
worst, at = 0.0, 0
for y in ys[4:-4]:
    above, below = sum(row[y - 1 - i] for i in range(4)) / 4, sum(row[y + i] for i in range(4)) / 4
    ratio = (max(above, below) + 4) / (min(above, below) + 4)
    if ratio > worst: worst, at = ratio, y
print("the road's largest step: %.2f times (row %d)" % (worst, at))
if max(row.values()) < 15: sys.exit("FAIL: the road is black: nothing was measured")
sys.exit("FAIL: the light changes on one line at the mouth" if worst > 1.35 else 0)
PY
status=$?
[ $status -eq 0 ] && echo "mouth_night_line_game: ok" && rm -rf "${work:?}"
exit $status
