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

# one of the game's own cars: its pipes are the game's until edited; the tweak carries them, Copy to game repo writes them into data/car_pipes/
mkdir -p "$work/repo/core/formats" "$work/own"
cp -R "$repo/data" "$work/repo/data" && cp "$repo/core/formats/car_paint.c" "$work/repo/core/formats/" || { fail "a copy of the repo"; exit "$failures"; }
data="$work/repo/data"
printf 'pipes=0.50,0.22,0.55\n' > "$data/car_pipes/TSupra.txt"   # the test's own value: the game's is tuned
orun() { "$editor" --workspace "$ws" --user "$work/u" --cd "$repo/original" --port-data "$data" --window 1440x900 --frames 10 "$@" 2>&1; }
out=$("$editor" --export-car TSupra --into "$work/own" --cd "$repo/original" --port-data "$data" --frames 1 --user "$work/u" 2>&1) || fail "Export original car: $out"
own="$work/own/$(ls "$work/own" | head -n 1)"
out=$(orun "$own" --steps repo-ask,print-publish,status)
case $out in *car_pipes*) fail "an untouched original lists its pipes: $out" ;; esac
out=$(orun "$own" --steps "$open,ui-click:pipes_add,save,tweak-make,status,repo-ask,print-publish,repo-copy,status") || fail "the original's pipes: $out"
want="0.50,0.22,0.55;-0.50,0.22,0.55"
[ "$(sed -n 's/^pipes=//p' "$own/mod.ini")" = "$want" ] || fail "Add did not mirror the game's own pipe: '$(sed -n 's/^pipes=//p' "$own/mod.ini")' $out"
grep -qx "pipes=$want" "$ws/tweaks/tsupra-tweak/car_pipes/TSupra.txt" || fail "the tweak has not the pipes: $out"
case $out in *car_pipes/TSupra.txt*) ;; *) fail "Copy's question does not list the pipes: $out" ;; esac
grep -qx "pipes=$want" "$data/car_pipes/TSupra.txt" || fail "Copy did not write the pipes: $out"

exit $failures
