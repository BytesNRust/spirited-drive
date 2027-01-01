#!/bin/sh
# A track of a High Stakes disc becomes a circuit piece (tnfs-studio nfs3 track DISC NAME): it validates and the game drives it. A made-up disc
# (test_hs_road writes it) over the game's CD.
# usage: studio_hs_track.sh TNFS STUDIO MAKER ORIGINAL_DIR
set -u
tnfs=$1
studio=$2
maker=$3
orig=$4
work=$(mktemp -d)
trap 'rm -rf "${work:?}"' EXIT
export TNFS_PREF_DIR="$work/pref"
export SDL_VIDEO_DRIVER=dummy SDL_RENDER_DRIVER=software
failures=0
fail() { echo "FAIL: $*" >&2; failures=$((failures + 1)); }

[ -f "$orig/SIMDATA/MISC/AL1.TRI" ] || { echo "skip: no AL1.TRI"; exit 77; }

disc="$work/disc"
mkdir -p "$disc/DATA/TRACKS/PARK" "$disc/DATA/GAMEART"
"$maker" --disc "$disc" || { echo "FAIL: the made-up disc"; exit 1; }
proj="$work/proj"
piece="$proj/piece"
"$studio" nfs3 track "$disc" park "$proj" --data "$orig" >"$work/log" 2>&1 || fail "nfs3 track: $(cat "$work/log")"
grep -q '\.raw' "$work/log" && fail "the import names its temporary folder: $(cat "$work/log")"
grep -q "^project $proj: " "$work/log" || fail "the import does not name the project: $(cat "$work/log")"
grep -qx "source=nfs3" "$proj/project.ini" 2>/dev/null || fail "not a Studio project: $(cat "$proj/project.ini" 2>&1)"
for line in id=hs-park kind=circuit "name=High Stakes Park"; do
    grep -qx "$line" "$piece/mod.ini" 2>/dev/null || fail "mod.ini lacks $line: $(cat "$piece/mod.ini" 2>/dev/null)"
done
for line in traffic=yes police=yes; do
    grep -qx "$line" "$proj/project.ini" || fail "project.ini lacks $line: $(cat "$proj/project.ini")"
done
grep -q '^scenery: [1-9][0-9]* objects stand, 0 left out$' "$work/log" || fail "the import does not say what it left out: $(cat "$work/log")"
"$studio" validate "$piece" >"$work/log" 2>&1 || fail "it does not validate: $(cat "$work/log")"
grep -q '^error' "$work/log" && fail "validate reported errors: $(cat "$work/log")"
# the disc's baked light on the ground (grey 127) goes into the track's light file
grep -q '^paint 0 -128 -128 ' "$piece"/track_light/*.txt 2>/dev/null || fail "the ground's baked light is not painted: $(ls "$piece" "$piece/track_light" 2>&1)"
mkdir -p "$work/user" && . "$(dirname "$0")/../tools/capture_preset.sh" && capture_preset_files "$work/user"
for node in 0 400; do
    "$tnfs" --data "$orig" --user "$work/user" --mods "$piece" --drive hs-park --car 5 --racers 1 --node "$node" --screenshot "$work/$node.ppm" </dev/null >"$work/log" 2>&1 ||
        fail "the game does not drive it at node $node: $(tail -3 "$work/log")"
    [ -s "$work/$node.ppm" ] || fail "no picture at node $node"
done
# the disc's land shapes the track: the same road without it gives another one
mkdir -p "$work/bare/DATA/TRACKS/PARK" "$work/bare/DATA/GAMEART"
"$maker" --disc "$work/bare" --road-only
"$studio" nfs3 track "$work/bare" park "$work/flat" --data "$orig" >"$work/log" 2>&1 || fail "nfs3 track, road only: $(cat "$work/log")"
diff -r -q "$piece" "$work/flat/piece" >/dev/null && fail "the land of the disc changes nothing"
# and so do its land's pictures
mkdir -p "$work/plain/DATA/TRACKS/PARK" "$work/plain/DATA/GAMEART"
"$maker" --disc "$work/plain" --no-pictures
"$studio" nfs3 track "$work/plain" park "$work/unpainted" --data "$orig" >"$work/log" 2>&1 || fail "nfs3 track, no pictures: $(cat "$work/log")"
diff -r -q "$piece" "$work/unpainted/piece" >/dev/null && fail "the pictures of the disc change nothing"
# and what stands on the land
mkdir -p "$work/empty/DATA/TRACKS/PARK" "$work/empty/DATA/GAMEART"
"$maker" --disc "$work/empty" --no-scenery
"$studio" nfs3 track "$work/empty" park "$work/unplanted" --data "$orig" >"$work/log" 2>&1 || fail "nfs3 track, no scenery: $(cat "$work/log")"
diff -r -q "$piece" "$work/unplanted/piece" >/dev/null && fail "the scenery of the disc changes nothing"
# and the lines painted on its road
mkdir -p "$work/blank/DATA/TRACKS/PARK" "$work/blank/DATA/GAMEART"
"$maker" --disc "$work/blank" --no-lines
"$studio" nfs3 track "$work/blank" park "$work/unlined" --data "$orig" >"$work/log" 2>&1 || fail "nfs3 track, no lines: $(cat "$work/log")"
diff -r -q "$piece" "$work/unlined/piece" >/dev/null && fail "the lines of the disc change nothing"
# and the objects that stand beside it on their own
mkdir -p "$work/open/DATA/TRACKS/PARK" "$work/open/DATA/GAMEART"
"$maker" --disc "$work/open" --no-solids
"$studio" nfs3 track "$work/open" park "$work/cleared" --data "$orig" >"$work/log" 2>&1 || fail "nfs3 track, no objects: $(cat "$work/log")"
diff -r -q "$piece" "$work/cleared/piece" >/dev/null && fail "the objects of the disc change nothing"
# and the sky it has; without its files the donor's stays
mkdir -p "$work/grey/DATA/TRACKS/PARK" "$work/grey/DATA/GAMEART"
"$maker" --disc "$work/grey" --no-sky
"$studio" nfs3 track "$work/grey" park "$work/donors" --data "$orig" >"$work/log" 2>&1 || fail "nfs3 track, no sky: $(cat "$work/log")"
diff -r -q "$piece" "$work/donors/piece" >/dev/null && fail "the sky of the disc changes nothing"
# High Stakes' fences on a median, in the middle of our road, stand: both of the fence's sides, the outer one 4 m out
stand() { sed -n 's/^scenery: \([0-9]*\) objects stand.*/\1/p' "$1"; }
"$studio" nfs3 track "$disc" park "$work/unfenced" --data "$orig" >"$work/log" 2>&1 || fail "nfs3 track: $(cat "$work/log")"
mkdir -p "$work/fenced/DATA/TRACKS/PARK" "$work/fenced/DATA/GAMEART"
"$maker" --disc "$work/fenced" --median-fence
"$studio" nfs3 track "$work/fenced" park "$work/railed" --data "$orig" >"$work/log2" 2>&1 || fail "nfs3 track, a median's fence: $(cat "$work/log2")"
[ "$(stand "$work/log2")" -eq "$(($(stand "$work/log") + 1))" ] || fail "the median's fence does not stand: $(cat "$work/log") / $(cat "$work/log2")"
# a median's pillar makes the road's middle solid there, and nowhere else: bytes +0x22 of the road's nodes
medians() { od -An -v -tx1 -j 2444 -N 86400 "$1"/piece/SIMDATA/MISC/*.TRI | tr -s ' ' '\n' | sed '/^$/d' | awk '{ i = (NR - 1) % 36; if ((i == 34 || i == 35) && $1 != "00") n++ } END { print n + 0 }'; }
mkdir -p "$work/column/DATA/TRACKS/PARK" "$work/column/DATA/GAMEART"
"$maker" --disc "$work/column" --median-pillar
"$studio" nfs3 track "$work/column" park "$work/pillared" --data "$orig" >"$work/log2" 2>&1 || fail "nfs3 track, a median's pillar: $(cat "$work/log2")"
[ "$(medians "$work/unfenced")" -eq 0 ] || fail "a road with no pillar has a median: $(medians "$work/unfenced")"
[ "$(medians "$work/pillared")" -gt 0 ] || fail "the pillar leaves the middle of the road open: $(cat "$work/log2")"
"$studio" nfs3 track "$disc" SNOWY "$work/none" --data "$orig" >/dev/null 2>"$work/log" && fail "a track the disc lacks was accepted"
grep -q SNOWY "$work/log" || fail "the refusal does not name the track: $(cat "$work/log")"
[ -e "$work/none" ] && fail "a refused run left files"
[ "$failures" -eq 0 ] || exit 1
echo "studio_hs_track: ok"
