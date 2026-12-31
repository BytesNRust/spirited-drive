#!/bin/sh
# Going into a file tunnel the road only gets darker (mouth_cells.c): the mouth's polygon was held to the brightness of AL1's tunnel floor, so on a track whose own tunnel road is lighter (City
# Summit, 500..503) a dark stripe lay in front of the mouth and the inside read as a light band past it. Far chase view from node 496: the road right of the centre line, row by row across the mouth
# into the tunnel, never gets lighter again. usage: tests/tunnel_mouth_ramp_game.sh <tnfs binary> <original/ dir>   (run from the repo's root)  Exit 77 (skipped) without the CD's data.
# The CD's art (the track's own), which these thresholds were set on; known: on the menus' midday art the road gets lighter again going into the tunnel (open, not covered here).
export TNFS_MIDDAY=0
set -u
bin=$1
original=$2
[ -d "$original" ] || { echo "skipped: no $original"; exit 77; }
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_mouthramp.XXXXXX")
mkdir -p "$work/user" "$work/mod/track_light"
printf 'profile=restomod\npsx_dir=\n' > "$work/user/port.cfg"
printf 'id=mouth-ramp\nname=mouth ramp\nversion=1\ntype=tweak\n' > "$work/mod/mod.ini"
printf '# tnfs track light 2\ntrack CY1\ntunnel 500 503 gradient 1\ntime A\n  tunnel_look 40 lamps 0\ntime B\n  tunnel_look 40 lamps 0\n' > "$work/mod/track_light/CY1.txt"
TNFS_NO_SEND=1 TNFS_LIGHT_TIME=day TNFS_WEATHER=clear TNFS_AUTOPILOT=1 TNFS_NO_HUD=1 TNFS_VIEW=3 TNFS_START_NODE=496 SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy TNFS_PREF_DIR="$work/pref" \
  timeout -k 5 300 "$bin" --data "$original" --user "$work/user" --mods "$work/mod" --drive CY1 --racers 1 --node 25 --screenshot "$work/s.ppm" > /dev/null 2>&1
status=0
python3 -I - "$work/s.ppm" << 'PY' || status=1
import sys
d = open(sys.argv[1], "rb").read().split(b"\n", 3)
w, h = map(int, d[1].split())
px = d[3]
def row(y):   # the mean brightness of the road right of the centre line, at a row of a 960 high picture
    y = y * h // 960
    xs = range(w * 50 // 100, w * 53 // 100)
    return sum(0.30 * px[(y * w + x) * 3] + 0.59 * px[(y * w + x) * 3 + 1] + 0.11 * px[(y * w + x) * 3 + 2] for x in xs) / len(xs)
rows = [(y, row(y)) for y in range(510, 485, -1)]   # across the mouth, from its near side into the tunnel (nearer the car the asphalt's own grain is as large as the steps)
rise, at, low = 0.0, rows[0][0], rows[0][1]
for y, v in rows:
    if v - low > rise: rise, at = v - low, y
    low = min(low, v)
print("open %.0f, inside %.0f, largest rise going in %.1f (row %d)" % (row(540), low, rise, at))
if not low < 0.4 * row(540): sys.exit("FAIL: the far rows do not read as a tunnel")
if rise > 5.0: sys.exit("FAIL: the road gets lighter again going into the tunnel")
PY
[ $status -eq 0 ] && echo "tunnel_mouth_ramp_game: ok"
find "$work" -delete
exit $status
