#!/bin/sh
# The step navigator in the bar under the menu, headless: an own track has the steps Card, Layout, Sides and Look; none is active until one is clicked; a click shows that
# step's panels and the bottom row (Problems, Log, Changes) and closes the mode's other panels; the active step is kept in the ini and read back.
# usage: editor_project_steps.sh EDITOR
. "$(dirname "$0")/editor_headless_common.sh"

"$editor" "$work/p" --user "$work/u0" --frames 2 --save >"$work/log" 2>&1 || fail "New project: $(cat "$work/log")"

out=$("$editor" "$work/p" --user "$work/u" --window 1440x900 --frames 4 --steps print-step 2>&1)
for s in Card Layout Sides Look; do echo "$out" | grep -q "^step [0-9]: $s\$" || fail "the track has no step $s: $out"; done
echo "$out" | grep -q ' \*$' && fail "a step is active before any click: $out"
for s in Light Gameplay; do echo "$out" | grep -q "^step [0-9]: $s (empty)\$" || fail "the track has no empty step $s: $out"; done

# an empty step says why in its "(?)"-tip, shows only the bottom row, and the active step moves to it
out=$("$editor" "$work/p" --user "$work/u1" --window 1440x900 --frames 4 --steps ui-click:step_Gameplay,ui-tip:step_Gameplay,print-step,print-panels 2>&1)
echo "$out" | grep -q '^ui tip: step_Gameplay: .*Coming' || fail "the empty step Gameplay says nothing: $out"
echo "$out" | grep -q '^step [0-9]: Gameplay (empty) \*$' || fail "the empty step Gameplay cannot be chosen: $out"
echo "$out" | grep -q "^panel [0-9]*: Points: closed" || fail "step Gameplay: Points is not closed: $out"
echo "$out" | grep -q "^panel [0-9]*: Problems: open" || fail "step Gameplay: Problems is not open: $out"

out=$("$editor" "$work/p" --user "$work/u" --window 1440x900 --frames 4 --steps ui-click:step_Card,print-step,print-panels 2>&1)
echo "$out" | grep -q '^step 0: Card \*$' || fail "Card is not the active step after its click: $out"
for p in Project Track Viewport Problems Log Changes; do echo "$out" | grep -q "^panel [0-9]*: $p: open" || fail "step Card: $p is not open: $out"; done
for p in Points Point Limits; do echo "$out" | grep -q "^panel [0-9]*: $p: closed" || fail "step Card: $p is not closed: $out"; done
grep -q '^Step=track:Card$' "$work/u/track-editor.ini" || fail "the active step is not kept in the ini: $(cat "$work/u/track-editor.ini" 2>/dev/null)"

out=$("$editor" "$work/p" --user "$work/u" --window 1440x900 --frames 4 --steps print-step 2>&1)
echo "$out" | grep -q '^step 0: Card \*$' || fail "the active step was not read back from the ini: $out"

out=$("$editor" "$work/p" --user "$work/u" --window 1440x900 --frames 4 --steps ui-click:step_Layout,print-panels 2>&1)
for p in Points Point Viewport; do echo "$out" | grep -q "^panel [0-9]*: $p: open" || fail "step Layout: $p is not open: $out"; done
for p in Project Track; do echo "$out" | grep -q "^panel [0-9]*: $p: closed" || fail "step Layout: $p is not closed: $out"; done

# an own car: Card, Model, Look, Handling and the empty Sound; with the player's game files only
repo=${2:-}
if [ -f "$repo/original/SIMDATA/CARFAMS/DVIPER.CFM" ]; then
    mkdir -p "$work/ws"
    car() { "$editor" --workspace "$work/ws" --user "$work/uc" --cd "$repo/original" --port-data "$repo/data" "$@" 2>&1; }
    out=$(car --frames 10 --steps new-car:0,print-step) || fail "New car: $out"
    for s in Card Model Look Handling; do echo "$out" | grep -q "^step [0-9]: $s\$" || fail "the car has no step $s: $out"; done
    echo "$out" | grep -q '^step [0-9]: Sound (empty)$' || fail "the car has no empty step Sound: $out"
fi

# a traffic car (masks only): the one step Look
if [ -f "$repo/original/SIMDATA/CARFAMS/AXXESS.CFM" ] && [ -d "$repo/data/car_masks/axxess" ]; then
    "$editor" --export-car AXXESS --into "$work/tcars" --cd "$repo/original" --port-data "$repo/data" --frames 1 --user "$work/ut" >"$work/log" 2>&1 || fail "export AXXESS: $(cat "$work/log")"
    out=$("$editor" "$work/tcars/axxess" --port-data "$repo/data" --user "$work/ut2" --frames 6 --steps print-step 2>&1)
    echo "$out" | grep -q '^step [0-9]: Look$' || fail "a traffic car has no step Look: $out"
    for s in Card Model Handling Sound; do echo "$out" | grep -q "^step [0-9]: $s" && fail "a traffic car has the step $s: $out"; done
fi

[ "$failures" -eq 0 ] && echo "editor_project_steps: ok"
exit "$failures"
