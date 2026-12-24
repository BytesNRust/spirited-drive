#!/bin/sh
# Asking to quit (the window's close, Cmd+Q, the Dock, SIGTERM: all one SDL event) brings Studio to the front, again when the question is already up, and the question
# is a window wide enough with buttons the size of the main screen's.
# usage: editor_quit_question.sh EDITOR
. "$(dirname "$0")/editor_headless_common.sh"

export TNFS_STUDIO_PREFS="$work/prefs"
ws="$work/ws"
mkdir -p "$work/prefs" "$ws"

run() { HOME="$work/home" "$editor" "$@" >"$work/log" 2>&1; }
w() { awk -v n="$1" '$1 == "ui" && $3 == n { print $6 }' "$work/log" | head -1; }
h() { awk -v n="$1" '$1 == "ui" && $3 == n { print $7 }' "$work/log" | head -1; }
# the widget printed is a button of the main screen's size
button() { [ "$(w "$1")" = 96 ] && [ "$(h "$1")" = 32 ] || fail "$1 is not 96 x 32: $(grep " $1 " "$work/log")"; }

run --user "$work/u" --workspace "$ws" --frames 6 --steps new-track:9 || fail "make a track: $(tail -3 "$work/log")"
t="$ws/tracks/road-9"

run "$t" --user "$work/u" --workspace "$ws" --frames 6 --steps quit-event,ui-rect:confirm_modal,ui-rect:confirm_saved,ui-rect:confirm_quit,ui-rect:confirm_cancel,print-confirm ||
    fail "quit asked for: $(tail -5 "$work/log")"
grep -q "^front: asked$" "$work/log" || fail "Studio was not brought to the front: $(tail -5 "$work/log")"
grep -q "^confirm: quit$" "$work/log" || fail "no question: $(grep '^confirm' "$work/log")"
[ "$(w confirm_modal)" -ge 360 ] || fail "the question is narrow: $(grep confirm_modal "$work/log")"
button confirm_quit
button confirm_cancel

run "$t" --user "$work/u" --workspace "$ws" --frames 6 --steps quit-event,ui-rect:confirm_quit,quit-event,ui-rect:confirm_quit || fail "quit asked twice: $(tail -5 "$work/log")"
[ "$(grep -c '^front: asked$' "$work/log")" = 2 ] || fail "the second ask did not bring Studio to the front: $(tail -5 "$work/log")"

run "$t" --user "$work/u" --workspace "$ws" --edit --frames 6 --steps quit-event,ui-rect:confirm_modal,ui-rect:confirm_save,ui-rect:confirm_discard,ui-rect:confirm_cancel ||
    fail "quit with unsaved changes: $(tail -5 "$work/log")"
[ "$(w confirm_modal)" -ge 360 ] || fail "the unsaved question is narrow: $(grep confirm_modal "$work/log")"
button confirm_save
button confirm_discard
button confirm_cancel

# Enter and Escape as before
run "$t" --user "$work/u" --workspace "$ws" --frames 6 --steps quit-event,ui-rect:confirm_quit,key:Escape,print-confirm || fail "Escape on the question: $(tail -5 "$work/log")"
grep -q "^confirm: none$" "$work/log" || fail "Escape did not cancel: $(grep '^confirm' "$work/log")"

[ "$failures" = 0 ] && echo "editor_quit_question: ok"
