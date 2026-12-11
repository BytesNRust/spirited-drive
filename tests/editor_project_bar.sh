#!/bin/sh
# The project bar under the menu bar, headless: on an open track it has Undo and Redo (greyed with their reason while there is nothing to take back, live after an edit), and the
# Deliver menu holds Zip and Install for testing (Install says why it is greyed before a Build). Nothing is drawn on the start screen.
# usage: editor_project_bar.sh EDITOR
. "$(dirname "$0")/editor_headless_common.sh"

"$editor" "$work/p" --user "$work/u0" --frames 2 --save >"$work/log" 2>&1 || fail "New project: $(cat "$work/log")"
"$editor" "$work/p" --user "$work/u1" --window 1280x800 --frames 2 --steps ui-rect:undo,ui-rect:redo,ui-rect:save,ui-rect:drive,ui-rect:check_count,ui-rect:deliver,ui-tip:undo,ui-tip:redo,ui-tip:save >"$work/log" 2>&1 \
    || fail "the bar is not on the track project: $(cat "$work/log")"
grep -q "^ui tip: undo: Nothing to undo" "$work/log" || fail "Undo greyed with no reason: $(grep '^ui tip' "$work/log")"
grep -q "^ui tip: redo: Nothing to redo" "$work/log" || fail "Redo greyed with no reason: $(grep '^ui tip' "$work/log")"

grep -q "^ui tip: save: Nothing to save" "$work/log" || fail "Save greyed with no reason: $(grep '^ui tip' "$work/log")"

"$editor" "$work/p" --user "$work/u2" --window 1280x800 --frames 2 --steps ui-click:deliver,ui-rect:track_build,ui-tip:track_install >"$work/log" 2>&1 \
    || fail "Deliver does not open with Zip and Install for testing: $(cat "$work/log")"
grep -q "^ui tip: track_install: Build first" "$work/log" || fail "Install for testing greyed with no reason: $(grep '^ui tip' "$work/log")"

"$editor" --user "$work/u3" --window 1280x800 --frames 3 --steps ui-rect:undo >"$work/log" 2>&1 && fail "the bar is drawn on the start screen"
[ "$failures" -eq 0 ] && echo "editor_project_bar: ok"
