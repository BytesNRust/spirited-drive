#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# tnfs-studio od1 dash on a made-up disc (od1_disc writes it): an imported car gets its own cockpit, made of the disc's dashboard and the donor's.
# The donor is the CD's, so without original/ it is left out.
# usage: studio_od1_dash.sh <tnfs-studio> <od1_disc> <original> <data>
set -eu
studio=$1
original=$3
port=$4
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_od1.XXXXXX")
trap 'rm -rf "${work:?}"' EXIT

fail() { echo "FAIL: $1" >&2; cat "$work/out" >&2; exit 1; }
dash() { "$studio" od1 dash "$@" --data "$original" > "$work/out" 2>&1; }

donor=$(find "$original/" -iname MRX7DH.FSH 2>/dev/null | head -n 1)
if [ -z "$donor" ]; then echo "ok (no CD: cockpit left out)"; exit 0; fi

"$2" "$work"
piece="$work/piece"
"$studio" od1 import "$work/good" GOOD "$piece" --donor rx7 --data "$original" --port-data "$port" > "$work/out" 2>&1 || fail "the car was not imported"

dash "$work/good" BCNR "$piece" || fail "no cockpit was made"
grep -q '^radar_detector=visor' "$piece/mod.ini" || fail "its radar is not on the visor"   # no radar painted on the disc's dashboard
for f in DASH/NGOODDH.FSH DASH/NGOODDH.FMM GDASH/NGOODDH.FSH GDASH/NGOODDH.FMM; do
    [ -s "$piece/SIMDATA/$f" ] || fail "no $f"
done
[ "$(head -c 4 "$piece/SIMDATA/DASH/NGOODDH.FSH")" = SHPI ] || fail "not a picture bank"
cmp -s "$piece/SIMDATA/DASH/NGOODDH.FSH" "$piece/SIMDATA/GDASH/NGOODDH.FSH" && fail "the two dials are the same"
"$studio" validate "$piece" > "$work/out" 2>&1 || true
grep -q 'files checked' "$work/out" || fail "validate did not run"
if grep -q 'PIECE.DASH' "$work/out"; then fail "the game would refuse the cockpit"; fi

if dash "$work/good" BCNR "$piece"; then fail "a cockpit was overwritten without --force"; fi
dash "$work/good" BCNR "$piece" --force || fail "--force failed"
if dash "$work/good" GOOD "$piece" --force; then fail "a car with no measures got a cockpit"; fi
grep -q 'no measures' "$work/out" || fail "it does not say why"
if dash "$work/disc" BCNR "$piece" --force; then fail "a disc without the dashboard was taken"; fi
grep -q 'ZDBCNR.PSH' "$work/out" || fail "it does not say what is missing"

# a car kit's cockpit goes into what Studio builds of it: build/piece/ and the zip
kit="$work/kit"
piece="$work/kit-from"
"$studio" car new --template rx7 --id od1-kit --stem NKIT --out "$piece" --data "$original" --port-data "$port" > "$work/out" 2>&1 || fail "no car was made"
"$studio" car kit "$piece" "$kit" > "$work/out" 2>&1 || fail "no kit was made"
dash "$work/good" BCNR "$kit" || fail "no cockpit was made for the kit"
grep -q '^radar_detector=visor' "$kit/mod.ini" || fail "the kit's radar is not on the visor"
"$studio" car build "$kit" > "$work/out" 2>&1 || fail "the kit was not built"
for f in DASH/NKITDH.FSH DASH/NKITDH.FMM GDASH/NKITDH.FSH GDASH/NKITDH.FMM; do
    cmp -s "$kit/SIMDATA/$f" "$kit/build/piece/SIMDATA/$f" || fail "the built piece has no $f"
    unzip -l "$kit/build/od1-kit.zip" | grep -q "SIMDATA/$f" || fail "the zip has no $f"
done
echo ok
