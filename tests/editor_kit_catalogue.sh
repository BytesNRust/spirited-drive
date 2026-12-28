#!/bin/sh
# Deliver > Catalogue on a cloned whole track, with no CD (tests/track_kit_fixture.sh), headless: the licence and description go to the kit's mod.ini, the zip
# is made through Deliver > Zip's table, the picture goes beside it and the form's address is what the browser would open. Cancelled zip: no form.
# usage: editor_kit_catalogue.sh EDITOR STUDIO
set -u
editor=$1
studio=$2
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
mkdir "$work/tmp" && export TMPDIR="$work/tmp/"
export SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy SDL_AUDIODRIVER=dummy
export TNFS_STUDIO_CATALOGUE=1
export TNFS_STUDIO_CATALOGUE_ADDRESS=https://github.com/Some-Org/mods/releases/download/
failures=0
fail() { echo "FAIL: $*" >&2; failures=$((failures + 1)); }
. "$(dirname "$0")/track_kit_fixture.sh"

kit="$work/ws/tracks/my-road"
mkdir -p "$work/ws/tracks"
"$studio" track kit --data "$data" --port-data "$port" --from CL --id my-road --stem MYROAD --name "My Road" --out "$kit" >"$work/log" 2>&1 || { fail "track kit: $(cat "$work/log")"; exit 1; }
printf '\211PNG\r\n\032\nx' > "$work/s.png"
cd "$work" || exit 1   # a step holds 48 characters: the typed paths are short, from here

run() { "$editor" "$kit" --workspace "$work/ws" --user "$work/u" --game no-game --cd "$data" --port-data "$port" --window 1280x800 --frames 30 --steps "$1" >"$work/log" 2>&1; }
open="patience:5,ui-click:deliver,ui-click:catalogue"
fill="$open,ui-click:catalogue_licence,ui-click:catalogue_licence_1,ui-click:catalogue_description,ui-text:Red dusk,ui-click:catalogue_shot_1,ui-text:s.png"

run "$fill,ui-click:catalogue_send,zip-wait,ui-click:zip_cancel,status" || fail "cancelled: $(tail -8 "$work/log")"
grep -q '^open-url:' "$work/log" && fail "a cancelled zip opened the form"
ls "$kit"/build/my-road-*.zip >/dev/null 2>&1 && fail "a cancelled zip left the zip to share"

run "$fill,ui-click:catalogue_send,zip-wait,ui-click:zip_write,build-wait,poll-wait:1,status" || fail "send: $(tail -8 "$work/log")"
[ ! -e "$kit/.unsaved" ] || fail "the card sent is still waiting for Save"
grep -q '^status.*catalogue: attach' "$work/log" || fail "no attach line: $(tail -8 "$work/log")"
grep -qF "open-url: https://github.com/Some-Org/mods/issues/new?template=submit.yml&title=%5Btrack%5D" "$work/log" || fail "no form address: $(tail -8 "$work/log")"
grep -qF "&licence=CC-BY-4.0&description=Red%20dusk" "$work/log" || fail "licence or description not in the address"
grep -qx 'licence=CC-BY-4.0' "$kit/mod.ini" || fail "the card has no licence: $(cat "$kit/mod.ini")"
zip=$(ls "$kit"/build/my-road-*.zip 2>/dev/null | head -1)
[ -n "$zip" ] && unzip -p "$zip" mod.ini | grep -qx 'licence=CC-BY-4.0' || fail "no zip with the licence: $(ls "$kit/build")"
cmp -s "$kit/build/catalogue/shot-1.png" "$work/s.png" || fail "the picture is not beside the zip"

[ "$failures" -eq 0 ] || exit 1
echo "ok"
