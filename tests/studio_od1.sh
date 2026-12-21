#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# tnfs-studio od1 list on a made-up disc (od1_disc writes it; nothing comes from a real one): as a folder, an .iso and a raw .bin.
# usage: studio_od1.sh <tnfs-studio> <od1_disc>
set -eu
studio=$1
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_od1.XXXXXX")
trap 'rm -rf "${work:?}"' EXIT

fail() { echo "FAIL: $1" >&2; cat "$work/out" >&2; exit 1; }
has() { grep -qxF "$1" "$work/out" || fail "no line '$1'"; }

"$2" "$work"
for disc in "$work/disc" "$work/disc.iso" "$work/disc.bin"; do
    "$studio" od1 list "$disc" > "$work/out" 2>&1 || fail "list of $disc failed"
    has "TEST    mesh 10 bytes, textures 3 bytes, physics 4 + 5 bytes"
    grep -q '^BAD     cannot be read: no BAD.por in ZBAD.VSM' "$work/out" || fail "the car with no mesh is not said"
    grep -q '^JUNK    cannot be read: not a car archive' "$work/out" || fail "the file that is not an archive is not said"
    [ "$(sed -n 's/ .*//p' "$work/out" | tr '\n' ' ')" = "BAD JUNK TEST " ] || fail "the cars are not in order, or README was listed"
done

# the folder a PlayStation dump comes in: the image and its .cue
mkdir "$work/dump"
cp "$work/disc.bin" "$work/dump/Disc.BIN"
echo 'FILE "Disc.BIN" BINARY' > "$work/dump/Disc.cue"
"$studio" od1 list "$work/dump" > "$work/out" 2>&1 || fail "list of a folder that holds the image failed"
has "TEST    mesh 10 bytes, textures 3 bytes, physics 4 + 5 bytes"

mkdir "$work/empty"
if "$studio" od1 list "$work/empty" > "$work/out" 2>&1; then fail "a folder with no cars passed"; fi
grep -q 'no car' "$work/out" || fail "it does not say what is missing"
if "$studio" od1 list "$work/nowhere" > "$work/out" 2>&1; then fail "a path that is not there passed"; fi
if "$studio" od1 > "$work/out" 2>&1; then fail "od1 with nothing passed"; fi
grep -q '^tnfs-studio: usage: tnfs-studio od1 list DISC' "$work/out" || fail "the usage is not shown"
"$studio" od1 --help > "$work/out" 2>&1 || fail "no help"
grep -q '^usage: tnfs-studio od1 list DISC' "$work/out" || fail "the help does not show the form"
grep -q '^       tnfs-studio od1 import DISC COD PIECE' "$work/out" || fail "the help does not show import"
