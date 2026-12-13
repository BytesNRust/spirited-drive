#!/bin/sh
# The Track light window's band under the photo: a cell per node and point, grey as the light the file leaves (the made rows of the fake game's dump, then the `rows` and `brightness` lines),
# and a click on it moves the photo's node. No CD data and no real game: a fake TRI and a fake game, as editor_light_rows.sh.
# usage: editor_light_band.sh EDITOR MAKE_FAKE_TRI
set -u
editor=$1 make_tri=$2
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
export SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy SDL_AUDIODRIVER=dummy
failures=0
fail() { echo "FAIL: $*" >&2; failures=$((failures + 1)); }
mkdir -p "$work/light/track_light" "$work/cd/SIMDATA/MISC" "$work/tmp" "$work/u"
"$make_tri" "$work/cd/SIMDATA/MISC/AL1.TRI" 30 || { echo "FAIL: no fake TRI" >&2; exit 1; }
export TMPDIR="$work/tmp/"
# node n's point p is n + p as made; nodes 0..19 doubled by a brightness line, nodes 90..119 set to 250 by a rows line
printf '# tnfs track light 2\ntrack AL1\ntunnel 10 20\n\ntime B\n  sun 150 50 55\n  brightness 0 19 200\n  rows 90 119 250 250 250 250 250 250 250 250 250 250 250\n' > "$work/light/track_light/AL1.txt"
cat > "$work/fake_game" <<'SH'
#!/bin/sh
shot=
while [ $# -gt 0 ]; do case $1 in --screenshot) shot=$2; shift;; esac; shift; done
cp "$FAKE_PICTURE" "$shot"
[ -z "$TNFS_LIGHT_ROWS_BEFORE" ] || awk 'BEGIN { for (n = 0; n < 120; n++) { printf "node %d", n; for (p = 0; p < 11; p++) printf " %d", n + p; print " 0" } }' > "$TNFS_LIGHT_ROWS_BEFORE"
SH
chmod +x "$work/fake_game"
export FAKE_PICTURE="$work/picture.ppm"
printf 'P6\n1280 960\n255\n' > "$FAKE_PICTURE"
head -c 3686400 /dev/zero | LC_ALL=C tr '\000' '\100' >> "$FAKE_PICTURE"
studio() { steps=$1; shift; "$editor" --game "$work/fake_game" --cd "$work/cd" --light-dir "$work/light" --user "$work/u" --ask light --window 1280x1000 --frames 4 --steps "$steps" "$@" > "$work/log" 2>&1; }
start=light-idle:600,ui-click:time_B,light-idle:600,layout-settled:30

studio "$start,ui-rect:light_band" --shot "$work/band.png" || fail "the band: $(tail -3 "$work/log")"
python3 -I - "$(dirname "$0")/../tools" "$work" <<'PY' || fail "the band's cells are not the light of the file"
import sys
sys.path.insert(0, sys.argv[1])
from rgb_image import Image
line = next(l for l in open(f"{sys.argv[2]}/log").read().splitlines() if l.startswith("ui rect: light_band "))
x, y, w, h = map(float, line.split()[3:7])
rows = Image.open(f"{sys.argv[2]}/band.png").convert("RGB")._rows
order = [10, 9, 8, 7, 6, 0, 1, 2, 3, 4, 5]
bad = 0
for node, point, want in ((5, 0, 10), (5, 10, 30), (30, 0, 30), (30, 5, 35), (60, 3, 63), (80, 9, 89), (100, 4, 250), (110, 0, 250)):
    px = int(x + (node + 0.5) * w / 120)
    py = int(y + (order.index(point) + 0.5) * h / 11)
    got = tuple(rows[py][px * 3:px * 3 + 3])
    if got != (want, want, want):
        print(f"node {node} point {point}: {got}, want {want}")
        bad = 1
sys.exit(bad)
PY

studio "$start,ui-at:light_band,0.5,light-idle:600,light-rows" || fail "the click: $(tail -3 "$work/log")"
node=$(grep '^light rows:' "$work/log" | awk '{ print $4 }')
[ "${node:-0}" -ge 59 ] && [ "${node:-0}" -le 61 ] || fail "a click in the middle of the band did not take the photo there: node $node"

[ "$failures" -eq 0 ] && echo "editor_light_band_window: ok"
exit "$failures"
