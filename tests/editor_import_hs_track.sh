#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The same tracks tab as editor_import_nfs3_track.sh with a High Stakes disc chosen as the Need for Speed III folder: its tracks are listed, one ticked,
# and the track's project in the workspace, which builds its zip. A made-up disc (test_hs_road writes it) over the game's CD: without a CD it is left out.
# usage: editor_import_hs_track.sh EDITOR MAKER ORIGINAL DATA
. "$(dirname "$0")/editor_headless_common.sh"
maker=$2
original=$3
port=$4
if [ ! -f "$original/SIMDATA/MISC/AL1.TRI" ]; then echo "editor_import_hs_track: ok (no CD: left out)"; exit 0; fi
export TNFS_STUDIO_PREFS="$work/prefs"
mkdir -p "$work/prefs" "$work/art" "$work/ws" "$work/disc/DATA/TRACKS/PARK" "$work/disc/DATA/GAMEART"
"$maker" --disc "$work/disc" || { echo "FAIL: no synthetic disc" >&2; exit 1; }
cd "$work" || exit 1   # a step holds 47 characters: the folder is named from here
run() { HOME="$work/home" "$editor" --workspace "$work/ws" --game "$work/no-game" --user "$work/u" --cd "$original" --port-data "$port" --art-dir "$work/art" --frames 6 --steps "$1" >"$work/log" 2>&1; }

tab="ui-click:origin_import,patience:2000,ui-click:import_tab_nfstrk,patience:2000"
run "source:nfs3:disc,$tab,ui-click:nfstrk_row_0,ui-click:nfstrk_go,patience:120,status,ui-click:import_close" || fail "the import: $(tail -5 "$work/log")"
grep -q "1 track imported" "$work/log" || fail "the status bar says what came in: $(tail -5 "$work/log")"
grep -q "making" "$work/log" && fail "the window's import names its temporary folder: $(tail -5 "$work/log")"
project="$work/ws/tracks/hs-park"
ini="$project/project.ini"
for line in "name=High Stakes Park" source=nfs3 kind=circuit base=AL; do
    grep -qx "$line" "$ini" 2>/dev/null || fail "project.ini lacks $line: $(cat "$ini" 2>&1; ls -R "$work/ws" 2>&1 | head)"
done
[ -f "$project/piece/SIMDATA/MISC/H0131.TRI" ] && [ -f "$project/piece/card.png" ] || fail "the road and the card picture: $(ls -R "$project" 2>&1 | head -20)"
ls "$work/ws/tracks" | grep -q "making\|raw" && fail "a temporary folder was left"

HOME="$work/home" "$editor" "$project" --workspace "$work/ws" --game "$work/no-game" --user "$work/u" --cd "$original" --port-data "$port" --art-dir "$work/art" --frames 6 --steps status,zip-ask,zip-wait,zip-write >"$work/log" 2>&1 || fail "opening it: $(tail -5 "$work/log")"
grep -q "built hs-park.zip" "$work/log" || fail "the zip does not build: $(tail -5 "$work/log")"

# the second visit: the track is there, so ticking it does nothing
cp "$ini" "$work/before.ini"
run "source:nfs3:disc,$tab,ui-click:nfstrk_row_0,ui-click:nfstrk_go,patience:30,status,ui-click:import_close" || fail "a second visit: $(tail -5 "$work/log")"
grep -q "1 track imported" "$work/log" && fail "a track already there was imported again"
cmp -s "$ini" "$work/before.ini" || fail "the project was rewritten"

[ "$failures" = 0 ] && echo "editor_import_hs_track: ok"
[ "$failures" = 0 ]
