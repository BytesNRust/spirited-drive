#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# tnfs-studio nfs2 list on a made-up disc (test_nfs2 writes it; nothing comes from a real one): as a folder and as an .iso.
# usage: studio_nfs2.sh <tnfs-studio> <test_nfs2>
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
    grep -q '^ab    cannot be read: no mesh' "$work/out" || fail "a car with no mesh and no textures is not said"
    ! grep -q pcar "$work/out" || fail "a police car was listed"
    [ "$(sed -n 's/ .*//p' "$work/out" | tr '\n' ' ')" = "ab f355 mcf1 strd " ] || fail "the cars are not in order"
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
echo "studio_nfs2 ok"
