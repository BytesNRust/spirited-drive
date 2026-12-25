#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# tnfs-studio nfs2 list and import on made-up discs (test_nfs2 and test_nfs2_model write them; nothing comes from a real one).
# The import takes its donor from the game's CD: without one it is left out.
# usage: studio_nfs2.sh <tnfs-studio> <test_nfs2> <test_nfs2_model> <original> <data>
set -eu
studio=$1
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_nfs2.XXXXXX")
trap 'rm -rf "${work:?}"' EXIT

fail() { echo "FAIL: $1" >&2; cat "$work/out" >&2; exit 1; }
has() { grep -qxF "$1" "$work/out" || fail "no line '$1'"; }

"$2" write "$work"
for disc in "$work/disc" "$work/disc.iso"; do
    "$studio" nfs2 list "$disc" > "$work/out" 2>&1 || fail "list of $disc failed"
    has "f355  Ferrari 355? F1? Bere  mesh 5000 bytes, physics 524 bytes"
    has "mcf1  McLaren F1  mesh 6000 bytes, physics 524 bytes"
    has "strd  cannot be read: no mesh (strd.geo)"
    has "sbus  NFS II School Bus  mesh 3000 bytes, traffic"
    grep -q '^volw  cannot be read: no textures' "$work/out" || fail "traffic with no textures is not said"
    grep -q '^ab    cannot be read: no mesh' "$work/out" || fail "a car with no mesh and no textures is not said"
    ! grep -q pcar "$work/out" || fail "a police car was listed"
    [ "$(sed -n 's/ .*//p' "$work/out" | tr '\n' ' ')" = "ab f355 mcf1 sbus strd volw " ] || fail "the cars are not in order"
done

# a disc with a mesh but no textures says so
mkdir "$work/bare" "$work/bare/GameData" "$work/bare/GameData/Sim" "$work/bare/GameData/Sim/CarData"
cp "$work/disc/GameData/Sim/CarData/CarData.viv" "$work/bare/GameData/Sim/CarData/"
"$studio" nfs2 list "$work/bare" > "$work/out" 2>&1 || fail "a disc with no textures failed"
has "f355  cannot be read: no textures (GAMEDATA/CARMODEL/PC/F355.QFS)"

mkdir "$work/empty"
if "$studio" nfs2 list "$work/empty" > "$work/out" 2>&1; then fail "a folder with no cars passed"; fi
grep -q 'CARDATA.VIV' "$work/out" || fail "it does not say what is missing"
if "$studio" nfs2 list "$work/nowhere" > "$work/out" 2>&1; then fail "a path that is not there passed"; fi
if "$studio" nfs2 list > "$work/out" 2>&1; then fail "a list with no disc passed"; fi
"$studio" nfs2 --help > "$work/out" 2>&1 || fail "no help"
grep -q '^usage: tnfs-studio nfs2 list DISC' "$work/out" || fail "the help does not show the form"
grep -q 'tnfs-studio nfs2 import DISC COD PIECE' "$work/out" || fail "the help does not show import"

mkdir "$work/car"
"$3" write "$work/car"
car="$work/car/disc"
if "$studio" nfs2 import "$car" none "$work/p-none" > "$work/out" 2>&1; then fail "a car that is not there was imported"; fi
if "$studio" nfs2 import "$work/disc" f355 "$work/p-qfs" > "$work/out" 2>&1; then fail "textures that cannot be unpacked were imported"; fi
if "$studio" nfs2 import "$car" f355 "$work/p-size" --wheel-size nope > "$work/out" 2>&1; then fail "a wheel size that is no number passed"; fi
[ ! -e "$work/p-none" ] && [ ! -e "$work/p-qfs" ] && [ ! -e "$work/p-size" ] || fail "a refused import left a piece"

donor=$(find "$4/" -iname DVIPER.CFM 2>/dev/null | head -n 1)
if [ -z "$donor" ]; then echo "studio_nfs2 ok (no CD: import left out)"; exit 0; fi
piece="$work/piece"
"$studio" nfs2 import "$car" F355 "$piece" --data "$4" --port-data "$5" > "$work/out" 2>&1 || fail "import failed"
for line in id=nfs2-f355 name=F355 stem=SF355; do grep -qx "$line" "$piece/mod.ini" || fail "mod.ini has no $line"; done
cfm=$(find "$piece" -name SF355.CFM | head -n 1)
[ -n "$cfm" ] || fail "no CFM"
! cmp -s "$cfm" "$donor" || fail "the CFM is still the donor's"
[ ! -e "$piece/disc_source" ] || fail "the converted model was left in the piece"
grep -q '^paints=Red:' "$piece/mod.ini" || fail "the card offers no colours"
[ -s "$piece/car_masks/SF355/body_mask.png" ] || fail "no mask: the colours would paint nothing"
! grep -q "donor's physics" "$work/out" || fail "the .dat was not applied"
"$studio" nfs2 import "$car" sbus "$work/p-bus" --data "$4" --port-data "$5" > "$work/out" 2>&1 || fail "import of a traffic car failed"
for line in id=nfs2-sbus "name=NFS II School Bus" stem=SSBUS; do grep -qx "$line" "$work/p-bus/mod.ini" || fail "the bus's mod.ini has no $line"; done
! grep -q "donor's physics" "$work/out" || fail "a car the disc gives no physics is warned about"
! grep -q '^police=' "$work/p-bus/mod.ini" || fail "a traffic car is marked police"
"$studio" car new --template viper --id nfs2-f355 --stem SF355 --out "$work/plain" --data "$4" --port-data "$5" > "$work/out" 2>&1 || fail "car new failed"
pbs=$(cd "$work/plain" && find . -name SF355.PBS)
[ -n "$pbs" ] && ! cmp -s "$work/plain/$pbs" "$piece/$pbs" || fail "the performance record is still the donor's"
"$studio" validate "$piece" > "$work/out" 2>&1 || fail "the piece does not validate"
# the school bus is listed with its real size: longer than its mesh as the disc draws it
"$studio" unpack "$(find "$work/p-bus" -name SSBUS.PBS | head -n 1)" "$work/bus-specs" > "$work/out" 2>&1 || fail "the bus's PBS does not unpack"
bus=$(awk -F'\t' '$1 == "0x2e4" { print $4; exit }' "$work/bus-specs/specs.tsv")
[ "$bus" -gt 260000 ] || fail "the bus is not stretched to its real length (half length $bus; 234496 as the disc draws it)"
echo "studio_nfs2 ok"
