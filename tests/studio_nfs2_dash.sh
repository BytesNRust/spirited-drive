#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# tnfs-studio nfs2 dash on a made-up disc (test_nfs2 writes it): a car gets its own cockpit, made of the disc's dashboard alone (nothing of the CD's), and the
# picture a wide version is painted on. The car piece it goes into is made from the CD's, so without original/ it is left out.
# usage: studio_nfs2_dash.sh <tnfs-studio> <test_nfs2> <original> <data>
set -eu
studio=$1
original=$3
port=$4
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_nfs2_dash.XXXXXX")
trap 'rm -rf "${work:?}"' EXIT

fail() { echo "FAIL: $1" >&2; cat "$work/out" >&2; exit 1; }
dash() { "$studio" nfs2 dash "$@" --data "$work/no-cd" > "$work/out" 2>&1; }   # no CD under the cockpit

donor=$(find "$original/" -iname MRX7DH.FSH 2>/dev/null | head -n 1)
if [ -z "$donor" ]; then echo "ok (no CD: cockpit left out)"; exit 0; fi

"$2" write "$work"
disc="$work/disc"
piece="$work/piece"
"$studio" car new --template rx7 --id nfs2-dash --stem SF355 --out "$piece" --data "$original" --port-data "$port" > "$work/out" 2>&1 || fail "no car was made"

dash "$disc" f355 "$piece" --art "$work/art" || fail "no cockpit was made"
grep -q '^radar_detector=visor' "$piece/mod.ini" || fail "its radar is not on the visor"
for f in DASH/SF355DH.FSH DASH/SF355DH.FMM GDASH/SF355DH.FSH GDASH/SF355DH.FMM; do
    [ -s "$piece/SIMDATA/$f" ] || fail "no $f"
done
[ "$(head -c 4 "$piece/SIMDATA/DASH/SF355DH.FSH")" = SHPI ] || fail "not a picture bank"
cmp -s "$piece/SIMDATA/DASH/SF355DH.FSH" "$piece/SIMDATA/GDASH/SF355DH.FSH" && fail "the two units' marks are the same"
[ "$(head -c 24 "$work/art/SF355.png" | od -An -tx1 -j16 | tr -d ' \n')" = 0000054000000240 ] || fail "no 1344 x 576 picture to paint on"
"$studio" validate "$piece" > "$work/out" 2>&1 || true
grep -q 'files checked' "$work/out" || fail "validate did not run"
if grep -q 'PIECE.DASH' "$work/out"; then fail "the game would refuse the cockpit"; fi

if dash "$disc" F355 "$piece"; then fail "a cockpit was overwritten without --force"; fi
dash "$disc" F355 "$piece" --force || fail "--force failed"

# the Mach III's green bodywork takes --paint; another car's art is left as it is
dash "$disc" mach "$piece" --force --art "$work/one" --paint 2040C0 || fail "no cockpit for the Mach III"
dash "$disc" mach "$piece" --force --art "$work/two" --paint C0C000 || fail "no cockpit for the Mach III in yellow"
cmp -s "$work/one/SF355.png" "$work/two/SF355.png" && fail "--paint did not paint the Mach III"
# with no --paint the bodywork takes the car's own first colour
printf 'paints=blue:2040c0,yellow:c0c000\n' >> "$piece/mod.ini"
dash "$disc" mach "$piece" --force --art "$work/own" || fail "no cockpit for the Mach III with colours of its own"
cmp -s "$work/own/SF355.png" "$work/one/SF355.png" || fail "the car's first colour was not taken"
if dash "$disc" mach "$piece" --force --paint blue; then fail "a colour that is none was taken"; fi

for refused in "idgo:no needles" "cala:no dashboard" "strd:no dashboard" "NONE:NONE"; do
    if dash "$disc" "${refused%%:*}" "$piece" --force; then fail "${refused%%:*} got a cockpit"; fi
    grep -q "${refused#*:}" "$work/out" || fail "it does not say why ${refused%%:*} is refused"
done
"$studio" nfs2 --help > "$work/out" 2>&1 || fail "no help"
grep -q 'tnfs-studio nfs2 dash DISC COD PIECE' "$work/out" || fail "the help does not show dash"
echo ok
