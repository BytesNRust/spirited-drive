#!/bin/sh
# A whole track opens in the plan view (read only), with no CD (tests/track_kit_fixture.sh): editor/kit_plan.h against a kit and its CD, then the
# window as the author uses it, headless: the Card step shows the plan, the stage radio shows the next stage.
# usage: editor_kit_plan.sh EDITOR STUDIO TEST_PROGRAM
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

cp -R "$kit" "$work/unit-kit"
"$unit" "$work/unit-kit" "$data" || fail "kit_plan against the CD's TRI"

run() { "$editor" "$kit" --workspace "$work/ws" --user "$work/u" --cd "$data" --port-data "$port" --frames 6 ${2:-} --steps "$1" >"$work/log" 2>&1; }
run "patience:5,ui-rect:kit_plan,kit-plan,ui-click:kit_plan_stage2,patience:5,kit-plan" || fail "the plan view: $(tail -5 "$work/log")"
grep -q "^kit plan: stage 1 nodes [1-9][0-9]* " "$work/log" || fail "no plan of stage 1: $(grep -i plan "$work/log")"
grep -q "^kit plan: stage 1 .* tunnel 2 lamps 0 roof [0-9]*$" "$work/log" || fail "the plan does not show the kit's tunnel: $(grep -i plan "$work/log")"
grep -q "^kit plan: stage 2 nodes [1-9][0-9]* " "$work/log" || fail "the radio did not show stage 2: $(grep -i plan "$work/log")"

# opened again, the saved window layout settles after the first frame: the plan still fits
run "patience:5,kit-plan" || fail "the plan view, opened again: $(tail -5 "$work/log")"
grep -q "^kit view: fitted" "$work/log" || fail "a plan nobody moved does not fit its window: $(grep -i 'kit view' "$work/log")"

# the road property's own roof shows in the plan beside the light file's tunnels: typed on a stretch, then Undo
run "patience:5,kit-plan,ui-at:kit_road_from,0.2,ui-text:10,key:Return,ui-click:kit_road_to,ui-text:20,key:Return,ui-click:kit_road_property,ui-text:4,key:Return,patience:5,kit-plan,undo,patience:5,kit-plan" ||
    fail "setting the roof: $(tail -5 "$work/log")"
roofs=$(sed -n 's/^kit plan: stage 1 .* roof \([0-9]*\)$/\1/p' "$work/log" | tr '\n' ' ')
echo "$roofs" | awk '{ exit !(NF == 3 && $2 == $1 + 11 && $3 == $1) }' || fail "the plan does not show the roofed stretch: '$roofs' $(grep -i '^kit plan' "$work/log")"

# the edges (walls, shoulders, kinds, ground, fences) are typed on the Edges and scenery step, as on a track drawn from nothing: not on the Card
run "patience:5,ui-click:step_Card,patience:5,ui-click:kit_road_left_wall" && fail "the walls are still on the Card step"
edges="ui-click:step_Edges and scenery,patience:5,ui-click:kit_road_edges,patience:5"

# the road's width typed for the picked stretch on the Layout step, as the Track window sets it on a track drawn from nothing; Undo takes it back
layout='ui-click:step_Layout,patience:5'
run "patience:5,$layout,ui-at:kit_road_from,0.2,ui-text:30,key:Return,ui-click:kit_road_to,ui-text:40,key:Return,kit-road,ui-click:kit_road_width,ui-text:14,key:Return,patience:5,kit-road,undo,patience:5,kit-road" "--window 1280x800" ||
    fail "setting the width: $(tail -5 "$work/log")"
widths=$(sed -n 's/^kit road: from 30 to 40 width \([0-9.]*\) .*/\1/p' "$work/log" | tr '\n' ' ')
echo "$widths" | awk '{ exit !(NF == 3 && $1 != 14 && $2 == 14 && $3 == $1) }' || fail "the typed width did not reach the stretch: '$widths' $(grep -i 'road' "$work/log")"
run "patience:5,$layout,ui-click:kit_road_whole,patience:5,kit-road" "--window 1280x800" || fail "picking the whole road: $(tail -5 "$work/log")"
grep -q '^kit road: from 0 to [1-9][0-9][0-9]* ' "$work/log" || fail "the whole road was not picked: $(grep 'kit road' "$work/log")"

# a stretch picked by its node numbers, its left wall typed, then Undo
run "patience:5,$edges,ui-at:kit_road_from,0.2,ui-text:10,key:Return,ui-click:kit_road_to,ui-text:20,key:Return,kit-road,ui-click:kit_road_left_wall,ui-text:9.5,key:Return,patience:5,kit-road,undo,patience:5,kit-road" ||
    fail "editing a stretch: $(tail -5 "$work/log")"
[ "$(grep -c '^kit road: from 10 to 20 ' "$work/log")" -eq 3 ] || fail "the stretch was not picked: $(grep -i 'kit road' "$work/log")"
grep '^kit road:' "$work/log" | sed -n 1p | grep -q 'changed 0$' || fail "an untouched road reads as changed: $(grep 'kit road' "$work/log")"
grep '^kit road:' "$work/log" | sed -n 2p | grep -q 'left-wall 9.500 .*changed 11$' || fail "the typed wall did not reach the stretch: $(grep 'kit road' "$work/log")"
grep '^kit road:' "$work/log" | sed -n 3p | grep -q 'changed 0$' || fail "Undo did not take it back: $(grep 'kit road' "$work/log")"

# the lanes of the stretch typed
run "patience:5,ui-click:step_Card,patience:5,ui-at:kit_road_from,0.2,ui-text:10,key:Return,ui-click:kit_road_to,ui-text:20,key:Return,ui-click:kit_road_left_lanes,ui-text:3,key:Return,patience:5,kit-road" ||
    fail "editing the lanes: $(tail -5 "$work/log")"
grep -q '^kit road: from 10 to 20 .* lanes 3 ' "$work/log" || fail "the typed lanes did not reach the stretch: $(grep 'kit road' "$work/log")"

# a segment's field typed the same way: the speed limit of the two segments under the stretch (8 nodes, over the 11 whose lanes were typed before)
run "patience:5,ui-at:kit_road_from,0.2,ui-text:42,key:Return,ui-click:kit_road_to,ui-text:45,key:Return,ui-click:kit_road_speed_limit,ui-text:99,key:Return,patience:5,kit-road" ||
    fail "editing a segment: $(tail -5 "$work/log")"
grep -q '^kit road: from 42 to 45 .*speed 99 .*changed 19$' "$work/log" || fail "the typed speed did not reach the segments: $(grep -i 'kit road' "$work/log")"

# a strip's picture, typed by the name its folder has
run "patience:5,ui-at:kit_road_from,0.2,ui-text:60,key:Return,ui-click:kit_road_to,ui-text:63,key:Return,ui-click:kit_road_textures,patience:5,ui-click:kit_road_texture_right2,ui-text:2b,key:Return,patience:5,kit-road" ||
    fail "setting a strip's picture: $(tail -5 "$work/log")"
grep -q '^kit road: from 60 to 63 .*textures [0-9]*[ABC] 2B ' "$work/log" || fail "the typed picture did not reach the strip: $(grep -i 'kit road' "$work/log")"

# the terrain's cross section: a point picked in it, raised for the stretch, Undo
run "patience:5,ui-at:kit_road_from,0.2,ui-text:80,key:Return,ui-click:kit_road_to,ui-text:83,key:Return,ui-click:kit_road_terrain,patience:5,ui-click:kit_terrain_right3,patience:5,kit-road,ui-click:kit_road_raise,ui-text:2,key:Return,patience:5,kit-road,undo,patience:5,kit-road" "--window 1280x800" ||
    fail "raising a terrain point: $(tail -5 "$work/log")"
heights=$(sed -n 's/^kit road: .* terrain right 3 \([-0-9.]*\) .*/\1/p' "$work/log" | tr '\n' ' ')
echo "$heights" | awk '{ exit !(NF == 3 && $2 - $1 > 1.99 && $2 - $1 < 2.01 && $3 == $1) }' || fail "the point did not go up 2 m and back: '$heights' $(grep -i 'road' "$work/log")"
marked=$(sed -n 's/^kit road: .* changed \([0-9]*\)$/\1/p' "$work/log" | tr '\n' ' ')
echo "$marked" | awk '{ exit !(NF == 3 && $2 == $1 + 4 && $3 == $1) }' || fail "the raised stretch is not marked: '$marked'"

# a bump of one node smoothed along the stretch around it: the mean of itself and its two neighbours; Undo
pick81='ui-at:kit_road_from,0.2,ui-text:81,key:Return'
run "patience:5,$pick81,ui-click:kit_road_to,ui-text:81,key:Return,ui-click:kit_road_terrain,patience:5,ui-click:kit_terrain_right3,patience:5,kit-road,ui-click:kit_road_raise,ui-text:3,key:Return,patience:5,kit-road,ui-at:kit_road_from,0.2,ui-text:80,key:Return,ui-click:kit_road_to,ui-text:83,key:Return,ui-click:kit_road_smooth,patience:5,$pick81,patience:5,kit-road,undo,patience:5,kit-road" "--window 1280x800" ||
    fail "smoothing a terrain point: $(tail -5 "$work/log")"
heights=$(sed -n 's/^kit road: .* terrain right 3 \([-0-9.]*\) .*/\1/p' "$work/log" | tr '\n' ' ')
echo "$heights" | awk '{ exit !(NF == 4 && $3 - $1 > 0.99 && $3 - $1 < 1.01 && $4 == $2) }' || fail "the bump was not smoothed and back: '$heights' $(grep -i 'road' "$work/log" | cut -c1-80)"

[ "$failures" -eq 0 ] || exit 1
echo "ok"
