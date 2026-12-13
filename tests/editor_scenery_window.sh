#!/bin/sh
# Objects beside an own track's road, in the window, headless: the step "Edges and scenery"; a click on the plan places nothing until "Place by clicking" is
# ticked; placed objects are saved, copied, removed, and Build writes them into the piece.
# usage: editor_scenery_window.sh EDITOR
. "$(dirname "$0")/editor_headless_common.sh"

"$editor" "$work/p" --user "$work/u0" --frames 2 --save >"$work/log" 2>&1 || fail "New project: $(cat "$work/log")"
step="ui-click:step_Edges and scenery,layout-settled:30"

objects() { grep -o '"node"' "$work/p/trace.json" | wc -l | tr -d ' '; }

"$editor" "$work/p" --user "$work/u" --window 1280x800 --frames 90 --steps "$step,plan-click:12,200,save" >"$work/log" 2>&1 || fail "a click, not ticked: $(cat "$work/log")"
[ "$(objects)" = 0 ] || fail "a click placed an object with Place by clicking off: $(cat "$work/p/trace.json")"

"$editor" "$work/p" --user "$work/u" --window 1280x800 --frames 90 --steps "$step,ui-click:scenery_place,plan-click:12,200,plan-click:-40,600,save" >"$work/log" 2>&1 || fail "placing: $(cat "$work/log")"
[ "$(objects)" = 2 ] || fail "two clicks did not place two objects: $(cat "$work/p/trace.json")"

"$editor" "$work/p" --user "$work/u" --window 1280x800 --frames 90 --steps "$step,ui-click:scenery_row0,ui-click:scenery_copy,save" >"$work/log" 2>&1 || fail "Copy: $(cat "$work/log")"
[ "$(objects)" = 3 ] || fail "Copy did not add the third: $(cat "$work/p/trace.json")"

"$editor" "$work/p" --user "$work/u" --window 1280x800 --frames 90 --steps "$step,ui-click:scenery_row0,ui-click:scenery_remove,save,build" >"$work/log" 2>&1 || fail "Remove and Build: $(cat "$work/log")"
[ "$(objects)" = 2 ] || fail "Remove did not take one: $(cat "$work/p/trace.json")"
grep -q '^build: built ' "$work/log" || fail "Build of a track with objects: $(cat "$work/log")"
exit "$failures"
