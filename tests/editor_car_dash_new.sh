#!/bin/sh
# A dashboard of the player's own art on a car's page, headless: its two pictures taken in (--own-dash, --own-wheel, as Choose...
# does), a dial's point dragged in the window, the car's four dashboard files made, and a second Make asking before it replaces them.
# Needs the player's game files (original/): skipped without them.
# usage: editor_car_dash_new.sh EDITOR REPO TEST_DASH_SPEC
. "$(dirname "$0")/editor_headless_common.sh"
repo=$2
[ -f "$repo/original/SIMDATA/CARFAMS/TSUPRA.CFM" ] || { echo "skip: no original/"; exit 77; }
ws="$work/ws"
mkdir -p "$ws"
run() { "$editor" --workspace "$ws" --user "$work/u" --cd "$repo/original" --port-data "$repo/data" --window 1440x2000 --frames 10 "$@" 2>&1; }
"$3" write "$work"
kit="$ws/cars/car-supra"
own="$kit/art-source/dash_own"

out=$(run --steps new-car:0) || fail "New car: $out"
stem=$(sed -n 's/^stem=//p' "$kit/mod.ini" | tr -d '\r')
[ -n "$stem" ] || fail "no car"
out=$(run "$kit" --steps ui-click:own_points) || fail "the page: $out"
[ ! -e "$own/dash.ini" ] || fail "looking at the window wrote a file"

out=$(run "$kit" --own-dash "$work/wheel.png") && fail "a 160 x 160 dashboard was taken"
case "$out" in *"160 x 160"*"640 x 480"*) ;; *) fail "it does not say the sizes: $out" ;; esac
out=$(run "$kit" --own-dash "$work/dash.png" --own-wheel "$work/wheel.png") || fail "taking the pictures: $out"
[ -s "$own/dash.png" ] && [ -s "$own/wheel.png" ] || fail "the pictures were not kept: $out"

out=$(run "$kit" --steps ui-click:own_points,ui-span:own_speed_centre,0.5,3) || fail "dragging a point: $out"
x=$(sed -n 's/^speedo = \([0-9]*\) .*/\1/p' "$own/dash.ini")
[ -n "$x" ] && [ "$x" -gt 200 ] || fail "the speedometer's centre did not move right: $x"

# an unsaved card: Make waits for Save, as it writes the card itself
out=$(run "$kit" --steps ui-click:card_Year,ui-text:1999,key:Tab,ui-click:own_points,ui-click:own_make) || fail "Make on an unsaved card: $out"
[ ! -e "$kit/SIMDATA/DASH/${stem}DH.FSH" ] || fail "Make ran over an unsaved card"

out=$(run "$kit" --steps ui-click:own_points,ui-click:own_make) || fail "Make: $out"
for f in "DASH/${stem}DH.FSH" "DASH/${stem}DH.FMM" "GDASH/${stem}DH.FSH" "GDASH/${stem}DH.FMM"; do
    [ -s "$kit/SIMDATA/$f" ] || fail "no $f: $out"
done

: > "$kit/SIMDATA/DASH/${stem}DH.FMM"
out=$(run "$kit" --steps ui-click:own_points,ui-click:own_make) || fail "Make again: $out"
[ ! -s "$kit/SIMDATA/DASH/${stem}DH.FMM" ] || fail "a second Make did not ask first"
out=$(run "$kit" --steps ui-click:own_points,ui-click:own_make,ui-click:own_replace) || fail "Replace: $out"
[ -s "$kit/SIMDATA/DASH/${stem}DH.FMM" ] || fail "Replace did not make the files: $out"

# figures and a rev bar, ticked in the window: kept in dash.ini, and Make puts their places in mod.ini
out=$(run "$kit" --steps ui-click:own_points,ui-click:own_figures,ui-click:own_revbar,ui-click:own_make,ui-click:own_replace) || fail "figures and bar: $out"
grep -q '^figures = ' "$own/dash.ini" && grep -q '^revbar = ' "$own/dash.ini" || fail "dash.ini does not keep them: $out"
grep -q '^speed_digits=[0-9]' "$kit/mod.ini" && grep -q '^rpm_bar=[0-9]' "$kit/mod.ini" || fail "mod.ini does not place them: $out"

exit $failures
