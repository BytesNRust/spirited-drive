#!/bin/sh
# A track's warnings in Problems open the step where they are fixed, as a car's do: a click on the line selects it.
# A road not made and a stage too short open Layout; lanes, the barrier and objects open Edges and scenery.
# usage: editor_track_warning_links.sh EDITOR
. "$(dirname "$0")/editor_headless_common.sh"

mkdir "$work/p"
printf '{\n  "version": 7,\n  "width": 40.0,\n  "points": [[0.0, 0.0], [0.0, 60.0], [0.0, 120.0], [0.0, 180.0], [0.0, 240.0], [0.0, 300.0]],\n  "keys": [{"point": 0, "barrier_r_m": 8.0, "barrier_r_custom": true}, {"point": 1, "lanes": "1+2"}, {"point": 2, "width_m": 12.0}, {"point": 3, "lanes": "1+1"}],\n  "scenery": [{"node": 200, "side_m": 8, "height_m": 0, "turn_deg": 0, "picture": 0}, {"node": 4, "side_m": 0, "height_m": 0, "turn_deg": 0, "picture": 0}]\n}\n' > "$work/p/trace.json"

# open_from LINK OPEN CLOSED: from the Gameplay step, a click on the line LINK leaves the panel OPEN open and CLOSED closed
open_from() {
    out=$("$editor" "$work/p" --user "$work/u-$1" --game no-game --window 1440x1400 --frames 30 \
        --steps "ui-click:step_Gameplay,layout-settled:30,ui-click:$1,layout-settled:30,print-panels" 2>&1) || { fail "$1: $out"; return; }
    echo "$out" | grep -qE "^panel [0-9]+: $2: open, " || fail "$1: $2 is not open: $(echo "$out" | grep '^panel')"
    echo "$out" | grep -qE "^panel [0-9]+: $3: closed, " || fail "$1: $3 is not closed: $(echo "$out" | grep '^panel')"
}

open_from link_stage Points Gameplay
open_from link_lanes "Road profile" Points
open_from link_barrier "Road profile" Points
open_from link_scenery Scenery Points
open_from link_on_road Scenery Points

mkdir "$work/none"
printf '{"version": 1, "width": 40.0, "points": [[0.0, 0.0], [0.0, 0.0]]}\n' > "$work/none/trace.json"
out=$("$editor" "$work/none" --user "$work/u-none" --game no-game --window 1440x1400 --frames 30 \
    --steps "ui-click:step_Gameplay,layout-settled:30,ui-click:link_road,layout-settled:30,print-panels" 2>&1) || fail "link_road: $out"
echo "$out" | grep -qE '^panel [0-9]+: Points: open, ' || fail "link_road: Points is not open: $(echo "$out" | grep '^panel')"

exit $failures
