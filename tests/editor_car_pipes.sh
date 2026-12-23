#!/bin/sh
# The exhaust pipes of a kit car, headless: added, dragged by their marker on the Model view, taken off and put back to the default in the Model window; Save writes the
# card's pipes= line. Needs the player's game files (original/): skipped without them.
# usage: editor_car_pipes.sh EDITOR REPO
. "$(dirname "$0")/editor_headless_common.sh"
repo=$2
[ -f "$repo/original/SIMDATA/CARFAMS/TSUPRA.CFM" ] || { echo "skip: no original/"; exit 77; }
ws="$work/ws"
mkdir -p "$ws"
run() { "$editor" --workspace "$ws" --user "$work/u" --cd "$repo/original" --port-data "$repo/data" --window 1440x900 --frames 10 "$@" 2>&1; }
kit="$ws/cars/car-supra"
pipes() { sed -n 's/^pipes=//p' "$kit/mod.ini"; }
open=ui-click:step_Model,ui-click:pipes_header

out=$(run --steps new-car:0) || fail "New car: $out"
[ -z "$(pipes)" ] || fail "a new car already has pipes: $(pipes)"

out=$(run "$kit" --steps "$open,ui-click:pipes_add,save") || fail "adding a pipe: $out"
[ "$(pipes)" = "0.45,0.22,0.55;-0.45,0.22,0.55" ] || fail "a pipe added does not mirror the one there: '$(pipes)' $out"

out=$(run "$kit" --steps "$open,ui-click:pipes_remove_1,save") || fail "removing a pipe: $out"
[ "$(pipes)" = "0.45,0.22,0.55" ] || fail "the second pipe is not gone: '$(pipes)'"

out=$(run "$kit" --steps "$open,ui-span:pipe_marker_0,0.5,4.0,save") || fail "dragging a marker: $out"
case "$(pipes)" in
""|"0.45,0.22,0.55") fail "the marker's drag did not move the pipe: '$(pipes)'" ;;
esac

out=$(run "$kit" --steps "$open,ui-click:pipes_default,save") || fail "back to the default: $out"
[ -z "$(pipes)" ] || fail "Default left the line: '$(pipes)'"

exit $failures
