#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# tnfs-studio nfs3 list and import on a made-up disc (test_nfs3 writes it; nothing comes from a real one): as a folder and as an .iso.
# The import takes its donor from the game's CD: without one it is left out.
# usage: studio_nfs3.sh <tnfs-studio> <test_nfs3> <original> <data>
set -eu
studio=$1
original=$3
port=$4
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_nfs3.XXXXXX")
trap 'rm -rf "${work:?}"' EXIT

fail() { echo "FAIL: $1" >&2; cat "$work/out" >&2; exit 1; }
has() { grep -qxF "$1" "$work/out" || fail "no line '$1'"; }

"$2" write "$work"
for disc in "$work/disc" "$work/disc.iso"; do
    "$studio" nfs3 list "$disc" > "$work/out" 2>&1 || fail "list of $disc failed"
    has "TEST  7 vertices, 3 triangles, 2 parts, 1500 kg, 6 gears"
    grep -q '^BAD   cannot be read: ' "$work/out" || fail "the broken car is not said"
    ! grep -q TRAFFIC "$work/out" || fail "a folder with no CAR.VIV was listed"
    [ "$(sed -n 's/ .*//p' "$work/out" | tr '\n' ' ')" = "BAD FULL TEST T003 P001 " ] || fail "the traffic and police cars are not listed after the others"
    [ "$(sed -n '1s/ .*//p' "$work/out")" = BAD ] || fail "the cars are not in order"
done

# High Stakes keeps its cars under DATA/CARS
for disc in "$work/hs" "$work/hs.iso"; do
    "$studio" nfs3 list "$disc" > "$work/out" 2>&1 || fail "list of $disc failed"
    has "STAK  24 vertices, 20 triangles, 5 parts, 1500 kg, 6 gears"
done

mkdir "$work/empty"
if "$studio" nfs3 list "$work/empty" > "$work/out" 2>&1; then fail "a folder with no cars passed"; fi
grep -q 'GAMEDATA/CARMODEL' "$work/out" && grep -q 'DATA/CARS' "$work/out" || fail "it does not say what is missing"
if "$studio" nfs3 list "$work/nowhere" > "$work/out" 2>&1; then fail "a path that is not there passed"; fi
"$studio" nfs3 --help > "$work/out" 2>&1 || fail "no help"
grep -q '^usage: tnfs-studio nfs3 list DISC' "$work/out" || fail "the help does not show the form"
grep -q 'tnfs-studio nfs3 import DISC COD PIECE' "$work/out" || fail "the help does not show import"

if "$studio" nfs3 import "$work/disc" NONE "$work/p-none" > "$work/out" 2>&1; then fail "a car that is not there was imported"; fi
if "$studio" nfs3 import "$work/disc" BAD "$work/p-bad" > "$work/out" 2>&1; then fail "a broken car was imported"; fi
if "$studio" nfs3 import "$work/disc" TEST "$work/p-test" > "$work/out" 2>&1; then fail "a car with no wheels was imported"; fi
[ ! -e "$work/p-none" ] && [ ! -e "$work/p-bad" ] && [ ! -e "$work/p-test" ] || fail "a refused import left a piece"

# a PNG's width and height, from its header
png_size() { od -An -tu1 -j16 -N8 "$1" | awk 'NR == 1 { print $1*16777216+$2*65536+$3*256+$4, $5*16777216+$6*65536+$7*256+$8 }'; }

donor=$(find "$original/" -iname DVIPER.CFM 2>/dev/null | head -n 1)
if [ -z "$donor" ]; then echo "ok (no CD: import left out)"; exit 0; fi
for disc in "$work/disc" "$work/disc.iso"; do
    piece="$work/piece-$(basename "$disc")"
    "$studio" nfs3 import "$disc" FULL "$piece" --data "$original" --port-data "$port" > "$work/out" 2>&1 || fail "import of $disc failed"
    for line in id=nfs3-full "name=Made Up Car" stem=NFULL sound_from=viper photos=photo1.png,photo2.png; do grep -qx "$line" "$piece/mod.ini" || fail "mod.ini has no $line"; done
    for wav in engine.wav engine_off.wav shift.wav; do [ -s "$piece/$wav" ] || fail "no $wav: the car would sound like its donor"; done
    cfm=$(find "$piece" -name NFULL.CFM | head -n 1)
    [ -n "$cfm" ] || fail "no CFM"
    ! cmp -s "$cfm" "$donor" || fail "the CFM is still the donor's"
    [ ! -e "$piece/disc_source" ] || fail "the converted model was left in the piece"
    grep -qx "abs=yes" "$piece/mod.ini" || fail "the card does not say the car has ABS"
    grep -qx "paints=Scarlet:ff0000,Sea Blue:0000ff" "$piece/mod.ini" || fail "the card does not offer the disc's colours"
    # the showroom's slides, their black bars cut, and the first as Control Central's card
    for photo in photo1.png photo2.png; do [ -s "$piece/$photo" ] || fail "no $photo"; done
    [ "$(png_size "$piece/card.png")" = "309 166" ] || fail "the card is not the disc's picture at 309 x 166"
    [ "$(png_size "$piece/photo1.png")" = "320 176" ] || fail "photo1 is not the slide without its bars, 320 wide"
    for mask in body_mask.png body_lo_mask.png; do [ -s "$piece/car_masks/NFULL/$mask" ] || fail "no $mask: the colours would paint nothing"; done
    "$studio" validate "$piece" > "$work/out" 2>&1 || fail "the piece does not validate"
    "$studio" unpack "$(find "$piece" -name NFULL.PBS | head -n 1)" "$piece.specs" > "$work/out" 2>&1 || fail "the piece's PBS does not unpack"
    # 1500 kg, the top gear of six + 3, 7000 rpm: the disc's physics over the donor's
    for row in "0x008	unknown_008	i32	98304000" "0x058	gear_limit	i32	8" "0x0ac	unknown_0ac	i32	7000"; do
        grep -qxF "$row" "$piece.specs/specs.tsv" || fail "the PBS has no '$row'"
    done
done
cmp -s "$(find "$work/piece-disc" -name NFULL.CFM)" "$(find "$work/piece-disc.iso" -name NFULL.CFM)" || fail "folder and .iso differ"
if "$studio" nfs3 import "$work/disc" FULL "$work/piece-disc" --data "$original" --port-data "$port" > "$work/out" 2>&1; then fail "a piece was overwritten without --force"; fi
"$studio" nfs3 import "$work/disc" FULL "$work/piece-disc" --data "$original" --port-data "$port" --force --name "Full car" > "$work/out" 2>&1 || fail "--force failed"
grep -qx "name=Full car" "$work/piece-disc/mod.ini" || fail "--name is not the card's"
# High Stakes' car: its name, its colours and the paint its alpha marks
for disc in "$work/hs" "$work/hs.iso"; do
    piece="$work/piece-$(basename "$disc")"
    "$studio" nfs3 import "$disc" STAK "$piece" --data "$original" --port-data "$port" > "$work/out" 2>&1 || fail "import of $disc failed"
    grep -qx "name=Made Up Stakes" "$piece/mod.ini" || fail "High Stakes' name"
    grep -qx "paints=Scarlet:ff0000,Sea Blue:0000ff" "$piece/mod.ini" || fail "the card does not offer High Stakes' colours"
    for wav in engine.wav shift.wav; do [ -s "$piece/$wav" ] || fail "High Stakes: no $wav, the car would sound like its donor"; done
    [ ! -e "$piece/engine_off.wav" ] || fail "High Stakes' one engine loop plays off the throttle too"
    "$studio" validate "$piece" > "$work/out" 2>&1 || fail "High Stakes' piece does not validate"
done
# a traffic car has no gearing and no sounds: it keeps the donor's; a police car brings its sounds
"$studio" nfs3 import "$work/disc.iso" t003 "$work/traffic" --data "$original" --port-data "$port" > "$work/out" 2>&1 || fail "the traffic car was not imported"
grep -q "no gearing" "$work/out" || fail "it does not say the donor's physics stay"
for line in id=nfs3-t003 stem=NT003 "name=NFS III traffic 3"; do grep -qx "$line" "$work/traffic/mod.ini" || fail "the traffic car's mod.ini has no $line"; done
[ ! -e "$work/traffic/engine.wav" ] || fail "a car with no sounds got an engine"
"$studio" validate "$work/traffic" > "$work/out" 2>&1 || fail "the traffic car does not validate"
"$studio" nfs3 import "$work/disc" P001 "$work/police" --data "$original" --port-data "$port" > "$work/out" 2>&1 || fail "the police car was not imported"
grep -qx "name=NFS III police 1" "$work/police/mod.ini" || fail "the police car's name"
[ -s "$work/police/engine.wav" ] || fail "the police car has no engine"
# the wheels' size is the player's: another size, another picture
"$studio" nfs3 import "$work/disc" FULL "$work/piece-small" --data "$original" --port-data "$port" --wheel-size 60 > "$work/out" 2>&1 || fail "--wheel-size failed"
! cmp -s "$(find "$work/piece-disc.iso" -name NFULL.CFM)" "$(find "$work/piece-small" -name NFULL.CFM)" || fail "--wheel-size changed nothing"
if "$studio" nfs3 import "$work/disc" FULL "$work/piece-huge" --data "$original" --port-data "$port" --wheel-size 400 > "$work/out" 2>&1; then fail "a wheel size of 400 passed"; fi
grep -q -- '--wheel-size' "$work/out" || fail "the refusal does not name --wheel-size"
[ ! -e "$work/piece-huge" ] || fail "a refused size left a piece"
echo "ok"
