#!/bin/sh
# The Card step of a whole track, with no CD (tests/track_kit_fixture.sh): name, author, description and licence are typed in the window as on an own
# track's card, headless, kept in the kit's mod.ini and built into the piece; a name left empty is said and not kept.
# usage: editor_kit_card.sh EDITOR STUDIO
set -u
editor=$1
studio=$2
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
mkdir "$work/tmp" && export TMPDIR="$work/tmp/"
export SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy SDL_AUDIODRIVER=dummy
failures=0
fail() { echo "FAIL: $*" >&2; failures=$((failures + 1)); }
. "$(dirname "$0")/track_kit_fixture.sh"

kit="$work/ws/tracks/my-road"
mkdir -p "$work/ws/tracks"
"$studio" track kit --data "$data" --port-data "$port" --from CL --id my-road --stem MYROAD --name "My Road" --out "$kit" >"$work/log" 2>&1 || { fail "track kit: $(cat "$work/log")"; exit 1; }

run() { "$editor" "$kit" --workspace "$work/ws" --user "$work/u" --game no-game --cd "$data" --port-data "$port" --window 1280x800 --frames 6 --steps "$1" >"$work/log" 2>&1; }

run "patience:5,ui-click:card_name,ui-text:Coast Run,key:Return,ui-click:card_author,ui-text:Ana,key:Return,ui-click:card_description,ui-text:Fast and wide,key:Return,ui-click:card_licence,ui-click:card_lic_0,patience:5,build" ||
    fail "typing the card: $(tail -8 "$work/log")"
grep -q '^build: built ' "$work/log" || fail "the kit does not build: $(tail -5 "$work/log")"
for l in "name=Coast Run" "author=Ana" "description=Fast and wide"; do
    grep -q "^$l\$" "$kit/mod.ini" || fail "the kit's mod.ini lacks $l: $(cat "$kit/mod.ini")"
    grep -q "^$l\$" "$kit/build/piece/mod.ini" || fail "the piece's mod.ini lacks $l"
done
grep -q '^licence=.' "$kit/mod.ini" || fail "no licence in the card: $(cat "$kit/mod.ini")"
grep -q '^licence=.' "$kit/build/piece/mod.ini" || fail "no licence in the piece's card"

# opened again the boxes show what the card says: emptied, the author leaves the card; a name left empty is said and the old one stays
run "patience:5,ui-click:card_author,key:Backspace,key:Backspace,key:Backspace,key:Return,ui-click:card_name,key:Backspace,key:Return,patience:5,ui-rect:kit_card_refused" ||
    fail "an empty name is not said: $(tail -8 "$work/log")"
grep -q '^author=' "$kit/mod.ini" && fail "an emptied author stays in the card"
grep -q '^name=Coast Run$' "$kit/mod.ini" || fail "an empty name changed the card: $(cat "$kit/mod.ini")"

[ "$failures" -eq 0 ] || exit 1
echo "ok"
