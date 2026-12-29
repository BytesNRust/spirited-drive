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
printf '# tnfs track light 2\ntrack AL1\ntunnel 10 20 gradient 0\n\ntime B\n  sun 150 50 55\n  tunnel_look 70\n  tunnel_look 16 18 200 ff0000\n  brightness 0 19 200\n  rows 90 119 250 250 250 250 250 250 250 250 250 250 250\n' > "$work/light/track_light/AL1.txt"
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
for node, point, want in ((5, 0, 10), (5, 10, 30), (30, 0, 30), (30, 5, 35), (60, 3, 63), (80, 9, 89), (100, 4, 250), (110, 0, 250), (15, 0, 21), (17, 0, (68, 0, 0))):
    px = int(x + (node + 0.5) * w / 120)
    py = int(y + (order.index(point) + 0.5) * h / 11)
    got = tuple(rows[py][px * 3:px * 3 + 3])
    if got != (want if isinstance(want, tuple) else (want, want, want)):
        print(f"node {node} point {point}: {got}, want {want}")
        bad = 1
for edge in (10, 21):   # the tunnel's mouths: a purple line down the whole band
    px = int(x + edge * w / 120)
    for row in (0, 5, 10):
        got = tuple(rows[int(y + (row + 0.5) * h / 11)][px * 3:px * 3 + 3])
        if got != (150, 110, 220):
            print(f"no line at node {edge}, row {row}: {got}")
            bad = 1
sys.exit(bad)
PY

studio "$start,ui-at:light_band,0.5,light-idle:600,light-rows" || fail "the click: $(tail -3 "$work/log")"
node=$(grep '^light rows:' "$work/log" | awk '{ print $4 }')
[ "${node:-0}" -ge 59 ] && [ "${node:-0}" -le 61 ] || fail "a click in the middle of the band did not take the photo there: node $node"

# a click in a tunnel with Look opens the Tunnels tab on its row, a stretch's own row first; outside a tunnel, or with a brush, it does not
marked() {   # marked STEPS NAME: the Tunnels row marked after the steps ("" none)
    studio "$start,$1,light-idle:600,layout-settled:30,ui-rect:$2"
    grep -q "^ui rect: $2 " "$work/log"
}
marked "ui-click:tab_rows,ui-at:light_band,0.104" tunnel_marked_0 || fail "a click in the tunnel did not open Tunnels on its row: $(tail -3 "$work/log")"
marked "ui-click:tab_rows,ui-at:light_band,0.142" tunnel_marked_1 || fail "a click on a stretch of its own did not mark that row: $(tail -3 "$work/log")"
marked "ui-click:tab_rows,ui-at:light_band,0.5" tunnel_marked_0 && fail "a click outside every tunnel marked a row"
marked "ui-click:tab_rows,ui-click:light_brush_lighten,ui-at:light_band,0.104" tunnel_marked_0 && fail "a brush's click left the tab it was on"

# painting inside a tunnel writes what it writes outside: the row's offsets, not the tunnel's
cp "$work/light/track_light/AL1.txt" "$work/AL1.keep"
studio "$start,ui-click:light_brush_flatten,ui-at:light_brush_value,1.0,ui-span:light_band,0.09,0.15,light-idle:600,ui-click:save,light-idle:600" || fail "the stroke in the tunnel: $(tail -3 "$work/log")"
grep -q '^  paint 15 225 0 0 0 0 0 0 0 0 0 0$' "$work/light/track_light/AL1.txt" || fail "node 15 in the tunnel was not taken to 255 from the row's 30: $(grep '^  paint 15 ' "$work/light/track_light/AL1.txt")"
cp "$work/AL1.keep" "$work/light/track_light/AL1.txt"

# the brush: Flatten to 255 dragged along the middle row (point C), then Save: paint lines for the nodes under the drag alone, the difference from the light that was there
cp "$work/light/track_light/AL1.txt" "$work/AL1.before"
brush="$start,ui-click:light_brush_flatten,ui-at:light_brush_value,1.0,ui-span:light_band,0.25,0.75,light-idle:600"
studio "$brush,ui-click:save,light-idle:600" || fail "the flatten stroke: $(tail -3 "$work/log")"
file="$work/light/track_light/AL1.txt"
grep -q '^  paint 60 195 0 0 0 0 0 0 0 0 0 0$' "$file" || fail "node 60 was not taken to 255 (made 60): $(grep -c '^  paint' "$file") paint lines"
grep -q '^  paint 45 210 0 0 0 0 0 0 0 0 0 0$' "$file" || fail "node 45 was skipped by the drag"
grep -q '^  paint 100 ' "$file" && fail "a node past the drag was painted"
grep -q '^  paint 10 ' "$file" && fail "a node before the drag was painted"
cp "$file" "$work/AL1.painted"
# undo: a second stroke and Undo (the button, then Cmd+Z) leave the first one alone; Undo of the only stroke leaves the file as it was
second="ui-span:light_band,0.8,0.9,light-idle:600"
for undo in ui-click:undo key:cmd-z; do
    cp "$work/AL1.before" "$file"
    studio "$brush,$second,$undo,light-idle:600,ui-click:save,light-idle:600" || fail "$undo: $(tail -3 "$work/log")"
    cmp -s "$file" "$work/AL1.painted" || fail "$undo after two strokes did not leave the first: $(diff "$work/AL1.painted" "$file" | head -3)"
done
cp "$work/AL1.before" "$file"
studio "$brush,ui-click:undo,light-idle:600,ui-click:save,light-idle:600" || fail "undo of the only stroke: $(tail -3 "$work/log")"
cmp -s "$file" "$work/AL1.before" || fail "undo of the only stroke left: $(diff "$work/AL1.before" "$file" | head -3)"

# Smooth: a stroke across the edge of the Rows line (node 90, 89 beside 250) blurs it along the road: the two nodes at the edge meet, the ones further on are level and stay unpainted
cp "$work/AL1.before" "$file"
studio "$start,ui-click:light_brush_smooth,ui-span:light_band,0.72,0.78,light-idle:600,ui-click:save,light-idle:600" || fail "the smooth stroke: $(tail -3 "$work/log")"
grep -q '^  paint 89 6[0-9] ' "$file" || fail "node 89 was not lifted towards the 250 beside it: $(grep '^  paint 8[89]' "$file" | head -2)"
grep -q '^  paint 90 -6[0-9] ' "$file" || fail "node 90 was not brought down towards the 89 beside it: $(grep '^  paint 9[01]' "$file" | head -2)"
grep -q '^  paint 80 ' "$file" && fail "a level stretch was painted by Smooth"
grep -q '^  paint 100 ' "$file" && fail "a node past the drag was painted by Smooth"

# Copy retouches to...: Day's paint and Rows lines at Night; one made otherwise there asks first, and the menu says so
cp "$work/AL1.painted" "$file"
copy="$start,ui-click:light_paint_copy,ui-click:paint_copy_Night,light-idle:600"
studio "$copy,ui-click:save,light-idle:600" || fail "copy paint: $(tail -3 "$work/log")"
night() { sed -n '/^time N/,$p' "$file"; }
night | grep -q '^  paint 60 195 0 0 0 0 0 0 0 0 0 0$' || fail "the paint did not reach Night: $(night | head -5)"
grep -c '^  paint 60 ' "$file" | grep -qx 2 || fail "Day lost its paint"
for answer in replace skip; do
    sed -i.bak '/^time N/,$s/^  paint 60 195 /  paint 60 100 /' "$file"
    studio "$copy,ui-click:copy_$answer,light-idle:600,ui-click:save,light-idle:600" || fail "copy paint, $answer: $(tail -3 "$work/log")"
    want=195
    [ "$answer" = skip ] && want=100
    night | grep -q "^  paint 60 $want " || fail "copy paint, $answer: $(night | grep -m1 '^  paint 60 ')"
done
studio "$copy,ui-click:copy_replace,light-idle:600,ui-click:save,light-idle:600" || fail "copy paint, replace again: $(tail -3 "$work/log")"
night | grep -q '^  rows 90 119 250 ' || fail "the Rows line did not go with the paint: $(night | head -5)"
menu="$start,ui-click:light_paint_copy,patience:5"
studio "$menu,ui-rect:paint_copy_has_Night" || fail "the menu does not say Night has it: $(tail -3 "$work/log")"
sed -i.bak '/^time N/,$s/^  rows 90 119 250 /  rows 90 119 100 /' "$file"
studio "$menu,ui-rect:paint_copy_differs_Night" || fail "the menu does not say Night differs: $(tail -3 "$work/log")"
# Rows lines alone are retouches too; with neither the button does nothing
cp "$work/AL1.before" "$file"
studio "$copy,ui-click:save,light-idle:600" || fail "copy the Rows lines alone: $(tail -3 "$work/log")"
night | grep -q '^  rows 90 119 250 ' || fail "the Rows line alone did not reach Night: $(night | head -5)"

# the brush's footprint under the pointer: over node 30, ±2 nodes of the 120 on the band, one row of the eleven
studio "$start,ui-click:light_brush_lighten,ui-hover:light_band,0.2542,patience:5,ui-rect:light_band,ui-rect:light_brush_footprint" || fail "the footprint: $(tail -3 "$work/log")"
awk '$1 == "ui" && $3 == "light_band" { x = $4; y = $5; w = $6 } $1 == "ui" && $3 == "light_brush_footprint" { fx = $4; fy = $5; fw = $6; fh = $7; seen = 1 }
     function near(a, b) { return a - b <= 2 && b - a <= 2 }
     END { exit !(seen && near(fx, x + 28 * w / 120) && near(fw, 5 * w / 120) && near(fy, y + 5 * 13) && near(fh, 13)) }' "$work/log" || fail "the footprint is not where the brush reaches: $(grep '^ui rect' "$work/log")"
cp "$work/AL1.painted" "$file"

# Erase over the same cells takes every line out again
studio "$start,ui-click:light_brush_erase,ui-span:light_band,0.2,0.8,light-idle:600,ui-click:save,light-idle:600" || fail "the erase stroke: $(tail -3 "$work/log")"
grep -q '^  paint ' "$file" && fail "Erase left paint: $(grep -m3 '^  paint' "$file")"
grep -q '^  brightness 0 19 200$' "$file" || fail "the other lines of the file did not stay"

# Select: a stretch of point C (nodes 30..41) copied and pasted from node 65 on: the pasted cells equal the copied ones, from cells nobody painted; keys and buttons alike; each action is one Undo
sel="$start,ui-click:light_select,ui-span:light_band,0.254,0.346,light-idle:600"
for how in "key:cmd-c,ui-at:light_band,0.546,light-idle:600,key:cmd-v" "ui-click:light_clip_copy,ui-at:light_band,0.546,light-idle:600,ui-click:light_clip_paste"; do
    cp "$work/AL1.before" "$file"
    studio "$sel,$how,light-idle:600,ui-click:save,light-idle:600" || fail "copy and paste ($how): $(tail -3 "$work/log")"
    for n in 65 76; do grep -q "^  paint $n -35 0 0 0 0 0 0 0 0 0 0$" "$file" || fail "$how: node $n is not the copied 30..41: $(grep "^  paint $n " "$file")"; done
    grep -q '^  paint 77 \|^  paint 30 ' "$file" && fail "$how: pasted past the stretch or over the source"
done
cp "$work/AL1.before" "$file"
studio "$sel,key:cmd-c,ui-at:light_band,0.546,light-idle:600,key:cmd-v,light-idle:600,key:cmd-z,light-idle:600,ui-click:save,light-idle:600" || fail "undo of a paste: $(tail -3 "$work/log")"
cmp -s "$file" "$work/AL1.before" || fail "one undo did not take the paste back: $(diff "$work/AL1.before" "$file" | head -3)"
# the copy survives a change of the time of day
studio "$sel,key:cmd-c,ui-click:time_N,light-idle:600,layout-settled:30,ui-at:light_band,0.546,light-idle:600,key:cmd-v,light-idle:600,ui-click:save,light-idle:600" || fail "paste at Night: $(tail -3 "$work/log")"
night | grep -q '^  paint 65 ' || fail "Day's copy was not pasted at Night: $(night | head -4)"
sed -n '1,/^time N/p' "$file" | grep -q '^  paint ' && fail "the paste at Night painted Day"
# Cut: the copy, and the light without the retouches: the Rows line (nodes 90..119, 250) gives point C back to the made light, the other points keep it
cp "$work/AL1.before" "$file"
studio "$start,ui-click:light_select,ui-span:light_band,0.754,0.796,light-idle:600,key:cmd-x,light-idle:600,ui-at:light_band,0.046,light-idle:600,key:cmd-v,light-idle:600,ui-click:save,light-idle:600" || fail "cut: $(tail -3 "$work/log")"
grep -q '^  rows 90 90 90 250 250 250 250 250 250 250 250 250 250$' "$file" || fail "cut: point C of node 90 was not given back to the made light: $(grep '^  rows' "$file" | head -3)"
grep -q '^  rows 96 119 250' "$file" || fail "cut: the Rows line past the stretch is gone"
grep -q '^  paint 5 ' "$file" || fail "cut: what was cut was not pasted at node 5"
# Delete: a drag on the ruler marks all the rows, so the Rows line loses those nodes; the key and the button; one undo
for how in key:Delete key:Backspace ui-click:light_clip_delete; do
    cp "$work/AL1.before" "$file"
    studio "$start,ui-click:light_select,ui-span:light_ruler,0.754,0.846,light-idle:600,$how,light-idle:600,ui-click:save,light-idle:600" || fail "delete ($how): $(tail -3 "$work/log")"
    grep -q '^  rows 102 119 250' "$file" && ! grep -q '^  rows 90 ' "$file" || fail "$how: the Rows line was not cut back: $(grep '^  rows' "$file" | head -3)"
done
# Esc drops the selection: Delete then does nothing
cp "$work/AL1.before" "$file"
studio "$start,ui-click:light_select,ui-span:light_ruler,0.754,0.846,light-idle:600,key:Escape,light-idle:600,key:Delete,light-idle:600,ui-click:save,light-idle:600" || fail "Esc: $(tail -3 "$work/log")"
cmp -s "$file" "$work/AL1.before" || fail "Delete after Esc changed the file"

# the toolbox: one strip of square icon buttons in this order, the clip ones too (shaded without a selection), each saying on hover what it is
tools="light_brush_look light_select light_brush_lighten light_brush_darken light_brush_flatten light_brush_smooth light_brush_erase light_clip_cut light_clip_copy light_clip_paste light_clip_delete"
steps=$start; for t in $tools; do steps="$steps,ui-rect:$t"; done
studio "$steps" || fail "the toolbox: $(tail -3 "$work/log")"
awk -v tools="$tools" 'BEGIN { n = split(tools, want, " ") } $1 == "ui" && $2 == "rect:" { x[$3] = $4; y[$3] = $5; w[$3] = $6; h[$3] = $7 }
     END { for (i = 1; i <= n; i++) { t = want[i]; if (!(t in x) || w[t] != h[t] || w[t] != w[want[1]] || y[t] != y[want[1]] || (i > 1 && x[t] < x[want[i - 1]] + w[t])) exit 1 } }' "$work/log" || fail "the tools are not one strip of square buttons in order: $(grep '^ui rect' "$work/log")"
for t in "light_brush_look:Look" "light_select:Select" "light_brush_lighten:Lighten" "light_brush_smooth:Smooth" "light_clip_copy:Copy (Cmd+C)" "light_clip_paste:Paste (Cmd+V)"; do
    studio "$start,ui-tip:${t%%:*}" || fail "hover ${t%%:*}: $(tail -3 "$work/log")"
    grep -qF "ui tip: ${t%%:*}: ${t#*:}" "$work/log" || fail "${t%%:*} does not say what it is: $(grep '^ui tip' "$work/log")"
done
# a click elsewhere in the window takes the keys from the band: Delete then does nothing
cp "$work/AL1.before" "$file"
studio "$start,ui-click:light_select,ui-span:light_ruler,0.754,0.846,light-idle:600,ui-click:light_tool_name,light-idle:600,key:Delete,light-idle:600,ui-click:save,light-idle:600" || fail "keys away from the band: $(tail -3 "$work/log")"
cmp -s "$file" "$work/AL1.before" || fail "Delete after a click outside the band changed the file"

[ "$failures" -eq 0 ] && echo "editor_light_band_window: ok"
exit "$failures"
