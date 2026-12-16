#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# tnfs-studio nfs3 list on a made-up disc (test_nfs3 writes it; nothing comes from a real one): as a folder and as an .iso.
# usage: studio_nfs3.sh <tnfs-studio> <test_nfs3>
set -eu
studio=$1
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
    [ "$(sed -n '1s/ .*//p' "$work/out")" = BAD ] || fail "the cars are not in order"
done

mkdir "$work/empty"
if "$studio" nfs3 list "$work/empty" > "$work/out" 2>&1; then fail "a folder with no cars passed"; fi
grep -q 'GAMEDATA/CARMODEL' "$work/out" || fail "it does not say what is missing"
if "$studio" nfs3 list "$work/nowhere" > "$work/out" 2>&1; then fail "a path that is not there passed"; fi
"$studio" nfs3 --help > "$work/out" 2>&1 || fail "no help"
grep -q '^usage: tnfs-studio nfs3 list DISC' "$work/out" || fail "the help does not show the form"
echo "ok"
