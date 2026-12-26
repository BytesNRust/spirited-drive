#!/bin/sh
# Pop-up headlights drawn on a kit car, headless: a face marked by clicking the car in the Model window, unmarked by clicking it again, marked, saved into the card's
# popup= line, and taken off with Clear; one of the game's own cars' go by its tweak into data/car_popup/. Needs the player's game files (original/): skipped without them.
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

# the lid placed and sized inside the face: a new one starts in the middle; dragging its place keeps its size, dragging its size keeps its place
lid() { popup | sed -n 's/^[^;]*;[^;]*;//p'; }   # U0-U1,V0-V1
out=$(run "$kit" --steps "$open,ui-click:popup_box,save") || fail "a lid inside the face: $out"
[ "$(popup)" = "$marked;20-80,20-80" ] || fail "the new lid is not in the card: '$(popup)' $out"
drag() { out=$(run "$kit" --steps "$open,ui-span:popup_$1,0.4,0.6,save") || fail "dragging $1: $out"; set -- $(lid | tr ',-' '  '); u0=${1-0} u1=${2-0} v0=${3-0} v1=${4-0}; }
drag x
[ "$u0" -gt 20 ] && [ $((u1 - u0)) -eq 60 ] && [ "$v0,$v1" = 20,80 ] || fail "dragged across: '$(popup)' $out"
x0=$u0
drag w
[ "$u0" -eq "$x0" ] && [ $((u1 - u0)) -gt 60 ] || [ "$u1" -eq 100 ] && [ "$u0" -eq "$x0" ] || fail "made wider: '$(popup)' $out"
drag y
[ "$v0" -gt 20 ] && [ $((v1 - v0)) -eq 60 ] || fail "dragged along: '$(popup)' $out"
y0=$v0
drag h
[ "$v0" -eq "$y0" ] && [ $((v1 - v0)) -ne 60 ] || [ "$v1" -eq 100 ] && [ "$v0" -eq "$y0" ] || fail "made longer: '$(popup)' $out"
out=$(run "$kit" --steps "$open,ui-click:popup_box,save") || fail "the whole face again: $out"
[ "$(popup)" = "$marked" ] || fail "the lid did not go: '$(popup)'"

out=$(run "$kit" --steps "$open,ui-click:popup_clear,save") || fail "Clear: $out"
[ -z "$(popup)" ] || fail "Clear left the line: '$(popup)'"

# one of the game's own cars: the tweak carries its lids, Copy to game repo writes them into data/car_popup/, and another export of the car shows them
mkdir -p "$work/repo/core/formats" "$work/own" "$work/again"
cp -R "$repo/data" "$work/repo/data" && cp "$repo/core/formats/car_paint.c" "$work/repo/core/formats/" || { fail "a copy of the repo"; exit "$failures"; }
data="$work/repo/data"
rm -rf "${data:?}/car_popup"
orun() { "$editor" --workspace "$ws" --user "$work/u" --cd "$repo/original" --port-data "$data" --window 1440x900 --frames 10 "$@" 2>&1; }
out=$("$editor" --export-car TSupra --into "$work/own" --cd "$repo/original" --port-data "$data" --frames 1 --user "$work/u" 2>&1) || fail "Export original car: $out"
own="$work/own/$(ls "$work/own" | head -n 1)"
out=$(orun "$own" --steps "$open,ui-click:model_picture,ui-click:popup_box,save,tweak-make,status,repo-ask,print-publish,repo-copy,status") || fail "the original's lids: $out"
want=$(sed -n 's/^popup=//p' "$own/mod.ini")
[ -n "$want" ] || fail "the click marked nothing on the original: $out"
case $want in *";20-80,20-80") ;; *) fail "the original's lid has no place: '$want'" ;; esac
grep -qx "popup=$want" "$ws/tweaks/tsupra-tweak/car_popup/TSupra.txt" || fail "the tweak has not the lids: $out"
case $out in *car_popup/TSupra.txt*) ;; *) fail "Copy's question does not list the lids: $out" ;; esac
grep -qx "popup=$want" "$data/car_popup/TSupra.txt" || fail "Copy did not write the lids: $out"
out=$("$editor" --export-car TSupra --into "$work/again" --cd "$repo/original" --port-data "$data" --frames 1 --user "$work/u" 2>&1) || fail "Export again: $out"
again="$work/again/$(ls "$work/again" | head -n 1)"
out=$(orun "$again" --steps "$open,ui-click:model_picture,save") || fail "the game's lids on a fresh export: $out"
[ -z "$(sed -n 's/^popup=//p' "$again/mod.ini")" ] || fail "the fresh export did not show the game's lids (the click added one): '$(sed -n 's/^popup=//p' "$again/mod.ini")' $out"

exit $failures
