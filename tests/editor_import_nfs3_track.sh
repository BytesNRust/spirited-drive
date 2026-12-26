#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Import on My projects, the Need for Speed tracks tab, with a Need for Speed III disc, as the player uses it: without the disc's folder it says where to choose one; with it, the disc's
# tracks, one ticked, and the track's project in the workspace; a second visit says it is there. A made-up disc (test_nfs3_road writes it) over the game's CD:
# without a CD it is left out.
# usage: editor_import_nfs3_track.sh EDITOR MAKER ORIGINAL DATA
. "$(dirname "$0")/editor_headless_common.sh"
maker=$2
original=$3
port=$4
if [ ! -f "$original/SIMDATA/MISC/AL1.TRI" ]; then echo "editor_import_nfs3_track: ok (no CD: left out)"; exit 0; fi
export TNFS_STUDIO_PREFS="$work/prefs"
mkdir -p "$work/prefs" "$work/art" "$work/ws" "$work/disc/GAMEDATA/TRACKS/TRK002"
"$maker" --disc "$work/disc" || { echo "FAIL: no synthetic disc" >&2; exit 1; }
cd "$work" || exit 1   # a step holds 47 characters: the folder is named from here
run() { HOME="$work/home" "$editor" --workspace "$work/ws" --game "$work/no-game" --user "$work/u" --cd "$original" --port-data "$port" --art-dir "$work/art" --frames 6 --steps "$1" >"$work/log" 2>&1; }

tab="ui-click:origin_import,patience:2000,ui-click:import_tab_nfstrk,patience:2000"
run "$tab,ui-rect:import_why,ui-click:import_close" || fail "without a folder the tab says so: $(tail -3 "$work/log")"

run "source:nfs3:disc,$tab,ui-click:nfstrk_row_0,ui-click:nfstrk_go,patience:120,status,ui-click:import_close" || fail "the import: $(tail -5 "$work/log")"
grep -q "1 track imported" "$work/log" || fail "the status bar says what came in: $(tail -5 "$work/log")"
project="$work/ws/tracks/nfs3-trk002"
ini="$project/project.ini"
grep -qx "name=NFS III Atlantica" "$ini" 2>/dev/null || fail "no project of the track: $(ls -R "$work/ws" 2>&1 | head)"
grep -qx "kind=circuit" "$ini" && grep -qx "base=AL" "$ini" || fail "a circuit over the donor: $(cat "$ini" 2>&1)"
[ -f "$project/piece/SIMDATA/MISC/N0021.TRI" ] && [ -f "$project/piece/card.png" ] || fail "the road and the card picture: $(ls -R "$project" 2>&1 | head -20)"
ls "$work/ws/tracks" | grep -q "making\|raw" && fail "a temporary folder was left"

# the project opens as an imported track, and its zip builds
HOME="$work/home" "$editor" "$project" --workspace "$work/ws" --game "$work/no-game" --user "$work/u" --cd "$original" --port-data "$port" --art-dir "$work/art" --frames 6 --steps status,zip-ask,zip-wait,zip-write >"$work/log" 2>&1 || fail "opening it: $(tail -5 "$work/log")"
grep -q "built nfs3-trk002.zip" "$work/log" || fail "the zip does not build: $(tail -5 "$work/log")"
for line in traffic=yes police=yes; do
    unzip -p "$project/build/nfs3-trk002.zip" mod.ini | grep -qx "$line" || fail "the zip's card lacks $line: $(unzip -p "$project/build/nfs3-trk002.zip" mod.ini)"
done
unzip -l "$project/build/nfs3-trk002.zip" | grep -q "mod.ini" || fail "no zip with the track's card"

# the second visit: the track is there, so ticking it does nothing
cp "$ini" "$work/before.ini"
run "source:nfs3:disc,$tab,ui-click:nfstrk_row_0,ui-click:nfstrk_go,patience:30,status,ui-click:import_close" || fail "a second visit: $(tail -5 "$work/log")"
grep -q "1 track imported" "$work/log" && fail "a track already there was imported again"
cmp -s "$ini" "$work/before.ini" || fail "the project was rewritten"

# a slow disk (the track takes 4 s more): the window goes on drawing while it is imported
rm -rf "${work:?}/ws/tracks"
TNFS_JOB_SLOW_MS=4000 TNFS_STATUS_STALLS=1 run "source:nfs3:disc,$tab,ui-click:nfstrk_row_0,ui-click:nfstrk_go,patience:120,print-messages,ui-click:import_close" || fail "the slow import: $(tail -5 "$work/log")"
grep -q "1 track imported" "$work/log" || fail "the slow import did not end: $(tail -12 "$work/log")"
grep -E "stopped( the window)? for ([4-9]|[1-9][0-9])" "$work/log" && fail "the window stopped drawing while the track was imported"

[ "$failures" = 0 ] && echo "editor_import_nfs3_track: ok"
[ "$failures" = 0 ]
