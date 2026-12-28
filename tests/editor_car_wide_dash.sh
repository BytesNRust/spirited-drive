#!/bin/sh
# The wide dashboard picture on a car's page, headless: shaded for a car with no dashboard of its own; with one, its template is
# written, a finished picture applied (--wide-dash, as Choose picture... does), a wrong size told, and Remove takes it out.
# Needs the player's game files (original/): skipped without them.
# usage: editor_car_wide_dash.sh EDITOR REPO TEST_WIDE_DASH
. "$(dirname "$0")/editor_headless_common.sh"
repo=$2
[ -f "$repo/original/SIMDATA/CARFAMS/TSUPRA.CFM" ] || { echo "skip: no original/"; exit 77; }
ws="$work/ws"
mkdir -p "$ws"
# the section is under the card's photos: a window tall enough to draw it unscrolled
run() { "$editor" --workspace "$ws" --user "$work/u" --cd "$repo/original" --port-data "$repo/data" --window 1440x2000 --frames 10 "$@" 2>&1; }
"$3" write "$work"
kit="$ws/cars/car-supra"

out=$(run --steps new-car:0) || fail "New car: $out"
stem=$(sed -n 's/^stem=//p' "$kit/mod.ini" | tr -d '\r')
[ -n "$stem" ] || fail "no car"
out=$(run "$kit" --steps ui-click:wide_template) || fail "the page: $out"
[ ! -e "$kit/art-source/dash_wide" ] || fail "a car with no dashboard of its own wrote a template"

mkdir -p "$kit/SIMDATA/DASH" && cp "$work/bank.FSH" "$kit/SIMDATA/DASH/${stem}DH.FSH"
out=$(run "$kit" --steps ui-click:wide_template) || fail "Write template: $out"
[ -s "$kit/art-source/dash_wide/${stem}_template.png" ] || fail "no template: $out"

out=$(run "$kit" --wide-dash "$work/picture.png") || fail "applying a picture: $out"
[ -s "$kit/art-generated/dash_wide/$stem.png" ] || fail "the picture was not applied: $out"

out=$(run "$kit" --wide-dash "$work/small.png") && fail "a 4 x 3 picture was taken"
case "$out" in *"4 x 3"*"1344 x 576"*) ;; *) fail "it does not say the sizes: $out" ;; esac
[ -s "$kit/art-generated/dash_wide/$stem.png" ] || fail "a refused picture took the earlier one away"

# the mask PSD: made once, and its mask follows it while there is a picture
out=$(run "$kit" --steps ui-click:wide_psd) || fail "Create mask PSD: $out"
[ -s "$kit/art-source/dash_wide/$stem.psd" ] || fail "no mask PSD: $out"
[ -s "$kit/art-generated/dash_wide/${stem}_mask.png" ] || fail "the PSD's mask was not made: $out"

# the wipers: three clicks on the picture make a blade's line (pivot, tip at rest, tip at the top), Clear takes it out
txt="$kit/art-generated/dash_wide/$stem.txt"
out=$(run "$kit" --steps ui-click:wide_wipers,ui-at:wipers_canvas,0.5,ui-at:wipers_canvas,0.25,ui-at:wipers_canvas,0.75) || fail "Place wipers: $out"
grep -Eq '^wiper=6[67][0-9] 28[0-9] 3[34][0-9] 28[0-9] 10[01][0-9] 28[0-9]$' "$txt" || fail "no wiper line from three clicks: $(cat "$txt" 2>/dev/null) $out"
out=$(run "$kit" --steps ui-click:wide_wipers,ui-at:wipers_canvas,0.5) || fail "a click on a placed blade: $out"
[ "$(grep -c '^wiper=' "$txt")" = 1 ] || fail "one click made or lost a line"
out=$(run "$kit" --steps ui-click:wide_wipers,ui-click:wipers_clear) || fail "Clear: $out"
if grep -q '^wiper=' "$txt" 2>/dev/null; then fail "Clear left the line"; fi

out=$(run "$kit" --steps ui-click:wide_remove) || fail "Remove: $out"
[ ! -e "$kit/art-generated/dash_wide/$stem.png" ] || fail "Remove left the picture: $out"
[ ! -e "$kit/art-generated/dash_wide/${stem}_mask.png" ] || fail "Remove left the mask: $out"

exit $failures
