#!/bin/sh
# Import on My projects, as the player uses it: without an Action Ware 6 folder it says where to choose one; with it, the list, two rows ticked,
# the report and the two projects in the workspace. Over a synthetic disc and CD.
# usage: editor_import_wizard.sh EDITOR MAKER REPO
. "$(dirname "$0")/editor_headless_common.sh"
maker=$2
repo=$3
export TNFS_STUDIO_PREFS="$work/prefs"
ws="$work/ws"
mkdir -p "$ws" "$work/prefs" "$work/art"
"$maker" --tree "$work" "$repo" || { echo "FAIL: no synthetic disc" >&2; exit 1; }
cd "$work" || exit 1   # a step holds 47 characters: the folder is named from here
run() { HOME="$work/home" "$editor" --workspace "$ws" --game "$work/no-game" --user "$work/u" --cd "$work/cd" --port-data "$work/port" --art-dir "$work/art" --frames 6 --steps "$1" >"$work/log" 2>&1; }

run "ui-click:origin_import,patience:10,ui-click:import_settings,patience:30,ui-click:settings_close" || fail "without a folder the window offers Settings: $(tail -3 "$work/log")"
run "ui-click:origin_import,patience:10,ui-click:import_close" || fail "without a folder: $(tail -3 "$work/log")"
# a long title is read whole: it wraps inside its column (taller than a short one's line) and does not run under the Author
run "source:aw6:aw6,ui-click:origin_import,patience:2000,ui-rect:import_title_0,ui-rect:import_title_1,ui-rect:import_author_1,ui-click:import_close" || fail "the titles: $(tail -5 "$work/log")"
awk '$1 == "ui" && $2 == "rect:" { x[$3] = $4; w[$3] = $6; h[$3] = $7 }
     END { exit !(("import_title_1" in x) && x["import_title_1"] + w["import_title_1"] <= x["import_author_1"] && h["import_title_1"] > h["import_title_0"]) }' "$work/log" ||
    fail "the long title is cut: $(grep "ui rect" "$work/log")"
# the rows are the scan's, by folder: tracks1/t01, tracks2/t02, t03 (no CD track), t04 (no base)
run "source:aw6:aw6,ui-click:origin_import,patience:2000,ui-click:import_row_0,ui-click:import_row_1,ui-click:import_go,patience:60,status,ui-click:import_close,patience:10,ui-click:library_row_pine-run,status" || fail "the import: $(tail -5 "$work/log")"
grep -q "2 tracks imported" "$work/log" || fail "the status bar says what came in: $(grep -i track "$work/log" | tail -3)"
[ -f "$ws/tracks/pine-run/project.ini" ] || fail "no project of the stage: $(ls "$ws/tracks" 2>&1)"
[ "$(ls "$ws/tracks" | wc -l | tr -d ' ')" = 2 ] || fail "two projects expected: $(ls "$ws/tracks")"

# a slow disk (each track takes 4 s more): the window goes on drawing while it is imported
rm -rf "${ws:?}/tracks"
# the folder is scanned off the window's thread: on a slow disk the window says so and goes on drawing
TNFS_JOB_SLOW_MS=4000 TNFS_STATUS_STALLS=1 run "source:aw6:aw6,ui-click:origin_import,patience:10,ui-hover:import_reading,0.5,patience:2000,ui-hover:import_row_0,0.5,print-messages,ui-click:import_close" || fail "the slow scan: $(tail -5 "$work/log")"
grep -E "stopped( the window)? for ([4-9]|[1-9][0-9])" "$work/log" && fail "the window stopped drawing while the folder was scanned"
TNFS_JOB_SLOW_MS=4000 TNFS_STATUS_STALLS=1 run "source:aw6:aw6,ui-click:origin_import,patience:2000,ui-click:import_row_0,ui-click:import_go,patience:60,print-messages,ui-click:import_close" || fail "the slow import: $(tail -5 "$work/log")"
grep -q "1 track imported" "$work/log" || fail "the slow import did not end: $(tail -12 "$work/log")"
grep -E "stopped( the window)? for ([4-9]|[1-9][0-9])" "$work/log" && fail "the window stopped drawing while the track was imported"

[ "$failures" = 0 ] && echo "editor_import_wizard: ok"
[ "$failures" = 0 ]
