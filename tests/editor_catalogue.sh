#!/bin/sh
# Deliver > Catalogue (M8 PR6), headless: for a new track, a kit car and an original's tweak, the window takes a licence, a description and a picture, the card keeps
# them, the zip is made and the address of the catalogue's form is what the browser would open. Not offered without TNFS_STUDIO_CATALOGUE=1, nor with unsaved
# changes. Needs the player's game files (original/): skipped without them.
# usage: editor_catalogue.sh EDITOR REPO
. "$(dirname "$0")/editor_headless_common.sh"
repo=$2
[ -f "$repo/original/SIMDATA/CARFAMS/TSUPRA.CFM" ] || { echo "skip: no original/"; exit 77; }
ws="$work/ws"
mkdir -p "$ws"
printf '\211PNG\r\n\032\nx' > "$work/s.png"
cd "$work" || exit 1   # a step holds 48 characters: the typed paths are short, from here
export TNFS_STUDIO_CATALOGUE=1
export TNFS_STUDIO_CATALOGUE_ADDRESS=https://github.com/Some-Org/mods/releases/download/   # instead of asking our API
run() { "$editor" --workspace "$ws" --user "$work/u" --cd "$repo/original" --port-data "$repo/data" --window 1280x800 "$@"; }
open="ui-click:deliver,ui-click:catalogue"
fill="$open,ui-click:catalogue_licence,ui-click:catalogue_licence_1,ui-click:catalogue_description,ui-text:Red dusk,ui-click:catalogue_shot_1,ui-text:s.png"
form="open-url: https://github.com/Some-Org/mods/issues/new?template=submit.yml&title=%5B"
url_of() { echo "$1" | grep -qF "$form$2%5D" || fail "$2: no form address: $1"; echo "$1" | grep -qF "&licence=CC-BY-4.0&description=Red%20dusk" || fail "$2: licence or description: $1"; }

# a track: the licence and description live in project.ini, the zip's card has them
out=$(run --frames 30 --steps "new-track:1,$fill,ui-click:catalogue_send,status" 2>&1) || fail "Track: $out"
url_of "$out" track
track=$(dirname "$(ls "$ws"/tracks/*/project.ini)")
grep -qx 'licence=CC-BY-4.0' "$track/project.ini" || fail "project.ini has no licence"
zip=$(ls "$track"/build/*.zip 2>/dev/null)
[ -n "$zip" ] && unzip -p "$zip" mod.ini | grep -qx 'licence=CC-BY-4.0' || fail "the track's zip has no licence: $zip"
cmp -s "$track/build/catalogue/shot-1.png" "$work/s.png" || fail "the track's picture is not beside the zip"
# what Send wrote in project.ini is saved: the window opens again straight after it
out=$(run --frames 30 "$track" --steps "$fill,ui-click:catalogue_send,$open,status" 2>&1) || fail "Track, again: $out"
echo "$out" | grep -q 'save your changes first' && fail "the track is unsaved right after sending: $out"

# a slow network: the window goes on drawing while the catalogue's address is asked, says so, and then sends
# (the asking is held until job-release: what is done meanwhile does not depend on how fast the machine draws)
out=$(TNFS_JOB_SLOW_MS=held run --frames 30 "$track" --steps "$open,ui-click:catalogue_send,ui-hover:catalogue_asking,0.5,job-release,status" 2>&1) || fail "Slow network: $out"
echo "$out" | grep -qF "${form}track%5D" || fail "slow network: no form address: $out"
# Cancel while it is asked: nothing is sent
out=$(TNFS_JOB_SLOW_MS=held run --frames 30 "$track" --steps "$open,ui-click:catalogue_send,ui-click:catalogue_cancel,job-release,poll-wait:2,status" 2>&1) || fail "Cancel while asking: $out"
echo "$out" | grep -q '^open-url:' && fail "a form was opened after Cancel: $out"
# Cancel, and the dialog opened again before the answer: nothing is sent until Send is pressed again
out=$(TNFS_JOB_SLOW_MS=held run --frames 30 "$track" --steps "$open,ui-click:catalogue_send,ui-click:catalogue_cancel,$open,job-release,poll-wait:2,status" 2>&1) || fail "Reopen after Cancel: $out"
echo "$out" | grep -q '^open-url:' && fail "a form was opened by reopening after Cancel: $out"

# with no address for the catalogue, Studio says so and sends nothing: no form, the card as it was
out=$(TNFS_STUDIO_CATALOGUE_ADDRESS= run --frames 30 "$track" --steps "$open,ui-click:catalogue_licence,ui-click:catalogue_licence_0,ui-click:catalogue_send,status" 2>&1) || fail "No address: $out"
echo "$out" | grep -q '^open-url:' && fail "a form was opened with no catalogue: $out"
echo "$out" | grep -q 'catalogue: no address' || fail "no address is not said: $out"
grep -qx 'licence=CC-BY-4.0' "$track/project.ini" || fail "nothing was to be sent, yet the licence changed"

# somebody else's content is sent as such: the card and the form carry the identifier
out=$(run --frames 30 "$track" --steps "$open,ui-click:catalogue_licence,ui-click:catalogue_licence_4,ui-click:catalogue_send,status" 2>&1) || fail "Third party: $out"
echo "$out" | grep -qF "&licence=LicenseRef-third-party" || fail "third party: no identifier in the form: $out"
grep -qx 'licence=LicenseRef-third-party' "$track/project.ini" || fail "third party: not in project.ini"

# a kit car: Deliver > Zip's table comes first; the address when the zip is written, none when it is cancelled
out=$(run --frames 10 --steps new-car:0 2>&1) || fail "New car: $out"
kit="$ws/cars/car-supra"
out=$(TNFS_STUDIO_CATALOGUE= run --frames 10 "$kit" --steps "$open" 2>&1) && fail "Catalogue is offered without TNFS_STUDIO_CATALOGUE"
out=$(run --frames 30 "$kit" --steps "$open,ui-click:catalogue_send,status" 2>&1) && echo "$out" | grep -q '^open-url:' && fail "sent with no licence: $out"
grep -q '^licence=' "$kit/mod.ini" && fail "the card has a licence nobody chose"
out=$(run --frames 30 "$kit" --steps "$fill,ui-click:catalogue_send,zip-wait,ui-click:zip_cancel,status" 2>&1) || fail "Car, cancelled: $out"
echo "$out" | grep -q '^open-url:' && fail "a cancelled zip opened the form: $out"
out=$(run --frames 30 "$kit" --steps "$fill,ui-click:catalogue_send,zip-wait,ui-click:zip_write,build-wait,poll-wait:1,status" 2>&1) || fail "Car: $out"
echo "$out" | grep '^status' | tail -1 | grep -q 'catalogue: attach' || fail "the attach line did not stay after the zip build: $out"
url_of "$out" car
grep -qx 'licence=CC-BY-4.0' "$kit/mod.ini" || fail "the car's card has no licence"
ls "$kit"/build/car-supra-*.zip >/dev/null 2>&1 || fail "no zip of the car to share"
cmp -s "$kit/build/catalogue/shot-1.png" "$work/s.png" || fail "the car's picture is not beside the zip"

# an original's tweak: unsaved changes are refused, then the tweak's card keeps the licence through the zip
out=$(run --frames 30 --steps "tweak-open-row:CY1,sun:120,30,70,$open,status" 2>&1) || fail "Tweak, unsaved: $out"
echo "$out" | grep -q 'catalogue: save your changes first' || fail "unsaved changes were not refused: $out"
out=$(run --frames 30 --steps "tweak-open-row:CY1,sun:120,30,70,save,$fill,ui-click:catalogue_send,status" 2>&1) || fail "Tweak: $out"
url_of "$out" tweak
grep -qx 'licence=CC-BY-4.0' "$ws"/tweaks/*/mod.ini || fail "the tweak's card has no licence"
[ "$failures" = 0 ] || exit 1
