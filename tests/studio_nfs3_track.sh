#!/bin/sh
# A track of an NFS III disc becomes a circuit piece (tnfs-studio nfs3 track): it validates, the game drives it, a second run keeps what is there, and what
# cannot be read stops with a reason. A made-up disc (test_nfs3_road writes it) over the game's CD.
# usage: studio_nfs3_track.sh TNFS STUDIO MAKER ORIGINAL_DIR
set -u
tnfs=$1
studio=$2
maker=$3
orig=$4
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
export TNFS_PREF_DIR="$work/pref"
export SDL_VIDEO_DRIVER=dummy SDL_RENDER_DRIVER=software
failures=0
fail() { echo "FAIL: $*" >&2; failures=$((failures + 1)); }

[ -f "$orig/SIMDATA/MISC/AL1.TRI" ] || { echo "skip: no AL1.TRI"; exit 77; }

disc="$work/disc"
mkdir -p "$disc/GAMEDATA/TRACKS/TRK002" "$disc/GAMEDATA/RENDER/PC"
"$maker" --disc "$disc" || { echo "FAIL: the made-up disc"; exit 1; }
mv "$disc/GAMEDATA/TRACKS/TRK002/SFX.FSH" "$disc/GAMEDATA/RENDER/PC/SFX.FSH" || { echo "FAIL: the made-up disc's lane marks"; exit 1; }
proj="$work/proj"
piece="$proj/piece"
"$studio" nfs3 track "$disc" TRK002 "$proj" --data "$orig" >"$work/log" 2>&1 || fail "nfs3 track: $(cat "$work/log")"
grep -q '\.raw' "$work/log" && fail "the import names its temporary folder: $(cat "$work/log")"
grep -q "^project $proj: " "$work/log" || fail "the import does not name the project: $(cat "$work/log")"
grep -qx "source=nfs3" "$proj/project.ini" 2>/dev/null || fail "not a Studio project: $(cat "$proj/project.ini" 2>&1)"
for line in id=nfs3-trk002 kind=circuit "name=NFS III Atlantica" stem=N002; do
    grep -qx "$line" "$piece/mod.ini" 2>/dev/null || fail "mod.ini lacks $line: $(cat "$piece/mod.ini" 2>/dev/null)"
done
# the circuit races with traffic and police
for line in traffic=yes police=yes; do
    grep -qx "$line" "$piece/mod.ini" 2>/dev/null || fail "mod.ini lacks $line: $(cat "$piece/mod.ini" 2>/dev/null)"
done
# the computer's speeds come from the road's bends (this circle turns about 3.5 degrees in 24 m: 56 27 36), not one entry of the CD's template for all
speeds=$(od -An -tu1 -j $((0x15b0c)) -N 6 "$piece/SIMDATA/MISC/N0021.TRI" | tr -s ' \n' ' ')
[ "$speeds" = " 56 27 36 56 27 36 " ] || fail "the computer's speeds are '$speeds'"
"$studio" validate "$piece" >"$work/log" 2>&1 || fail "it does not validate: $(cat "$work/log")"
grep -q '^error' "$work/log" && fail "validate reported errors: $(cat "$work/log")"
# the disc's baked light on the ground (grey 128 under the square) goes into the track's light file, for dawn, day and dusk; the night keeps ours
light="$piece/track_light/N0021.txt"
[ "$(head -1 "$light" 2>/dev/null)" = "track N0021" ] || fail "no light file of the track: $(ls "$piece" "$piece/track_light" 2>&1)"
[ "$(sed -n 2p "$light" 2>/dev/null)" = over_made ] || fail "the light file does not say it goes over the made light: $(head -3 "$light" 2>/dev/null)"
[ "$(grep -c '^time ' "$light" 2>/dev/null)" = 3 ] || fail "not three times of day in the light file"
grep -q '^paint 0 -127 -127 ' "$light" 2>/dev/null || fail "the ground's baked light is not painted: $(grep -m3 paint "$light" 2>&1)"
# the ground is the disc's, in its pictures
"$maker" --raised "$piece/SIMDATA/MISC/N0021.TRI" || fail "the ground beside the road is not the disc's"
art=0
for fam in "$piece"/SIMDATA/*TRACKFM/N0021_001.FAM; do
    "$maker" --dressed "$fam" || fail "the ground's picture is not the disc's in $fam"
    "$maker" --placed "$piece/SIMDATA/MISC/N0021.TRI" "$fam" || fail "the objects beside the road are not the disc's in $fam"
    "$maker" --marked "$fam" || fail "no lane mark is painted on the ground in $fam"
    "$maker" --mirrored "$fam" || fail "one side of the road wears its ground's picture mirrored in $fam"
    "$maker" --sky "$fam" || fail "the sky is not the disc's in $fam"
    art=$((art + 1))
done
[ "$art" -gt 0 ] || fail "the piece has no FAM"
# most tracks' far land is in pictures twice the size
mkdir "$work/big" && cp -R "$disc/." "$work/big" && "$maker" --big-sky "$work/big" || fail "the disc with the big sky"
"$studio" nfs3 track "$work/big" TRK002 "$work/bigpiece" --data "$orig" >"$work/log" 2>&1 || fail "the big sky: $(cat "$work/log")"
for fam in "$work/bigpiece/piece"/SIMDATA/*TRACKFM/N0021_001.FAM; do
    "$maker" --sky "$fam" || fail "the sky of big pictures is not the disc's in $fam"
done
mv "$disc/GAMEDATA/TRACKS/TRK002/TR020.QFS" "$work/TR020.QFS"
"$studio" nfs3 track "$disc" TRK002 "$work/plain" --data "$orig" >"$work/log" 2>&1 || fail "a disc without the track's pictures: $(cat "$work/log")"
for fam in "$work/plain/piece"/SIMDATA/*TRACKFM/N0021_001.FAM; do
    "$maker" --dressed "$fam" 2>/dev/null && fail "pictures the disc lacks in $fam"
done
echo junk > "$disc/GAMEDATA/TRACKS/TRK002/TR020.QFS"
"$studio" nfs3 track "$disc" TRK002 "$work/none" --data "$orig" >/dev/null 2>"$work/log" && fail "damaged pictures were accepted"
grep -q picture "$work/log" || fail "the refusal does not name the pictures: $(cat "$work/log")"
mv "$work/TR020.QFS" "$disc/GAMEDATA/TRACKS/TRK002/TR020.QFS"
"$studio" nfs3 track "$disc" TRK002 "$proj" --data "$orig" >/dev/null 2>"$work/log" && fail "a second run overwrote the piece"
grep -q exist "$work/log" || fail "the refusal does not say a file exists: $(cat "$work/log")"
"$studio" nfs3 track "$disc" trk002 "$proj" --data "$orig" --id my-loop --name "My loop" --force >"$work/log" 2>&1 || fail "--force: $(cat "$work/log")"
grep -qx 'name=My loop' "$piece/mod.ini" || fail "--name was not used"
# a re-import keeps what the user wrote on the card, and turns on what an older import lacks
for line in traffic=yes police=yes; do
    grep -qx "$line" "$proj/project.ini" || fail "project.ini lacks $line: $(cat "$proj/project.ini")"
done
sed 's/^police=yes$/police=no/; /^traffic=/d; s/^name=.*/name=Renamed loop/; s/^description=.*/description=My words/; s/^author=.*/author=Me/; s/^laps=.*/laps=short/' "$proj/project.ini" >"$work/card" && cp "$work/card" "$proj/project.ini"
"$studio" nfs3 track "$disc" TRK002 "$proj" --data "$orig" --id my-loop --force >"$work/log" 2>&1 || fail "--force over an edited project: $(cat "$work/log")"
for line in "name=Renamed loop" "description=My words" author=Me laps=short; do
    grep -qx "$line" "$proj/project.ini" || fail "the re-import lost $line: $(cat "$proj/project.ini")"
done
[ "$(grep '^police=' "$proj/project.ini")" = police=no ] || fail "the edited police line was not kept: $(cat "$proj/project.ini")"
[ "$(grep '^traffic=' "$proj/project.ini")" = traffic=yes ] || fail "the missing traffic line was not added: $(cat "$proj/project.ini")"

mkdir -p "$work/user" && . "$(dirname "$0")/../tools/capture_preset.sh" && capture_preset_files "$work/user"
for node in 0 400; do
    "$tnfs" --data "$orig" --user "$work/user" --mods "$piece" --drive my-loop --car 5 --racers 1 --node "$node" --screenshot "$work/$node.ppm" </dev/null >"$work/log" 2>&1 ||
        fail "the game does not drive it at node $node: $(tail -3 "$work/log")"
    [ -s "$work/$node.ppm" ] || fail "no picture at node $node"
done
cmp -s "$work/0.ppm" "$work/400.ppm" && fail "the car did not move along the track"
# the game takes the light file: the road on the shaded ground is darker than with the file away
"$tnfs" --data "$orig" --user "$work/user" --mods "$piece" --drive my-loop --car 5 --racers 1 --node 0 --screenshot "$work/lit.ppm" </dev/null >"$work/log" 2>&1
grep -q 'not well-formed' "$work/log" && fail "the game refuses the light file: $(grep 'well-formed' "$work/log")"
TNFS_TRACK_LIGHT_FILE=0 "$tnfs" --data "$orig" --user "$work/user" --mods "$piece" --drive my-loop --car 5 --racers 1 --node 0 --screenshot "$work/unlit.ppm" </dev/null >"$work/log" 2>&1
cmp -s "$work/lit.ppm" "$work/unlit.ppm" && fail "the light file changes nothing in the race"
# nothing but the paint changes: with the paint lines away the light is the one the game makes without a file (its tones, tunnels and walls)
made_light() { sed -n 's/^[^ ]* \([0-9a-f]*\) car_row=.*/\1/p' "$1" | tail -1; }
TNFS_TRACK_LIGHT_FILE=0 TNFS_LIGHT_FINGERPRINT="$work/made.txt" "$tnfs" --data "$orig" --user "$work/user" --mods "$piece" --drive my-loop --car 5 --racers 1 --node 0 --screenshot "$work/unlit.ppm" </dev/null >"$work/log" 2>&1
cp "$light" "$work/light.kept" && grep -v '^ *paint ' "$work/light.kept" >"$light"
TNFS_LIGHT_FINGERPRINT="$work/bare.txt" "$tnfs" --data "$orig" --user "$work/user" --mods "$piece" --drive my-loop --car 5 --racers 1 --node 0 --screenshot "$work/bare.ppm" </dev/null >"$work/log" 2>&1
cp "$work/light.kept" "$light"
[ -n "$(made_light "$work/made.txt")" ] && [ "$(made_light "$work/made.txt")" = "$(made_light "$work/bare.txt")" ] ||
    fail "the file without paint is not the made light: $(cat "$work/made.txt" "$work/bare.txt" 2>&1)"
# the panel's retouches work over the made light too: a row, a street lamp at night
drive_with() { rm -f "$work/$1.txt"; TNFS_VERBOSE=1 TNFS_LIGHT_TIME="${2:-day}" TNFS_LIGHT_FINGERPRINT="$work/$1.txt" "$tnfs" --data "$orig" --user "$work/user" --mods "$piece" --drive my-loop --car 5 --racers 1 --node 0 --screenshot "$work/$1.ppm" </dev/null >"$work/$1.log" 2>&1; }
grep -v '^ *paint ' "$work/light.kept" | awk '{ print } $1 == "time" && $2 == "B" { print "  rows 0 3 0 0 0 0 0 0 0 0 0 0 0" }' >"$light"
drive_with rows
[ -n "$(made_light "$work/rows.txt")" ] && [ "$(made_light "$work/rows.txt")" != "$(made_light "$work/made.txt")" ] || fail "a rows line does nothing over the made light"
{ cat "$work/light.kept"; printf 'time N\n  lamp 0 200 ff2000 4\n'; } >"$light"
drive_with lamp night
grep -q 'lamps: 1 placed' "$work/lamp.log" || fail "a lamp line is not placed over the made light: $(grep -i lamp "$work/lamp.log")"
cp "$work/light.kept" "$light"

# a town of far more shapes than the 64 descriptors of a track of the CD: all of them are in, it validates and the game drives it
town="$work/town-disc"
mkdir -p "$town/GAMEDATA/TRACKS/TRK002" "$town/GAMEDATA/RENDER/PC"
"$maker" --town "$town" || { echo "FAIL: the made-up town"; exit 1; }
mv "$town/GAMEDATA/TRACKS/TRK002/SFX.FSH" "$town/GAMEDATA/RENDER/PC/SFX.FSH" || { echo "FAIL: the made-up town's lane marks"; exit 1; }
"$studio" nfs3 track "$town" TRK002 "$work/town" --data "$orig" --id my-town >"$work/log" 2>&1 || fail "the town: $(cat "$work/log")"
for fam in "$work/town/piece"/SIMDATA/*TRACKFM/N0021_001.FAM; do
    "$maker" --many "$work/town/piece/SIMDATA/MISC/N0021.TRI" "$fam" || fail "shapes of the town are missing in $fam"
done
"$studio" validate "$work/town/piece" >"$work/log" 2>&1 || fail "the town does not validate: $(cat "$work/log")"
grep -q '^error' "$work/log" && fail "validate reported errors on the town: $(cat "$work/log")"
"$tnfs" --data "$orig" --user "$work/user" --mods "$work/town/piece" --drive my-town --car 5 --racers 1 --node 0 --screenshot "$work/town.ppm" </dev/null >"$work/log" 2>&1 ||
    fail "the game does not drive the town: $(tail -3 "$work/log")"
[ -s "$work/town.ppm" ] || fail "no picture of the town"
cmp -s "$work/0.ppm" "$work/town.ppm" && fail "the town's shapes are not drawn"
# the race draws the models past the 64th too: without them the picture is another
"$maker" --hide-high "$work/town/piece/SIMDATA/MISC/N0021.TRI" || fail "the town holds no model past the 64th"
"$tnfs" --data "$orig" --user "$work/user" --mods "$work/town/piece" --drive my-town --car 5 --racers 1 --node 0 --screenshot "$work/fewer.ppm" </dev/null >"$work/log" 2>&1 ||
    fail "the game does not drive the town again: $(tail -3 "$work/log")"
[ -s "$work/fewer.ppm" ] || fail "no second picture of the town"
cmp -s "$work/town.ppm" "$work/fewer.ppm" && fail "the race does not draw the models past the 64th"

# a roof over the road, as a covered bridge's: it is not part of the ground, and the piece places it up there
roofed="$work/roof-disc"
mkdir -p "$roofed/GAMEDATA/TRACKS/TRK002" "$roofed/GAMEDATA/RENDER/PC"
"$maker" --roof-disc "$roofed" || { echo "FAIL: the made-up roof"; exit 1; }
mv "$roofed/GAMEDATA/TRACKS/TRK002/SFX.FSH" "$roofed/GAMEDATA/RENDER/PC/SFX.FSH" || { echo "FAIL: the roofed disc's lane marks"; exit 1; }
"$studio" nfs3 track "$roofed" TRK002 "$work/roofed" --data "$orig" --id my-roof >"$work/log" 2>&1 || fail "the roofed track: $(cat "$work/log")"
"$maker" --roofed "$work/roofed/piece/SIMDATA/MISC/N0021.TRI" || fail "the roof is not over the road"
"$studio" validate "$work/roofed/piece" >"$work/log" 2>&1 || fail "the roofed track does not validate: $(cat "$work/log")"

"$studio" nfs3 track "$disc" TRK009 "$work/none" --data "$orig" >/dev/null 2>"$work/log" && fail "a track the disc lacks was accepted"
grep -q TRK009 "$work/log" || fail "the refusal does not name the track: $(cat "$work/log")"
"$studio" nfs3 track "$disc" viper "$work/none" --data "$orig" >/dev/null 2>"$work/log" && fail "a word that is no track was accepted"
"$studio" nfs3 track "$disc" TRK002 >/dev/null 2>&1 && fail "no piece folder was accepted"
[ -e "$work/none" ] && fail "a refused run left files"
"$studio" nfs3 track --help >"$work/log" 2>&1 || fail "--help"
grep -q "nfs3 track DISC" "$work/log" || fail "--help does not name the command: $(cat "$work/log")"
[ "$failures" -eq 0 ] || exit 1
echo "studio_nfs3_track: ok"
