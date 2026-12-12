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

exit $failures
