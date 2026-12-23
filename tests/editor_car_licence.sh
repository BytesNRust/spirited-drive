#!/bin/sh
# The licence on a kit car's card, headless: picked on the Card step it is written in mod.ini by Save, and 'Not given' takes the line out again. Needs the player's game
# files (original/): skipped without them.
# usage: editor_car_licence.sh EDITOR REPO
. "$(dirname "$0")/editor_headless_common.sh"
repo=$2
[ -f "$repo/original/SIMDATA/CARFAMS/TSUPRA.CFM" ] || { echo "skip: no original/"; exit 77; }
ws="$work/ws"
mkdir -p "$ws"
run() { "$editor" --workspace "$ws" --user "$work/u" --cd "$repo/original" --port-data "$repo/data" --window 1440x900 --frames 10 "$@" 2>&1; }

out=$(run --steps new-car:0) || fail "New car: $out"
kit="$ws/cars/car-supra"
grep -q '^licence=' "$kit/mod.ini" && fail "a new car already has a licence: $(cat "$kit/mod.ini")"

out=$(run "$kit" --steps ui-click:step_Card,ui-click:licence_box,ui-click:licence_1,save) || fail "picking a licence: $out"
grep -qx 'licence=CC-BY-4.0' "$kit/mod.ini" || fail "the licence picked is not on the card: $(cat "$kit/mod.ini")"

out=$(run "$kit" --steps ui-click:step_Card,ui-click:licence_box,ui-click:licence_none,save) || fail "taking the licence off: $out"
grep -q '^licence=' "$kit/mod.ini" && fail "'Not given' left the licence on the card: $(cat "$kit/mod.ini")"

# the "Police car" box, on the same card: ticked it writes police=yes, cleared it takes the line out
out=$(run "$kit" --steps ui-click:step_Card,ui-click:police_car,save) || fail "ticking Police car: $out"
grep -qx 'police=yes' "$kit/mod.ini" || fail "the police car box is not on the card: $(cat "$kit/mod.ini")"

out=$(run "$kit" --steps ui-click:step_Card,ui-click:police_car,save) || fail "clearing Police car: $out"
grep -q '^police=' "$kit/mod.ini" && fail "a cleared box left the line: $(cat "$kit/mod.ini")"

exit $failures
