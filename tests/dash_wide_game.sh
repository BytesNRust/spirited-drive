#!/bin/sh
# The wide dash art (dash_wide.h) in a race: <user folder>/dash_wide/<car>.png draws the sides of the dash on a 21:9 screen, the middle stays the
# CD's at its own size; without the file, at 4:3, in Stock and at a field of view other than 0 the picture is the one without it. The art is a
# white block made here (no game data). usage: tests/dash_wide_game.sh <tnfs binary> <original/ dir>   (from the repo's root)   Exit 77 without the CD.
set -u
bin=$1
original=$2
[ -d "$original" ] || { echo "skipped: no $original"; exit 77; }
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_dashwide.XXXXXX")
mkdir -p "$work/art/dash_wide"
python3 -I - "$work/art/dash_wide/car.png" << 'PY'
import struct, sys, zlib
W, H = 1344, 576
clear, white = b"\0\0\0\0", b"\xff\xff\xff\xff"
rows = b"".join(b"\0" + (clear * 112 + white * 200 + clear * (W - 312) if 400 <= y < 500 else clear * W) for y in range(H))
def chunk(t, d): return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d))
open(sys.argv[1], "wb").write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", W, H, 8, 6, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(rows)) + chunk(b"IEND", b""))
PY
# name mode screen fov art(0/1)
run() {
  mkdir -p "$work/$1"
  printf 'profile=%s\npsx_dir=\nfov_adjust=%s\n' "$2" "$4" > "$work/$1/port.cfg"
  printf 'fov_adjust=%s\nrender_scale=1\n' "$4" > "$work/$1/$2.cfg"
  if [ "$5" = 1 ]; then
    mkdir -p "$work/$1/dash_wide"
    for f in "$original"/SIMDATA/CARFAMS/*.CFM; do s=$(basename "$f" .CFM); cp "$work/art/dash_wide/car.png" "$work/$1/dash_wide/$s.png"; done
  fi
  TNFS_SCREEN=$3 TNFS_LIGHT_TIME=day TNFS_WEATHER=clear TNFS_VIEW=0 TNFS_AUTOPILOT=1 TNFS_FRAMES=1 SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy \
    "$bin" --data "$original" --user "$work/$1" --drive CL1 --car 3 --node 30 --screenshot "$work/$1.ppm" > "$work/$1.log" 2>&1 || { echo "FAIL: $1 did not run"; tail -5 "$work/$1.log"; exit 1; }
}
run wide       restomod 21:9 0 1
run plain      restomod 21:9 0 0
run narrow     restomod 4:3  0 1
run narrowbare restomod 4:3  0 0
run stock      stock    21:9 0 1
run stockbare  stock    21:9 0 0
run fov        restomod 21:9 5 1
run fovbare    restomod 21:9 5 0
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
bad = 0
def check(ok, what):
    global bad
    if not ok:
        print("FAIL: " + what)
        bad = 1
W = ppm("wide")[0]
check(W == 1120, "the 21:9 frame is %d wide" % W)
# the white block: art rows 400..499 are the frame's 329..428, its columns 112..311 the frame's 0..199
white, bare = box("wide", 10, 340, 190, 420), box("plain", 10, 340, 190, 420)
check(min(white) > 200, "the art's white block is not at the frame's left side")
check(white != bare, "the art changed nothing")
# the middle is the CD's dash at its size: the 4:3 frame's, 240 columns in and 25 rows down
check(box("wide", 440, 425, 640, 470) == box("narrow", 200, 400, 400, 445), "the middle is not the 4:3 dash at its own size")
for a, b, what in (("narrow", "narrowbare", "4:3"), ("stock", "stockbare", "Stock"), ("fov", "fovbare", "field of view +5")):
    check(ppm(a) == ppm(b), "the art changed the picture at " + what)
sys.exit(bad)
PY
grep -q "wide dash: " "$work/wide.log" || { echo "FAIL: the log does not name the art"; exit 1; }
echo "dash_wide_game: ok" && rm -rf "${work:?}"
