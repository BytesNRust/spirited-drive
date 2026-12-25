#!/bin/sh
# Open on a project's row of My projects opens it off the window's thread: on a slow disk the window goes on drawing, the middle of it says so, and the
# project is open once it ends.
# usage: editor_library_open_slow.sh EDITOR MAKE_FAKE_TRI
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

# an original track's the same (its light folder and the CD's road are read): the Track light window is open once it ends
mkdir -p "$work/data/track_light" "$work/cd/SIMDATA/MISC"
for t in AL1 AL2 AL3 CL1 CL2 CL3 CY1 CY2 CY3 TR1 TR2 TR3 TR4 TR5 TR6 TR7; do
    printf '# tnfs track light 2\ntrack %s\n' "$t" >"$work/data/track_light/$t.txt"
    "$2" "$work/cd/SIMDATA/MISC/$t.TRI" 200 || fail "no fake TRI for $t"
done
orig() { HOME="$work/home" "$editor" --user "$work/u" --workspace "$ws" --cd "$work/cd" --port-data "$work/data" --frames 6 --steps "$1" >"$work/log" 2>&1; }
orig "add-originals" || fail "add-originals: $(tail -3 "$work/log")"
TNFS_JOB_SLOW_MS=4000 TNFS_STATUS_STALLS=1 orig "ui-click:library_row_CL1,patience:10,ui-click:library_open,ui-hover:opening_project,0.5,patience:60,title,status,print-messages" || fail "an original track over a slow disk: $(tail -5 "$work/log")"
grep -qi "Original track CL1" "$work/log" || fail "the original track did not open over a slow disk: $(tail -5 "$work/log")"
grep -E "stopped( the window)? for ([4-9]|[1-9][0-9])" "$work/log" && fail "the window stopped drawing while the original track was opened"

# Duplicate copies the project's tree off the window's thread too: the same wait in the middle, and the copy is in the list once it ends
TNFS_JOB_SLOW_MS=4000 TNFS_STATUS_STALLS=1 run "ui-click:library_row_alps,patience:10,ui-click:library_duplicate,ui-hover:opening_project,0.5,patience:60,ui-rect:library_row_alps-copy,print-messages" || fail "Duplicate over a slow disk: $(tail -5 "$work/log")"
grep -E "stopped( the window)? for ([4-9]|[1-9][0-9])" "$work/log" && fail "the window stopped drawing while the project was duplicated"
[ -f "$ws/tracks/alps-copy/project.ini" ] || fail "no copy was made: $(tail -3 "$work/log")"

# New > Track opens what it made off the window's thread too, and keeps the name typed
TNFS_JOB_SLOW_MS=4000 TNFS_STATUS_STALLS=1 run "ui-click:origin_new,patience:10,ui-click:wizard_track,patience:5,ui-click:wizard_name,patience:5,ui-text:Hill Road,patience:5,ui-click:wizard_create,ui-hover:opening_project,0.5,patience:30,title,print-messages" || fail "a new track over a slow disk: $(tail -5 "$work/log")"
grep -qi "^title:.*hill" "$work/log" || fail "the new track did not open over a slow disk: $(tail -5 "$work/log")"
grep -E "stopped( the window)? for ([4-9]|[1-9][0-9])" "$work/log" && fail "the window stopped drawing while the new track was opened"
grep -qx "name=Hill Road" "$ws/tracks/hill-road/project.ini" || grep -q "Hill Road" "$ws/tracks/hill-road/project.ini" || fail "the new track's name was not kept: $(cat "$ws/tracks/hill-road/project.ini")"

# the project bar's "name · origin · state" is read off the window's thread too: on a slow disk the bar is drawn without it first
TNFS_JOB_SLOW_MS=4000 TNFS_STATUS_STALLS=1 HOME="$work/home" "$editor" "$ws/tracks/alps" --user "$work/u" --workspace "$ws" --frames 6 --steps "ui-absent:project_label,patience:600,ui-hover:project_label,0.1" >"$work/log" 2>&1 || fail "the project bar over a slow disk: $(tail -5 "$work/log")"

[ "$failures" = 0 ] && echo "editor_library_open_slow: ok"
