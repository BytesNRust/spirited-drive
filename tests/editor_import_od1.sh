#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Import on My projects, the Over Drivin' Skyline tab, as the player uses it: without the disc's folder it says where to choose one; with it, the
# disc's cars, one ticked, and the car's project in the workspace. A made-up disc (od1_disc writes it) over the game's CD: without a CD it is left out.
# usage: editor_import_od1.sh EDITOR MAKER ORIGINAL DATA
. "$(dirname "$0")/editor_headless_common.sh"
maker=$2
original=$3
port=$4
if [ -z "$(find "$original/" -iname DVIPER.CFM 2>/dev/null | head -n 1)" ]; then echo "editor_import_od1: ok (no CD: left out)"; exit 0; fi
export TNFS_STUDIO_PREFS="$work/prefs"
mkdir -p "$work/prefs" "$work/art" "$work/ws"
pdn=$(find "$original/" -iname DVIPER.PDN | head -n 1)
pbs=$(find "$original/" -iname DVIPER.PBS | head -n 1)
"$maker" "$work" "$pdn" "$pbs" || { echo "FAIL: no synthetic disc" >&2; exit 1; }
cd "$work" || exit 1   # a step holds 47 characters: the folder is named from here
run() { HOME="$work/home" "$editor" --workspace "$work/ws" --game "$work/no-game" --user "$work/u" --cd "$original" --port-data "$port" --art-dir "$work/art" --frames 6 --steps "$1" >"$work/log" 2>&1; }

run "ui-click:origin_import,patience:10,ui-click:import_tab_od1,patience:10,ui-rect:import_why,ui-click:import_close" || fail "without a folder the tab says so: $(tail -3 "$work/log")"

# rows by name: BAD (cannot be read), GOOD
run "source:od1:good,ui-click:origin_import,patience:2000,ui-click:import_tab_od1,patience:2000,ui-click:od1_row_1,ui-click:od1_go,patience:120,status,ui-click:import_close" || fail "the import: $(tail -5 "$work/log")"
grep -q "1 car imported from Over Drivin'" "$work/log" || fail "the status bar says what came in: $(tail -12 "$work/log")"
ini=$(find "$work/ws/cars/od1-good" -name mod.ini | head -n 1)
[ -n "$ini" ] || fail "no project of the car: $(ls -R "$work/ws" 2>&1 | head)"
grep -qx "name=Skyline GOOD" "$ini" 2>/dev/null || fail "the project is not named: $(cat "$ini" 2>&1)"
# the disc has no photo of the car: the card is drawn from its model, not left as New car's empty box
card=$(find "$work/ws/cars/od1-good" -name card.png | head -n 1)
[ -n "$card" ] || fail "the project has no card"
cmp -s "$card" "$port/../editor/art/empty_car/card.png" && fail "the card is the empty box"
[ ! -e "$work/ws/cars/od1-good.piece" ] && [ ! -e "$work/ws/cars/od1-good.making" ] || fail "work folders were left"

# a slow disk (each car takes 4 s more): the window goes on drawing while the car is converted
rm -rf "${work:?}/ws/cars"
TNFS_JOB_SLOW_MS=4000 TNFS_STATUS_STALLS=1 run "source:od1:good,ui-click:origin_import,patience:2000,ui-click:import_tab_od1,patience:2000,ui-click:od1_row_1,ui-click:od1_go,patience:600,print-messages,ui-click:import_close" || fail "the slow import: $(tail -5 "$work/log")"
grep -q "1 car imported from Over Drivin'" "$work/log" || fail "the slow import did not end: $(tail -12 "$work/log")"
grep -E "stopped( the window)? for ([4-9]|[1-9][0-9])" "$work/log" && fail "the window stopped drawing while the car was imported"

# a car whose dashboard the disc has comes in with its own cockpit, and the slow one above (no measures) keeps the donor's
[ -z "$(find "$work/ws/cars/od1-good" -name '*DH.FSH')" ] || fail "a car with no measures got a cockpit"
run "source:od1:cab,ui-click:origin_import,patience:2000,ui-click:import_tab_od1,patience:2000,ui-click:od1_row_0,ui-click:od1_go,patience:600,status,ui-click:import_close" || fail "the import with a cockpit: $(tail -5 "$work/log")"
kit="$work/ws/cars/od1-bcnr"
for d in DASH GDASH; do
    for e in FSH FMM; do
        [ -n "$(find "$kit/SIMDATA/$d" -name "*DH.$e" 2>/dev/null)" ] || fail "no $d cockpit .$e in the project: $(ls -R "$kit" 2>&1 | head -20; tail -3 "$work/log")"
    done
done

# a disc without that car's dashboard file: the car still comes in, with the donor's cockpit and nothing half made
rm -rf "${work:?}/ws/cars"
run "source:od1:nodash,ui-click:origin_import,patience:2000,ui-click:import_tab_od1,patience:2000,ui-click:od1_row_0,ui-click:od1_go,patience:600,status,ui-click:import_close" || fail "the import without a dashboard: $(tail -5 "$work/log")"
grep -q "1 car imported from Over Drivin'" "$work/log" || fail "a disc without the dashboard refused the car: $(tail -12 "$work/log")"
[ -z "$(find "$work/ws/cars/od1-bcnr" -name '*DH.*')" ] || fail "half a cockpit was left"

[ "$failures" = 0 ] && echo "editor_import_od1: ok"
[ "$failures" = 0 ]
