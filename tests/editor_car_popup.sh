#!/bin/sh
# Pop-up headlights drawn on a kit car, headless: a face marked by clicking the car in the Model window, unmarked by clicking it again, marked, saved into the card's
# popup= line, and taken off with Clear; a car made as a clone of one of the game's takes the same steps. Needs the player's game files (original/): skipped without them.
# usage: editor_car_popup.sh EDITOR REPO
. "$(dirname "$0")/editor_headless_common.sh"
repo=$2
[ -f "$repo/original/SIMDATA/CARFAMS/TSUPRA.CFM" ] || { echo "skip: no original/"; exit 77; }
ws="$work/ws"
mkdir -p "$ws"
run() { "$editor" --workspace "$ws" --user "$work/u" --cd "$repo/original" --port-data "$repo/data" --window 1440x900 --frames 10 "$@" 2>&1; }
kit="$ws/cars/car-supra"
popup() { sed -n 's/^popup=//p' "$kit/mod.ini"; }
open=ui-click:step_Model,ui-click:popup_header

out=$(run --steps new-car:0) || fail "New car: $out"
[ -z "$(popup)" ] || fail "a new car already has lids: $(popup)"

out=$(run "$kit" --steps "$open,ui-click:model_picture,save") || fail "marking a face: $out"
case "$(popup)" in
"30,0;"[0-9]*) ;;
*) fail "the clicked face is not in the card: '$(popup)' $out" ;;
esac
marked=$(popup)

out=$(run "$kit" --steps "$open,ui-click:model_picture,save") || fail "unmarking: $out"
[ -z "$(popup)" ] || fail "a second click did not unmark: '$(popup)' (was '$marked')"

out=$(run "$kit" --steps "$open,ui-click:model_picture,ui-click:popup_up,save") || fail "the preview raised: $out"
[ "$(popup)" = "$marked" ] || fail "raising the preview changed the card: '$(popup)'"

out=$(run "$kit" --steps "$open,ui-click:popup_clear,save") || fail "Clear: $out"
[ -z "$(popup)" ] || fail "Clear left the line: '$(popup)'"

exit $failures
