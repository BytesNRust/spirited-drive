#!/bin/sh
# A double click on a project of the start screen opens it, on a card, a list row and the Continue card; one click only chooses it.
# Headless, with a workspace and settings of the test's own.
# usage: editor_library_dblclick.sh EDITOR
. "$(dirname "$0")/editor_headless_common.sh"

export TNFS_STUDIO_PREFS="$work/prefs"
ws="$work/ws"
mkdir -p "$work/prefs" "$ws"

lib() { HOME="$work/home" "$editor" --user "$work/u" --workspace "$ws" --frames 6 --steps "$1" >"$work/log" 2>&1; }
# $1: the steps before, $2: what is done; the project must then be open, on the Project panel
opens() {
    lib "$1$2,patience:10,ui-absent:library_row_road-9,print-project" || fail "$2 does not open: $(tail -3 "$work/log")"
    grep -q "^project: .*road-9" "$work/log" || fail "$2: $(grep '^project' "$work/log")"
}

"$editor" --user "$work/u" --workspace "$ws" --frames 6 --steps new-track:9 >"$work/log" 2>&1 || fail "make a track: $(tail -3 "$work/log")"

# one click only chooses
lib "ui-click:library_row_road-9,patience:10,ui-rect:library_row_road-9,ui-rect:library_open" || fail "one click leaves the start screen: $(tail -3 "$work/log")"

opens "" "ui-dblclick:library_row_road-9"
opens "ui-click:library_view_list,patience:10," "ui-dblclick:library_row_road-9"

# what was opened last: its Continue card opens on a double click too, one click does nothing
"$editor" "$ws/tracks/road-9" --user "$work/u" --workspace "$ws" --frames 4 --steps title >"$work/log" 2>&1 || fail "open the track: $(tail -3 "$work/log")"
lib "ui-click:library_continue_card,patience:10,ui-rect:library_continue_card" || fail "one click on Continue leaves the start screen: $(tail -3 "$work/log")"
opens "" "ui-dblclick:library_continue_card"

[ "$failures" = 0 ] && echo "editor_library_dblclick: ok"
