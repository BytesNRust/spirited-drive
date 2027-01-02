#!/bin/sh
# With the second light engine the road's texture does not change on one line at a tunnel mouth: each side's asphalt is dithered into the other's. City 1's underpass ends at 1172, the car at 1169, by day.
# usage: tests/mouth_asphalt_mix_game.sh <tnfs binary> <original/ dir>      (run from the repo's root)  Exit 77 (skipped) without the CD's data.
set -u
bin=$1
original=$2
[ -d "$original" ] || { echo "skipped: no $original"; exit 77; }
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_mix.XXXXXX")
. tools/capture_preset.sh
capture_preset_files "$work/user" || exit 1
mkdir -p "$work/mods/track_light"
cp tests/fixtures/track_light/CY1_engine2_mouth.txt "$work/mods/track_light/CY1.engine2.txt"   # a copy of the shipped file: the test checks the code, not our tuning of CY1
TNFS_NO_SEND=1 TNFS_LIGHT_ENGINE=2 TNFS_LIGHT_TIME=day TNFS_WEATHER=clear TNFS_AUTOPILOT=1 TNFS_FRAMES=1 TNFS_VIEW=3 TNFS_NO_HUD=1 TNFS_START_NODE=1169 SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy TNFS_PREF_DIR="$work/pref" \
  timeout -k 5 250 "$bin" --data "$original" --user "$work/user" --mods "$work/mods" --drive CY1 --car 1 --node 40 --screenshot "$work/day.ppm" </dev/null > /dev/null 2>&1
python3 -I - "$work/day.ppm" << 'PY'
import sys
try:
    d = open(sys.argv[1], "rb").read().split(b"\n", 3)
    w, h = map(int, d[1].split())
    px = d[3]
except Exception:
    sys.exit("FAIL: no screenshot")
# the road beside the car: the largest step between the means of the four rows above and the four below
x0, x1 = w * 1010 // 1708, w * 1110 // 1708
row = {y: sum(px[(y * w + x0) * 3:(y * w + x1) * 3]) / (3.0 * (x1 - x0)) for y in range(h * 470 // 960, h * 560 // 960)}
ys = sorted(row)
step, at = max((abs(sum(row[y + i] for i in range(4)) - sum(row[y - 1 - i] for i in range(4))) / 4, y) for y in ys[4:-4])
print("the road's largest step: %.1f (row %d)" % (step, at))
sys.exit("FAIL: the asphalt changes on one line at the mouth" if step > 20 else 0)
PY
status=$?
[ $status -eq 0 ] && echo "mouth_asphalt_mix_game: ok" && rm -rf "${work:?}"
exit $status
