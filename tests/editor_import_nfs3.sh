#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Import on My projects, the Need for Speed III tab, as the player uses it: without the disc's folder it says where to choose one; with it, the
# disc's cars, one ticked, the wheel size moved, and the car's project in the workspace. A made-up disc (test_nfs3 writes it) over the game's CD:
# without a CD it is left out.
# usage: editor_import_nfs3.sh EDITOR MAKER ORIGINAL DATA
. "$(dirname "$0")/editor_headless_common.sh"
maker=$2
original=$3
port=$4
if [ -z "$(find "$original/" -iname DVIPER.CFM 2>/dev/null | head -n 1)" ]; then echo "editor_import_nfs3: ok (no CD: left out)"; exit 0; fi
export TNFS_STUDIO_PREFS="$work/prefs"
mkdir -p "$work/prefs" "$work/art" "$work/ws" "$work/ws2" "$work/hs1" "$work/hs2" "$work/hs3" "$work/hs4"
"$maker" write "$work" || { echo "FAIL: no synthetic disc" >&2; exit 1; }
cd "$work" || exit 1   # a step holds 47 characters: the folder is named from here
run() { w=$1; shift; HOME="$work/home" "$editor" --workspace "$work/$w" --game "$work/no-game" --user "$work/u" --cd "$original" --port-data "$port" --art-dir "$work/art" --frames 6 --steps "$1" >"$work/log" 2>&1; }

run ws "ui-click:origin_import,patience:10,ui-click:import_tab_nfs3,patience:10,ui-rect:import_why,ui-rect:import_window,ui-click:import_close" || fail "without a folder the tab says so: $(tail -3 "$work/log")"
awk '$1 == "ui" && $2 == "rect:" && $3 == "import_window" { found = 1; h = $7 } END { exit !(found && h >= 200) }' "$work/log" || fail "a tab without its folder leaves the window a strip: $(grep '^ui rect' "$work/log")"

# the disc's cars and their pictures are read off the window's thread
TNFS_JOB_SLOW_MS=4000 TNFS_STATUS_STALLS=1 run ws "source:nfs3:disc,ui-click:origin_import,patience:10,ui-hover:import_reading,0.5,patience:2000,ui-hover:nfs3_row_1,0.5,print-messages,ui-click:import_close" || fail "the slow disc: $(tail -5 "$work/log")"
grep -E "stopped( the window)? for ([4-9]|[1-9][0-9])" "$work/log" && fail "the window stopped drawing while the disc was read"

# rows in the disc's order: BAD (cannot be read), FULL, TEST (no wheels)
run ws "source:nfs3:disc,ui-click:origin_import,patience:2000,ui-click:import_tab_nfs3,patience:2000,ui-click:nfs3_row_1,ui-click:nfs3_go,patience:120,status,ui-click:import_close" || fail "the import: $(tail -5 "$work/log")"
grep -q "1 car imported" "$work/log" || fail "the status bar says what came in: $(tail -5 "$work/log")"
ini=$(find "$work/ws/cars/nfs3-full" -name mod.ini | head -n 1)
[ -n "$ini" ] || fail "no project of the car: $(ls -R "$work/ws" 2>&1 | head)"
grep -qx "name=Made Up Car" "$ini" 2>/dev/null || fail "the project is not named by the disc: $(cat "$ini" 2>&1)"
[ ! -e "$work/ws/cars/nfs3-full.piece" ] && [ ! -e "$work/ws/cars/nfs3-full.making" ] || fail "work folders were left"
# a car whose dashboard the disc has comes in with its own cockpit
for d in DASH GDASH; do
    for e in FSH FMM; do
        [ -n "$(find "$work/ws/cars/nfs3-full/SIMDATA/$d" -name "*DH.$e" 2>/dev/null)" ] || fail "no $d cockpit .$e in the project"
    done
done

run ws2 "source:nfs3:disc,ui-click:origin_import,patience:2000,ui-click:import_tab_nfs3,patience:2000,ui-click:nfs3_row_1,ui-at:nfs3_wheel_size,0.05,ui-click:nfs3_go,patience:120,ui-click:import_close" || fail "a smaller wheel: $(tail -5 "$work/log")"
[ -d "$work/ws2/cars/nfs3-full" ] || fail "no project with the smaller wheel"
if diff -rq "$work/ws/cars/nfs3-full" "$work/ws2/cars/nfs3-full" >/dev/null 2>&1; then fail "the wheel size changed nothing"; fi

# High Stakes keeps its cabin apart: «Interior» discards it (the default, with the silver grey glass picture) or keeps it, and the glass takes one colour or a picture of the modder's
tab="ui-click:origin_import,patience:2000,ui-click:import_tab_nfs3,patience:2000"
go="ui-click:nfs3_row_0,ui-click:nfs3_go,patience:120,ui-click:import_close"
# line FOLDER LINE: the car imported into that workspace carries LINE in its card
line() { grep -qx "$2" "$work/$1"/cars/nfs3-*/mod.ini 2>/dev/null || fail "$1: no line $2 in: $(cat "$work/$1"/cars/nfs3-*/mod.ini 2>&1)"; }
run hs1 "source:nfs3:hs,$tab,$go" || fail "High Stakes, as it comes: $(tail -5 "$work/log")"
line hs1 interior=discard
line hs1 glass=texture
# a car the disc has no dashboard of comes in with the donor's cockpit
[ -z "$(find "$work"/hs1/cars/nfs3-* -name '*DH.*')" ] || fail "half a cockpit was left"
run hs2 "source:nfs3:hs,$tab,ui-click:nfs3_interior,ui-click:nfs3_interior_keep,$go" || fail "Keep: $(tail -5 "$work/log")"
line hs2 interior=keep
run hs3 "source:nfs3:hs,$tab,ui-click:nfs3_glass,ui-click:nfs3_glass_colour,$go" || fail "a glass colour: $(tail -5 "$work/log")"
line hs3 'glass=#808288'
echo 'iVBORw0KGgoAAAANSUhEUgAAAAQAAAAECAIAAAAmkwkpAAAAEElEQVR4nGPgOiEHRwzEcQCFAw8B0Y/K4AAAAABJRU5ErkJggg==' | base64 -d >"$work/g.png"   # 4 x 4 of one green
run hs4 "source:nfs3:hs,$tab,ui-click:nfs3_glass,ui-click:nfs3_glass_picture,ui-click:nfs3_glass_png,ui-text:g.png,$go" || fail "the modder's picture: $(tail -5 "$work/log")"
line hs4 glass=picture

# NFS III has its cabin inside the body: the choice is shaded, and says why
run ws "source:nfs3:disc,$tab,ui-hover:nfs3_row_1,0.5,ui-tip:nfs3_interior,ui-click:import_close" || fail "the shaded choice: $(tail -5 "$work/log")"
grep -q "^ui tip: nfs3_interior: .*High Stakes" "$work/log" || fail "the shaded choice says who it is for: $(grep 'ui tip' "$work/log")"

[ "$failures" = 0 ] && echo "editor_import_nfs3: ok"
[ "$failures" = 0 ]
