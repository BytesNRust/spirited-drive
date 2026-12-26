#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# tnfs-studio car dash-new on made-up art (test_dash_spec writes it): a car gets its own cockpit from dash.png, wheel.png and dash.ini, the rest
# the donor's. The donor is the CD's, so without original/ only the refusals that need no donor are tried.
# usage: studio_dash_new.sh <tnfs-studio> <test_dash_spec> <original> <data>
set -eu
studio=$1
original=$3
port=$4
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_dash_new.XXXXXX")
trap 'rm -rf "${work:?}"' EXIT

fail() { echo "FAIL: $1" >&2; cat "$work/out" >&2; exit 1; }
dash() { "$studio" car dash-new "$@" --data "$original" > "$work/out" 2>&1; }

art="$work/art"
mkdir -p "$art"
"$2" write "$art"
if dash "$work/none" "$work/nothing"; then fail "a folder that is not there was taken"; fi
grep -q 'dash.ini' "$work/out" || fail "it does not name the missing file"

donor=$(find "$original/" -iname MRX7DH.FSH 2>/dev/null | head -n 1)
if [ -z "$donor" ]; then echo "ok (no CD: cockpit left out)"; exit 0; fi

piece="$work/piece"
"$studio" car new --template rx7 --id own-dash --stem ODASH --out "$piece" --data "$original" --port-data "$port" > "$work/out" 2>&1 || fail "no car was made"

dash "$piece" "$art" || fail "no cockpit was made"
for f in DASH/ODASHDH.FSH DASH/ODASHDH.FMM GDASH/ODASHDH.FSH GDASH/ODASHDH.FMM; do
    [ -s "$piece/SIMDATA/$f" ] || fail "no $f"
done
cmp -s "$piece/SIMDATA/DASH/ODASHDH.FSH" "$piece/SIMDATA/GDASH/ODASHDH.FSH" && fail "the two units' marks are the same"
grep -q '^radar_detector=visor' "$piece/mod.ini" || fail "the radar is not on the visor"
grep -q 'colours' "$work/out" && fail "a picture of one grey was said to have too many colours"
"$studio" validate "$piece" > "$work/out" 2>&1 || true
grep -q 'files checked' "$work/out" || fail "validate did not run"
if grep -q 'PIECE.DASH' "$work/out"; then fail "the game would refuse the cockpit"; fi

grep -q '^speed_digits=.\|^rpm_bar=.' "$piece/mod.ini" && fail "a dashboard of needles names figures or a bar"
printf 'figures = 300 360 10 18 12 00ff00 002000\nrevbar = 200 300 100 10 ffcc00 ff0000 202020\n' >> "$art/dash.ini"
dash "$piece" "$art" --force || fail "no cockpit with figures and a bar"
grep -q '^speed_digits=300,360,12' "$piece/mod.ini" || fail "mod.ini does not place the figures"
grep -q '^rpm_bar=200,300' "$piece/mod.ini" || fail "mod.ini does not place the bar"
"$studio" validate "$piece" > "$work/out" 2>&1 || true
if grep -q 'PIECE.DASH' "$work/out"; then fail "the game would refuse the digital cockpit"; fi
"$2" write "$art"
dash "$piece" "$art" --force || fail "back to needles failed"
grep -q '^speed_digits=.\|^rpm_bar=.' "$piece/mod.ini" && fail "needles again, and mod.ini keeps figures or a bar"
if dash "$piece" "$art"; then fail "a cockpit was overwritten without --force"; fi
dash "$piece" "$art" --force || fail "--force failed"

# what cannot be built leaves the car as it was, and says why
cp "$piece/SIMDATA/DASH/ODASHDH.FSH" "$work/before"
cp "$art/wheel.png" "$art/dash.png"
if dash "$piece" "$art" --force; then fail "a picture of the wrong size was taken"; fi
grep -q '640 x 480' "$work/out" || fail "it does not say the size wanted"
"$2" write "$art"
printf 'speedo = 20 300 0 300 40 300 200 mph\ntach = 440 300 410 330 470 330 8000\nwheel = 320 420\n' > "$art/dash.ini"
if dash "$piece" "$art" --force; then fail "a dial off the screen was taken"; fi
grep -q 'dial' "$work/out" || fail "it does not say which part is off the screen"
cmp -s "$piece/SIMDATA/DASH/ODASHDH.FSH" "$work/before" || fail "a refused cockpit changed the car's"
"$studio" car --help > "$work/out" 2>&1 || true
grep -q 'car dash-new' "$work/out" || fail "the help does not show dash-new"
echo ok
