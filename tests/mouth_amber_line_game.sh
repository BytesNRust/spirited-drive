#!/bin/sh
# With the second light engine a tunnel's own colour does not start on one line at its mouth: the node by the open road has the open road's colour. City 3's amber tunnels, by day: leaving the first (it ends at 483,
# the car at 481) and entering the second (it begins at 1596, the car at 1594).
# usage: tests/mouth_amber_line_game.sh <tnfs binary> <original/ dir>      (run from the repo's root)  Exit 77 (skipped) without the CD's data.
set -u
bin=$1
original=$2
[ -d "$original" ] || { echo "skipped: no $original"; exit 77; }
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_amber.XXXXXX")
. tools/capture_preset.sh
mkdir -p "$work/mods/track_light"
cp tests/fixtures/track_light/CY3_engine2_amber.txt "$work/mods/track_light/CY3.engine2.txt"   # a copy of the shipped file: the test checks the code, not our tuning of CY3
for node in 481 1594; do
  capture_preset_files "$work/user$node" || exit 1
  TNFS_NO_SEND=1 TNFS_LIGHT_ENGINE=2 TNFS_LIGHT_TIME=day TNFS_WEATHER=clear TNFS_AUTOPILOT=1 TNFS_FRAMES=1 TNFS_VIEW=3 TNFS_NO_HUD=1 TNFS_START_NODE=$node SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy TNFS_PREF_DIR="$work/pref$node" \
    timeout -k 5 250 "$bin" --data "$original" --user "$work/user$node" --mods "$work/mods" --drive CY3 --car 1 --node 40 --screenshot "$work/$node.ppm" </dev/null > /dev/null 2>&1 &
done
wait
python3 -I - "$work/481.ppm" "$work/1594.ppm" << 'PY'
import sys
bad = 0
for name in sys.argv[1:]:
    try:
        d = open(name, "rb").read().split(b"\n", 3)
        w, h = map(int, d[1].split())
        px = d[3]
    except Exception:
        sys.exit("FAIL: no screenshot")
    # the road beside the car: how yellow each row is (red less blue), and the largest step between the means of the four rows above and the four below
    x0, x1 = w * 1010 // 1708, w * 1110 // 1708
    row = {}
    for y in range(h * 490 // 960, h * 570 // 960):
        s = px[(y * w + x0) * 3:(y * w + x1) * 3]
        row[y] = (sum(s[0::3]) - sum(s[2::3])) / (x1 - x0)
    ys = sorted(row)
    step, at = max((abs(sum(row[y + i] for i in range(4)) - sum(row[y - 1 - i] for i in range(4))) / 4, y) for y in ys[4:-4])
    most = max(row.values())
    print("%s: the colour's largest step %.1f (row %d), the yellowest row %.1f" % (name.rsplit("/", 1)[1], step, at, most))
    bad |= step > 12 or most < 10   # and the tunnel is still amber further in
sys.exit("FAIL: the tunnel's colour starts on one line at the mouth" if bad else 0)
PY
status=$?
[ $status -eq 0 ] && echo "mouth_amber_line_game: ok" && rm -rf "${work:?}"
exit $status
