#!/bin/sh
# track kit and track build (studio/track_kit.h; the kit's paths: core/formats/track_kit_paths.h), with no CD: the "CD track" CL is made
# here (fam build, track new --generic), two stages, the dusk art in both, a light file and a mask of the port for stage 1.
# 1. track kit: the tables, the INFO, the pictures, light and masks, the card (traits_from=coastal) and studio/origin.ini.
# 2. track build: build/piece/ holds every file byte for byte under the new names, build/<id>.zip is made, a second build is the same.
# 3. An edited picture changes its bank only, and in it that picture only; an edited scenery row reaches the TRI.
# 4. Refused, nothing written: a track that is not one of the three, a bad stem, a folder that has files, build of a folder that is no kit.
# usage: track_kit.sh STUDIO
set -u
studio=$1
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
failures=0
fail() { echo "FAIL: $*" >&2; failures=$((failures + 1)); }

. "$(dirname "$0")/track_kit_fixture.sh"

# 1. the kit
k="$work/kit"
kit() { "$studio" track kit --data "$data" --port-data "$port" "$@"; }
kit --from CL --id my-road --stem MYROAD --name "My Road" --out "$k" >"$work/log" 2>&1 || { fail "track kit: $(cat "$work/log")"; exit 1; }
for f in README.txt mod.ini stage1/road/nodes.tsv stage1/road/scenery.tsv stage1/info.txt stage1/art/day-english/tree.tsv stage1/art/day-german/tree.tsv \
         stage1/art/dusk/tree.tsv stage1/light.txt stage1/masks/scenery_00.png stage2/road/nodes.tsv stage2/art/dusk/tree.tsv; do
    [ -f "$k/$f" ] || fail "the kit has no $f"
done
[ ! -e "$k/stage3" ] || fail "a third stage from nothing"
[ ! -e "$k/stage1/art/mirror" ] && [ ! -e "$k/stage2/light.txt" ] || fail "the kit has files the track has not"
for line in "id=my-road" "name=My Road" "type=track" "stem=MYROAD" "segments=2" "times=dawn,day,dusk,night" "traits_from=coastal"; do
    grep -q "^$line\$" "$k/mod.ini" || fail "mod.ini has no $line: $(cat "$k/mod.ini")"
done
grep -q '^origin=clone$' "$k/studio/origin.ini" && grep -q '^base=CL$' "$k/studio/origin.ini" || fail "studio/origin.ini"

# 2. the build
b="$k/build/piece"
"$studio" track build "$k" >"$work/log" 2>&1 || { fail "track build: $(cat "$work/log")"; exit 1; }
for n in 1 2; do
    cmp -s "$data/SIMDATA/MISC/CL$n.TRI" "$b/SIMDATA/MISC/MYROAD$n.TRI" || fail "stage $n: the TRI is not the track's"
    cmp -s "$data/SIMDATA/MISC/CL${n}INFO" "$b/SIMDATA/MISC/MYROAD${n}INFO" || fail "stage $n: the INFO is not the track's"
    for d in ETRACKFM GTRACKFM; do cmp -s "$work/art.fam" "$b/SIMDATA/$d/MYROAD${n}_001.FAM" || fail "stage $n: the $d art is not the track's"; done
    cmp -s "$work/art.fam" "$b/SIMDATA/NTRACKFM/MYROAD${n}_T01.FAM" || fail "stage $n: the dusk art is not the track's"
done
# the game takes a light or places file only when its "track" line names the track it loads (game/race/track_light_track.c)
for f in track_light track; do
    sed 's/^track CL1$/track MYROAD1/' "$port/$f/CL1.txt" | cmp -s - "$b/$f/MYROAD1.txt" || fail "$f/MYROAD1.txt does not name the new track: $(cat "$b/$f/MYROAD1.txt" 2>&1)"
done
[ -f "$k/stage1/light.engine2.txt" ] || fail "the kit has no light file of the second engine"
sed 's/^track CL1$/track MYROAD1/' "$port/track_light/CL1.engine2.txt" | cmp -s - "$b/track_light/MYROAD1.engine2.txt" || fail "the second engine's light file is not built under the new name: $(cat "$b/track_light/MYROAD1.engine2.txt" 2>&1)"
cmp -s "$work/p.png" "$b/track_masks/MYROAD1/scenery_00.png" || fail "no mask under the new name"
[ -z "$(find "$b" -name 'CL*')" ] || fail "a file keeps the CD's name: $(find "$b" -name 'CL*')"
[ -f "$k/build/my-road.zip" ] || fail "no build/my-road.zip"
cp "$k/build/my-road.zip" "$work/first.zip"
"$studio" track build "$k" >"$work/log" 2>&1 || fail "second build: $(cat "$work/log")"
cmp -s "$work/first.zip" "$k/build/my-road.zip" || fail "a second build gives another zip"

# 2b. a reshaped stretch (stage<n>/reshape.tsv, formats/road_reshape.h) is laid over the built road; the tables stay; a list that does not read
# or fit refuses the build; with the list gone the road is the base's again
cp "$k/stage2/road/nodes.tsv" "$work/nodes.was"
printf 'first\tat\tlast\tdx\tdz\n10\t25\t40\t3\t0\n' > "$k/stage2/reshape.tsv"
"$studio" track build "$k" >"$work/log" 2>&1 || fail "build with a reshaped stretch: $(cat "$work/log")"
cmp -s "$data/SIMDATA/MISC/CL2.TRI" "$b/SIMDATA/MISC/MYROAD2.TRI" && fail "the reshaped stretch did not reach the TRI"
cmp -s "$data/SIMDATA/MISC/CL1.TRI" "$b/SIMDATA/MISC/MYROAD1.TRI" || fail "stage 1 changed with stage 2's list"
cmp -s "$work/nodes.was" "$k/stage2/road/nodes.tsv" || fail "the build changed the kit's table"
printf 'first\tat\tlast\tdx\tdz\n10\t12\t14\t50\t0\n' > "$k/stage2/reshape.tsv"
"$studio" track build "$k" >"$work/log" 2>&1 && fail "a stretch that does not start a segment was built"
grep -q 'stage2/reshape.tsv.*node ' "$work/log" || fail "the refusal does not name the file and the node: $(cat "$work/log")"
printf 'nonsense\n' > "$k/stage2/reshape.tsv"
"$studio" track build "$k" >"$work/log" 2>&1 && fail "a list that does not read was built"
grep -q 'reshape.tsv line 1' "$work/log" || fail "the refusal does not name the line: $(cat "$work/log")"
rm "$k/stage2/reshape.tsv"
"$studio" track build "$k" >"$work/log" 2>&1 || fail "build with the list gone: $(cat "$work/log")"
cmp -s "$work/first.zip" "$k/build/my-road.zip" || fail "with the list gone the build is not the first one"

# 2c. a stretch drawn anew (stage<n>/redraw.tsv, formats/road_redraw.h): nodes 4..36 through a point to the side; the road gets longer, the light lines
# past it move with their nodes; the tables stay; a list that does not fit refuses the build
cp "$k/stage1/light.txt" "$work/light.was"
printf 'lamp 100\n' >> "$k/stage1/light.txt"
printf 'redraw 4 36 40 120\n' > "$k/stage1/redraw.tsv"
"$studio" track build "$k" >"$work/log" 2>&1 || fail "build with a stretch drawn anew: $(cat "$work/log")"
cmp -s "$data/SIMDATA/MISC/CL1.TRI" "$b/SIMDATA/MISC/MYROAD1.TRI" && fail "the stretch drawn anew did not reach the TRI"
lamp=$(sed -n 's/^lamp //p' "$b/track_light/MYROAD1.txt")
[ "${lamp:-0}" -gt 100 ] || fail "the lamp past the stretch did not move with its node: $lamp"
grep -q '^tunnel 2 3$' "$b/track_light/MYROAD1.txt" || fail "the tunnel before the stretch moved"
printf 'redraw 5 36 40 120\n' > "$k/stage1/redraw.tsv"
"$studio" track build "$k" >"$work/log" 2>&1 && fail "a stretch that does not start a segment was built"
grep -q 'stage1/redraw.tsv' "$work/log" || fail "the refusal does not name the file: $(cat "$work/log")"
rm "$k/stage1/redraw.tsv"
cp "$work/light.was" "$k/stage1/light.txt"
"$studio" track build "$k" >"$work/log" 2>&1 || fail "build with the stretch gone: $(cat "$work/log")"
cmp -s "$work/first.zip" "$k/build/my-road.zip" || fail "with the stretch gone the build is not the first one"

# 2c. a curve the stretch closes slows the computer drivers there (the speed byte at 0x15b0c of each segment); a speed set by hand stays
fast="$work/fast"
cp -R "$k" "$fast"
segments=$(grep -c "^[0-9]" "$fast/stage2/road/brightness.tsv")
i=0
while [ $i -lt $segments ]; do
    printf 'Z' | dd of="$fast/base/2/road.tri" bs=1 seek=$((88844 + 3 * i)) conv=notrunc 2>/dev/null   # 'Z' is 90 m/s
    i=$((i + 1))
done
table() { awk -F'\t' -v OFS='\t' -v speed="$1" '/^[0-9]/ { $2 = speed } 1' "$fast/stage2/road/brightness.tsv" > "$work/speeds" && cp "$work/speeds" "$fast/stage2/road/brightness.tsv"; }
speeds() { od -An -v -tu1 -j 88844 -N $((3 * segments)) "$fast/build/piece/SIMDATA/MISC/MYROAD2.TRI" | tr -s ' ' '\n' | grep . | awk 'NR % 3 == 1' | sort -n | tr '\n' ' '; }
table 90
printf 'first\tat\tlast\tdx\tdz\n10\t25\t40\t12\t0\n' > "$fast/stage2/reshape.tsv"
"$studio" track build "$fast" >"$work/log" 2>&1 || fail "build with a closed curve: $(cat "$work/log")"
grep -q 'stage2/reshape.tsv.*computer drivers.*lowered' "$work/log" || fail "nothing says the speed was lowered: $(cat "$work/log")"
case "$(speeds)" in "90 "*) fail "no speed was lowered: $(speeds)" ;; esac
table 88
"$studio" track build "$fast" >"$work/log" 2>&1 || fail "build with a speed set by hand: $(cat "$work/log")"
grep -q 'stage2/reshape.tsv.*set by hand' "$work/log" || fail "nothing says the hand-set speed stays: $(cat "$work/log")"
case "$(speeds)" in "88 "*) ;; *) fail "a speed set by hand changed: $(speeds)" ;; esac

# 2d. cut and inserted segments (reshape.tsv): the built road is shorter or longer, and the light file's and places file's nodes follow it
cp "$k/stage1/light.txt" "$work/light.was"
printf '# tnfs track light 2\ntrack CL1\ntunnel 40 80\ntime A\n  lamp 20 150\n  lamp 90 150\n' > "$k/stage1/light.txt"
nodes_of() { od -An -tu2 -j 6 -N 2 "$1" | tr -d ' '; }
had=$(nodes_of "$data/SIMDATA/MISC/CL1.TRI")
printf 'first\tat\tlast\tdx\tdz\ncut\t16\t8\n' > "$k/stage1/reshape.tsv"
"$studio" track build "$k" >"$work/log" 2>&1 || fail "build with a cut: $(cat "$work/log")"
[ "$(nodes_of "$b/SIMDATA/MISC/MYROAD1.TRI")" = $((had - 2)) ] || fail "the cut left $(nodes_of "$b/SIMDATA/MISC/MYROAD1.TRI") segments of $had"
grep -q '^tunnel 32 72$' "$b/track_light/MYROAD1.txt" && grep -q '^  lamp 82 150$' "$b/track_light/MYROAD1.txt" && ! grep -q '^  lamp 20 ' "$b/track_light/MYROAD1.txt" \
    || fail "the light file's nodes did not follow the cut: $(cat "$b/track_light/MYROAD1.txt")"
printf 'first\tat\tlast\tdx\tdz\ninsert\t16\t8\n' > "$k/stage1/reshape.tsv"
"$studio" track build "$k" >"$work/log" 2>&1 || fail "build with an insert: $(cat "$work/log")"
[ "$(nodes_of "$b/SIMDATA/MISC/MYROAD1.TRI")" = $((had + 2)) ] || fail "the insert left $(nodes_of "$b/SIMDATA/MISC/MYROAD1.TRI") segments"
grep -q '^tunnel 48 88$' "$b/track_light/MYROAD1.txt" || fail "the tunnel did not follow the insert: $(cat "$b/track_light/MYROAD1.txt")"
printf 'first\tat\tlast\tdx\tdz\ncut\t18\t8\n' > "$k/stage1/reshape.tsv"
"$studio" track build "$k" >"$work/log" 2>&1 && fail "a cut of part of a segment was built"
grep -q 'stage1/reshape.tsv.*whole segments' "$work/log" || fail "no reason for the refused cut: $(cat "$work/log")"
rm -f "$k/stage1/reshape.tsv"; cp "$work/light.was" "$k/stage1/light.txt"
"$studio" track build "$k" >"$work/log" 2>&1 || fail "build after the splices: $(cat "$work/log")"
cmp -s "$data/SIMDATA/MISC/CL1.TRI" "$b/SIMDATA/MISC/MYROAD1.TRI" || fail "without the list the road is not the base's"

# 3. edits
bank="$k/stage1/art/day-english"
picture=$(cd "$bank" && find . -name '*.png' | LC_ALL=C sort | head -1)
if [ -z "$picture" ]; then
    fail "no picture in the day art"
else
    png "$bank/$picture" 250 10
    "$studio" track build "$k" >"$work/log" 2>&1 || fail "build with an edited picture: $(cat "$work/log")"
    cmp -s "$work/art.fam" "$b/SIMDATA/ETRACKFM/MYROAD1_001.FAM" && fail "the edited picture did not reach the bank"
    cmp -s "$work/art.fam" "$b/SIMDATA/GTRACKFM/MYROAD1_001.FAM" || fail "another bank changed"
    cmp -s "$work/art.fam" "$b/SIMDATA/ETRACKFM/MYROAD2_001.FAM" || fail "the other stage changed"
    cmp -s "$data/SIMDATA/MISC/CL1.TRI" "$b/SIMDATA/MISC/MYROAD1.TRI" || fail "a picture changed the TRI"
    "$studio" export "$work/art.fam" "$work/was" >/dev/null 2>&1
    "$studio" export "$b/SIMDATA/ETRACKFM/MYROAD1_001.FAM" "$work/now" >/dev/null 2>&1
    changed=$(cd "$work/was" && find . -type f | while read -r f; do cmp -s "$f" "$work/now/$f" || echo "$f"; done)
    [ "$changed" = "$picture" ] || fail "changed in the bank: $changed, expected $picture alone"
fi

tsv="$k/stage2/road/scenery.tsv"
# the made track has no slot for a placement: give it one
t=$(printf '\t')
sed "s/scenery_slots${t}u32${t}0\$/scenery_slots${t}u32${t}1/" "$k/stage2/road/track.tsv" > "$work/track.tsv" && cp "$work/track.tsv" "$k/stage2/road/track.tsv"
printf '%s\t1\t0\t0\t00000000\t500\t0\t0\n' "$(grep -c '^[0-9]' "$tsv")" >> "$tsv"   # row, node, descriptor, orientation, flags, x, y, z
"$studio" track build "$k" >"$work/log" 2>&1 || fail "build with a new scenery row: $(cat "$work/log")"
cmp -s "$data/SIMDATA/MISC/CL2.TRI" "$b/SIMDATA/MISC/MYROAD2.TRI" && fail "the scenery row did not reach the TRI"
"$studio" export "$b/SIMDATA/MISC/MYROAD2.TRI" "$work/tri" >/dev/null 2>&1
cmp -s "$tsv" "$work/tri/scenery.tsv" || fail "the built TRI's scenery is not the edited table"

# the help of each command
"$studio" track kit --help 2>&1 | grep -q -- "--from AL|CL|CY" || fail "track kit --help does not say --from"
"$studio" track build --help 2>&1 | grep -q "track build KIT_DIR" || fail "track build --help"
"$studio" track --help 2>&1 | grep -q "track kit" || fail "track --help does not name track kit"

# 4. refused
refused() { out=$1; shift; "$@" >/dev/null 2>&1 && fail "accepted: $*"; [ -e "$out" ] && fail "something was written: $out"; }
refused "$work/r1" kit --from TR1 --id my-road --stem MYROAD --out "$work/r1"
refused "$work/r2" kit --from AL --id my-road --stem MYROAD --out "$work/r2"   # not in this data
refused "$work/r3" kit --from CL --id my-road --stem CLONE --out "$work/r3"
refused "$work/r4" kit --from CL --id 'My Road' --stem MYROAD --out "$work/r4"
kit --from CL --id my-road --stem MYROAD --out "$k" >/dev/null 2>&1 && fail "a kit over a folder that has files"
mkdir "$work/empty"
"$studio" track build "$work/empty" >/dev/null 2>&1 && fail "build of a folder that is no kit"
[ -e "$work/empty/build" ] && fail "a refused build wrote"

[ "$failures" -eq 0 ] && echo "track_kit: ok"
exit "$failures"
