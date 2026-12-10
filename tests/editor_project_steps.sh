#!/bin/sh
# The step navigator in the bar under the menu, headless: an own track has the steps Card, Layout, Sides and Look; none is active until one is clicked; a click shows that
# step's panels and the bottom row (Problems, Log, Changes) and closes the mode's other panels; the active step is kept in the ini and read back.
# usage: editor_project_steps.sh EDITOR
. "$(dirname "$0")/editor_headless_common.sh"

"$editor" "$work/p" --user "$work/u0" --frames 2 --save >"$work/log" 2>&1 || fail "New project: $(cat "$work/log")"

out=$("$editor" "$work/p" --user "$work/u" --window 1440x900 --frames 4 --steps print-step 2>&1)
for s in Card Layout Sides Look; do echo "$out" | grep -q "^step [0-9]: $s\$" || fail "the track has no step $s: $out"; done
echo "$out" | grep -q ' \*$' && fail "a step is active before any click: $out"

out=$("$editor" "$work/p" --user "$work/u" --window 1440x900 --frames 4 --steps ui-click:step_Card,print-step,print-panels 2>&1)
echo "$out" | grep -q '^step 0: Card \*$' || fail "Card is not the active step after its click: $out"
for p in Project Track Viewport Problems Log Changes; do echo "$out" | grep -q "^panel [0-9]*: $p: open" || fail "step Card: $p is not open: $out"; done
for p in Points Node Limits; do echo "$out" | grep -q "^panel [0-9]*: $p: closed" || fail "step Card: $p is not closed: $out"; done
grep -q '^Step=track:Card$' "$work/u/track-editor.ini" || fail "the active step is not kept in the ini: $(cat "$work/u/track-editor.ini" 2>/dev/null)"

out=$("$editor" "$work/p" --user "$work/u" --window 1440x900 --frames 4 --steps print-step 2>&1)
echo "$out" | grep -q '^step 0: Card \*$' || fail "the active step was not read back from the ini: $out"

out=$("$editor" "$work/p" --user "$work/u" --window 1440x900 --frames 4 --steps ui-click:step_Layout,print-panels 2>&1)
for p in Points Node Viewport; do echo "$out" | grep -q "^panel [0-9]*: $p: open" || fail "step Layout: $p is not open: $out"; done
for p in Project Track; do echo "$out" | grep -q "^panel [0-9]*: $p: closed" || fail "step Layout: $p is not closed: $out"; done

[ "$failures" -eq 0 ] && echo "editor_project_steps: ok"
exit "$failures"
