#!/bin/sh
# Studio M3 PR2: Test drive of one of the game's cars with a changed mask takes the car's TWEAK as a piece, the way a player's game would: the tweak is packed, installed into
# the scratch player folder by the game's installer, named by the edition "Studio test", and the game is not given TNFS_CAR_MASKS or TNFS_DASH_MASKS (before, a changed texture of
# the retouch did not show in Test drive: only the masks went through those variables).
# the Wagon is exported, one of its masks changed from outside, Test drive started and stopped; the command has no mask variables and the log says the tweak went in.
# usage: editor_drive_tweak_texture.sh EDITOR TNFS ORIGINAL_DIR PORT_DATA. Exit 77 (skipped) without the CD's data.
. "$(dirname "$0")/editor_headless_common.sh"
tnfs=$2
orig=$3
data=$4
[ -r "$orig/SIMDATA/CARFAMS/WAGON.CFM" ] && [ -d "$data/car_masks/Wagon" ] || { echo "skip: no game files in $orig"; exit 77; }
runs=0
mkdir -p "$work/ws" "$work/art" || exit 1
studio() { runs=$((runs + 1)); "$editor" "$@" --user "$work/player$runs" --workspace "$work/ws" --art-dir "$work/art" >"$work/log" 2>&1; }   # a workspace: the tweak lives in its tweaks/
car="$work/ws/cars/wagon"
mask="$car/art-generated/car_masks/side_mask.png"

studio --export-car Wagon --into "$work/ws/cars" --cd "$orig" --port-data "$data" --frames 1 || fail "Export original car: $(cat "$work/log")"
[ -f "$mask" ] || { fail "Export made no kit"; exit "$failures"; }
python3 -I "$(dirname "$0")/mask_poke.py" "$mask" 142 26 8 5 248 || fail "the outside change of the mask"

studio "$car" --game "$tnfs" --cd "$orig" --port-data "$data" --frames 2 --steps race,status,race-log,race-stop || fail "Test drive: $(cat "$work/log")"
grep -q "^race env: TNFS_CAR_MASKS=" "$work/log" && fail "the game is given TNFS_CAR_MASKS: the tweak has to carry the masks: $(grep '^race' "$work/log")"
grep -q "^race env: TNFS_DASH_MASKS=" "$work/log" && fail "the game is given TNFS_DASH_MASKS: $(grep '^race' "$work/log")"
grep '^race: ' "$work/log" | grep -q -- "--drive [A-Z0-9]* --car [0-9]* --type 1" || fail "the command line of Test drive (the Wagon is a traffic car: --type 1): $(grep '^race' "$work/log")"
grep -q "^status: the game is running with the car's tweak" "$work/log" || fail "Test drive did not take the car's tweak: $(grep '^status' "$work/log")"
grep -q '^race log: race car: slot 0 is ' "$work/log" || fail "the game's log has no car of the race: $(grep '^race' "$work/log")"
grep -q '^race end: Stopped.' "$work/log" || fail "Stop did not end the game: $(grep '^race' "$work/log")"

exit "$failures"
