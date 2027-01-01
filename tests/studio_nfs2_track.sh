#!/bin/sh
# A track of an NFS II SE disc becomes a circuit piece (tnfs-studio nfs2 track): it validates and the game drives it; a ramp too steep for the game is eased,
# a track that goes over itself comes in with a warning, the land beside the road takes the heights of the disc's .TRK, and what cannot be read stops with a reason. A made-up disc (test_nfs2_road writes it) over the game's CD.
# usage: studio_nfs2_track.sh TNFS STUDIO MAKER ORIGINAL_DIR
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
mkdir -p "$disc/GAMEDATA/TRACKS/SE" "$disc/GAMEDATA/TRACKS/PC"
"$maker" --disc "$disc" || { echo "FAIL: the made-up disc"; exit 1; }
proj="$work/proj"
piece="$proj/piece"
"$studio" nfs2 track "$disc" TR02 "$proj" --data "$orig" >"$work/log" 2>&1 || fail "nfs2 track: $(cat "$work/log")"
grep -q '\.raw' "$work/log" && fail "the import names its temporary folder: $(cat "$work/log")"
grep -q "^project $proj: " "$work/log" || fail "the import does not name the project: $(cat "$work/log")"
grep -qx "source=nfs2" "$proj/project.ini" 2>/dev/null || fail "not a Studio project: $(cat "$proj/project.ini" 2>&1)"
for line in id=nfs2-tr02 kind=circuit "name=NFS II TR02" stem=S002; do
    grep -qx "$line" "$piece/mod.ini" 2>/dev/null || fail "mod.ini lacks $line: $(cat "$piece/mod.ini" 2>/dev/null)"
done
speeds=$(od -An -tu1 -j $((0x15b0c)) -N 6 "$piece/SIMDATA/MISC/S0021.TRI" | tr -s ' \n' ' ')
[ "$speeds" = " 56 27 36 56 27 36 " ] || fail "the computer's speeds are '$speeds'"
"$maker" --raised "$piece/SIMDATA/MISC/S0021.TRI" >"$work/log" 2>&1 || fail "the land beside the road is not the disc's: $(cat "$work/log")"
art=0
for fam in "$piece"/SIMDATA/*TRACKFM/S0021_001.FAM; do
    "$maker" --dressed "$fam" || fail "the ground's picture is not the disc's in $fam"
    "$maker" --placed "$piece/SIMDATA/MISC/S0021.TRI" "$fam" || fail "the objects beside the road are not the disc's in $fam"
    art=$((art + 1))
done
[ "$art" -gt 0 ] || fail "the piece has no FAM"
# the track's own sky: its eight pictures side by side as the horizon, on a ring mirrored for the second half turn (ring type 2)
ring_type() { tr -d '\r' <"$1" | awk '/^#ring type/ { f = 1; next } f && !/^#/ && NF { print; exit }'; }
for fam in "$piece"/SIMDATA/*TRACKFM/S0021_001.FAM; do
    "$maker" --sky "$fam" || fail "the horizon is not the disc's in $fam"
done
[ "$(ring_type "$piece/SIMDATA/MISC/S0021INFO")" = 2 ] || fail "the piece's ring type is '$(ring_type "$piece/SIMDATA/MISC/S0021INFO")'"
# other tracks of the disc have their panorama in pictures of other sizes
mkdir "$work/small" && cp -R "$disc/." "$work/small" && "$maker" --small-sky "$work/small" || fail "the disc with the small sky"
"$studio" nfs2 track "$work/small" TR02 "$work/smallpiece" --data "$orig" >"$work/log" 2>&1 || fail "the small sky: $(cat "$work/log")"
for fam in "$work/smallpiece/piece"/SIMDATA/*TRACKFM/S0021_001.FAM; do
    "$maker" --sky "$fam" || fail "the horizon of small pictures is not the disc's in $fam"
done
"$studio" validate "$piece" >"$work/log" 2>&1 || fail "it does not validate: $(cat "$work/log")"
grep -q '^error' "$work/log" && fail "validate reported errors: $(cat "$work/log")"
"$studio" nfs2 track "$disc" TR02 "$proj" --data "$orig" >/dev/null 2>"$work/log" && fail "a second run overwrote the piece"
grep -q exist "$work/log" || fail "the refusal does not say a file exists: $(cat "$work/log")"
"$studio" nfs2 track "$disc" tr02 "$proj" --data "$orig" --id my-loop --name "My loop" --force >"$work/log" 2>&1 || fail "--force: $(cat "$work/log")"
grep -qx 'name=My loop' "$piece/mod.ini" || fail "--name was not used"
# the circuit races with traffic and police; a re-import keeps what the user wrote on the card, and turns on what an older import lacks
for line in traffic=yes police=yes; do
    grep -qx "$line" "$piece/mod.ini" || fail "mod.ini lacks $line: $(cat "$piece/mod.ini")"
done
for line in traffic=yes police=yes; do
    grep -qx "$line" "$proj/project.ini" || fail "project.ini lacks $line: $(cat "$proj/project.ini")"
done
sed 's/^police=yes$/police=no/; /^traffic=/d; s/^name=.*/name=Renamed loop/; s/^description=.*/description=My words/; s/^author=.*/author=Me/; s/^laps=.*/laps=short/' "$proj/project.ini" >"$work/card" && cp "$work/card" "$proj/project.ini"
"$studio" nfs2 track "$disc" tr02 "$proj" --data "$orig" --id my-loop --force >"$work/log" 2>&1 || fail "--force over an edited project: $(cat "$work/log")"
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

# a track of more objects than a road's file of the CD holds: all of them come in
crowded="$work/crowded"
mkdir -p "$crowded/GAMEDATA/TRACKS/SE" "$crowded/GAMEDATA/TRACKS/PC"
"$maker" --crowded "$crowded" || fail "the crowded disc"
"$studio" nfs2 track "$crowded" TR02 "$work/crowd" --data "$orig" >"$work/log" 2>&1 || fail "the crowded track: $(tail -3 "$work/log")"
"$maker" --crowd-placed "$work/crowd/piece/SIMDATA/MISC/S0021.TRI" >"$work/log" 2>&1 || fail "the crowded track's objects: $(cat "$work/log")"

steep="$work/steep"
"$studio" nfs2 track "$disc" TR04 "$steep" --data "$orig" >"$work/log" 2>&1 || fail "the steep track: $(cat "$work/log")"
grep -qi steep "$work/log" || fail "it does not say the ramps were eased: $(cat "$work/log")"
"$studio" validate "$steep/piece" >"$work/log" 2>&1 || fail "the steep one does not validate: $(cat "$work/log")"
grep -q '^error' "$work/log" && fail "the steep one has errors: $(cat "$work/log")"

mv "$disc/GAMEDATA/TRACKS/PC/TR020.QFS" "$work/TR020.QFS"
"$studio" nfs2 track "$disc" TR02 "$work/plain" --data "$orig" >"$work/log" 2>&1 || fail "a disc without the track's pictures: $(cat "$work/log")"
for fam in "$work/plain/piece"/SIMDATA/*TRACKFM/S0021_001.FAM; do
    "$maker" --dressed "$fam" && fail "pictures the disc lacks in $fam"
done
[ "$(ring_type "$work/plain/piece/SIMDATA/MISC/S0021INFO")" != 2 ] || fail "without the disc's pictures the sky is not the donor's"
echo junk > "$disc/GAMEDATA/TRACKS/PC/TR020.QFS"
"$studio" nfs2 track "$disc" TR02 "$work/none" --data "$orig" >/dev/null 2>"$work/log" && fail "damaged pictures were accepted"
grep -q picture "$work/log" || fail "the refusal does not name the pictures: $(cat "$work/log")"
mv "$work/TR020.QFS" "$disc/GAMEDATA/TRACKS/PC/TR020.QFS"

over="$work/over"
"$studio" nfs2 track "$disc" TR03 "$over" --data "$orig" >"$work/log" 2>&1 || fail "a track that goes over itself: $(cat "$work/log")"
grep -q "TR03.*over itself" "$work/log" || fail "it does not warn of the crossing: $(cat "$work/log")"
"$studio" validate "$over/piece" >"$work/log" 2>&1 || fail "the crossing one does not validate: $(cat "$work/log")"
grep -q '^error' "$work/log" && fail "the crossing one has errors: $(cat "$work/log")"
"$tnfs" --data "$orig" --user "$work/user" --mods "$over/piece" --drive nfs2-tr03 --car 5 --racers 1 --node 40 --screenshot "$work/over.ppm" </dev/null >"$work/log" 2>&1 ||
    fail "the game does not drive the crossing one: $(tail -3 "$work/log")"
"$studio" nfs2 track "$disc" TR09 "$work/none" --data "$orig" >/dev/null 2>"$work/log" && fail "a track the disc lacks was accepted"
grep -q TR09 "$work/log" || fail "the refusal does not name the track: $(cat "$work/log")"
echo junk > "$disc/GAMEDATA/TRACKS/SE/TR02.TRK"
"$studio" nfs2 track "$disc" TR02 "$work/none" --data "$orig" >/dev/null 2>"$work/log" && fail "a damaged .TRK was accepted"
grep -q '\.TRK' "$work/log" || fail "the refusal does not name the .TRK: $(cat "$work/log")"
"$studio" nfs2 track "$disc" viper "$work/none" --data "$orig" >/dev/null 2>"$work/log" && fail "a word that is no track was accepted"
"$studio" nfs2 track "$disc" TR02 >/dev/null 2>&1 && fail "no piece folder was accepted"
[ -e "$work/none" ] && fail "a refused run left files"
"$studio" nfs2 track --help >"$work/log" 2>&1 || fail "--help"
grep -q "nfs2 track DISC" "$work/log" || fail "--help does not name the command: $(cat "$work/log")"
[ "$failures" -eq 0 ] || exit 1
echo "studio_nfs2_track: ok"
