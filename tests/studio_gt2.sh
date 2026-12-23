#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# tnfs-studio gt2 list and import on a made-up disc (gt2_disc_write writes it; nothing comes from a real one): as a folder and as an .iso.
# The import takes its donor from the game's CD: without one it is left out.
# usage: studio_gt2.sh <tnfs-studio> <gt2_disc_write> <original> <data>
set -eu
studio=$1
writer=$2
original=$3
port=$4
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_gt2.XXXXXX")
trap 'rm -rf "${work:?}"' EXIT

fail() { echo "FAIL: $1" >&2; cat "$work/out" >&2; exit 1; }
has() { grep -qxF "$1" "$work/out" || fail "no line '$1'"; }

"$2" "$work"
for disc in "$work/disc" "$work/disc.iso"; do
    "$studio" gt2 list "$disc" > "$work/out" 2>&1 || fail "list of $disc failed"
    has "a-emn  Made Up Coupe '97, 1500 kg, 5 gears"
    ! grep -q a-emr "$work/out" || fail "a car with no model was listed"
done

mkdir "$work/empty"
if "$studio" gt2 list "$work/empty" > "$work/out" 2>&1; then fail "a folder with no disc passed"; fi
grep -q 'GT2.VOL' "$work/out" || fail "it does not say what is missing"
"$studio" gt2 --help > "$work/out" 2>&1 || fail "no help"
grep -q '^usage: tnfs-studio gt2 list DISC' "$work/out" || fail "the help does not show the form"
grep -q 'tnfs-studio gt2 import DISC CODE PIECE' "$work/out" || fail "the help does not show import"

if "$studio" gt2 import "$work/disc" none "$work/p-none" > "$work/out" 2>&1; then fail "a car that is not there was imported"; fi
if "$studio" gt2 import "$work/disc" a-emr "$work/p-nomodel" > "$work/out" 2>&1; then fail "a car with no model was imported"; fi
[ ! -e "$work/p-none" ] && [ ! -e "$work/p-nomodel" ] || fail "a refused import left a piece"

donor=$(find "$original/" -iname DVIPER.CFM 2>/dev/null | head -n 1)
if [ -z "$donor" ]; then echo "ok (no CD: import left out)"; exit 0; fi
for disc in "$work/disc" "$work/disc.iso"; do
    piece="$work/piece-$(basename "$disc")"
    "$studio" gt2 import "$disc" A-EMN "$piece" --data "$original" --port-data "$port" > "$work/out" 2>&1 || fail "import of $disc failed"
    for line in id=gt2-a-emn "name=Made Up Coupe '97" stem=GAXEMN sound_from=viper; do grep -qx "$line" "$piece/mod.ini" || fail "mod.ini has no $line"; done
    cfm=$(find "$piece" -name GAXEMN.CFM | head -n 1)
    [ -n "$cfm" ] || fail "no CFM"
    ! cmp -s "$cfm" "$donor" || fail "the CFM is still the donor's"
    grep -qx 'paints=Red:f80000,Blue:0000f8' "$piece/mod.ini" || fail "mod.ini has not the disc's two colours"
    for tex in body body_lo; do [ -f "$piece/car_masks/GAXEMN/${tex}_mask.png" ] || fail "no mask ${tex}"; done
    "$writer" --has-lamp "$piece/car_masks/GAXEMN/body_mask.png" || fail "the mask has not the night picture's lamps"
    wav=$(find "$piece" -name engine.wav | head -n 1)
    [ -n "$wav" ] || fail "no engine.wav"
    [ "$(od -A n -t u4 -j 24 -N 4 "$wav" | tr -d ' ')" = 22050 ] || fail "engine.wav is not the disc's mid loop"
    [ ! -e "$piece/disc_source" ] || fail "the converted model was left in the piece"
    "$studio" validate "$piece" > "$work/out" 2>&1 || fail "the piece does not validate"
    "$studio" unpack "$(find "$piece" -name GAXEMN.PBS | head -n 1)" "$piece.specs" > "$work/out" 2>&1 || fail "the piece's PBS does not unpack"
    # 1500 kg, five gears + 2, 7000 rpm: the disc's physics over the donor's
    for row in "0x008	unknown_008	i32	98304000" "0x058	gear_limit	i32	7" "0x0ac	unknown_0ac	i32	7000"; do
        grep -qxF "$row" "$piece.specs/specs.tsv" || fail "the PBS has no '$row'"
    done
done
cmp -s "$(find "$work/piece-disc" -name GAXEMN.CFM)" "$(find "$work/piece-disc.iso" -name GAXEMN.CFM)" || fail "folder and .iso differ"
if "$studio" gt2 import "$work/disc" a-emn "$work/piece-disc" --data "$original" --port-data "$port" > "$work/out" 2>&1; then fail "a piece was overwritten without --force"; fi
"$studio" gt2 import "$work/disc" a-emn "$work/piece-disc" --data "$original" --port-data "$port" --force --name "Mine" > "$work/out" 2>&1 || fail "--force failed"
grep -qx "name=Mine" "$work/piece-disc/mod.ini" || fail "--name was not taken"
echo ok
