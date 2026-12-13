#!/bin/sh
# The Gameplay step of an own track, as a player of Studio uses it: the step's panel, a road, a "races as", a time of day and a length set, Save and Build; the piece's
# mod.ini holds each and project.ini keeps them for the next open. The off-road ground is here and no longer on Card's Track panel.
# usage: editor_gameplay_step.sh EDITOR
. "$(dirname "$0")/editor_headless_common.sh"

"$editor" "$work/loop" --user "$work/u0" --game no-game --frames 2 --save >"$work/log" 2>&1 || fail "New project: $(cat "$work/log")"
run() { "$editor" "$work/loop" --user "$work/u" --game no-game --window 1440x900 --frames 4 --steps "$1" 2>&1; }

out=$(run ui-click:step_Gameplay,print-step,print-panels)
echo "$out" | grep -q '^step [0-9]: Gameplay \*$' || fail "Gameplay is not a step with a panel: $out"
echo "$out" | grep -q '^panel [0-9]*: Gameplay: open' || fail "step Gameplay: its panel is not open: $out"
echo "$out" | grep -q '^panel [0-9]*: Points: closed' || fail "step Gameplay: Points is not closed: $out"

out=$(run ui-click:step_Gameplay,ui-click:gp_road,ui-click:gp_road_dirt,ui-click:gp_base,ui-click:gp_base_city,ui-click:gp_time_night,ui-rect:gp_records_note,ui-click:gp_length,ui-text:9_mi,key:Return,save,build)
echo "$out" | grep -q '^build: built ' || fail "the Gameplay edits do not build: $out"
for l in road=dirt traits_from=city times=day,night; do grep -q "^$l\$" "$work/loop/project.ini" || fail "project.ini lacks $l: $(cat "$work/loop/project.ini")"; done
card=$(unzip -p "$work"/loop/build/loop.zip mod.ini)
for l in road=dirt traits_from=city times=day,night edge=grass; do echo "$card" | grep -q "^$l\$" || fail "the piece's mod.ini lacks $l: $card"; done
echo "$card" | grep -q '^length=9' || fail "the piece's mod.ini lacks the length typed: $card"

# untouched, the length is the trace's
"$editor" "$work/plain" --user "$work/u2" --game no-game --frames 2 --save --steps build >"$work/log" 2>&1 || fail "a new project's build: $(cat "$work/log")"
unzip -p "$work"/plain/build/plain.zip mod.ini | grep -q '^length=[0-9]*\.[0-9] km$' || fail "the piece has no length from the trace: $(unzip -p "$work"/plain/build/plain.zip mod.ini)"

out=$(run ui-click:step_Gameplay,ui-tip:gp_base_help)
echo "$out" | grep -q '^ui tip: gp_base_help: .*traffic' || fail "the races-as key has no help: $out"

exit $failures
