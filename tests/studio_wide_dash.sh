#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# tnfs-studio car wide-dash: a kit's template is written, the finished picture is applied, replaced and removed; and, with the CD,
# the built car carries it in its folder and its zip, and a kit made from that car has it again.
# usage: studio_wide_dash.sh <tnfs-studio> <test_wide_dash> <test_nfs3> <original> <data>
set -eu
studio=$1
original=$4
port=$5
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_wide_dash.XXXXXX")
trap 'rm -rf "${work:?}"' EXIT

fail() { echo "FAIL: $1" >&2; cat "$work/out" >&2; exit 1; }
wide() { "$studio" car wide-dash "$@" > "$work/out" 2>&1; }
size_of() { head -c 24 "$1" | od -An -tx1 -j16 | tr -d ' \n'; }

: > "$work/out"
"$2" write "$work"
kit="$work/bare"
mkdir -p "$kit/SIMDATA/DASH"
if wide "$kit" template; then fail "a car with no dashboard of its own got a template"; fi
grep -q "no dashboard of its own" "$work/out" || fail "it does not say why"
cp "$work/bank.FSH" "$kit/SIMDATA/DASH/NTESTDH.FSH"
wide "$kit" template || fail "no template"
[ "$(size_of "$kit/art-source/dash_wide/NTEST_template.png")" = 0000054000000240 ] || fail "the template is not 1344 x 576"

wide "$kit" apply "$work/picture.png" || fail "the picture was not applied"
[ -s "$kit/art-generated/dash_wide/NTEST.png" ] || fail "no applied picture"
grep -q '^mirror=960 100 180' "$kit/art-generated/dash_wide/NTEST.txt" || fail "no mirror line"
if wide "$kit" apply "$work/small.png"; then fail "a 4 x 3 picture was taken"; fi
grep -q "4 x 3.*1344 x 576" "$work/out" || fail "it does not say the sizes"
[ -s "$kit/art-generated/dash_wide/NTEST.png" ] || fail "a refused picture took the earlier one away"

# replaced by one with its own .txt and body picture beside it: they come along, and the earlier ones go
cp "$work/picture.png" "$work/own.png"
cp "$work/picture.png" "$work/own_body.png"
cp "$work/picture.png" "$work/own_mask.png"
echo "hide=1 1 2 1 2 2" > "$work/own.txt"
wide "$kit" apply "$work/own.png" || fail "not replaced"
grep -q '^hide=' "$kit/art-generated/dash_wide/NTEST.txt" || fail "the picture's own .txt was not taken"
[ -s "$kit/art-generated/dash_wide/NTEST_body.png" ] || fail "the body picture was not taken"
[ -s "$kit/art-generated/dash_wide/NTEST_mask.png" ] || fail "the mask was not taken"
wide "$kit" apply "$work/picture.png" || fail "not replaced again"
[ ! -e "$kit/art-generated/dash_wide/NTEST_mask.png" ] || fail "the earlier mask stayed"
[ ! -e "$kit/art-generated/dash_wide/NTEST_body.png" ] || fail "the earlier body picture stayed"

# the wiper's two drawings, small pictures of their own, come along too
cp "$work/picture.png" "$work/arm.png"
cp "$work/small.png" "$work/arm_wiper_side.png"
cp "$work/small.png" "$work/arm_wiper_top.png"
echo "wiper=1 1 2 2 3 3" > "$work/arm.txt"
wide "$kit" apply "$work/arm.png" || fail "a picture with wiper drawings was not applied"
[ -s "$kit/art-generated/dash_wide/NTEST_wiper_side.png" ] && [ -s "$kit/art-generated/dash_wide/NTEST_wiper_top.png" ] || fail "the wiper drawings were not taken"
cp "$work/picture.png" "$work/arm_wiper_side.png"
if wide "$kit" apply "$work/arm.png"; then fail "a 1344 x 576 wiper drawing was taken"; fi
grep -q "at most 1024 x 256" "$work/out" || fail "it does not say the drawing's size"

wide "$kit" remove || fail "not removed"
[ ! -e "$kit/art-generated/dash_wide/NTEST_wiper_side.png" ] || fail "the wiper drawing is still there"
[ ! -e "$kit/art-generated/dash_wide/NTEST.png" ] || fail "the picture is still there"
[ ! -e "$kit/art-generated/dash_wide/NTEST.txt" ] || fail "the .txt is still there"
[ -s "$kit/art-source/dash_wide/NTEST_template.png" ] || fail "remove took the template"

# the wiper's points: written into the picture's .txt beside its other lines, kept when the picture is replaced, and cleared
wide "$kit" apply "$work/picture.png" || fail "not applied for the wipers"
wide "$kit" wipers 1 2 3 4 5 6 7 8 9 10 11 12 || fail "the wiper points were not taken"
grep -qx 'wiper=1 2 3 4 5 6' "$kit/art-generated/dash_wide/NTEST.txt" && grep -qx 'wiper=7 8 9 10 11 12' "$kit/art-generated/dash_wide/NTEST.txt" || fail "no wiper lines"
grep -q '^mirror=960 100 180' "$kit/art-generated/dash_wide/NTEST.txt" || fail "the wiper points lost the mirror"
wide "$kit" apply "$work/picture.png" || fail "not replaced under the wiper points"
[ "$(grep -c '^wiper=' "$kit/art-generated/dash_wide/NTEST.txt")" = 2 ] || fail "a new picture lost the wiper points"
wide "$kit" wipers || fail "not cleared"
if grep -q '^wiper=' "$kit/art-generated/dash_wide/NTEST.txt"; then fail "the wiper lines stayed"; fi
if wide "$kit" wipers 1 2 3; then fail "half a blade was taken"; fi
wide "$kit" remove || fail "not removed after the wipers"
if wide "$kit" wipers 1 2 3 4 5 6; then fail "points with no picture were taken"; fi

# a picture whose .txt says so is kept behind the mirror (a High Stakes cabin has no roof of its own there)
cp "$work/mirrorbank.FSH" "$kit/SIMDATA/DASH/NTESTDH.FSH"
wide "$kit" apply "$work/red.png" || fail "not applied over the mirror's bank"
[ "$("$2" alpha "$kit/art-generated/dash_wide/NTEST.png" 912 176)" = 0 ] || fail "kept behind the mirror unasked"
cp "$work/red.png" "$work/behind.png"
echo "behind_mirror=keep" > "$work/behind.txt"
wide "$kit" apply "$work/behind.png" || fail "not applied with behind_mirror"
[ "$("$2" alpha "$kit/art-generated/dash_wide/NTEST.png" 912 176)" = 255 ] || fail "not kept behind the mirror"
# that line alone does not lose the painted mirror's
cp "$work/picture.png" "$work/behind.png"
wide "$kit" apply "$work/behind.png" || fail "a painted picture with behind_mirror was not applied"
grep -qx 'mirror=960 100 180' "$kit/art-generated/dash_wide/NTEST.txt" || fail "behind_mirror lost the mirror line"
grep -qx 'behind_mirror=keep' "$kit/art-generated/dash_wide/NTEST.txt" || fail "the mirror line replaced behind_mirror"
# and a .txt that places the mirror itself keeps its own
printf 'mirror=1 2 3\n' > "$work/behind.txt"
wide "$kit" apply "$work/behind.png" || fail "not applied with a placed mirror"
[ "$(grep -c '^mirror=' "$kit/art-generated/dash_wide/NTEST.txt")" = 1 ] || fail "two mirror lines"
grep -qx 'mirror=1 2 3' "$kit/art-generated/dash_wide/NTEST.txt" || fail "the .txt's own mirror line was replaced"
wide "$kit" remove || fail "not removed again"

"$studio" car --help > "$work/out" 2>&1 || true
grep -q 'car wide-dash KIT' "$work/out" || fail "the help does not show wide-dash"

donor=$(find "$original/" -iname MRX7DH.FSH 2>/dev/null | head -n 1)
if [ -z "$donor" ]; then echo "ok (no CD: the built car left out)"; exit 0; fi

"$3" write "$work"
piece="$work/piece"
"$studio" car new --template rx7 --id nfs3-dash --stem NDASH --out "$piece" --data "$original" --port-data "$port" > "$work/out" 2>&1 || fail "no car was made"
"$studio" nfs3 dash "$work/dash" f355 "$piece" --data "$original" > "$work/out" 2>&1 || fail "no cockpit was made"
"$studio" car kit "$piece" "$work/kit" > "$work/out" 2>&1 || fail "no kit"
wide "$work/kit" apply "$work/picture.png" || fail "the picture was not applied to a real kit"
"$studio" car build "$work/kit" > "$work/out" 2>&1 || fail "the car did not build"
built="$work/kit/build/piece"
[ -s "$built/dash_wide/NDASH.png" ] && [ -s "$built/dash_wide/NDASH.txt" ] || fail "the built car has no wide picture"
unzip -l "$work/kit/build/nfs3-dash.zip" > "$work/out" 2>&1 || fail "no zip"
grep -q 'dash_wide/NDASH.png' "$work/out" || fail "the zip has no wide picture"
"$studio" car kit "$built" "$work/kit2" > "$work/out" 2>&1 || fail "no kit from the built car"
[ -s "$work/kit2/art-generated/dash_wide/NDASH.png" ] || fail "the kit of the built car lost the wide picture"
echo ok
