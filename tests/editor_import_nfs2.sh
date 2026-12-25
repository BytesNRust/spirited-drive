#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Import on My projects, the Need for Speed II SE cars tab, as the player uses it: without the disc's folder it says where to choose one; with it, the
# disc's cars, the one with no mesh shaded, one ticked, the wheel size moved, and the car's project in the workspace. A made-up disc (test_nfs2_model
# writes it) over the game's CD: without a CD it is left out.
# usage: editor_import_nfs2.sh EDITOR MAKER ORIGINAL DATA DASHES   (DASHES: test_nfs2, which writes the made-up dashboards)
. "$(dirname "$0")/editor_headless_common.sh"
maker=$2
original=$3
port=$4
dashes=$5
if [ -z "$(find "$original/" -iname DVIPER.CFM 2>/dev/null | head -n 1)" ]; then echo "editor_import_nfs2: ok (no CD: left out)"; exit 0; fi
export TNFS_STUDIO_PREFS="$work/prefs"
mkdir -p "$work/prefs" "$work/art" "$work/ws" "$work/ws2"
"$maker" write "$work" || { echo "FAIL: no synthetic disc" >&2; exit 1; }
mkdir -p "$work/dashes" && "$dashes" write "$work/dashes" && cp -R "$work/dashes/disc/GameData/DashHud" "$work/disc/GameData/" || { echo "FAIL: no synthetic dashboards" >&2; exit 1; }
cd "$work" || exit 1   # a step holds 47 characters: the folder is named from here
run() { w=$1; shift; HOME="$work/home" "$editor" --workspace "$work/$w" --game "$work/no-game" --user "$work/u" --cd "$original" --port-data "$port" --art-dir "$work/art" --frames 6 --steps "$1" >"$work/log" 2>&1; }

tab="ui-click:origin_import,patience:2000,ui-click:import_tab_nfs2,patience:2000"
run ws "ui-click:origin_import,patience:10,ui-click:import_tab_nfs2,patience:10,ui-rect:import_why,ui-click:import_close" || fail "without a folder the tab says so: $(tail -3 "$work/log")"

# rows by code: f355, sbus (traffic), strd (no mesh). The refused one alone cannot be ticked
run ws "source:nfs2:disc,$tab,ui-click:nfs2_row_2,ui-click:nfs2_go,patience:60,status,ui-click:import_close" || fail "the refused row: $(tail -5 "$work/log")"
grep -q "imported from" "$work/log" && fail "the car with no mesh could be ticked: $(tail -5 "$work/log")"
run ws "source:nfs2:disc,$tab,ui-click:nfs2_row_2,ui-click:nfs2_row_0,ui-click:nfs2_go,patience:120,status,ui-click:import_close" || fail "the import: $(tail -5 "$work/log")"
grep -q "1 car imported from Need for Speed II SE" "$work/log" || fail "the status bar says what came in: $(tail -5 "$work/log")"
ini=$(find "$work/ws/cars/nfs2-f355" -name mod.ini | head -n 1)
[ -n "$ini" ] || fail "no project of the car: $(ls -R "$work/ws" 2>&1 | head)"
grep -qx "name=F355" "$ini" 2>/dev/null || fail "the project is not named by the car: $(cat "$ini" 2>&1)"
[ ! -e "$work/ws/cars/nfs2-f355.piece" ] && [ ! -e "$work/ws/cars/nfs2-f355.making" ] || fail "work folders were left"

run ws2 "source:nfs2:disc,$tab,ui-click:nfs2_row_0,ui-at:nfs2_wheel_size,0.05,ui-click:nfs2_go,patience:120,ui-click:import_close" || fail "a smaller wheel: $(tail -5 "$work/log")"
[ -d "$work/ws2/cars/nfs2-f355" ] || fail "no project with the smaller wheel"
if diff -rq "$work/ws/cars/nfs2-f355" "$work/ws2/cars/nfs2-f355" >/dev/null 2>&1; then fail "the wheel size changed nothing"; fi

# a car whose dashboard the disc has comes in with its own cockpit
for d in DASH GDASH; do
    for e in FSH FMM; do
        [ -n "$(find "$work/ws/cars/nfs2-f355/SIMDATA/$d" -name "*DH.$e" 2>/dev/null)" ] || fail "no $d cockpit .$e in the project"
    done
done

# a disc without that car's dashboard: the car still comes in, with the donor's cockpit
rm -rf "${work:?}/ws/cars" "${work:?}/disc/GameData/DashHud/PC/DSH02.QFS"
run ws "source:nfs2:disc,$tab,ui-click:nfs2_row_0,ui-click:nfs2_go,patience:600,status,ui-click:import_close" || fail "the import without a dashboard: $(tail -5 "$work/log")"
grep -q "1 car imported from Need for Speed II SE" "$work/log" || fail "a disc without the dashboard refused the car: $(tail -12 "$work/log")"
[ -z "$(find "$work/ws/cars/nfs2-f355" -name '*DH.*')" ] || fail "half a cockpit was left"

# a traffic vehicle comes in as a car of its own
run ws "source:nfs2:disc,$tab,ui-click:nfs2_row_1,ui-click:nfs2_go,patience:600,status,ui-click:import_close" || fail "the traffic vehicle: $(tail -5 "$work/log")"
grep -qx "name=NFS II School Bus" "$work/ws/cars/nfs2-sbus/mod.ini" 2>/dev/null || fail "no school bus: $(tail -12 "$work/log")"

[ "$failures" = 0 ] && echo "editor_import_nfs2: ok"
[ "$failures" = 0 ]
