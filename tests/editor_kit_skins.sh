#!/bin/sh
# A car kit's skins in the Look step, headless: New skin... makes art-source/skins/<name>/ with a copy of every texture PSD, its folder can be shown, and Delete moves it to the trash
# after asking. Needs the player's game files (original/): skipped without them.
# usage: editor_kit_skins.sh EDITOR REPO
. "$(dirname "$0")/editor_headless_common.sh"
repo=$2
[ -f "$repo/original/SIMDATA/CARFAMS/DVIPER.CFM" ] || { echo "skip: no original/"; exit 77; }
ws="$work/ws"
mkdir -p "$ws" "$work/home/.Trash"   # trash_move never makes the trash itself on macOS
run() { HOME="$work/home" "$editor" --workspace "$ws" --user "$work/u" --cd "$repo/original" --port-data "$repo/data" --window 1280x800 "$@" >"$work/log" 2>&1; }

run --frames 10 --steps new-car:0 || fail "New car: $(cat "$work/log")"
kit="$ws/cars/car-supra"
[ -f "$kit/art-source/mesh/near.mtl" ] || fail "the new car has no kit"

look="ui-click:step_Look,patience:10"
run --frames 30 "$kit" --steps "$look,ui-click:skin_new,ui-click:skin_name,ui-text:night,ui-click:skin_new_ok,patience:10,ui-rect:skin_row_night" ||
    fail "New skin: $(tail -5 "$work/log")"
ls "$kit/art-source/skins/night/near/"*.psd >/dev/null 2>&1 || fail "the skin has no PSDs"
ls "$kit/art-generated/skins/night/"*.png >/dev/null 2>&1 || fail "the skin's PNGs were not made"

run --frames 30 "$kit" --steps "$look,ui-click:skin_folder_night,patience:5" || fail "Show folder: $(tail -5 "$work/log")"
grep -q "^reveal: .*/art-source/skins/night\$" "$work/log" || fail "Show folder asked for no folder: $(grep -i reveal "$work/log")"

run --frames 30 "$kit" --steps "$look,ui-click:skin_delete_night,patience:5,ui-click:skin_delete_no,patience:5,ui-rect:skin_row_night" || fail "Cancel: $(tail -5 "$work/log")"
[ -d "$kit/art-source/skins/night" ] || fail "Cancel deleted the skin"
run --frames 30 "$kit" --steps "$look,ui-click:skin_delete_night,patience:5,ui-click:skin_delete_yes,patience:10" || fail "Delete: $(tail -5 "$work/log")"
[ ! -e "$kit/art-source/skins/night" ] && [ ! -e "$kit/art-generated/skins/night" ] || fail "the skin is still there"

[ "$failures" = 0 ] || exit 1
