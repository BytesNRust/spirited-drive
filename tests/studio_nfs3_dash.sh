#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# tnfs-studio nfs3 dash on a made-up disc (test_nfs3 writes it): a car gets its own cockpit, made of the disc's dashboard alone (nothing of the CD's),
# and the picture a wide version is painted on. The car piece it goes into is made from the CD's, so without original/ it is left out.
# usage: studio_nfs3_dash.sh <tnfs-studio> <test_nfs3> <original> <data>
set -eu
studio=$1
original=$3
port=$4
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_nfs3_dash.XXXXXX")
trap 'rm -rf "${work:?}"' EXIT

fail() { echo "FAIL: $1" >&2; cat "$work/out" >&2; exit 1; }
dash() { "$studio" nfs3 dash "$@" --data "$work/no-cd" > "$work/out" 2>&1; }   # no CD under the cockpit

donor=$(find "$original/" -iname MRX7DH.FSH 2>/dev/null | head -n 1)
if [ -z "$donor" ]; then echo "ok (no CD: cockpit left out)"; exit 0; fi

"$2" write "$work"
disc="$work/dash"
piece="$work/piece"
"$studio" car new --template rx7 --id nfs3-dash --stem NDASH --out "$piece" --data "$original" --port-data "$port" > "$work/out" 2>&1 || fail "no car was made"

dash "$disc" f355 "$piece" --art "$work/art" || fail "no cockpit was made"
for f in DASH/NDASHDH.FSH DASH/NDASHDH.FMM GDASH/NDASHDH.FSH GDASH/NDASHDH.FMM; do
    [ -s "$piece/SIMDATA/$f" ] || fail "no $f"
done
[ "$(head -c 4 "$piece/SIMDATA/DASH/NDASHDH.FSH")" = SHPI ] || fail "not a picture bank"
cmp -s "$piece/SIMDATA/DASH/NDASHDH.FSH" "$piece/SIMDATA/GDASH/NDASHDH.FSH" && fail "the two units' marks are the same"
[ "$(head -c 24 "$work/art/NDASH.png" | od -An -tx1 -j16 | tr -d ' \n')" = 0000054000000240 ] || fail "no 1344 x 576 picture to paint on"
[ ! -e "$work/art/NDASH.txt" ] || fail "a painted cabin keeps its picture behind the mirror"
"$studio" validate "$piece" > "$work/out" 2>&1 || true
grep -q 'files checked' "$work/out" || fail "validate did not run"
if grep -q 'PIECE.DASH' "$work/out"; then fail "the game would refuse the cockpit"; fi

if dash "$disc" F355 "$piece"; then fail "a cockpit was overwritten without --force"; fi
dash "$disc" F355 "$piece" --force || fail "--force failed"

# High Stakes: the cabin in 3D, drawn from the driver's eyes; its wide picture is the same view, wider
dash "$work/hsdash" bmw5 "$piece" --force --art "$work/hsart" || fail "no cockpit was made of a High Stakes cabin"
[ -s "$piece/SIMDATA/GDASH/NDASHDH.FSH" ] || fail "no High Stakes cockpit"
[ "$(head -c 24 "$work/hsart/NDASH.png" | od -An -tx1 -j16 | tr -d ' \n')" = 0000054000000240 ] || fail "no wide picture of the cabin"
grep -qx 'behind_mirror=keep' "$work/hsart/NDASH.txt" || fail "a High Stakes cabin's picture is not kept behind the mirror"
"$studio" validate "$piece" > "$work/out" 2>&1 || true
grep -q 'files checked' "$work/out" || fail "validate did not run"
if grep -q 'PIECE.DASH' "$work/out"; then fail "the game would refuse the High Stakes cockpit"; fi
dash "$work/hsdash" BCAM "$piece" --force || fail "a car whose painted dials are measured was refused"
if dash "$work/hsdash" STAK "$piece" --force; then fail "a car whose dials' ends are not known got a cockpit"; fi
grep -q -- "--dials" "$work/out" || fail "it does not say how to import STAK"
dash "$work/hsdash" STAK "$piece" --force --dials 260kmh,9000 || fail "--dials did not import STAK"
for bad in 180 0,8000 180,0 fast,8000 "180mph,8000" "180,8000x"; do
    if dash "$work/hsdash" STAK "$piece" --force --dials "$bad"; then fail "--dials $bad was taken"; fi
done

# High Stakes' police El Nino is a cabin like any other: the police rule is about NFS III's painted radio and radar
dash "$work/hsdash" PELN "$piece" --force --dials 200,8000 || fail "High Stakes' PELN was refused"
grep -q '^radar_detector=visor' "$piece/mod.ini" || fail "High Stakes' cabin has no painted radar: its radar is not on the visor"

# NFS III's police cabins: radio and radar are painted. PELN's game lights go on the painted radar; LCOP's and VCOP's is where they cannot be
# seen, so theirs is our own radar on the sun visor (and a place left by an earlier dashboard goes)
dash "$disc" PELN "$piece" --force || fail "PELN was refused"
grep -q '^radar_detector=92,371' "$piece/mod.ini" || fail "PELN's lights are not on its painted radar"
dash "$disc" LCOP "$piece" --force || fail "LCOP was refused"
grep -q '^radar_detector=visor' "$piece/mod.ini" || fail "LCOP's radar is not on the visor"

# a digital dashboard: the speed is written in figures where the car's art has its display, and a later needle dashboard takes that off the card
dash "$disc" MERC "$piece" --force || fail "MERC's digital dashboard was refused"
grep -q '^speed_digits=[0-9]*,[0-9]*,[0-9]*' "$piece/mod.ini" || fail "MERC's card does not say where the speed goes"
"$studio" validate "$piece" > "$work/out" 2>&1 || true
grep -q 'files checked' "$work/out" || fail "validate did not run"
if grep -q 'PIECE.DASH' "$work/out"; then fail "the game would refuse MERC's cockpit"; fi
dash "$disc" F355 "$piece" --force || fail "F355 after MERC was refused"
if grep -q '^speed_digits=' "$piece/mod.ini"; then fail "a needle dashboard kept the figures"; fi
dash "$work/hsdash" mcf1 "$piece" --force || fail "MCF1's digital speedometer was refused"
grep -q '^speed_digits=[0-9]*,[0-9]*,[0-9]*' "$piece/mod.ini" || fail "MCF1's card does not say where the speed goes"

for refused in "DIGI:no needles" "NODA:no dash.qfs" "NONE:NONE"; do
    if dash "$disc" "${refused%%:*}" "$piece" --force; then fail "${refused%%:*} got a cockpit"; fi
    grep -q "${refused#*:}" "$work/out" || fail "it does not say why ${refused%%:*} is refused"
done
"$studio" nfs3 --help > "$work/out" 2>&1 || fail "no help"
grep -q 'tnfs-studio nfs3 dash DISC COD PIECE' "$work/out" || fail "the help does not show dash"
echo ok
