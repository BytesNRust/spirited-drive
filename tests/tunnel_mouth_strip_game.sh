#!/bin/sh
# With the second light engine a tunnel mouth only gets darker going in: no lighter strip between the gradient's open step outside and its first step inside. City 1's underpass at 500 (gradient 1), the car at 499, by day (at dawn the tint's own bands in the dither are larger than the strip).
# usage: tests/tunnel_mouth_strip_game.sh <tnfs binary> <original/ dir>      (run from the repo's root)  Exit 77 (skipped) without the CD's data.
set -u
bin=$1
original=$2
[ -d "$original" ] || { echo "skipped: no $original"; exit 77; }
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_strip.XXXXXX")
. tools/capture_preset.sh
capture_preset_files "$work/user" || exit 1
mkdir -p "$work/mods/track_light"
cp tests/fixtures/track_light/CY1_engine2_mouth.txt "$work/mods/track_light/CY1.engine2.txt"   # a copy of the shipped file: the test checks the code, not our tuning of CY1
for t in day; do
  TNFS_NO_SEND=1 TNFS_LIGHT_ENGINE=2 TNFS_LIGHT_TIME=$t TNFS_WEATHER=clear TNFS_AUTOPILOT=1 TNFS_FRAMES=1 TNFS_VIEW=3 TNFS_NO_HUD=1 TNFS_START_NODE=499 SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy TNFS_PREF_DIR="$work/pref" \
    timeout -k 5 250 "$bin" --data "$original" --user "$work/user" --mods "$work/mods" --drive CY1 --car 1 --node 40 --screenshot "$work/$t.ppm" </dev/null > /dev/null 2>&1
done
python3 -I - "$work" << 'PY'
import sys
bad = 0
for t in ("day",):
    try:
        d = open("%s/%s.ppm" % (sys.argv[1], t), "rb").read().split(b"\n", 3)
        w, h = map(int, d[1].split())
        px = d[3]
    except Exception:
        sys.exit("FAIL: no screenshot (%s)" % t)
    # the road ahead, from near to far (up the screen): each row's median brightness over two strips of it, either side of the car (the car's own pixels out)
    low, rise, at = 10 ** 6, 0, 0
    for y in range(h * 690 // 960, h * 500 // 960, -2):
        row = sorted(sum(px[(y * w + x) * 3:(y * w + x) * 3 + 3]) // 3 for a, b in ((620, 740), (990, 1100)) for x in range(w * a // 1708, w * b // 1708))
        m = row[len(row) // 2]
        low = min(low, m)
        if m - low > rise:
            rise, at = m - low, y
    print("%s: the road ahead gets lighter again by %d (row %d)" % (t, rise, at))
    if rise > 12:
        bad = 1
sys.exit("FAIL: a lighter strip at the mouth" if bad else 0)
PY
status=$?
[ $status -eq 0 ] && echo "tunnel_mouth_strip_game: ok" && rm -rf "${work:?}"
exit $status
