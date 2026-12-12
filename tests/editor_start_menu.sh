#!/bin/sh
# Studio with no project given starts at its main menu (owner, 2026-11-30), whatever was open last; what was open is still under Recent, and a project given on the command line
# opens as before. Headless, with a settings folder of the test's own (TNFS_STUDIO_PREFS: where recent.txt is).
# usage: editor_start_menu.sh EDITOR
. "$(dirname "$0")/editor_headless_common.sh"

export TNFS_STUDIO_PREFS="$work/prefs"
mkdir "$work/prefs"

# a project opened by name: it opens, and is remembered
"$editor" "$work/proj" --frames 4 --save --steps title >"$work/log" 2>&1 || fail "open a project: $(cat "$work/log")"
grep -q "^title: .*proj" "$work/log" || fail "the project given did not open: $(cat "$work/log")"
grep -q "proj" "$work/prefs/recent.txt" || fail "the project is not in the recent list: $(cat "$work/prefs/recent.txt" 2>&1)"
cp "$work/prefs/recent.txt" "$work/recent.before"

# the next start, with nothing given: the main menu, not that project; the recent list as it was
"$editor" --frames 4 --steps title,print-panels >"$work/log" 2>&1 || fail "the next start: $(cat "$work/log")"
grep -q "^title: " "$work/log" || fail "no title printed: $(cat "$work/log")"
grep -q "^title: .*proj" "$work/log" && fail "the next start reopened the last project instead of the main menu: $(cat "$work/log")"
cmp -s "$work/prefs/recent.txt" "$work/recent.before" || fail "a start at the main menu changed the recent list: $(cat "$work/prefs/recent.txt")"

# the Library lists the workspace's projects with their kind, origin and state; a click on a row offers Open; a workspace with none says so
ws="$work/lib-ws"
mkdir "$ws" "$ws/cars" "$ws/tracks"
"$editor" --user "$work/u-lib" --workspace "$ws" --frames 6 --steps new-track:9 >"$work/log" 2>&1 || fail "make a track for the Library: $(cat "$work/log")"
"$editor" --user "$work/u-lib" --workspace "$ws" --frames 6 --steps ui-rect:library_open >"$work/log" 2>&1 && fail "Open was drawn with no row chosen"
grep -q "ui-rect:library_open: no such widget drawn" "$work/log" || fail "no row chosen: the run did not end at the missing Open: $(tail -3 "$work/log")"
"$editor" --user "$work/u-lib" --workspace "$ws" --frames 6 --steps ui-click:library_row_road-9,patience:10,ui-rect:library_open >"$work/log" 2>&1 || fail "a chosen row has an Open (a headless run drops the open itself, as a->go is dropped): $(tail -3 "$work/log")"
"$editor" --user "$work/u-lib" --workspace "$ws" --frames 6 --steps ui-click:library_search,ui-rect:library_row_road-9 >"$work/log" 2>&1 || fail "the row is drawn with the search box empty: $(cat "$work/log")"
mkdir "$work/empty-ws"
"$editor" --user "$work/u-lib2" --workspace "$work/empty-ws" --frames 6 --steps ui-rect:origin_new,ui-rect:library_row_road-9 >"$work/log" 2>&1 && fail "a row was drawn in an empty workspace"
grep -q "ui-rect:library_row_road-9: no such widget drawn" "$work/log" || fail "the empty workspace's run did not end at the missing row: $(tail -3 "$work/log")"

# the last opened is first in the table: with two tracks, opening the second by name puts it above road-9 (seen by the row's height)
"$editor" --user "$work/u-lib" --workspace "$ws" --frames 6 --steps new-track:14 >"$work/log" 2>&1 || fail "a second track: $(cat "$work/log")"
second=$(ls "$ws/tracks" | grep -v '^road-9$')
"$editor" "$ws/tracks/$second" --user "$work/u-lib" --workspace "$ws" --frames 4 --steps title >"$work/log" 2>&1 || fail "open the second track: $(cat "$work/log")"
top() { "$editor" --user "$work/u-lib" --workspace "$ws" --frames 6 --steps "ui-rect:library_row_$1" 2>/dev/null | sed -n 's/^ui rect: [^ ]* [^ ]* \([0-9]*\).*/\1/p'; }
[ "$(top "$second")" -lt "$(top road-9)" ] || fail "the last opened is not first: $second at $(top "$second"), road-9 at $(top road-9)"

# Delete asks first; No keeps the project, Yes moves its folder to the trash (HOME is the test's own here)
mkdir -p "$work/home/.Trash"
HOME="$work/home" "$editor" --user "$work/u-lib" --workspace "$ws" --frames 6 --steps ui-click:library_row_road-9,patience:10,ui-click:library_delete,patience:10,ui-click:library_delete_no,patience:10,ui-rect:library_row_road-9 >"$work/log" 2>&1 || fail "Delete then Cancel: $(tail -3 "$work/log")"
[ -d "$ws/tracks/road-9" ] || fail "Cancel deleted the project"
HOME="$work/home" "$editor" --user "$work/u-lib" --workspace "$ws" --frames 6 --steps ui-click:library_row_road-9,patience:10,ui-click:library_delete,patience:10,ui-click:library_delete_yes,patience:10,ui-rect:library_row_road-9 >"$work/log" 2>&1 && fail "the deleted project is still in the table"
grep -q "ui-rect:library_row_road-9: no such widget drawn" "$work/log" || fail "the run after Delete did not end at the missing row: $(tail -3 "$work/log")"
[ -d "$ws/tracks/road-9" ] && fail "Delete left the folder in the workspace"
[ -n "$(find "$work/home" -path '*Trash*' -name project.ini)" ] || fail "the deleted project is not in the trash"

# New... opens the one wizard: a car or a track, what it starts as; a Create with no name is refused and the window stays; Cancel closes it
wiz() { "$editor" --user "$work/u-wiz" --workspace "$work/empty-ws" --frames 6 --steps "$1" >"$work/log" 2>&1; }
wiz ui-click:origin_new,patience:30,ui-rect:wizard_base || fail "New... opened no wizard: $(tail -3 "$work/log")"
wiz ui-click:origin_new,ui-click:wizard_track,ui-click:wizard_create,patience:10,ui-rect:wizard_create || fail "a track with no name: the wizard did not stay: $(tail -3 "$work/log")"
wiz ui-click:origin_new,ui-click:wizard_cancel,patience:10,ui-rect:wizard_create && fail "Cancel left the wizard up"
grep -q "ui-rect:wizard_create: no such widget drawn" "$work/log" || fail "Cancel: the run did not end at the missing Create: $(tail -3 "$work/log")"
[ -z "$(ls "$work/empty-ws/cars" "$work/empty-ws/tracks" 2>/dev/null | grep -v ':$')" ] || fail "the wizard made a project with no Create that could: $(ls -R "$work/empty-ws")"

# with no workspace the two windows that need one offer to choose it (the menu bar is behind them)
TNFS_STUDIO_PREFS="$work/prefs-nows" "$editor" --user "$work/u-nows" --frames 6 --steps ui-click:origin_new,patience:10,ui-rect:wizard_workspace >"$work/log" 2>&1 || fail "New project with no workspace offers none: $(tail -3 "$work/log")"
TNFS_STUDIO_PREFS="$work/prefs-nows" "$editor" --user "$work/u-nows" --frames 6 --steps ui-click:door_tweak,patience:10,ui-rect:tweak_workspace >"$work/log" 2>&1 || fail "Retouch with no workspace offers none: $(tail -3 "$work/log")"

exit $failures
