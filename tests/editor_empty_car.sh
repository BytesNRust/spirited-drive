#!/bin/sh
# New > Car (M9), headless, with no CD: the New window's Car makes <workspace>/cars/<id> as a copy of data/empty_car under the name typed, and opens it; the kit builds and
# passes `car check`, the game takes its zip as a mod with no CD files, and (with the player's game files in original/) the built car races.
# usage: editor_empty_car.sh EDITOR STUDIO TNFS REPO
. "$(dirname "$0")/editor_headless_common.sh"
studio=$2 tnfs=$3 repo=$4
ws="$work/ws"
mkdir -p "$ws" "$work/nocd"
run() { "$editor" --workspace "$ws" --user "$work/u" --cd "$work/nocd" --port-data "$repo/data" --frames 6 --steps "$1" >"$work/log" 2>&1; }
new() { echo "ui-click:origin_new,patience:10,ui-click:wizard_car,patience:5,ui-click:wizard_name,patience:5,ui-text:$1,patience:5,ui-click:wizard_create,patience:30,title"; }

run "$(new 'My box')" || fail "New car: $(tail -3 "$work/log")"
grep -q '^title: .*my-box' "$work/log" || fail "the new car is not the one open: $(tail -3 "$work/log")"
kit="$ws/cars/my-box"
for line in id=my-box 'name=My box' sound_from=supra dash_from=supra type=car; do
    grep -qx "$line" "$kit/mod.ini" 2>/dev/null || fail "mod.ini lacks $line"
done
# default colours and masks, as a clone brings its donor's: without the masks a chosen colour, the brake lights and the headlights do nothing
grep -q "^paints=.*:[0-9a-f]\{6\}," "$kit/mod.ini" || fail "the empty car offers no colours"
for m in topv frnt rsid bott frnt_lo rear_lo side_lo; do
    [ -s "$kit/art-generated/car_masks/${m}_mask.png" ] || fail "the empty car has no ${m} mask"
done
[ -s "$kit/art-generated/dash_masks/dash_mask.png" ] || fail "the empty car has no dash mask of its donor"
grep -qx 'stem=XEMPTY' "$kit/mod.ini" && fail "the car keeps the placeholder stem"
[ -e "$kit.making" ] && fail "New car left its scratch folder"

# File > New car in Cars opens the New window on the empty car: the same car, two steps less
"$editor" "$kit" --workspace "$ws" --user "$work/u" --cd "$work/nocd" --port-data "$repo/data" --frames 10 \
    --steps "ui-click:menu_file,patience:5,ui-click:menu_new_car,patience:10,ui-click:wizard_name,patience:5,ui-text:Menu box,patience:5,ui-click:wizard_create,patience:30,title" >"$work/log" 2>&1 || fail "File > New car: $(tail -3 "$work/log")"
grep -q '^title: .*menu-box' "$work/log" || fail "File > New car did not make and open the car: $(tail -3 "$work/log")"
grep -qx sound_from=supra "$ws/cars/menu-box/mod.ini" 2>/dev/null || fail "File > New car made something else than the empty car"

# the same name again: refused, the first untouched
before=$(cksum < "$kit/mod.ini")
run "ui-click:origin_new,patience:10,ui-click:wizard_car,patience:5,ui-click:wizard_name,patience:5,ui-text:My box,patience:5,ui-click:wizard_create,patience:10,ui-rect:wizard_create" || fail "a taken id: the window did not stay: $(tail -3 "$work/log")"
[ "$(cksum < "$kit/mod.ini")" = "$before" ] || fail "the refused car changed the first"

"$studio" car build "$kit" >"$work/log" 2>&1 || fail "car build: $(tail -5 "$work/log")"
"$studio" car check "$kit" >"$work/log" 2>&1 || fail "car check: $(tail -5 "$work/log")"
ls "$kit"/build/piece/car_masks/*/rsid_mask.png >/dev/null 2>&1 || fail "the built car has no masks"
"$tnfs" --check-mod --no-cd "$kit/build/my-box.zip" >"$work/log" 2>&1
grep -q '^ok-no-cd' "$work/log" || fail "the zip is not a mod without CD files: $(tail -5 "$work/log")"

if [ -f "$repo/original/SIMDATA/CARFAMS/DVIPER.CFM" ]; then
    mkdir "$work/race" && . "$(dirname "$0")/../tools/capture_preset.sh" && capture_preset_files "$work/race"
    SDL_RENDER_DRIVER=software TNFS_NO_SEND=1 "$tnfs" --data "$repo/original" --user "$work/race" --mods "$kit/build/piece" --drive TR1 --car my-box --racers 1 --node 200 \
        --screenshot "$work/race.ppm" >"$work/log" 2>&1 || fail "the empty car did not race: $(tail -5 "$work/log")"
    [ -s "$work/race.ppm" ] || fail "no frame of the empty car"
fi
[ "$failures" -eq 0 ]
