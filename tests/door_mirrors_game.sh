#!/bin/sh
# The door mirrors of the wide dash (door_mirror.h) in a race: the Dash view mirrors row's four values on the Supra (the car with door-mirror art) and on the
# Viper (a car without it), at 21:9 and the Supra at 4:3. usage: tests/door_mirrors_game.sh <tnfs binary> <original/ dir>   (from the repo's root)   Exit 77 without the CD.
set -u
bin=$1
original=$2
[ -d "$original" ] || { echo "skipped: no $original"; exit 77; }
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_doors.XXXXXX")
trap 'rm -rf "${work:?}"' EXIT
run() {   # name mode car mirrors(empty: the mode's default) screen(empty: 21:9)
  mkdir -p "$work/$1"
  printf 'profile=%s\npsx_dir=\n' "$2" > "$work/$1/port.cfg"
  printf 'render_scale=1\n' > "$work/$1/$2.cfg"
  [ -z "${4:-}" ] || printf 'mirrors=%s\n' "$4" >> "$work/$1/$2.cfg"
  TNFS_DOOR_MIRRORS="${DOORS:-1}" TNFS_SCREEN="${5:-21:9}" TNFS_LIGHT_TIME=day TNFS_WEATHER=clear TNFS_VIEW=0 TNFS_AUTOPILOT=1 TNFS_FRAMES=1 SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy \
    "$bin" --data "$original" --user "$work/$1" --drive CL1 --car "$3" --node 30 --screenshot "$work/$1.ppm" > "$work/$1.log" 2>&1 || { echo "FAIL: $1 did not run"; tail -5 "$work/$1.log"; exit 1; }
}
SUPRA=0
VIPER=5   # DVIPER in the CD's order
DOORS=0   # BYTES-829: without the hidden switch a saved "doors" is Inside only
run players   restomod $SUPRA doors
run default   restomod $SUPRA
DOORS=1
run doors      restomod $SUPRA doors
run plain      restomod $SUPRA doors_plain
run inside     restomod $SUPRA inside
run hidden     restomod $SUPRA hidden
run viper      restomod $VIPER doors
run viperin    restomod $VIPER inside
run viperoff   restomod $VIPER hidden
run stock      stock    $SUPRA doors
run stockbare  stock    $SUPRA
run narrow     restomod $SUPRA doors  4:3   # no wide art: no door mirror, not even its housing
run narrowin   restomod $SUPRA inside 4:3
python3 -I - "$work" << 'PY' || exit 1
import sys
w = sys.argv[1]
def ppm(n):
    d = open("%s/%s.ppm" % (w, n), "rb").read().split(b"\n", 3)
    W, H = map(int, d[1].split())
    return W, H, d[3]
def box(n, x0, y0, x1, y1):
    W, H, p = ppm(n)
    return b"".join(p[(y * W + x0) * 3:(y * W + x1) * 3] for y in range(y0, y1))
def outside(a, b, x0, y0, x1, y1):
    W, H, p = ppm(a)
    q = ppm(b)[2]
    return sum(1 for y in range(H) for x in range(W) if not (x0 <= x < x1 and y0 <= y < y1) and p[(y * W + x) * 3:(y * W + x) * 3 + 3] != q[(y * W + x) * 3:(y * W + x) * 3 + 3])
bad = 0
def check(ok, what):
    global bad
    if not ok:
        print("FAIL: " + what)
        bad = 1
# the mirror's housing (art x 178..392, y 337..437) and its glass (art x 197..342, y 345..427), in this frame: the art's x less 112, its y less 71
HOUSING = (66, 266, 280, 366)
GLASS = (85, 274, 230, 356)
check(ppm("players") == ppm("inside"), "a player's saved door mirrors are not Inside only")
check(ppm("default") == ppm("inside"), "Restomod's default is not Inside only")
check(box("doors", *HOUSING) != box("inside", *HOUSING), "no door mirror on the Supra")
check(outside("doors", "inside", *HOUSING) == 0, "the door mirror changes the picture away from itself (%d pixels)" % outside("doors", "inside", *HOUSING))
check(box("doors", *GLASS) != box("plain", *GLASS), "the glass shows no reflection")
check(outside("doors", "plain", *GLASS) == 0, "the reflection leaves the glass (%d pixels)" % outside("doors", "plain", *GLASS))
INNER = (900, 40, 1120, 130)   # the inside mirror, at the frame's right top
def black(n, x0, y0, x1, y1):
    p = box(n, x0, y0, x1, y1)
    return sum(1 for i in range(0, len(p), 3) if max(p[i:i + 3]) < 8) / (len(p) / 3)
check(box("hidden", *INNER) != box("inside", *INNER), "Hidden still shows the inside mirror")
for a in ("hidden", "viperoff"):   # no empty glass, no frame, no stalk: the road shows where they were (the CD draws them near black)
    for part, at in (("housing", (792, 114, 864, 144)), ("stalk", (850, 92, 856, 106))):
        check(black(a, *at) < 0.2, "%s: the inside mirror's %s is still there (%.2f black)" % (a, part, black(a, *at)))
check(box("hidden", *HOUSING) == box("inside", *HOUSING), "Hidden shows a door mirror")
check(ppm("viper") == ppm("viperin"), "a car without door-mirror art is not as before")
check(box("viperoff", *INNER) != box("viperin", *INNER), "Hidden still shows the Viper's inside mirror")
check(ppm("stock") == ppm("stockbare"), "Stock changed")
check(ppm("narrow") == ppm("narrowin"), "something of the door mirror is painted at 4:3")
sys.exit(bad)
PY
grep -q "door mirror: " "$work/doors.log" || { echo "FAIL: the log does not name the door mirror"; exit 1; }
! grep -q "door mirror: " "$work/inside.log" || { echo "FAIL: Inside only loads the door mirror"; exit 1; }
