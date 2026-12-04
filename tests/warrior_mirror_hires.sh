#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The Warrior's rear mirror (in the cockpit view, on the dash by the wheel) is drawn at the render scale like the other cars' (at the windshield's top): at scale 2 its
# picture is not the 640 one with every pixel doubled (0.13.1: it was, issue 57). Both cars' mirrors are cut from a cockpit shot at render scale 2 and the share of their 2 x 2
# pixel blocks that hold one colour is measured: the doubled picture has all of them, a drawn-at-scale one few.
# Needs the CD's data (original/): the test is only registered when it is there. usage: warrior_mirror_hires.sh TNFS REPO WORK [DATA]
set -u
TNFS=$1 REPO=$2 WORK=$3 DATA=${4:-$2/original}
mkdir -p "$WORK"
WORK=$(mktemp -d "$WORK/run.XXXXXX")
trap 'rc=$?; if [ "$rc" -ne 0 ] && [ "${TNFS_KEEP_RUN:-0}" = 1 ]; then echo "kept: $WORK" >&2; else find "$WORK" -delete; fi' EXIT
mkdir -p "$WORK/user" "$WORK/mods"
printf 'profile=restomod\nrender_scale=2\nunlock_level=1\n' > "$WORK/user/port.cfg"
shot() {   # CAR OUT [SCREEN]
    env ${3:+TNFS_SCREEN=$3} TNFS_AUTOPILOT=1 TNFS_FRAMES=1 TNFS_WEATHER=clear TNFS_VIEW=0 TNFS_LIGHT_TIME=day TNFS_START_NODE=5 TNFS_NO_SEND=1 \
        SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy SDL_AUDIODRIVER=dummy \
        "$TNFS" --data "$DATA" --user "$WORK/user" --mods "$WORK/mods" --drive TR5 --car "$1" --node 200 --screenshot "$2" > "$WORK/run.out" 2>&1 || { cat "$WORK/run.out" >&2; echo "FAIL: the game failed (car $1)" >&2; exit 1; }
}
shot 0 "$WORK/rx7.ppm"
shot 11 "$WORK/warrior.ppm"
shot 11 "$WORK/warrior_16x9.ppm" 16:9
shot 11 "$WORK/warrior_21x9.ppm" 21:9
python3 -I - "$WORK" <<'PY' || exit 1
import sys
w_ = sys.argv[1]
def rd(name):
    d = open(w_ + "/" + name, "rb").read()
    head = d.split(b"\n", 3)
    w, h = map(int, head[1].split())
    return w, h, head[3]
def doubled(px, w, h, box):   # the share of the box's 2 x 2 blocks of one colour; the box as fractions of the picture
    x0, y0, x1, y1 = int(box[0] * w) & ~1, int(box[1] * h) & ~1, int(box[2] * w), int(box[3] * h)
    total = same = 0
    for y in range(y0, y1 - 1, 2):
        for x in range(x0, x1 - 1, 2):
            p = [px[((y + j) * w + x + i) * 3:((y + j) * w + x + i) * 3 + 3] for j in (0, 1) for i in (0, 1)]
            total += 1
            same += all(c == p[0] for c in p)
    return same / total
w, h, rx7 = rd("rx7.ppm")
w2, h2, war = rd("warrior.ppm")
assert (w, h) == (w2, h2) and (w, h) == (1280, 960), (w, h, w2, h2)
ROOF, DASH = (0.86, 0.17, 0.97, 0.245), (0.80, 0.525, 0.925, 0.575)   # the RX-7's mirror at the windshield's top; the Warrior's on the dash
a, b = doubled(rx7, w, h, ROOF), doubled(war, w, h, DASH)
assert a < 0.5, "the RX-7's mirror is the 640 picture doubled (%.2f of its 2 x 2 blocks are one colour): the box is wrong" % a
assert b < 0.5, "the Warrior's mirror is the 640 picture doubled at render scale 2 (%.2f of its 2 x 2 blocks are one colour; the RX-7's: %.2f)" % (b, a)
def comb(px, w, h, box):   # the share of the box's pixels that are an A B A along a row, A != B
    x0, y0, x1, y1 = int(box[0] * w), int(box[1] * h), int(box[2] * w), int(box[3] * h)
    total = teeth = 0
    for y in range(y0, y1):
        for x in range(x0, x1 - 2):
            a_, b_, c_ = (px[(y * w + x + i) * 3:(y * w + x + i) * 3 + 3] for i in range(3))
            total += 1
            teeth += a_ == c_ and a_ != b_
    return teeth / total
for name, box in (("warrior_16x9.ppm", (0.72, 0.575, 0.90, 0.632)), ("warrior_21x9.ppm", (0.67, 0.575, 0.88, 0.632))):
    ww, hh, px = rd(name)
    assert ww > 1280 and hh == 960, (name, ww, hh)
    c = comb(px, ww, hh, box)
    assert c < 0.1, "the Warrior's mirror on %s has a comb (%.2f of its pixels are an A B A; 0.31 and 0.42 with the dash's column repeated, under 0.05 followed)" % (name, c)
print("warrior_mirror_hires: ok")
PY
