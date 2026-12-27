#!/bin/sh
# dep100 item 6: the originals as kits (tools/car_export_kits.c, editor/car_export_kit.c). Every car Export original lists (21, with the game's masks) and the Probe, which has them too, are made a kit in the
# current layout, and each kit builds the original's CFM byte for byte (the exporter says so); the masks in art-generated are the game's data/ bytes (but the
# stray data/car_masks/<CAR>/dash_mask.png, which no kit carries); a traffic car's kit has the minimal card and no specs; a drivable car's has its specs.
# `car build` of an original's kit makes its car file only (a preview build: build/piece/SIMDATA/CARFAMS/<STEM>.CFM, the original's bytes) and no package: a
# traffic car has no PBS and an original's stem is not allowed for a piece, so there is nothing to validate or install. A body texture with no mask in the game's
# data would get a PSD with an empty mask layer over it; every original has its masks now (the Probe's and the Warrior's too), so none gets one.
# usage: car_export_kits.sh CAR_EXPORT_KITS ORIGINAL_DIR DATA_DIR TNFS_STUDIO
set -u
exporter=$1
orig=$2
data=$3
studio=$4
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
failures=0
fail() { echo "FAIL: $*" >&2; failures=$((failures + 1)); }
[ -f "$orig/SIMDATA/CARFAMS/DVIPER.CFM" ] || { echo "skip: no DVIPER.CFM"; exit 77; }

"$exporter" "$orig" "$data" "$work/out" >"$work/log" 2>&1 || fail "the export: $(tail -3 "$work/log")"
grep -q '^22 kits made, 0 failed$' "$work/log" || fail "not 22 kits: $(tail -2 "$work/log")"
[ "$(grep -c '^cfm .*byte for byte$' "$work/log")" -eq 22 ] || fail "not every kit builds its original's CFM"
for stem in p911 dviper wagon copmust axxess; do
    k="$work/out/$stem"
    for f in mod.ini README.txt art-source/mesh/near.obj art-source/mesh/far.obj art-generated/model/near/mesh/mesh.header.tsv art-generated/model/near/bank/bank.tsv art-generated/model/far/bank/bank.tsv; do
        [ -f "$k/$f" ] || fail "$stem has no $f"
    done
    [ ! -e "$k/model" ] && [ ! -e "$k/car_masks" ] || fail "$stem has an old-layout folder"
    ls "$k"/art-source/textures/near/*.psd "$k"/art-source/textures/far/*.psd >/dev/null 2>&1 || fail "$stem has no texture PSDs"
    [ ! -e "$k/art-generated/car_masks/dash_mask.png" ] || fail "$stem carries the stray car_masks dash_mask.png"
done
for f in "$work"/out/p911/art-generated/car_masks/*_mask.png; do
    cmp -s "$f" "$data/car_masks/P911/${f##*/}" || fail "p911's ${f##*/} is not data/'s"
done
cmp -s "$work/out/p911/art-generated/dash_masks/dash_mask.png" "$data/dash_masks/P911/dash_mask.png" || fail "p911's dash mask is not data/'s"
[ -f "$work/out/p911/specs/specs.tsv" ] && [ ! -e "$work/out/wagon/specs/specs.tsv" ] || fail "specs: the 911 has them, the wagon has none"
grep -q '^stem=WAGON$' "$work/out/wagon/mod.ini" && ! grep -q redistributable "$work/out/wagon/mod.ini" || fail "the wagon's minimal card"
for stem in wagon copmust; do   # no engine of the eight to take the sound from: the game's traffic sound, so the card shows no problem
    grep -q '^sound_from=warrior$' "$work/out/$stem/mod.ini" || fail "the $stem card has no sound_from=warrior"
done
[ -f "$work/out/traffc/specs/specs.tsv" ] && [ -f "$work/out/traffc/art-generated/car_masks/side_mask.png" ] || fail "the Warrior's kit has no specs or masks"
# the Probe's and the Warrior's masks are the game's, as the others': copied, not Studio's drafts, so no manifest and no blank PSDs
for pair in probe:probe traffc:Traffc; do
    for f in "$work/out/${pair%%:*}/art-generated/car_masks"/*_mask.png; do
        cmp -s "$f" "$data/car_masks/${pair##*:}/${f##*/}" || fail "${pair%%:*}'s ${f##*/} is not data/'s"
    done
    n=$(ls "$work/out/${pair%%:*}/art-generated/car_masks"/*_mask.png 2>/dev/null | wc -l)
    [ "$n" -eq "$(ls "$data/car_masks/${pair##*:}"/*_mask.png | wc -l)" ] || fail "${pair%%:*}'s kit does not carry all the game's masks ($n)"
    [ ! -e "$work/out/${pair%%:*}/art-generated/.generated.tsv" ] || fail "${pair%%:*}'s copied masks got a manifest"
    [ ! -e "$work/out/${pair%%:*}/art-source/masks" ] || fail "${pair%%:*} got blank PSDs though the game has its masks"
done
[ ! -e "$work/out/p911/art-generated/.generated.tsv" ] || fail "the 911's copied masks got a manifest"
[ ! -e "$work/out/p911/art-source/masks" ] && [ ! -e "$work/out/wagon/art-source/masks" ] || fail "a car with the game's masks got blank PSDs"
! grep -q 'with an empty mask layer' "$work/log" || fail "the report counts blank PSDs: every original has its masks"
for stem in p911 wagon copmust traffc probe; do
    up=$(echo "$stem" | tr a-z A-Z)
    "$studio" car build "$work/out/$stem" >"$work/log3" 2>&1 || fail "car build of the original $stem: $(cat "$work/log3")"
    cmp -s "$orig/SIMDATA/CARFAMS/$up.CFM" "$work/out/$stem/build/piece/SIMDATA/CARFAMS/$up.CFM" || fail "$stem's preview CFM is not the original's"
    for f in "$work/out/$stem"/art-generated/car_masks/*_mask.png; do
        [ ! -e "$f" ] || cmp -s "$f" "$(find "$data/car_masks" -ipath "*/$stem/${f##*/}")" || fail "Build changed $stem's ${f##*/}"
    done
    ls "$work/out/$stem"/build/*.zip >/dev/null 2>&1 && fail "$stem was packaged: an original has no package"
done
"$exporter" "$orig" "$data" "$work/out" >"$work/log2" 2>&1 && fail "a second export into the same folder went on"
[ "$failures" -eq 0 ] && echo "car_export_kits: ok"
exit "$failures"
