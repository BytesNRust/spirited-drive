#!/bin/sh
# The radar detector of an added car, headless: placed by a click on the dash picture of Preview's Dash view, hidden, put back to the dash's own place; Save writes the
# card's radar_detector= line. Needs the player's game files (original/): skipped without them.
# usage: editor_car_radar.sh EDITOR REPO
. "$(dirname "$0")/editor_headless_common.sh"
repo=$2
[ -f "$repo/original/SIMDATA/DASH/SUPRADH.FSH" ] || [ -f "$repo/original/SIMDATA/CARFAMS/TSUPRA.CFM" ] || { echo "skip: no original/"; exit 77; }
ws="$work/ws"
mkdir -p "$ws"
run() { "$editor" --workspace "$ws" --user "$work/u" --cd "$repo/original" --port-data "$repo/data" --window 1440x900 --frames 10 "$@" 2>&1; }
kit="$ws/cars/car-supra"
radar() { sed -n 's/^radar_detector=//p' "$kit/mod.ini"; }
open=ui-click:preview_dash

out=$(run --steps new-car:0) || fail "New car: $out"
[ -z "$(radar)" ] || fail "a new car already has a detector's place: $(radar)"

# the picture is 640 x 480: a click 80 % across it, half way down
out=$(run "$kit" --steps "$open,ui-span:radar_dash,0.8,0.8,save") || fail "a click on the dash: $out"
case "$(radar)" in
51[123],2[34][019]) ;;
*) fail "the click did not place the detector at 512,240: '$(radar)' $out" ;;
esac

out=$(run "$kit" --steps "$open,ui-click:radar_hidden,save") || fail "hiding it: $out"
[ "$(radar)" = "off" ] || fail "Hidden did not write off: '$(radar)' $out"

out=$(run "$kit" --steps "$open,ui-click:radar_visor,save") || fail "on the visor: $out"
[ "$(radar)" = "visor" ] || fail "On the visor did not write visor: '$(radar)' $out"

out=$(run "$kit" --steps "$open,ui-click:radar_default,save") || fail "back to the dash's own: $out"
[ -z "$(radar)" ] || fail "Default left the line: '$(radar)'"

# the car's own dashboard is the one shown: a broken one leaves nothing to click
stem=$(sed -n 's/^stem=//p' "$kit/mod.ini" | tr -d '\r')
mkdir -p "$kit/SIMDATA/DASH" && echo broken >"$kit/SIMDATA/DASH/${stem}DH.FSH"
out=$(run "$kit" --steps "$open,ui-span:radar_dash,0.8,0.8,save") && fail "a broken dashboard of the car's own was not the one read: $out"
rm "$kit/SIMDATA/DASH/${stem}DH.FSH"

# one of the game's own cars: the game reads the key of added cars only, so it cannot be opened
"$editor" --export-car TSupra --into "$work/own" --cd "$repo/original" --port-data "$repo/data" --frames 1 --user "$work/u" >"$work/log" 2>&1 || fail "Export original car: $(cat "$work/log")"
own="$work/own/$(ls "$work/own" | head -n 1)"
out=$(run "$own" --steps "$open,ui-span:radar_dash,0.8,0.8,save")
grep -q "^radar_detector=" "$own/mod.ini" && fail "an original's card took a detector: $(cat "$own/mod.ini")"

exit $failures
