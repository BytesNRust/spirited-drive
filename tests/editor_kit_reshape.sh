#!/bin/sh
# The road of a whole track reshaped in the plan, with no CD (tests/track_kit_fixture.sh): the module (test_editor_kit_reshape), then the Layout step's
# handle dragged with the mouse, built, and undone.
# usage: editor_kit_reshape.sh EDITOR STUDIO UNIT_TEST
set -u
editor=$1
studio=$2
unit=$3
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
mkdir "$work/tmp" && export TMPDIR="$work/tmp/"
export SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy SDL_AUDIODRIVER=dummy
failures=0
fail() { echo "FAIL: $*" >&2; failures=$((failures + 1)); }
. "$(dirname "$0")/track_kit_fixture.sh"

kit="$work/ws/tracks/my-road"
mkdir -p "$work/ws/tracks"
"$studio" track kit --data "$data" --port-data "$port" --from CL --id my-road --stem MYROAD --name "My Road" --out "$kit" >"$work/log" 2>&1 || { fail "track kit: $(cat "$work/log")"; exit 1; }
"$unit" "$kit" >"$work/log" 2>&1 || fail "the module: $(cat "$work/log")"
rm -f "$kit/stage1/reshape.tsv"

run() { perl -e 'alarm 120; exec @ARGV' "$editor" "$kit" --workspace "$work/ws" --user "$work/u" --cd "$data" --port-data "$port" --window 1280x800 --frames 6 --steps "$1" >"$work/log" 2>&1; }
pick="ui-click:step_Layout,patience:10,ui-at:kit_road_from,0.2,ui-text:4,key:Return,ui-click:kit_road_to,ui-text:44,key:Return"

run "$pick,ui-span:kit_reshape_handle,0.5,1.75,status" || fail "the drag: $(tail -5 "$work/log")"
grep -q '^4	24	44	' "$kit/stage1/reshape.tsv" 2>/dev/null || fail "the drag wrote no line: $(cat "$kit/stage1/reshape.tsv" 2>&1) $(tail -3 "$work/log")"
grep -q 'reshaped.*records anew' "$work/log" || fail "the status does not say what was done: $(grep '^status' "$work/log")"
"$studio" track build "$kit" >"$work/log" 2>&1 || fail "build with the reshaped road: $(tail -5 "$work/log")"

rm -f "$kit/stage1/reshape.tsv"
run "$pick,ui-span:kit_reshape_handle,0.5,1.75,undo,status" || fail "drag and Undo: $(tail -5 "$work/log")"
grep -q '^4	24	44	' "$kit/stage1/reshape.tsv" 2>/dev/null && fail "Undo did not take the drag back: $(cat "$kit/stage1/reshape.tsv")"

short="ui-click:step_Layout,patience:10,ui-at:kit_road_from,0.2,ui-text:40,key:Return,ui-click:kit_road_to,ui-text:59,key:Return"
rm -f "$kit/stage1/reshape.tsv"
run "$short,patience:5,ui-click:kit_road_repeat,status" || fail "Repeat: $(tail -5 "$work/log")"
grep -q '^insert	60	20' "$kit/stage1/reshape.tsv" 2>/dev/null || fail "Repeat wrote no line: $(cat "$kit/stage1/reshape.tsv" 2>&1) $(tail -3 "$work/log")"
grep -q 'repeated.*records anew' "$work/log" || fail "the status does not say what was done: $(grep '^status' "$work/log")"
"$studio" track build "$kit" >"$work/log" 2>&1 || fail "build with a repeated stretch: $(tail -5 "$work/log")"
run "$short,patience:5,ui-click:kit_road_unsplice,status" || fail "taking the repeat away: $(tail -5 "$work/log")"
grep -q '^insert	' "$kit/stage1/reshape.tsv" && fail "the repeat stayed: $(cat "$kit/stage1/reshape.tsv")"
run "$short,patience:5,ui-click:kit_road_cut,status" || fail "Cut: $(tail -5 "$work/log")"
grep -q '^cut	40	20' "$kit/stage1/reshape.tsv" 2>/dev/null || fail "Cut wrote no line: $(cat "$kit/stage1/reshape.tsv" 2>&1) $(tail -3 "$work/log")"
"$studio" track build "$kit" >"$work/log" 2>&1 || fail "build with a cut stretch: $(tail -5 "$work/log")"

# a road with its objects table nearly full (4095 of 4096, all on node 45): the repeat says how many of the stretch's objects did not fit
i=0; while [ $i -lt 4095 ]; do printf '%s\t45\t0\t0\t00000000\t0\t0\t0\n' $i; i=$((i + 1)); done >>"$kit/stage1/road/scenery.tsv"
rm -f "$kit/stage1/reshape.tsv"
run "$short,patience:5,ui-click:kit_road_repeat,status" || fail "Repeat with a full table: $(tail -5 "$work/log")"
grep -q '4094 objects of the repeated stretch did not fit' "$work/log" || fail "the status does not say what did not fit: $(grep '^status' "$work/log")"

# the Layout step: the plan with a handle on a node every 16; a handle dragged reshapes the road between its neighbours; Insert and Remove change the handles only
rm -f "$kit/stage1/reshape.tsv" "$kit/stage1/points.tsv"
layout="ui-click:step_Layout,patience:10,ui-focus:Distance strip,patience:5,ui-click:kit_point_2,patience:5"
run "$layout,ui-span:kit_point_handle,0.5,1.75,status" || fail "Layout drag: $(tail -5 "$work/log")"
grep -q '^16	32	48	' "$kit/stage1/reshape.tsv" 2>/dev/null || fail "the point's drag wrote no line: $(cat "$kit/stage1/reshape.tsv" 2>&1) $(tail -3 "$work/log")"
rm -f "$kit/stage1/reshape.tsv"
run "$layout,ui-span:kit_point_handle,0.5,1.75,undo,status" || fail "Layout drag and Undo: $(tail -5 "$work/log")"
grep -q '^16	32	48	' "$kit/stage1/reshape.tsv" 2>/dev/null && fail "Undo did not take the point back: $(cat "$kit/stage1/reshape.tsv")"
run "$layout,ui-click:kit_point_insert,status" || fail "Insert: $(tail -5 "$work/log")"
grep -qx 40 "$kit/stage1/points.tsv" 2>/dev/null || fail "Insert put no point halfway: $(cat "$kit/stage1/points.tsv" 2>&1) $(tail -3 "$work/log")"
grep -q '^16	32	48	' "$kit/stage1/reshape.tsv" 2>/dev/null && fail "Insert changed the road"
rm -f "$kit/stage1/points.tsv"
run "$layout,ui-click:kit_point_remove,status" || fail "Remove: $(tail -5 "$work/log")"
grep -qx 48 "$kit/stage1/points.tsv" 2>/dev/null || fail "Remove wrote no points: $(cat "$kit/stage1/points.tsv" 2>&1) $(tail -3 "$work/log")"
grep -qx 32 "$kit/stage1/points.tsv" && fail "the removed point stayed"


# x and z typed in the Point window; a picked point is the node Drive from here and the live view start at; the stretch's tools are on Layout only
rm -f "$kit/stage1/reshape.tsv" "$kit/stage1/points.tsv"
run "$layout,ui-click:kit_point_x,ui-text:3,key:Return,patience:5,status" || fail "typed x: $(tail -5 "$work/log")"
grep -q '^16	32	48	' "$kit/stage1/reshape.tsv" 2>/dev/null || fail "typed x wrote no line: $(cat "$kit/stage1/reshape.tsv" 2>&1) $(tail -3 "$work/log")"
# height, bank and width of the point, typed as they are to be
for f in height:3 bank:2 width:17.25; do
    rm -f "$kit/stage1/reshape.tsv" "$kit/stage1/points.tsv"
    run "$layout,ui-click:kit_point_${f%:*},ui-text:${f#*:},key:Return,patience:5,status" || fail "typed ${f%:*}: $(tail -5 "$work/log")"
    grep -q '^16	32	48	0	0	' "$kit/stage1/reshape.tsv" 2>/dev/null || fail "typed ${f%:*} wrote no line: $(cat "$kit/stage1/reshape.tsv" 2>&1) $(tail -3 "$work/log")"
done
run "$layout,kit-road" || fail "pick: $(tail -5 "$work/log")"
grep -q '^kit road: from 32 to 32' "$work/log" || fail "the picked point is not the picked node: $(grep '^kit road' "$work/log")"
run "ui-click:step_Card,patience:10,ui-click:kit_road_repeat" && fail "Repeat is still on the Card step"
# a move the road cannot take is refused in plain words, by the point
rm -f "$kit/stage1/reshape.tsv" "$kit/stage1/points.tsv"
run "$layout,ui-click:kit_point_x,ui-text:400,key:Return,patience:5,status" || fail "typed x past the limit: $(tail -5 "$work/log")"
grep -q '^status: road: point [0-9]*: the road would ' "$work/log" || fail "the refusal is not in plain words: $(grep '^status' "$work/log")"
[ ! -f "$kit/stage1/reshape.tsv" ] || fail "the refused move was written"

# a stretch drawn anew from the Layout step: asked first, written whole segments, undone; a click on the plan is a point of it, not a pick
draw="ui-click:step_Layout,patience:10,ui-at:kit_road_from,0.2,ui-text:41,key:Return,ui-click:kit_road_to,ui-text:71,key:Return,patience:5,ui-click:kit_redraw"
rm -f "$kit/stage1/reshape.tsv" "$kit/stage1/points.tsv" "$kit/stage1/redraw.tsv"
run "$draw,patience:5,ui-click:kit_redraw_apply,patience:5,ui-click:kit_redraw_ok,patience:5,status" || fail "Draw anew: $(tail -5 "$work/log")"
grep -q '^redraw 40 72' "$kit/stage1/redraw.tsv" 2>/dev/null || fail "Draw anew wrote no line: $(cat "$kit/stage1/redraw.tsv" 2>&1) $(tail -3 "$work/log")"
grep -q '^status: nodes 40 to 72 drawn anew.*records anew' "$work/log" || fail "the status does not say what was drawn: $(grep '^status' "$work/log")"
rm -f "$kit/stage1/redraw.tsv"
run "$draw,patience:5,ui-click:kit_redraw_apply,patience:5,ui-click:kit_redraw_ok,patience:5,undo,status" || fail "Draw anew and Undo: $(tail -5 "$work/log")"
grep -q '^redraw ' "$kit/stage1/redraw.tsv" 2>/dev/null && fail "Undo did not take the drawing back: $(cat "$kit/stage1/redraw.tsv")"
run "$draw,patience:5,ui-at:kit_plan,0.5,patience:5,status" || fail "a point clicked: $(tail -5 "$work/log")"
grep -q '^status: point 1 of 16' "$work/log" || fail "a click on the plan gave no point: $(grep '^status' "$work/log")"
rm -f "$kit/stage1/redraw.tsv"
run "$draw,patience:5,ui-click:kit_redraw_apply,patience:5,ui-click:kit_redraw_ok,patience:5,ui-click:kit_redraw_remove,status" || fail "taking the drawing away: $(tail -5 "$work/log")"
grep -q '^redraw ' "$kit/stage1/redraw.tsv" 2>/dev/null && fail "the drawing stayed: $(cat "$kit/stage1/redraw.tsv")"

# the stretch mirrored from the points' window: asked first, one line, again takes it back, Undo too
pick="${draw%,ui-click:kit_redraw}"
rm -f "$kit/stage1/redraw.tsv"
run "$pick,ui-click:kit_mirror_lr,patience:5,ui-click:kit_mirror_ok,patience:5,status" || fail "Mirror: $(tail -5 "$work/log")"
grep -qx 'mirror 40 72 lr' "$kit/stage1/redraw.tsv" 2>/dev/null || fail "Mirror wrote no line: $(cat "$kit/stage1/redraw.tsv" 2>&1) $(tail -3 "$work/log")"
grep -q '^status: nodes 40 to 72 mirrored left/right' "$work/log" || fail "the status does not say what was mirrored: $(grep '^status' "$work/log")"
run "$pick,ui-click:kit_mirror_fb,patience:5,ui-click:kit_mirror_ok,patience:5,status" || fail "Mirror front/back: $(tail -5 "$work/log")"
grep -qx 'mirror 40 72 lr fb' "$kit/stage1/redraw.tsv" 2>/dev/null || fail "the two ways did not add up: $(cat "$kit/stage1/redraw.tsv" 2>&1)"
run "$pick,ui-click:kit_mirror_fb,patience:5,ui-click:kit_mirror_ok,patience:5,undo,status" || fail "Mirror and Undo: $(tail -5 "$work/log")"
grep -qx 'mirror 40 72 lr fb' "$kit/stage1/redraw.tsv" 2>/dev/null || fail "Undo did not take the second front/back back: $(cat "$kit/stage1/redraw.tsv" 2>&1)"
rm -f "$kit/stage1/redraw.tsv"

# the Road profile window, as a track made from scratch has it beside Point: both sides of the picked stretch, one value typed
before=$(cat "$kit/stage1/road/nodes.tsv" | cksum)
run "$pick,patience:5,ui-focus:Road profile,patience:5,ui-click:kit_profile_left_shoulder,ui-text:9.5,key:Return,patience:5,status" || fail "Road profile: $(tail -5 "$work/log")"
[ "$(cat "$kit/stage1/road/nodes.tsv" | cksum)" != "$before" ] || fail "the Road profile window wrote no shoulder: $(tail -5 "$work/log")"

# the value bars under the Distance strip, as a track from scratch has them: a bar is a run of one value; a click picks its nodes
run "$pick,patience:5,ui-focus:Distance strip,patience:5,ui-click:kit_bar_left_shoulder_1,patience:5,status" || fail "value bars: $(tail -5 "$work/log")"
grep -q '^status: nodes 41 to 71 picked: Shoulder left 9.500 m' "$work/log" || fail "the bar did not pick its run: $(grep '^status' "$work/log")"

# the Distance strip on a clone's Layout step: the road's height along it, a point's mark dragged up sets its height when let go
rm -f "$kit/stage1/reshape.tsv" "$kit/stage1/points.tsv"
run "$layout,ui-vspan:kit_profile_handle,0.5,-3,patience:5,status" || fail "profile drag: $(tail -5 "$work/log")"
grep -q '^16	32	48	0	0	[1-9]' "$kit/stage1/reshape.tsv" 2>/dev/null || fail "the profile's drag raised no point: $(cat "$kit/stage1/reshape.tsv" 2>&1) $(tail -3 "$work/log")"
grep -q '^status: point 2 changed' "$work/log" || fail "the status does not say what was done: $(grep '^status' "$work/log")"
rm -f "$kit/stage1/reshape.tsv"
run "$layout,ui-vspan:kit_profile_handle,0.5,-3,patience:5,undo,status" || fail "profile drag and Undo: $(tail -5 "$work/log")"
grep -q '^16	32	48	' "$kit/stage1/reshape.tsv" 2>/dev/null && fail "Undo did not take the height back: $(cat "$kit/stage1/reshape.tsv")"

# Save means what it means on a track made from scratch: a change is unsaved until Save, and Discard puts the file back
rm -rf "$kit/stage1/reshape.tsv" "$kit/stage1/points.tsv" "$kit/stage1/redraw.tsv" "$kit/.unsaved"
run "$layout,ui-span:kit_point_handle,0.5,1.75,patience:5,ui-click:to_library,patience:5,ui-click:confirm_discard,patience:5" || fail "drag, then Discard: $(tail -5 "$work/log")"
grep -q '^16	32	48	' "$kit/stage1/reshape.tsv" 2>/dev/null && fail "Discard kept the drag: $(cat "$kit/stage1/reshape.tsv")"
[ ! -e "$kit/.unsaved" ] || fail "Discard left the kept copies"
run "$layout,ui-span:kit_point_handle,0.5,1.75,patience:5,ui-click:save,patience:5,status" || fail "drag, then Save: $(tail -5 "$work/log")"
grep -q '^16	32	48	' "$kit/stage1/reshape.tsv" 2>/dev/null || fail "Save lost the drag"
[ ! -e "$kit/.unsaved" ] || fail "Save left the kept copies"
grep -q '^status: saved' "$work/log" || fail "Save says nothing: $(grep '^status' "$work/log")"

[ "$failures" = 0 ] || exit 1
echo ok
