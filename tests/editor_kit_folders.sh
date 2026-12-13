#!/bin/sh
# After a Retouch of a car and a Clone of a game car, cars/ holds the kits and nothing else (none of the folders Studio works in while it makes one), and the Library
# has one row for the Retouch. Needs the player's game files (original/): skipped without them.
# usage: editor_kit_folders.sh EDITOR REPO
. "$(dirname "$0")/editor_headless_common.sh"
repo=$2
[ -f "$repo/original/SIMDATA/CARFAMS/DVIPER.CFM" ] || { echo "skip: no original/"; exit 77; }
export TNFS_STUDIO_PREFS="$work/prefs"
ws="$work/ws"
mkdir -p "$ws" "$work/prefs"
run() { HOME="$work/home" "$editor" --workspace "$ws" --user "$work/u" --cd "$repo/original" --port-data "$repo/data" --frames 6 --steps "$1" >"$work/log" 2>&1; }

run "ui-click:door_tweak,patience:10,ui-click:tweak_tab_car,ui-click:tweak_row_Dodge Viper RT/10,ui-click:tweak_open,patience:60,title" || fail "Retouch of a car: $(tail -3 "$work/log")"
run "ui-click:origin_clone,patience:10,ui-click:wizard_name,patience:5,ui-text:Red one,patience:5,ui-click:wizard_create,patience:30,title" || fail "Clone of a game car: $(tail -3 "$work/log")"
got=$(ls -A "$ws/cars" | grep -v '^\.DS_Store$' | tr '\n' ' ')
[ "$got" = "dviper red-one " ] || fail "cars/ holds more than the kits: $got"
grep -qx "origin=retouch" "$ws/cars/dviper/studio/origin.ini" || fail "the Retouch's copy does not say what it is: $(cat "$ws/cars/dviper/studio/origin.ini" 2>&1)"
run "ui-rect:library_row_dviper-tweak" || fail "the Retouch has no row: $(tail -3 "$work/log")"
run "ui-rect:library_row_dviper" && fail "the Retouch's working copy is a row of its own"
run "ui-rect:library_row_red-one" || fail "the Clone has no row: $(tail -3 "$work/log")"

[ "$failures" = 0 ] && echo "editor_kit_folders: ok"
