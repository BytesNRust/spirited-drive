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

png() {   # FILE R G: a 32x32 gradient when R is "-", else FILE painted one colour at its own size
    python3 - "$@" <<'PY'
import sys, zlib, struct
flat = sys.argv[2] != "-"
w, h = struct.unpack(">II", open(sys.argv[1], "rb").read()[16:24]) if flat else (32, 32)
def pixel(x, y): return (int(sys.argv[2]), int(sys.argv[3]), 90) if flat else (x * 8 % 256, y * 8 % 256, 90)
raw = b"".join(b"\x00" + b"".join(bytes(pixel(x, y)) for x in range(w)) for y in range(h))
def chunk(t, d):
    return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d) & 0xffffffff)
open(sys.argv[1], "wb").write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(raw)) + chunk(b"IEND", b""))
PY
}

png "$work/p.png" - - || { echo "skip: no python3"; exit 77; }
{ i=0; while [ $i -lt 10 ]; do echo "terrain $i letters=A p.png"; i=$((i + 1)); done; echo "terrain 10 letters=C p.png"; echo "horizon p.png"; } > "$work/art.txt"
"$studio" fam build "$work/art.txt" --out "$work/art.fam" >"$work/log" 2>&1 || { fail "fam build: $(cat "$work/log")"; exit 1; }
printf 'section 10\nsection 20 turn=90 grade=2\nsection 10\n' > "$work/t.trk"
"$studio" track new "$work/t.trk" --generic "$work/art.fam" --piece --id gen-test --stem GENTEST --out "$work/gen" >"$work/log" 2>&1 || { fail "track new: $(cat "$work/log")"; exit 1; }

data="$work/cd"
port="$work/port"
mkdir -p "$data/SIMDATA/MISC" "$data/SIMDATA/ETRACKFM" "$data/SIMDATA/GTRACKFM" "$data/SIMDATA/NTRACKFM" "$port/track_light" "$port/track_masks/CL1"
for n in 1 2; do
    cp "$work/gen/SIMDATA/MISC/GENTEST1.TRI" "$data/SIMDATA/MISC/CL$n.TRI"
    cp "$work/gen/SIMDATA/MISC/GENTEST1INFO" "$data/SIMDATA/MISC/CL${n}INFO"
    cp "$work/art.fam" "$data/SIMDATA/ETRACKFM/CL${n}_001.FAM"
    cp "$work/art.fam" "$data/SIMDATA/GTRACKFM/CL${n}_001.FAM"
    cp "$work/art.fam" "$data/SIMDATA/NTRACKFM/CL${n}_T01.FAM"
done
printf '# tnfs track light 2\ntrack CL1\ntunnel 2 3\n' > "$port/track_light/CL1.txt"
cp "$work/p.png" "$port/track_masks/CL1/scenery_00.png"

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
for line in "id=my-road" "name=My Road" "type=track" "stem=MYROAD" "segments=2" "times=dawn,day,dusk" "traits_from=coastal"; do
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
cmp -s "$port/track_light/CL1.txt" "$b/track_light/MYROAD1.txt" || fail "no light file under the new name"
cmp -s "$work/p.png" "$b/track_masks/MYROAD1/scenery_00.png" || fail "no mask under the new name"
[ -z "$(find "$b" -name 'CL*')" ] || fail "a file keeps the CD's name: $(find "$b" -name 'CL*')"
[ -f "$k/build/my-road.zip" ] || fail "no build/my-road.zip"
cp "$k/build/my-road.zip" "$work/first.zip"
"$studio" track build "$k" >"$work/log" 2>&1 || fail "second build: $(cat "$work/log")"
cmp -s "$work/first.zip" "$k/build/my-road.zip" || fail "a second build gives another zip"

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
