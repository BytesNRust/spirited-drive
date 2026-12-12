#!/bin/sh
# Studio M3 PR5: the Drive dialog's choice. A track of the workspace is built, the dialog picks it with the game's car 0 and Test drive starts; the game's command line takes the
# piece through the edition (--drive <id>, no --mods), the choice is kept in <project>/studio/drive.ini and comes back when the dialog is opened again, and the build is Tested once a drive on it took the piece and ended (its
# studio/state.ini holds the zip's hash), and not before. A pick of two of the game's pieces is refused (the old Test race is for that).
# usage: editor_drive_dialog.sh EDITOR TNFS ORIGINAL_DIR PORT_DATA. Exit 77 (skipped) without the CD's data.
. "$(dirname "$0")/editor_headless_common.sh"
tnfs=$2
orig=$3
data=$4
[ -r "$orig/SIMDATA/CARFAMS/WAGON.CFM" ] && [ -d "$data/car_masks/Wagon" ] || { echo "skip: no game files in $orig"; exit 77; }
runs=0
mkdir -p "$work/ws/tracks" || exit 1
studio() { runs=$((runs + 1)); "$editor" "$@" --user "$work/player$runs" --workspace "$work/ws" >"$work/log" 2>&1; }
track="$work/ws/tracks/loop"

studio "$track" --frames 2 --save || fail "New track: $(cat "$work/log")"
studio "$track" --frames 2 --build || fail "Build: $(cat "$work/log")"
[ -f "$track/build/loop.zip" ] || { fail "Build made no zip: $(cat "$work/log")"; exit "$failures"; }

studio "$track" --game "$tnfs" --cd "$orig" --port-data "$data" --frames 2 --steps drive-open,drive-pick:1,0,0,0,drive-night:1,drive-start,drive-print,race-log,race-stop || fail "Drive: $(cat "$work/log")"
grep '^drive: ' "$work/log" | grep -q -- "--drive loop" || fail "the command line takes the own track: $(grep '^drive' "$work/log")"
grep '^drive: ' "$work/log" | grep -q -- "--mods" && fail "the piece is not given by --mods: $(grep '^drive' "$work/log")"
grep -q '^drive choice: track=loop own=1 car=0 own=0 night=1 tested=0' "$work/log" || fail "the choice after the start (not Tested yet): $(grep '^drive choice' "$work/log")"
grep -q "^drive note: Drive, night" "$work/log" || fail "the drive is not at night: $(grep '^drive' "$work/log")"
grep -q '^race end: Stopped.' "$work/log" || fail "Stop did not end the game: $(grep '^race' "$work/log")"
[ -f "$track/studio/drive.ini" ] || fail "the choice was not kept in studio/drive.ini"

studio "$track" --frames 2 --steps drive-open,drive-print || fail "Drive again: $(cat "$work/log")"
grep -q '^drive choice: track=loop own=1 car=0 own=0 night=1 tested=1' "$work/log" || fail "the kept choice (and the Tested build) did not come back: $(grep '^drive' "$work/log")"

studio "$track" --frames 2 --steps drive-open,drive-pick:0,0,0,0,drive-print || fail "Drive, other pick: $(cat "$work/log")"
grep -q 'own=0 car=0 own=0 .*tested=0' "$work/log" || fail "another pick still says Tested: $(grep '^drive choice' "$work/log")"
studio "$track" --frames 2 --steps drive-open,drive-pick:0,0,0,0,drive-pick:1,0,0,0,drive-print || fail "Drive, pick back: $(cat "$work/log")"
grep -q '^drive choice: track=loop own=1 car=0 own=0 .*tested=1' "$work/log" || fail "picking the Tested build back lost the flag: $(grep '^drive choice' "$work/log")"

studio "$track" --game "$work/gone" --cd "$orig" --frames 2 --steps drive-open,drive-pick:1,0,0,0,drive-start || true
grep -q '^drive: Settings opened' "$work/log" || fail "a Drive with no game did not ask where it is: $(grep '^drive' "$work/log")"

studio "$track" --game "$tnfs" --cd "$orig" --port-data "$data" --frames 2 --steps drive-open,drive-pick:0,0,0,0,drive-start || true
grep -q '^drive: drive: pick a track or a car of the workspace' "$work/log" || fail "two of the game's pieces were not refused: $(grep '^drive' "$work/log")"

exit "$failures"
