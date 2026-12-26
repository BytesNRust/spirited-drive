#!/bin/sh
# The pedals and wheel readout in a race: off by default, Restomod's "pedals_hud=1" draws it at the left of the picture and nowhere else, Stock never does.
# usage: pedals_hud_shot.sh TNFS REPO WORK [DATA]   (needs the CD's data)
set -u
TNFS=$1 REPO=$2 WORK=$3 DATA=${4:-$2/original}
mkdir -p "$WORK"
WORK=$(mktemp -d "$WORK/run.XXXXXX")
trap 'rc=$?; if [ "$rc" -ne 0 ] && [ "${TNFS_KEEP_RUN:-0}" = 1 ]; then echo "kept: $WORK" >&2; else find "$WORK" -delete; fi' EXIT
shot() {   # NAME PROFILE PEDALS_HUD
    mkdir -p "$WORK/$1/user" "$WORK/$1/mods"
    printf 'profile=%s\n' "$2" > "$WORK/$1/user/port.cfg"
    printf 'pedals_hud=%s\n' "$3" > "$WORK/$1/user/$2.cfg"
    env TNFS_WEATHER=clear TNFS_VIEW=3 TNFS_FRAMES=100 TNFS_NO_SEND=1 TNFS_BANDS=0 TNFS_PREF_DIR="$WORK/$1/pref" \
        SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy SDL_AUDIODRIVER=dummy ASAN_OPTIONS=detect_leaks=0 \
        "$TNFS" --data "$DATA" --user "$WORK/$1/user" --mods "$WORK/$1/mods" --drive TR5 --screenshot "$WORK/$1.ppm" > "$WORK/out.txt" 2>&1 ||
        { cat "$WORK/out.txt" >&2; echo "FAIL: $1 did not run" >&2; exit 1; }
}
shot off restomod 0
shot on restomod 1
shot stock_off stock 0
shot stock_on stock 1
cmp -s "$WORK/stock_off.ppm" "$WORK/stock_on.ppm" || { echo "FAIL: Stock drew the readout" >&2; exit 1; }
python3 -I - "$WORK" <<'PY' || exit 1
import sys
def read(name):
    d = open(sys.argv[1] + "/" + name + ".ppm", "rb").read()
    head = d.split(b"\n", 3)
    w, h = map(int, head[1].split())
    return w, h, head[3]
w, h, off = read("off")
_, _, on = read("on")
changed = [(x, y) for y in range(h) for x in range(w) if off[(y * w + x) * 3:(y * w + x) * 3 + 3] != on[(y * w + x) * 3:(y * w + x) * 3 + 3]]
assert changed, "pedals_hud=1 changed nothing in the picture"
assert max(x for x, _ in changed) < 0.15 * w, "the readout is not at the left"
ys = [y for _, y in changed]
assert min(ys) > 0.25 * h and max(ys) < 0.45 * h, "the readout is not between the HUD's top row and the rev counter"
PY
