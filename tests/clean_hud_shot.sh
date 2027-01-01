#!/bin/sh
# #417: Restomod '26's "Right panel" Clear map and "Rev counter" Hidden, in the chase view of a CD track (TR5, day), against the same shot with nothing set and against the
# 3D alone (TNFS_NO_HUD): the rev counter's square is the 3D's very pixels, the map's is the 3D's darkened by the circle (map_disc.h) with the road line, the car dots and their
# shadow on it, its corners the 3D's very pixels; the top bar as before;
# Box and Dial written out give the default picture, pixel for pixel. At 16:9 and 21:9 the clear map's circle is at 4:3's height (the rev counter's, the same in every format). usage: clean_hud_shot.sh TNFS REPO WORK [DATA]   (needs the CD's data)
set -u
TNFS=$1 REPO=$2 WORK=$3 DATA=${4:-$2/original}
mkdir -p "$WORK"
WORK=$(mktemp -d "$WORK/run.XXXXXX")
trap 'rc=$?; if [ "$rc" -ne 0 ] && [ "${TNFS_KEEP_RUN:-0}" = 1 ]; then echo "kept: $WORK" >&2; else find "$WORK" -delete; fi' EXIT
shot() {   # NAME NO_HUD SETTINGS-LINES...
    name=$1 nohud=$2
    shift 2
    mkdir -p "$WORK/$name/user" "$WORK/$name/mods"
    . "$(dirname "$0")/../tools/capture_preset.sh" && capture_preset_files "$WORK/$name/user" && printf 'light_effects=1\n' >> "$WORK/$name/user/port.cfg"
    for line in "$@"; do printf '%s\n' "$line"; done >> "$WORK/$name/user/restomod.cfg"
    env TNFS_AUTOPILOT=1 TNFS_FRAMES=1 TNFS_WEATHER=clear TNFS_VIEW=3 TNFS_LIGHT_TIME=day TNFS_START_NODE=5 TNFS_NO_HUD="$nohud" TNFS_NO_SEND=1 \
        SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy SDL_AUDIODRIVER=dummy \
        "$TNFS" --data "$DATA" --user "$WORK/$name/user" --mods "$WORK/$name/mods" --drive TR5 --node 200 --screenshot "$WORK/$name.ppm" > "$WORK/$name.out" 2>&1 || { cat "$WORK/$name.out" >&2; echo "FAIL: the game failed" >&2; exit 1; }
}
shot default 0
shot written 0 dash_box=map tach=dial
shot clean 0 dash_box=clear tach=hidden
shot nohud 1
for f in 16:9 21:9; do
    shot "clean_${f%:9}" 0 format=$f dash_box=clear tach=hidden
    shot "nohud_${f%:9}" 1 format=$f
done
python3 -I - "$WORK" <<'PY' || exit 1
import sys
def rd(name):
    d = open(sys.argv[1] + "/" + name + ".ppm", "rb").read()
    head = d.split(b"\n", 3)
    w, h = map(int, head[1].split())
    return w, h, head[3]
def box(px, w, h, fx0, fy0, fx1, fy1):   # a box as fractions of the picture
    x0, y0, x1, y1 = int(fx0 * w), int(fy0 * h), int(fx1 * w), int(fy1 * h)
    return [px[(y * w + x) * 3:(y * w + x) * 3 + 3] for y in range(y0, y1) for x in range(x0, x1)]
def equal(a, b): return sum(1 for x, y in zip(a, b) if x == y) / len(a)
w, h, default = rd("default")
_, _, written = rd("written")
_, _, clean = rd("clean")
_, _, nohud = rd("nohud")
assert default == written, "Map and Dial written out are not the default picture"
TOP, TACH, MAP = (0, 0, 1, 0.06), (0.015, 0.6, 0.27, 0.92), (0.81, 0.64, 0.99, 0.93)
assert equal(box(clean, w, h, *TOP), box(default, w, h, *TOP)) > 0.99, "the top bar changed"
assert equal(box(default, w, h, *TACH), box(nohud, w, h, *TACH)) < 0.6, "no rev counter in the default shot"
assert equal(box(clean, w, h, *TACH), box(nohud, w, h, *TACH)) > 0.99, "the rev counter is still there"
assert equal(box(default, w, h, *MAP), box(nohud, w, h, *MAP)) < 0.5, "no map in the default shot"
m = equal(box(clean, w, h, *MAP), box(nohud, w, h, *MAP))
assert 0.15 < m < 0.55, "the clear map: %.3f of its square is the 3D" % m
CORNER = (0.81, 0.64, 0.825, 0.66)   # outside the circle
assert equal(box(clean, w, h, *CORNER), box(nohud, w, h, *CORNER)) > 0.99, "the clear map's corner is not the 3D's"
both = [(sum(a), sum(b)) for a, b in zip(box(clean, w, h, *MAP), box(nohud, w, h, *MAP)) if a != b]
dark = sum(1 for a, b in both if a < b) / len(both)
assert dark > 0.8, "the circle does not darken the 3D: %.3f of the changed pixels" % dark
def circle_middle(a, b):   # the height (a fraction) of the middle of what the clear map changes at the lower right, under the cars' road
    w, h, one = rd(a)
    _, _, two = rd(b)
    rows = [y for y in range(h // 2, h) if one[(y * w + w * 3 // 4) * 3:(y + 1) * w * 3] != two[(y * w + w * 3 // 4) * 3:(y + 1) * w * 3]]
    return (rows[0] + rows[-1]) / 2 / h
at43 = circle_middle("clean", "nohud")
for f in ("16", "21"):
    at = circle_middle("clean_" + f, "nohud_" + f)
    assert abs(at - at43) < 0.008, "%s:9: the clear map's middle is at %.3f of the height, at 4:3 %.3f" % (f, at, at43)
print("clean_hud_shot: ok, the clear map's square is %.1f%% the 3D's own, %.0f%% of the rest darker" % (100 * m, 100 * dark))
PY
