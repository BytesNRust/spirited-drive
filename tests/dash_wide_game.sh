#!/bin/sh
# The wide dash art (dash_wide.h) in a race: <user folder>/dash_wide/<car>.png draws the sides of the dash on a 21:9 screen, the middle stays the
# CD's at its own size; without the file, at 4:3, in Stock it is the picture without it; the field of view zooms the dash and its art. The art is a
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
def row(y):
    if 400 <= y < 500: return clear * 112 + white * 200 + clear * 788 + white * 140 + clear * 104   # the left side, and under the map
    return clear * 1100 + white * 140 + clear * 104 if 500 <= y < 540 else clear * W
rows = b"".join(b"\0" + row(y) for y in range(H))
def chunk(t, d): return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d))
open(sys.argv[1].replace("car.png", "back.png"), "wb").write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", W, H, 8, 6, 0, 0, 0))
    + chunk(b"IDAT", zlib.compress(b"".join(b"\0" + (white if 100 <= y < 180 else clear) * W for y in range(H)))) + chunk(b"IEND", b""))   # a white band behind the mirror's stalk
open(sys.argv[1], "wb").write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", W, H, 8, 6, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(rows)) + chunk(b"IEND", b""))
def bar(name, *rects):   # white bars (x0, x1, y0, y1) on a clear picture: a wiper's blade
    def row(y):
        line = bytearray(clear * W)
        for x0, x1, y0, y1 in rects:
            if y0 <= y < y1: line[x0 * len(white):x1 * len(white)] = white * (x1 - x0)
        return bytes(line)
    rows = b"".join(b"\0" + row(y) for y in range(H))
    open(sys.argv[1].replace("car.png", name), "wb").write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", W, H, 8, 6, 0, 0, 0))
        + chunk(b"IDAT", zlib.compress(rows)) + chunk(b"IEND", b""))
yellow = b"\xff\xff\0\xff"   # <car>_mask.png: the left side's block is a lit gauge
open(sys.argv[1].replace("car.png", "car_mask.png"), "wb").write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", W, H, 8, 6, 0, 0, 0))
    + chunk(b"IDAT", zlib.compress(b"".join(b"\0" + (clear * 112 + yellow * 200 + clear * (W - 312) if 400 <= y < 500 else clear * W) for y in range(H)))) + chunk(b"IEND", b""))
bar("parked.png", (720, 860, 296, 305), (810, 815, 423, 428))   # to the right of the pivot (672, 300), and a speck over the CD's dash
bar("key.png", (668, 677, 160, 401))      # over it, its root down behind the dash
bar("car_body.png", (112, 212, 400, 500))  # the left half of the left side's block is the car's paint
PY
# name mode screen fov art(0/1) mirror artname blade(0/1) hide car
run() {
  mkdir -p "$work/$1"
  printf 'profile=%s\npsx_dir=\nfov_adjust=%s\n' "$2" "$4" > "$work/$1/port.cfg"
  printf 'fov_adjust=%s\nrender_scale=1\n' "$4" > "$work/$1/$2.cfg"
  [ -z "${paint:-}" ] || printf 'extra_liveries=1\ncar_paint=%s\n' "$paint" >> "$work/$1/$2.cfg"
  [ "$2" != restomod ] || printf 'wipers=1\n' >> "$work/$1/$2.cfg"   # off by default: the blade checks need them on
  if [ "$5" = 1 ]; then
    mkdir -p "$work/$1/dash_wide"
    for f in "$original"/SIMDATA/CARFAMS/*.CFM; do
      s=$(basename "$f" .CFM); cp "$work/art/dash_wide/${7:-car}.png" "$work/$1/dash_wide/$s.png"
      [ -z "${6:-}" ] || printf 'mirror=%s\n' "$6" > "$work/$1/dash_wide/$s.txt"
      [ -z "${9:-}" ] || printf 'hide=%s\n' "$9" >> "$work/$1/dash_wide/$s.txt"
      [ -z "${paint:-}" ] || cp "$work/art/dash_wide/car_body.png" "$work/$1/dash_wide/${s}_body.png"
      [ -z "${mask:-}" ] || cp "$work/art/dash_wide/car_mask.png" "$work/$1/dash_wide/${s}_mask.png"
      [ -z "${8:-}" ] || { printf 'wiper=672 300\n' >> "$work/$1/dash_wide/$s.txt"
                           cp "$work/art/dash_wide/parked.png" "$work/$1/dash_wide/${s}_wiper.png"
                           cp "$work/art/dash_wide/key.png" "$work/$1/dash_wide/${s}_wiper1.png"; }
    done
  fi
  TNFS_SCREEN=$3 TNFS_LIGHT_TIME=${light:-day} TNFS_WEATHER=${weather:-clear} TNFS_WIPER_FRACTION=${fraction:-} TNFS_VIEW=0 TNFS_AUTOPILOT=1 TNFS_FRAMES=1 TNFS_DASH_WIDE=${shipped-$work/none} SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy \
    "$bin" --data "$original" --user "$work/$1" ${mods:+--mods "$mods"} --drive CL1 --car ${10:-3} --node 30 --screenshot "$work/$1.ppm" > "$work/$1.log" 2>&1 || { echo "FAIL: $1 did not run"; tail -5 "$work/$1.log"; exit 1; }
}
run wide       restomod 21:9 0 1
shipped=; run shipped restomod 21:9 0 0; unset shipped   # no file of the player's: the game's own art (data/dash_wide)
run plain      restomod 21:9 0 0
paint=444444444444; run painted restomod 21:9 0 1; paint=   # every car in its third catalogue colour
# a mod's dash (here the CD's own files under another name of folder): the game's art is for the CD's, so it stays off
mkdir -p "$work/mod/SIMDATA/DASH"
cp "$original"/SIMDATA/DASH/*DH.FSH "$work/mod/SIMDATA/DASH/" || { echo "FAIL: no dash files to copy"; exit 1; }
mods=$work/mod
shipped=; run modded restomod 21:9 0 0; unset shipped
run moddedplain restomod 21:9 0 0
mods=
run moved      restomod 21:9 0 1 '500 130'
run small      restomod 21:9 0 1 '500 130 90'
run narrow     restomod 4:3  0 1
run narrowbare restomod 4:3  0 0
run stock      stock    21:9 0 1
run stockbare  stock    21:9 0 0
run fov        restomod 21:9 20 1
run fovbare    restomod 21:9 20 0
run fovmirror  restomod 21:9 20 1 '500 130'
run fovlow     restomod 21:9 -10 1
run fovlowbare restomod 21:9 -10 0
run stalk      restomod 21:9 0 1 '' back
run stalkmoved restomod 21:9 0 1 '500 130' back
run hidden     restomod 21:9 0 1 '' car '' '800 415 830 415 830 435 800 435'
run nine       restomod 21:9 0 1 '' car '' ''                2
run ninehide   restomod 21:9 0 1 '' car '' '800 415 830 415 830 435 800 435' 2
run blade      restomod 21:9 0 1 '' car 1
weather=rain
fraction=0;   run bladerest restomod 21:9 0 1 '' car 1
fraction=1;   run bladetop  restomod 21:9 0 1 '' car 1
fraction=0.5; run bladehalf restomod 21:9 0 1 '' car 1
fraction=;    run rainart  restomod 21:9 0 1 '' car
weather=
light=night; run night restomod 21:9 0 1
mask=1; run nightlit restomod 21:9 0 1; mask=
light=
mask=1; run daymask restomod 21:9 0 1; mask=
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
check(box("shipped", 0, 100, 1120, 480) != box("plain", 0, 100, 1120, 480), "the game's own art did not show")
check(W == 1120, "the 21:9 frame is %d wide" % W)
# the white block: art rows 400..499 are the frame's 329..428, its columns 112..311 the frame's 0..199
white, bare = box("wide", 10, 340, 190, 420), box("plain", 10, 340, 190, 420)
check(min(white) > 200, "the art's white block is not at the frame's left side")
check(white != bare, "the art changed nothing")
# <car>_body.png: the art's paint there takes the car's chosen colour, the rest of the art keeps its own
painted = box("painted", 10, 340, 90, 420)
check(min(painted) < 200 and painted != box("plain", 10, 340, 90, 420), "the art's body did not take the car's paint")
check(min(box("painted", 110, 340, 190, 420)) > 200, "the paint went past the art's body mask")
check(ppm("modded") == ppm("moddedplain"), "the game's art shows round a mod's dash")
# the glass under the CD dash's top line: the race shows there, not an undrawn (black) band
low = box("wide", 0, 440, 100, 476)
check(sum(1 for i in range(0, len(low), 3) if max(low[i:i + 3]) > 8) > len(low) // 6, "the glass below the dash's top line is black")
# the map's box over the art: its see-through back is the art (here flat, so one shade under the map's lines and marks), not the CD's dash (its vents)
def commonest(n):
    p = box(n, 1010, 400, 1090, 450)
    px = [p[i:i + 3] for i in range(0, len(p), 3)]
    return max(px.count(c) for c in set(px)) / len(px)
check(commonest("wide") > 0.6 and commonest("plain") < 0.4, "the map's box does not show the art behind it (%.2f, %.2f)" % (commonest("wide"), commonest("plain")))
# mirror=500 130: the mirror's centre at the art's x 500 (the frame's 388), its top at the art's row 130 (the frame's 59)
check(box("moved", 340, 62, 436, 100) != box("wide", 340, 62, 436, 100), "the mirror is not at the file's place")
# a third number: the picture's width
check(box("small", 340, 62, 436, 100) != box("moved", 340, 62, 436, 100), "the file's width does not size the mirror")
check(box("moved", 980, 62, 1100, 100) != box("wide", 980, 62, 1100, 100), "the mirror is still at the right edge")
# the mirror the CD art cuts at the screen's right side has a border there as on its left, and its stalk stands over its middle
def stalk(n, x0, x1, y0, y1):
    W, H, p = ppm(n)
    xs = [x for y in range(y0, y1) for x in range(x0, x1) if max(p[(y * W + x) * 3:(y * W + x) * 3 + 3]) < 24]
    return (min(xs) + max(xs) + 1) / 2 if xs else None
check(box("plain", 1119, 80, 1120, 125) == box("plain", 902, 80, 903, 125), "the mirror has no right border")
for n, x0, x1, y0, want in (("stalk", 902, 1120, 44, 1011), ("stalkmoved", 260, 520, 65, 388)):
    at = stalk(n, x0, x1, y0, y0 + 10)
    check(at is not None and abs(at - want) <= 2, "%s: the stalk is not over the mirror's middle (%s, %d)" % (n, at, want))
# the body's top edge is one line: the halves and the middle drawn across the gap between them
def top_of(n, x, y0):
    W, H, p = ppm(n)
    return next((y for y in range(y0, H) if min(p[(y * W + x) * 3:(y * W + x) * 3 + 3]) < 200), None)
tops = sorted({top_of("stalkmoved", x, 80) for x in list(range(292, 370)) + list(range(406, 484))})
check(len(tops) == 1, "the mirror's top edge is at more than one height: %s" % tops)
# the art's wiper blade: parked (art 720..860, 300: the frame's 608..748, 229) when it is dry or at rest, the key turned on
# its pivot (the frame's 560, 229) as the sweep goes: up at the top, along the diagonal halfway
def white(n, x, y): return min(box(n, x, y, x + 1, y + 1)) > 200
PARKED, TOP, HALF = (700, 229), (560, 139), (624, 165)
for n, on in (("blade", PARKED), ("bladerest", PARKED), ("bladetop", TOP), ("bladehalf", HALF)):
    for at in (PARKED, TOP, HALF):
        check(white(n, *at) == (at == on), "%s: the blade is %s at %s" % (n, "not" if at == on else "also", at))
check(box("bladetop", 560, 310, 561, 311) == box("bladerest", 560, 310, 561, 311), "the dash does not hide the sweeping blade's root")
# where the parked picture lies the CD's dash is not shown while the blade sweeps (its own blade lies there), and it is beside it
check(box("bladetop", 700, 354, 701, 355) != box("rainart", 700, 354, 701, 355), "the CD's dash shows under the parked blade while it sweeps")
check(box("bladetop", 730, 354, 731, 355) == box("rainart", 730, 354, 731, 355), "the CD's dash is gone beside the parked blade")
# a hide= box: the CD's picture is not shown in it, and is beside it
check(box("hidden", 700, 354, 701, 355) != box("wide", 700, 354, 701, 355), "the CD's dash shows in a hide= box")
check(box("hidden", 740, 354, 741, 355) == box("wide", 740, 354, 741, 355), "the CD's dash is gone beside a hide= box")
# hide= alone, dry: the 911's own parked blades (the mask's) stay; the two pictures differ in the box alone
def outside(a, b, x0, y0, x1, y1):
    W, H, p = ppm(a)
    q = ppm(b)[2]
    return sum(1 for y in range(H) for x in range(W) if not (x0 <= x < x1 and y0 <= y < y1) and p[(y * W + x) * 3:(y * W + x) * 3 + 3] != q[(y * W + x) * 3:(y * W + x) * 3 + 3])
check(outside("nine", "ninehide", 684, 336, 724, 376) == 0, "a hide= line changes the 911 away from its box (%d pixels)" % outside("nine", "ninehide", 684, 336, 724, 376))
# the middle is the CD's dash at its size: the 4:3 frame's, 240 columns in and 25 rows down
check(box("wide", 440, 425, 640, 470) == box("narrow", 200, 400, 400, 445), "the middle is not the 4:3 dash at its own size")
# the field of view zooms the dash about the frame's bottom middle: at +20 (as at +10) the art is shrunk until it shows whole, so the left block (frame 0..199,
# 329..428 at the default view) is at 93..259, 354..437; at -10 it is grown (x1.24) and cut, at 0..113, 293..416
check(min(box("fov", 100, 362, 250, 430)) > 200, "fov +20: the art's left block is not where the shrunk dash puts it")
check(box("fov", 20, 362, 80, 420) == box("fovbare", 20, 362, 80, 420) or min(box("fov", 20, 362, 80, 420)) <= 200, "fov +20: the art is still at the default view's place")
check(min(box("fovlow", 10, 300, 100, 325)) > 200, "fov -10: the art's left block is not where the grown dash puts it")
check(min(box("wide", 10, 300, 100, 325)) <= 200, "the check above holds at the default view too")
# a mirror the art places hangs from the zoomed roof: lower, toward the middle and smaller
check(box("fovmirror", 340, 62, 436, 100) == box("fov", 340, 62, 436, 100), "fov +20: the art's mirror is still at the default view's place")
check(box("fovmirror", 370, 130, 470, 180) != box("fov", 370, 130, 470, 180), "fov +20: the art's mirror did not follow the dash")
# one the art does not place stays at the right edge
for n in ("fov", "fovlow"):
    check(box(n, 1119, 80, 1120, 125) == box("wide", 1119, 80, 1120, 125), "%s: the mirror moved" % n)
# <car>_mask.png: at night what it marks lit keeps its own light, the rest of the art takes the night's; by day it changes nothing
check(max(box("night", 10, 340, 190, 420)) < 200, "the art's block is not tinted at night")
lit = box("nightlit", 10, 340, 190, 420)
check(min(lit[0::3]) > 200 and min(lit[1::3]) > 150, "the mask's lit block does not glow at night")   # the gauges' own light
check(box("nightlit", 960, 410, 1100, 440) == box("night", 960, 410, 1100, 440), "the mask changed the art it does not mark")
check(ppm("daymask") == ppm("wide"), "the mask changed the picture by day")
for a, b, what in (("narrow", "narrowbare", "4:3"), ("stock", "stockbare", "Stock")):
    check(ppm(a) == ppm(b), "the art changed the picture at " + what)
sys.exit(bad)
PY
grep -q "wide dash: " "$work/wide.log" || { echo "FAIL: the log does not name the art"; exit 1; }
grep -q "wide dash: " "$work/shipped.log" || { echo "FAIL: the log does not name the game's own art"; exit 1; }
echo "dash_wide_game: ok" && rm -rf "${work:?}"
