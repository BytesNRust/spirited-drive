#!/bin/sh
# Open on a project's row of My projects opens it off the window's thread: on a slow disk the window goes on drawing, the middle of it says so, and the
# project is open once it ends.
# usage: editor_library_open_slow.sh EDITOR
. "$(dirname "$0")/editor_headless_common.sh"

export TNFS_STUDIO_PREFS="$work/prefs"
ws="$work/ws"
mkdir -p "$ws/tracks" "$work/prefs"
HOME="$work/home" "$editor" "$ws/tracks/alps" --user "$work/u" --frames 2 --save >"$work/log" 2>&1 || fail "the project was not made: $(tail -3 "$work/log")"
[ -f "$ws/tracks/alps/project.ini" ] || fail "no project.ini: $(tail -3 "$work/log")"
run() { HOME="$work/home" "$editor" --user "$work/u" --workspace "$ws" --frames 6 --steps "$1" >"$work/log" 2>&1; }

run "ui-click:library_row_alps,patience:10,ui-click:library_open,patience:60,ui-absent:library_open,title" || fail "Open from the row: $(tail -3 "$work/log")"
grep -qi "^title:.*alps" "$work/log" || fail "the project did not open: $(tail -3 "$work/log")"

TNFS_JOB_SLOW_MS=4000 TNFS_STATUS_STALLS=1 run "ui-click:library_row_alps,patience:10,ui-click:library_open,ui-hover:opening_project,0.5,patience:60,title,print-messages" || fail "Open over a slow disk: $(tail -5 "$work/log")"
grep -qi "^title:.*alps" "$work/log" || fail "the project did not open over a slow disk: $(tail -5 "$work/log")"
grep -E "stopped( the window)? for ([4-9]|[1-9][0-9])" "$work/log" && fail "the window stopped drawing while the project was opened"

# a car's row the same
mkdir -p "$ws/cars/fresh"
printf 'id=fresh\ntype=car\nversion=1.0.0\nstem=FRESH\nname=Fresh\n' >"$ws/cars/fresh/mod.ini"
mkdir -p "$ws/cars/fresh/SIMDATA/CARFAMS" && : >"$ws/cars/fresh/SIMDATA/CARFAMS/FRESH.CFM"
TNFS_JOB_SLOW_MS=4000 TNFS_STATUS_STALLS=1 run "ui-click:library_row_fresh,patience:10,ui-click:library_open,ui-hover:opening_project,0.5,patience:60,title,status,print-messages" || fail "a car over a slow disk: $(tail -5 "$work/log")"
grep -qi "^title:.*fresh" "$work/log" || fail "the car did not open over a slow disk: $(tail -5 "$work/log")"
grep -E "stopped( the window)? for ([4-9]|[1-9][0-9])" "$work/log" && fail "the window stopped drawing while the car was opened"

[ "$failures" = 0 ] && echo "editor_library_open_slow: ok"
