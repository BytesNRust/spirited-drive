#!/bin/sh
# With the second light engine the road's texture does not change on one line at a tunnel mouth: each side's asphalt is dithered into the other's. City 1's underpass ends at 1172, the car at 1169, by day;
# and City 2's, whose road is four lanes wide: its outer lanes' too (the tunnel ends at 767, the car at 765).
# Only the asphalt is mixed: the lines painted on the road stay solid, with no dots of paint beside them.
# usage: tests/mouth_asphalt_mix_game.sh <tnfs binary> <original/ dir>      (run from the repo's root)  Exit 77 (skipped) without the CD's data.
set -u
bin=$1
original=$2
[ -d "$original" ] || { echo "skipped: no $original"; exit 77; }
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_mix.XXXXXX")
. tools/capture_preset.sh
capture_preset_files "$work/user" || exit 1
mkdir -p "$work/mods/track_light"
# copies of the shipped files: the test checks the code, not our tuning of the tracks
cp tests/fixtures/track_light/CY1_engine2_mouth.txt "$work/mods/track_light/CY1.engine2.txt"
cp tests/fixtures/track_light/CY2_engine2_mouth.txt "$work/mods/track_light/CY2.engine2.txt"
capture_preset_files "$work/user2" || exit 1
shot() {   # shot TRACK NODE USER PICTURE
  TNFS_NO_SEND=1 TNFS_LIGHT_ENGINE=2 TNFS_LIGHT_TIME=day TNFS_WEATHER=clear TNFS_AUTOPILOT=1 TNFS_FRAMES=1 TNFS_VIEW=3 TNFS_NO_HUD=1 TNFS_START_NODE=$2 SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy TNFS_PREF_DIR="$work/pref-$1" \
    timeout -k 5 250 "$bin" --data "$original" --user "$3" --mods "$work/mods" --drive "$1" --car 1 --node 40 --screenshot "$4" </dev/null > /dev/null 2>&1
}
shot CY1 1169 "$work/user" "$work/day.ppm" &
shot CY2 765 "$work/user2" "$work/lanes.ppm" &
wait
python3 -I - "$work/day.ppm" "$work/lanes.ppm" << 'PY'
import sys
bad = smeared = uneven = 0
# the road beside the car, then the outer lane: the largest step between the means of the four rows above and the four below
for name, what, left, right, first, last in (sys.argv[1], "the road", 1010, 1110, 470, 560), (sys.argv[2], "the outer lane", 900, 950, 480, 570):
    try:
        d = open(name, "rb").read().split(b"\n", 3)
        w, h = map(int, d[1].split())
        px = d[3]
    except Exception:
        sys.exit("FAIL: no screenshot")
    x0, x1 = w * left // 1708, w * right // 1708
    row = {y: sum(px[(y * w + x0) * 3:(y * w + x1) * 3]) / (3.0 * (x1 - x0)) for y in range(h * first // 960, h * last // 960)}
    ys = sorted(row)
    step, at = max((abs(sum(row[y + i] for i in range(4)) - sum(row[y - 1 - i] for i in range(4))) / 4, y) for y in ys[4:-4])
    print("%s's largest step: %.1f (row %d)" % (what, step, at))
    bad |= step > 20
    # dots of paint: pixels far lighter than the four beside them, over the whole road; a dithered line is made of them
    def lum(x, y):
        return sum(px[(y * w + x) * 3:(y * w + x) * 3 + 3]) / 3.0
    dots = sum(all(lum(x, y) - lum(x + a, y + b) > 60 for a, b in ((1, 0), (-1, 0), (0, 1), (0, -1)))
               for y in range(h * 465 // 960, h * 512 // 960) for x in range(w * 760 // 1708, w * 1300 // 1708))
    print("%s's picture: %d dots of paint" % (what, dots))
    smeared |= dots > 40
    # and the two asphalts are as bright as each other where they mix: how far a pixel is from its two neighbours, by bands of ten rows (City 1's picture: in the other the car covers part of the lane)
    if name != sys.argv[1]:
        continue
    def chequer(top):
        far = [abs(2 * px[(y * w + x) * 3 + 1] - px[(y * w + x - 1) * 3 + 1] - px[(y * w + x + 1) * 3 + 1]) for y in range(top, top + 10) for x in range(x0, x1)]
        return sum(far) / len(far)
    most, at = max((chequer(y), y) for y in range(h * 480 // 960, h * last // 960, 10))
    print("%s's strongest chequer: %.1f (row %d)" % (what, most, at))
    uneven |= most > 40
if bad:
    sys.exit("FAIL: the asphalt changes on one line at the mouth")
if uneven:
    sys.exit("FAIL: a light and a dark asphalt are mixed pixel by pixel at the mouth")
sys.exit("FAIL: the road's painted lines are dithered at the mouth" if smeared else 0)
PY
status=$?
[ $status -eq 0 ] && echo "mouth_asphalt_mix_game: ok" && rm -rf "${work:?}"
exit $status
