#!/bin/sh
# The Drive window opened on a project that never kept a choice, as a new modder meets it: the open project is already picked, with a piece of the game's for the other half, so
# Drive is one click away. A track takes the game's first car; a kit car takes the game's first track.
# usage: editor_drive_default.sh EDITOR REPO
. "$(dirname "$0")/editor_headless_common.sh"
repo=$2
ws="$work/ws"
mkdir -p "$ws/tracks" "$work/nocd"
run() { "$editor" --workspace "$ws" --user "$work/u" --game no-game --cd "$work/nocd" --port-data "$repo/data" --frames 6 "$@" >"$work/log" 2>&1; }

run "$ws/tracks/loop" --save || fail "New track: $(cat "$work/log")"
run "$ws/tracks/loop" --steps drive-open,drive-print || fail "Drive on a track: $(tail -3 "$work/log")"
grep -q '^drive choice: track=loop own=1 car=0 own=0 ' "$work/log" || fail "a new track: Drive does not start with it and the game's first car: $(grep '^drive choice' "$work/log")"
run "$ws/tracks/loop" --steps drive-open,patience:5,ui-rect:drive_fixed_track,ui-rect:drive_car || fail "a track: the dialog does not show the track fixed and the car to pick: $(tail -3 "$work/log")"

run --steps 'ui-click:origin_new,patience:10,ui-click:wizard_car,patience:5,ui-click:wizard_name,patience:5,ui-text:My box,patience:5,ui-click:wizard_create,patience:30,drive-open,drive-print' \
    || fail "New car, then Drive: $(tail -3 "$work/log")"
grep -q '^drive choice: track=[A-Za-z0-9_-][A-Za-z0-9_-]* own=0 car=my-box own=1 ' "$work/log" || fail "a new car: Drive does not start with it and a track of the game's: $(grep '^drive choice' "$work/log")"

run "$ws/cars/my-box" --steps drive-open,drive-pick:0,0,0,3,drive-print || fail "Drive on a car: $(tail -3 "$work/log")"
grep -q '^drive choice: track=[A-Za-z0-9_-]* own=0 car=my-box own=1 ' "$work/log" || fail "the open car was swapped for another: $(grep '^drive choice' "$work/log")"
run "$ws/cars/my-box" --steps drive-open,patience:5,ui-rect:drive_fixed_car,ui-absent:drive_car || fail "a car: the dialog still lets another car be picked: $(tail -3 "$work/log")"

exit $failures
