#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# tnfs-studio od1 import on a made-up disc (od1_disc writes it): the car mod made from it. The donor car is the CD's, so without original/ it is left out.
# usage: studio_od1_import.sh <tnfs-studio> <od1_disc> <original> <data>
set -eu
studio=$1
original=$3
port=$4
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_od1.XXXXXX")
trap 'rm -rf "${work:?}"' EXIT

fail() { echo "FAIL: $1" >&2; cat "$work/out" >&2; exit 1; }
import() { "$studio" od1 import "$@" --data "$original" --port-data "$port" > "$work/out" 2>&1; }

donor=$(find "$original/" -iname DVIPER.CFM 2>/dev/null | head -n 1)
if [ -z "$donor" ]; then echo "ok (no CD: import left out)"; exit 0; fi

"$2" "$work"
piece="$work/piece"
import "$work/good" good "$piece" || fail "the car was not imported"
[ "$(cat "$piece/SIMDATA/CARFAMS/NGOOD.PDN")" = phys ] || fail "the physics are not the disc's"
[ "$(cat "$piece/SIMDATA/CARSPECS/NGOOD.PBS")" = specs ] || fail "the specs are not the disc's"
[ "$(head -c 4 "$piece/SIMDATA/CARFAMS/NGOOD.CFM")" = wwww ] || fail "no car file"
grep -a -q ORIP "$piece/SIMDATA/CARFAMS/NGOOD.CFM" || fail "the mesh was not converted"
[ "$(find "$piece/car_masks" -type f | LC_ALL=C sort | sed 's|.*/car_masks/||' | tr '\n' ' ')" = "NGOOD/Shad_lo_mask.png NGOOD/Shad_mask.png NGOOD/glas_lo_mask.png NGOOD/glas_mask.png " ] ||
    fail "the masks are not the tail lights' and the glass's: $(find "$piece/car_masks" -type f)"
# the two loading screens are the Car Showcase's photos; the card stays New car's (Studio draws it)
grep -qx "photos=photo1.png,photo2.png" "$piece/mod.ini" || fail "mod.ini lists no photos"
png_size() { od -A n -t u1 -j 16 -N 8 "$1" | awk 'NF { print $3 * 256 + $4, $7 * 256 + $8 }'; }
for photo in photo1.png photo2.png; do [ "$(png_size "$piece/$photo")" = "320 183" ] || fail "$photo is not the clean photo, 320 wide"; done
cmp -s "$piece/card.png" "$port/../editor/art/empty_car/card.png" || fail "the card is not New car's"
# the disc's second colour is a skin: the textures that differ, with the car's tail lights' and glass's masks
skin="$piece/skins/second-colour"
[ "$(find "$skin" -type f 2>/dev/null | LC_ALL=C sort | sed 's|.*/||' | tr '\n' ' ')" = "Shad.png Shad_lo.png Shad_lo_mask.png Shad_mask.png glas_lo_mask.png glas_mask.png " ] ||
    fail "the second colour's skin is not there: $(find "$piece/skins" 2>/dev/null)"
[ "$(png_size "$skin/Shad.png")" = "4 1" ] || fail "the skin's texture is not the car's size"
[ "$(od -A n -t u1 -j 25 -N 1 "$skin/Shad.png" | tr -d ' ')" = 3 ] || fail "the skin's texture does not keep the palette's indexes"
# (the made-up mesh is no car's, so only the skin's findings count)
"$studio" validate "$piece" > "$work/out" 2>&1 || true
grep -q 'PIECE\.' "$work/out" || fail "the car was not checked"
if grep -q 'PIECE\.SKIN' "$work/out"; then fail "the skin is not a valid one"; fi
# a second import keeps a card of one's own, and replaces a generic one
cp "$piece/photo1.png" "$piece/card.png"
import "$work/good" good "$piece" --force || fail "the car was not imported again"
cmp -s "$piece/card.png" "$piece/photo1.png" || fail "a second import lost the card"
# the disc's engine (its middle sample) and gear change, as 16-bit mono WAVs at the sample's own rate
rate_of() { od -A n -t u4 -j 24 -N 4 "$1" | tr -d ' '; }
[ "$(rate_of "$piece/engine.wav")" = 44085 ] || fail "the engine is not the middle sample"
[ "$(rate_of "$piece/shift.wav")" = 22050 ] || fail "the gear change is not the disc's"
[ "$(od -A n -t d2 -j 44 -N 2 "$piece/engine.wav" | tr -d ' ')" = 8192 ] || fail "the engine's samples are wrong"
[ ! -e "$piece/engine_off.wav" ] || fail "an off-throttle engine was made up"
grep -q 'Skyline GOOD' "$piece/mod.ini" || fail "the car has no name"

if import "$work/good" GOOD "$piece"; then fail "a piece was overwritten without --force"; fi
import "$work/good" GOOD "$piece" --force --name "My car" || fail "--force failed"
grep -q 'My car' "$piece/mod.ini" || fail "--name was not used"

# a car that cannot be read leaves no piece
if import "$work/disc" BAD "$work/bad"; then fail "a car with no mesh was imported"; fi
[ ! -e "$work/bad" ] || fail "a half-made piece was left"
if import "$work/disc" NOPE "$work/nope"; then fail "a car that is not there was imported"; fi
grep -q 'no ZNOPE.VSM' "$work/out" || fail "it does not say what is missing"
