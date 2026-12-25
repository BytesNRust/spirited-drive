#!/bin/sh
# The player's path to a car's dash lighting: a kit with no dash.psd, Masks > Create dash PSD (clicked), the PSD converts by itself and the night mask stays the car's.
# Needs the game's files (original/). usage: editor_car_dash_psd.sh EDITOR ORIGINAL_DIR DATA_DIR
. "$(dirname "$0")/editor_headless_common.sh"
orig=$2 data=$3
[ -r "$orig/SIMDATA/CARFAMS/ANSX.CFM" ] || { echo "skip: no game files in $orig"; exit 77; }
runs=0
studio() { runs=$((runs + 1)); "$editor" "$@" --user "$work/player$runs" >"$work/log" 2>&1; }
mkdir -p "$work/cars"
studio --export-car ANSX --into "$work/cars/k" --cd "$orig" --port-data "$data" --frames 1 || { fail "Export original car: $(cat "$work/log")"; exit "$failures"; }
k=$(ls -d "$work/cars/k"/*/ | head -n 1); k=${k%/}
psd="$k/art-source/masks/dash.psd" png="$k/art-generated/dash_masks/dash_mask.png"
[ ! -e "$psd" ] || fail "the exported kit has a dash.psd already"
[ -f "$png" ] && cp "$png" "$work/before.png"
studio "$k" --cd "$orig" --port-data "$data" --frames 30 --steps ui-click:step_Look,ui-click:dash_psd,psd-wait:2500
[ -f "$psd" ] || { fail "Create dash PSD made no dash.psd: $(tail -8 "$work/log")"; exit "$failures"; }
[ -f "$png" ] || fail "no dash_mask.png after the PSD: $(tail -8 "$work/log")"
if [ -f "$work/before.png" ]; then
    cmp -s "$png" "$work/before.png" || fail "an unpainted PSD changed the car's night mask"
fi
grep -q "Kept, not replaced" "$work/log" && fail "the car's mask counts as edited by hand: $(tail -8 "$work/log")"
[ "$failures" -eq 0 ] && echo "editor_car_dash_psd: ok"
exit "$failures"
