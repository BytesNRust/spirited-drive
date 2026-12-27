#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Import on My projects, the Need for Speed tracks tab with a Need for Speed II SE disc: its tracks, one ticked, the track's project in the workspace; the
# track whose file cannot be read cannot be ticked. A made-up disc (test_nfs2_road writes it) over the game's CD: without a CD it is left out.
# usage: editor_import_nfs2_track.sh EDITOR MAKER ORIGINAL DATA STUDIO
. "$(dirname "$0")/editor_headless_common.sh"
maker=$2
original=$3
port=$4
studio=$5
if [ ! -f "$original/SIMDATA/MISC/AL1.TRI" ]; then echo "editor_import_nfs2_track: ok (no CD: left out)"; exit 0; fi
export TNFS_STUDIO_PREFS="$work/prefs"
mkdir -p "$work/prefs" "$work/art" "$work/ws" "$work/disc/GAMEDATA/TRACKS/SE" "$work/disc/GAMEDATA/TRACKS/PC"
"$maker" --disc "$work/disc" || { echo "FAIL: no synthetic disc" >&2; exit 1; }
echo junk >"$work/disc/GAMEDATA/TRACKS/SE/TR05.COL"
cd "$work" || exit 1   # a step holds 47 characters: the folder is named from here
run() { HOME="$work/home" "$editor" --workspace "$work/ws" --game "$work/no-game" --user "$work/u" --cd "$original" --port-data "$port" --art-dir "$work/art" --frames 6 --steps "$1" >"$work/log" 2>&1; }

tab="ui-click:origin_import,patience:2000,ui-click:import_tab_nfstrk,patience:2000"
# the refused row alone cannot be ticked: nothing to import
run "source:nfs2:disc,$tab,ui-click:nfstrk_row_3,ui-click:nfstrk_go,patience:60,status,ui-click:import_close" || fail "the refused row: $(tail -5 "$work/log")"
grep -q "imported from" "$work/log" && fail "the unreadable track could be ticked: $(tail -5 "$work/log")"
# the rows are TR02, TR03 (goes over itself), TR04, TR05 (junk): the last cannot be ticked, the others come in
run "source:nfs2:disc,$tab,ui-click:nfstrk_row_3,ui-click:nfstrk_row_1,ui-click:nfstrk_row_0,ui-click:nfstrk_go,patience:120,status,ui-click:nfstrk_warn_1,ui-click:import_close" || fail "the import, or the row of the track that goes over itself says nothing: $(tail -5 "$work/log")"
grep -q "2 tracks imported" "$work/log" || fail "two tracks came in, not the refused one: $(tail -5 "$work/log")"
project="$work/ws/tracks/nfs2-tr02"
ini="$project/project.ini"
grep -qx "name=NFS II TR02" "$ini" 2>/dev/null || fail "no project of the track: $(ls -R "$work/ws" 2>&1 | head)"
grep -qx "kind=circuit" "$ini" && grep -qx "base=AL" "$ini" && grep -qx "source=nfs2" "$ini" || fail "a circuit over the donor: $(cat "$ini" 2>&1)"
[ -f "$project/piece/SIMDATA/MISC/S0021.TRI" ] && [ -f "$project/piece/card.png" ] || fail "the road and the card picture: $(ls -R "$project" 2>&1 | head -20)"
[ -f "$work/ws/tracks/nfs2-tr03/project.ini" ] || fail "no project of the track that goes over itself"
[ -d "$work/ws/tracks/nfs2-tr05" ] && fail "the unreadable track was imported"

# a track that does not go over itself says nothing: its row has no warning to click
mkdir -p "$work/ws2"
HOME="$work/home" "$editor" --workspace "$work/ws2" --game "$work/no-game" --user "$work/u" --cd "$original" --port-data "$port" --art-dir "$work/art" --frames 6 \
    --steps "source:nfs2:disc,$tab,ui-click:nfstrk_row_0,ui-click:nfstrk_go,patience:120,ui-click:nfstrk_warn_0" >"$work/log" 2>&1 && fail "the plain track's row warns"
[ -f "$work/ws2/tracks/nfs2-tr02/project.ini" ] || fail "the plain track did not import: $(tail -5 "$work/log")"

# the project opens as an imported track, and its zip builds
HOME="$work/home" "$editor" "$project" --workspace "$work/ws" --game "$work/no-game" --user "$work/u" --cd "$original" --port-data "$port" --art-dir "$work/art" --frames 6 --steps status,zip-ask,zip-wait,zip-write >"$work/log" 2>&1 || fail "opening it: $(tail -5 "$work/log")"
grep -q "built nfs2-tr02.zip" "$work/log" || fail "the zip does not build: $(tail -5 "$work/log")"
for line in traffic=yes police=yes; do
    unzip -p "$project/build/nfs2-tr02.zip" mod.ini | grep -qx "$line" || fail "the zip's card lacks $line: $(unzip -p "$project/build/nfs2-tr02.zip" mod.ini)"
done

# the same track imported by the command into a workspace is a project Studio lists, opens and builds
mkdir -p "$work/ws3/tracks"
project="$work/ws3/tracks/by-command"
"$studio" nfs2 track "$work/disc" TR02 "$project" --data "$original" >"$work/log" 2>&1 || fail "the command: $(tail -5 "$work/log")"
HOME="$work/home" "$editor" "$project" --workspace "$work/ws3" --game "$work/no-game" --user "$work/u" --cd "$original" --port-data "$port" --art-dir "$work/art" --frames 6 --steps status,zip-ask,zip-wait,zip-write >"$work/log" 2>&1 || fail "opening the command's project: $(tail -5 "$work/log")"
grep -q "built nfs2-tr02.zip" "$work/log" || fail "the command's project does not build: $(tail -5 "$work/log")"
grep -q "1 track in the workspace" "$work/log" || fail "the workspace does not list it: $(tail -5 "$work/log")"

[ "$failures" = 0 ] && echo "editor_import_nfs2_track: ok"
[ "$failures" = 0 ]
