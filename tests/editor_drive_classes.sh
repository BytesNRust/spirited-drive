#!/bin/sh
# Studio M3: Drive for each class of project, against the real game. A track and a car of the workspace are built; the Drive dialog then starts the game on
#   an own car on one of the game's tracks (--car <id> with the car's piece taken from the scratch folder's edition),
#   an own track and an own car together (--drive <id> --car <id>, both pieces installed),
# and the game's own end line says it took the pieces. The game's data root is never written. (The own track with a game's car is editor_drive_dialog.sh.)
# usage: editor_drive_classes.sh EDITOR TNFS ORIGINAL_DIR PORT_DATA. Exit 77 (skipped) without the CD's data.
. "$(dirname "$0")/editor_headless_common.sh"
tnfs=$2
orig=$3
data=$4
[ -r "$orig/SIMDATA/CARFAMS/WAGON.CFM" ] && [ -d "$data/car_masks/Wagon" ] || { echo "skip: no game files in $orig"; exit 77; }
runs=0
mkdir -p "$work/ws/tracks" || exit 1
studio() { runs=$((runs + 1)); "$editor" "$@" --user "$work/player$runs" --workspace "$work/ws" --cd "$orig" --port-data "$data" >"$work/log" 2>&1; }
track="$work/ws/tracks/loop"

studio "$track" --frames 2 --save || fail "New track: $(cat "$work/log")"
studio "$track" --frames 2 --build || fail "Build the track: $(cat "$work/log")"
[ -f "$track/build/loop.zip" ] || { fail "the track's build made no zip: $(cat "$work/log")"; exit "$failures"; }
studio --frames 4 --steps new-car:0,title || fail "New car: $(cat "$work/log")"
car=$work/ws/cars/car-supra
[ -f "$car/build/car-supra.zip" ] || { fail "the new car's build made no zip: $(cat "$work/log")"; exit "$failures"; }

# an own car on the game's first track: the game takes the piece through the edition (--car <id>), no --mods, and its own line says it took the car
studio "$track" --game "$tnfs" --frames 2 --steps drive-open,drive-pick:0,0,1,0,drive-start,drive-print,race-log,race-stop || fail "Own car on a game's track: $(cat "$work/log")"
grep '^drive: ' "$work/log" | grep -q -- "--car car-supra" || fail "the command line takes the own car: $(grep '^drive' "$work/log")"
grep '^drive: ' "$work/log" | grep -q -- "--mods" && fail "the car is not given by --mods: $(grep '^drive' "$work/log")"
grep -q '^drive choice: track=.* own=0 car=car-supra own=1' "$work/log" || fail "the choice after the start: $(grep '^drive choice' "$work/log")"
grep -q '^race end: .*The game took car-supra as car ' "$work/log" || fail "the game did not take the own car: $(grep '^race' "$work/log")"
grep -q '^race end: Stopped.' "$work/log" || fail "Stop did not end the game: $(grep '^race' "$work/log")"

# the own track and the own car together: both pieces installed, one game on them
studio "$track" --game "$tnfs" --frames 2 --steps drive-open,drive-pick:1,0,1,0,drive-start,drive-print,race-log,race-stop || fail "Own track and own car: $(cat "$work/log")"
grep '^drive: ' "$work/log" | grep -q -- "--drive loop" || fail "the command line takes the own track: $(grep '^drive' "$work/log")"
grep '^drive: ' "$work/log" | grep -q -- "--car car-supra" || fail "the command line takes the own car with the own track: $(grep '^drive' "$work/log")"
grep -q '^drive choice: track=loop own=1 car=car-supra own=1' "$work/log" || fail "the crossed choice: $(grep '^drive choice' "$work/log")"
grep -q '^race end: .*The game took car-supra as car .* on loop as track ' "$work/log" || fail "the game did not take the own car and the own track: $(grep '^race' "$work/log")"
grep -q '^race end: Stopped.' "$work/log" || fail "Stop did not end the game (crossed): $(grep '^race' "$work/log")"
exit "$failures"
