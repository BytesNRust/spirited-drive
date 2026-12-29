#!/bin/sh
# The Track light window's Rows grid: the rows the game made (the fake game's dump), a cell dragged writes the node's `rows` line, the list is every node of the road with the photo's one in view, the node column moves the focus, Revert takes the line off,
# "Copy to the next" writes one line over the following nodes and Copy to... takes a line to another time. No CD data and no real game: a fake TRI and a fake game, as editor_light_window.sh.
# usage: editor_light_rows.sh EDITOR MAKE_FAKE_TRI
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
printf '# tnfs track light 2\ntrack AL1\ntunnel 10 20\n\ntime B\n  sun 150 50 55\n' > "$work/light/track_light/AL1.txt"
# the fake track has 30 segments of 4 nodes; the fake game: the picture, and as the made rows node N's point p is N + p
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
studio_at() { "$editor" --game "$work/fake_game" --cd "$work/cd" --light-dir "$work/light" --user "$work/u" --ask light --window "1280x$1" --frames 4 --steps "$2" > "$work/log" 2>&1; }
studio() { studio_at 1000 "$1"; }
start=light-idle:600,ui-click:time_B,ui-click:tab_rows,ui-click:node_p10,light-idle:600
lines() { grep '^rows line:' "$work/log"; }

studio "$start,light-rows" || fail "the flow: $(tail -3 "$work/log")"
grep -q '^light rows: node 10 made yes: 10 11 12 13 14 15 16 17 18 19 20$' "$work/log" || fail "the made rows of the node in focus are not the game's: $(grep '^light rows' "$work/log")"

# Copy to... is there for a node with no line of its own too, shaded, and says why
studio "$start,ui-tip:rows10_copy" || fail "the shaded Copy to: $(tail -3 "$work/log")"
grep -q '^ui tip: rows10_copy: This node has no line of its own' "$work/log" || fail "Copy to... of a node with no line does not say why: $(grep '^ui tip' "$work/log")"

# a cell dragged: one line of the node, the other points the made ones; Revert takes it off
studio "$start,ui-span:rows10_c3,0.5,2.5,light-rows,light-idle:600,ui-click:rows10_revert,light-rows" || fail "the drag flow: $(tail -3 "$work/log")"
set -- $(lines | sed -n 1p | cut -d: -f2)
[ "${1:-}" = 10 ] && [ "${2:-}" = 10 ] && [ "${6:-0}" -gt 13 ] && [ "${3:-}" = 10 ] && [ "${13:-}" = 20 ] || fail "a dragged cell did not write the node's line: $(lines)"
[ "$(lines | wc -l | tr -d ' ')" = 1 ] || fail "Revert left a line, or the drag wrote more than one: $(lines)"

# the node column moves the focus
studio "$start,ui-click:rows13_node,light-rows,light-idle:600,ui-click:rows11_node,light-rows" || fail "the focus flow: $(tail -3 "$work/log")"
[ "$(grep '^light rows:' "$work/log" | awk '{ print $4 }' | tr '\n' ' ')" = "13 11 " ] || fail "a click on a node did not move the focus: $(grep '^light rows' "$work/log")"

# the list is every node of the road: a cell of a node far from the photo's one is edited where it is, without moving the photo there
studio "$start,ui-wheel:rows10_node,1000,light-idle:60,ui-span:rows0_c3,0.5,2.5,light-rows" || fail "editing the first node: $(tail -3 "$work/log")"
grep -q '^light rows: node 10 ' "$work/log" || fail "editing a far node moved the photo: $(grep '^light rows' "$work/log")"
lines | grep -q '^rows line: 0 0 ' || fail "the first node's cell was not written: $(lines)"
studio "$start,ui-wheel:rows10_node,-1000,light-idle:60,ui-span:rows119_c3,0.5,2.5,light-rows" || fail "editing the last node: $(tail -3 "$work/log")"
lines | grep -q '^rows line: 119 119 ' || fail "the last node's cell was not written: $(lines)"

# the columns' names stay over the list as it scrolls
studio "$start,ui-rect:rows_head,ui-wheel:rows10_node,-5,light-idle:60,ui-rect:rows_head" || fail "scrolling the list: $(tail -3 "$work/log")"
[ "$(grep '^ui rect: rows_head' "$work/log" | uniq | wc -l | tr -d ' ')" = 1 ] || fail "the header scrolled away with the list: $(grep '^ui rect' "$work/log")"

# the photo's node is in view when the window opens, and again when the panel moves the photo away from what is listed
far=light-idle:600,ui-click:time_B,ui-click:tab_rows,ui-click:node_p10,ui-click:node_p10,ui-click:node_p10,ui-click:node_p10,ui-click:node_p10,ui-click:node_p10,light-idle:600
foot=$far
studio "$foot,ui-click:rows60_node,light-rows" || fail "the photo's node is not in view: $(tail -3 "$work/log")"
studio "$foot,ui-click:rows0_node,light-rows" && fail "the list did not follow the photo's node: its first row is still in view"
studio "$foot,ui-wheel:rows60_node,1000,light-idle:60,ui-click:node_p10,light-idle:600,ui-click:rows70_node,light-rows" || fail "the list did not follow the photo to node 70: $(tail -3 "$work/log")"

# a taller window shows a taller list
tall() { studio_at "$1" "$start,ui-rect:rows_table" || fail "the list of a 1280x$1 window: $(tail -3 "$work/log")"; sed -n 's/^ui rect: rows_table [0-9]* [0-9]* [0-9]* //p' "$work/log"; }
short=$(tall 1000) high=$(tall 1400)
[ "${high:-0}" -gt "$((${short:-0} + 200))" ] || fail "the list is not taller in a taller window: $short, then $high"

# Copy to the next nodes, and Copy to... another time
studio "$start,ui-span:rows10_c3,0.5,2.5,light-idle:600,ui-click:rows_next,light-rows,ui-click:rows10_copy,ui-click:rows10_copy_Night,ui-click:time_N,light-rows" || fail "the copy flow: $(tail -3 "$work/log")"
lines | grep -q '^rows line: 11 13 10 ' || fail "Copy to the next did not write one line over the following three nodes: $(lines)"
[ "$(lines | tail -n 1 | cut -d' ' -f3-4)" = "10 10" ] || fail "Copy to... did not take the node's line to Night: $(lines)"

[ "$failures" -eq 0 ] && echo "editor_light_rows_window: ok"
exit "$failures"
