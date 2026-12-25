#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Import on My projects, the Gran Turismo 2 tab, as the player uses it: without the disc's folder it says where to choose one; with it, the disc's
# cars, the search box, one ticked, and the car's project in the workspace. A made-up disc (gt2_disc_write writes it) over the game's CD: without a CD
# it is left out.
# usage: editor_import_gt2.sh EDITOR MAKER ORIGINAL DATA
. "$(dirname "$0")/editor_headless_common.sh"
maker=$2
original=$3
port=$4
if [ -z "$(find "$original/" -iname DVIPER.CFM 2>/dev/null | head -n 1)" ]; then echo "editor_import_gt2: ok (no CD: left out)"; exit 0; fi
export TNFS_STUDIO_PREFS="$work/prefs"
mkdir -p "$work/prefs" "$work/art" "$work/ws"
"$maker" "$work" || { echo "FAIL: no synthetic disc" >&2; exit 1; }
cd "$work" || exit 1   # a step holds 47 characters: the folder is named from here
run() { HOME="$work/home" "$editor" --workspace "$work/ws" --game "$work/no-game" --user "$work/u" --cd "$original" --port-data "$port" --art-dir "$work/art" --frames 6 --steps "$1" >"$work/log" 2>&1; }
tab="ui-click:origin_import,patience:10,ui-click:import_tab_gt2,patience:2000"

run "$tab,ui-rect:import_why,ui-click:import_close" || fail "without a folder the tab says so: $(tail -3 "$work/log")"
run "source:gt2:disc,$tab,ui-rect:gt2_row_0,ui-click:gt2_find,ui-text:zzz,ui-absent:gt2_row_0,ui-click:import_close" || fail "a search that matches nothing hides the row: $(tail -5 "$work/log")"
run "source:gt2:disc,$tab,ui-click:gt2_find,ui-text:made up,ui-click:gt2_row_0,ui-click:gt2_go,patience:120,status,ui-click:import_close" || fail "the import: $(tail -5 "$work/log")"
grep -q "1 car imported" "$work/log" || fail "the status bar says what came in: $(tail -5 "$work/log")"
ini=$(find "$work/ws/cars/gt2-a-emn" -name mod.ini 2>/dev/null | head -n 1)
[ -n "$ini" ] || fail "no project of the car: $(ls -R "$work/ws" 2>&1 | head)"
grep -qx "name=Made Up Coupe '97" "$ini" 2>/dev/null || fail "the project is not named by the disc: $(cat "$ini" 2>&1)"

[ "$failures" = 0 ] && echo "editor_import_gt2: ok"
[ "$failures" = 0 ]
