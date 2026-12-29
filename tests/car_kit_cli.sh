#!/bin/sh
# dep85 step 2: a car kit of flat sources (tnfs-studio car kit) and its build (tnfs-studio car build), the paths of core/formats/car_kit_paths.h.
# 1. car new of the Viper, then `car kit PIECE KIT`: the kit has README.txt, the near and far model (Blender OBJ and bank files), specs/
#    and the masks flat (no stem level).
# 2. `car build KIT`: build/piece/ holds the car's CFM byte for byte, its PBS and PDN with the same records (unpacked to the same TSVs),
#    the masks under the stem again; validate finds nothing; build/<id>.zip is made. The kit's sources are byte for byte as before, and a
#    second build gives the same bytes.
# 4. `car check KIT`: the kit has no finding; with no near OBJ it says the model does not build and fails; a mask with no texture and masks that paint nothing are warnings.
# 3. Refused, nothing written: `car kit` into a folder that has files; `car build` of a folder that is not a kit.
# usage: car_kit_cli.sh STUDIO ORIGINAL_DIR PORT_DATA_DIR
set -u
studio=$1
orig=$2
port=$3
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
failures=0
fail() { echo "FAIL: $*" >&2; failures=$((failures + 1)); }
[ -f "$orig/SIMDATA/CARFAMS/DVIPER.CFM" ] || { echo "skip: no DVIPER.CFM"; exit 77; }

# the kit's sources, each file's hash, build/ left out
sources() { (cd "$1" && find . -type f ! -path './build/*' | LC_ALL=C sort | xargs $sum) }   # each file's hash; the MSYS2 shell has sha256sum, not shasum
if command -v sha256sum >/dev/null 2>&1; then sum=sha256sum; else sum='shasum -a 256'; fi

p="$work/piece"
"$studio" car new --template viper --id kit-car --stem KITCAR --out "$p" --data "$orig" --port-data "$port" >"$work/log" 2>&1 ||
    fail "car new: $(cat "$work/log")"
mkdir -p "$p/car_masks/KITCAR" "$p/dash_masks/KITCAR" && cp "$p/card.png" "$p/car_masks/KITCAR/note.png" && cp "$p/card.png" "$p/dash_masks/KITCAR/dash_mask.png"   # a file under the stem, to see it come back there

python3 - "$p" <<'P'   # piece 2: its own engine loops, to see them go into the kit and back into the build
import struct, sys, wave
for name, hz in (("engine.wav", 250), ("engine_off.wav", 125), ("shift.wav", 500)):
    w = wave.open(sys.argv[1] + "/" + name, "wb")
    w.setnchannels(1), w.setsampwidth(2), w.setframerate(22050)
    w.writeframes(b"".join(struct.pack("<h", 8000 if i * hz * 2 // 22050 % 2 else -8000) for i in range(4410)))
    w.close()
P

# a body mask of the piece's, to see it painted in the PSD and come back as it was
python3 - "$p/car_masks/KITCAR/frnt_mask.png" <<'P'
import struct, sys, zlib
def chunk(k, d): return struct.pack(">I", len(d)) + k + d + struct.pack(">I", zlib.crc32(k + d))
w = h = 16
open(sys.argv[1], "wb").write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)) +
                              chunk(b"IDAT", zlib.compress((b"\0" + b"\0\xff\0" * w) * h)) + chunk(b"IEND", b""))
P

# what Studio makes is read-only, with a note that says where to edit instead
locked() {
    [ -f "$1/art-generated/README.txt" ] || fail "$2: art-generated has no README.txt"
    w=$(find "$1/art-generated" -type f -perm -u+w ! -name README.txt | head -3)
    [ -z "$w" ] || fail "$2: generated files are not read-only: $w"
}

# 1. the kit
k="$work/kit"
"$studio" car kit "$p" "$k" >"$work/log" 2>&1 || fail "car kit: $(cat "$work/log")"
for f in README.txt mod.ini card.png art-source/mesh/near.obj art-source/mesh/near.mtl art-generated/model/near/mesh/mesh.header.tsv art-generated/model/near/bank/entries.tsv art-generated/model/near/bank/bank.tsv \
         art-source/mesh/far.obj art-generated/model/far/mesh/mesh.polygons.tsv art-generated/model/far/bank/bank.tsv specs/specs.tsv specs/pdn.tsv art-generated/car_masks/note.png art-generated/dash_masks/dash_mask.png; do
    [ -f "$k/$f" ] || fail "the kit has no $f"
done
for f in engine.wav engine_off.wav shift.wav; do cmp -s "$p/$f" "$k/$f" || fail "the kit has not the piece's $f"; done
[ ! -e "$k/art-generated/car_masks/KITCAR" ] || fail "the kit's masks keep the stem level"
[ ! -e "$k/car_masks" ] && [ ! -e "$k/dash_masks" ] || fail "the kit has masks at its top: they are generated, under art-generated/"
[ ! -e "$k/model" ] || fail "the kit has a model/ folder: the textures are art-source/textures/, the banks art-generated/model/"
for level in near far; do
    for png in "$k/art-generated/model/$level/bank/"*.png; do
        name=$(basename "$png" .png)
        [ -f "$k/art-source/textures/$level/$name.psd" ] || fail "no art-source/textures/$level/$name.psd"
    done
done
grep -q '^mtllib near.mtl$' "$k/art-source/mesh/near.obj" && grep -q '^mtllib far.mtl$' "$k/art-source/mesh/far.obj" || fail "an OBJ does not name its own MTL"
grep -q 'map_Kd \.\./\.\./art-generated/model/near/bank/' "$k/art-source/mesh/near.mtl" || fail "near.mtl's textures are not at ../../art-generated/model/near/bank/"
grep -q 'map_Kd \.\./\.\./art-generated/mesh-preview/far\.[a-z]*\.png' "$k/art-source/mesh/far.mtl" && [ -f "$k/art-generated/mesh-preview/far.frnt.png" ] ||
    fail "far.mtl's see-through copies are not in art-generated/mesh-preview/, named far.<label>.png"
[ -z "$(find "$k/art-source/mesh" -name '*.png')" ] || fail "art-source/mesh holds generated PNGs"
[ ! -e "$k/art-source/mesh/mesh.blender.obj" ] || fail "the OBJ keeps its old name"
[ ! -e "$k/build" ] || fail "car kit made build/"
grep -q "disposable" "$k/README.txt" || fail "README.txt does not say build/ is disposable"
grep -q "art-source/textures" "$k/README.txt" && grep -q "not tested" "$k/README.txt" || fail "README.txt does not say where the textures are and that the MTL path is untested"

# 2. the build
before=$(sources "$k")
locked "$k" "car kit"
"$studio" car build "$k" >"$work/log" 2>&1 || fail "car build: $(cat "$work/log")"
locked "$k" "car build"
b="$k/build/piece"
cmp -s "$p/SIMDATA/CARFAMS/KITCAR.CFM" "$b/SIMDATA/CARFAMS/KITCAR.CFM" || fail "the built CFM is not the piece's"
for f in SIMDATA/CARSPECS/KITCAR.PBS SIMDATA/CARFAMS/KITCAR.PDN; do
    "$studio" unpack "$p/$f" "$work/was-$(basename "$f")" >/dev/null 2>&1 && "$studio" unpack "$b/$f" "$work/now-$(basename "$f")" >/dev/null 2>&1 ||
        fail "unpack of $f"
    diff -r "$work/was-$(basename "$f")" "$work/now-$(basename "$f")" >/dev/null || fail "$f's record is not the piece's"
done
cmp -s "$p/car_masks/KITCAR/frnt_mask.png" "$b/car_masks/KITCAR/frnt_mask.png" || fail "an untouched mask is not the piece's byte for byte"
[ -f "$b/car_masks/KITCAR/note.png" ] && [ -f "$b/dash_masks/KITCAR/dash_mask.png" ] || fail "the build has no car_masks/KITCAR/note.png and dash_masks/KITCAR/dash_mask.png"
[ "$(sources "$k")" = "$before" ] || fail "building an unedited kit changed a file of it"
for f in engine.wav engine_off.wav shift.wav; do cmp -s "$p/$f" "$b/$f" || fail "the build has not the kit's $f"; done
[ ! -e "$b/art-generated" ] && [ ! -e "$b/art-source" ] || fail "the build carries the kit's art folders"
cmp -s "$p/card.png" "$b/card.png" && cmp -s "$p/mod.ini" "$b/mod.ini" || fail "the card is not copied as it is"
ls "$k"/build/*.zip >/dev/null 2>&1 || fail "no zip in build/"
"$studio" validate "$b" >"$work/log" 2>&1 && grep -q "no findings" "$work/log" || fail "validate of the build: $(cat "$work/log")"
[ "$(sources "$k")" = "$before" ] || fail "car build changed the kit's sources"
cp "$b/SIMDATA/CARFAMS/KITCAR.CFM" "$work/first.CFM"
"$studio" car build "$k" >"$work/log" 2>&1 || fail "car build again: $(cat "$work/log")"
cmp -s "$work/first.CFM" "$b/SIMDATA/CARFAMS/KITCAR.CFM" || fail "a second build gives other bytes"

# 2a. a repainted texture: Blender's see-through copy follows the build
cp -R "$k" "$work/repainted"
python3 -B "$(dirname "$0")/psd_paint.py" "$(ls "$work/repainted/art-source/textures/far/"*_frnt.psd)" 250 10 10
"$studio" car build "$work/repainted" >"$work/log" 2>&1 || fail "car build of a repainted kit: $(cat "$work/log")"
locked "$work/repainted" "car build of a repainted kit"
! cmp -s "$k/art-generated/mesh-preview/far.frnt.png" "$work/repainted/art-generated/mesh-preview/far.frnt.png" || fail "far.frnt.png, Blender's copy, is not repainted"

# 2b. the piece's skins (skins/<name>/<texture>.png) go into the kit as PSDs (BYTES-683) and come back out of the build
tex=$(cd "$k/art-generated/model/near/bank" && ls *frnt.png)
bank=$tex
stem=${bank%.png}
tex=${tex#*_}   # the bank's NNNN_ order is not part of a texture's name
pixels() { python3 -B "$(dirname "$0")/../tools/png_diff.py" "$1" "$2" "$work/diff.png" >/dev/null 2>&1; }
mkdir -p "$p/skins/red" && cp "$k/art-generated/model/near/bank/$bank" "$p/skins/red/$tex"
"$studio" car kit "$p" "$work/skinned" >"$work/log" 2>&1 || fail "car kit of a skinned piece: $(cat "$work/log")"
[ -f "$work/skinned/art-source/skins/red/near/$stem.psd" ] || fail "the kit has no PSD of the piece's skin"
[ ! -e "$work/skinned/skins" ] || fail "the kit keeps a PNG skin at its top"
"$studio" car build "$work/skinned" >"$work/log" 2>&1 || fail "car build of a skinned kit: $(cat "$work/log")"
pixels "$p/skins/red/$tex" "$work/skinned/build/piece/skins/red/$tex" || fail "the build has not the piece's skin"
[ -f "$work/skinned/build/piece/skins/red/frnt_mask.png" ] || fail "a skin with no mask of its own lost the car's"
locked "$work/skinned" "car build of a skinned kit"
rm -r "${p:?}/skins"

# 2c. car skin KIT NAME: a new skin with a copy of every texture PSD of the two banks, to paint over; the build makes its PNGs with the full set of masks
"$studio" car skin "$work/skinned" night >"$work/log" 2>&1 || fail "car skin: $(cat "$work/log")"
for l in near far; do
    [ "$(cd "$work/skinned/art-source/textures/$l" && ls)" = "$(cd "$work/skinned/art-source/skins/night/$l" && ls)" ] || fail "the new skin has not every $l texture"
done
cmp -s "$work/skinned/art-source/textures/near/$stem.psd" "$work/skinned/art-source/skins/night/near/$stem.psd" || fail "a skin's PSD is not the car's"
"$studio" car build "$work/skinned" >"$work/log" 2>&1 || fail "car build with a new skin: $(cat "$work/log")"
night="$work/skinned/build/piece/skins/night"
pixels "$k/art-generated/model/near/bank/$bank" "$night/$tex" || fail "a new skin's texture is not the car's"
ls "$night" | grep -q '_lo\.png$' || fail "the far bank's textures are not named _lo"
[ -f "$night/frnt_mask.png" ] || fail "the new skin has not the car's mask"   # made from the skin's PSD, so at the texture's size
python3 -B "$(dirname "$0")/psd_paint.py" "$work/skinned/art-source/skins/night/near/$stem.psd" 250 10 10
"$studio" car build "$work/skinned" >"$work/log" 2>&1 || fail "car build of a painted skin: $(cat "$work/log")"
! pixels "$k/art-generated/model/near/bank/$bank" "$night/$tex" || fail "a painted skin is not in the build"
pixels "$k/art-generated/model/near/bank/$bank" "$work/skinned/art-generated/model/near/bank/$bank" || fail "painting a skin repainted the car"
rm "$work/skinned/art-source/skins/night/near/$stem.psd"   # a texture whose PSD is not in the skin stays the car's, its mask too
"$studio" car build "$work/skinned" >"$work/log" 2>&1 || fail "car build of a skin without a PSD: $(cat "$work/log")"
[ ! -e "$night/$tex" ] || fail "a skin keeps a texture it has no PSD of"
cmp -s "$work/skinned/art-generated/car_masks/frnt_mask.png" "$night/frnt_mask.png" || fail "the car's mask is not in the skin without that PSD"

# 2d. a kit with a PNG skin at its top (before BYTES-683): the build brings it over, the PNGs kept aside
mkdir -p "$work/skinned/skins/old" && cp "$k/art-generated/model/near/bank/$bank" "$work/skinned/skins/old/$tex"
"$studio" car build "$work/skinned" >"$work/log" 2>&1 || fail "car build of a kit with a PNG skin: $(cat "$work/log")"
[ -f "$work/skinned/art-source/skins/old/near/$stem.psd" ] || fail "the PNG skin was not brought over to a PSD"
[ ! -e "$work/skinned/skins" ] && [ -f "$work/skinned/skins.before-psd/old/$tex" ] || fail "the PNG skin was not kept aside"
pixels "$k/art-generated/model/near/bank/$bank" "$work/skinned/build/piece/skins/old/$tex" || fail "the brought-over skin is not in the build"
for bad in night 'Bad Name' ../up; do
    "$studio" car skin "$work/skinned" "$bad" >"$work/log" 2>&1 && fail "car skin took '$bad'"
done

# 3. refusals
"$studio" car kit "$p" "$k" >"$work/log" 2>&1 && fail "car kit into a folder with files went on"
[ "$(sources "$k")" = "$before" ] || fail "a refused car kit wrote into the kit"
"$studio" car build "$p" >"$work/log" 2>&1 && fail "car build of a piece (not a kit) went on"
[ ! -e "$p/build" ] || fail "a refused car build made build/ in the piece"

# an old-layout kit (the OBJ and tables in model/near/mesh) is refused in words, and nothing is built or moved
old="$work/oldkit"
mkdir -p "$old/model/near/mesh" "$old/model/near/bank" && cp "$k/mod.ini" "$old/" && cp "$k/art-generated/model/near/bank/bank.tsv" "$old/model/near/bank/" &&
    cp "$k/art-source/mesh/near.obj" "$old/model/near/mesh/mesh.blender.obj"
"$studio" car build "$old" >"$work/log" 2>&1 && fail "car build of an old-layout kit went on"
grep -q "old layout" "$work/log" && grep -q "art-source/mesh" "$work/log" && grep -q "car kit" "$work/log" || fail "the old-layout refusal does not say so: $(cat "$work/log")"
[ ! -e "$old/build" ] || fail "a refused car build made build/ in an old-layout kit"
# 4. car check
"$studio" car check "$k" >"$work/log" 2>&1 || fail "car check of the kit: $(cat "$work/log")"
grep -q "^0 errors, 0 warnings" "$work/log" || fail "car check of the kit found something: $(cat "$work/log")"
cp -R "$k" "$work/nomesh" && rm "$work/nomesh/art-source/mesh/near.obj"
"$studio" car check "$work/nomesh" >"$work/log" 2>&1 && fail "car check of a kit with no near OBJ went on"
grep -q "^error: the model does not build" "$work/log" || fail "car check does not say the model does not build: $(cat "$work/log")"
cp -R "$k" "$work/masks"
chmod -R u+w "$work/masks/art-generated"   # the masks are broken by hand below: a person lifts the read-only first
m=$(ls "$work/masks/art-generated/car_masks" | head -1)
cp "$work/masks/art-generated/car_masks/$m" "$work/masks/art-generated/car_masks/zzzz_mask.png"
"$studio" car check "$work/masks" >"$work/log" 2>&1 || fail "car check of a kit with a mask of no texture is a warning, not an error: $(cat "$work/log")"
grep -q "^warning: zzzz_mask.png has no texture zzzz" "$work/log" || fail "car check does not say the mask has no texture: $(cat "$work/log")"
python3 -I - "$work/masks/art-generated/car_masks" <<'PY'
import os, struct, sys, zlib
def chunk(t, d): return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d) & 0xffffffff)
png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", 4, 4, 8, 0, 0, 0, 0)) + chunk(b"IDAT", zlib.compress((b"\x00" + b"\xff" * 4) * 4)) + chunk(b"IEND", b"")
for n in os.listdir(sys.argv[1]):
    open(os.path.join(sys.argv[1], n), "wb").write(png)
PY
"$studio" car check "$work/masks" >"$work/log" 2>&1 || fail "car check of a kit whose masks paint nothing is a warning: $(cat "$work/log")"
grep -q "^warning: no mask has a texel that takes the car's paint" "$work/log" || fail "car check does not say no mask paints: $(cat "$work/log")"

# 5. a PSD painted is the car's texture from the next build; one of another size is refused by name; the layout before this one is refused too
kp="$work/painted"
cp -R "$k" "$kp"
python3 - "$kp" <<'P'   # the layer "texture" of the near frnt painted red, in a PSD as a paint program saves one: one raw layer
import glob, struct, sys
png = glob.glob(sys.argv[1] + "/art-generated/model/near/bank/*_frnt.png")[0]
w, h = struct.unpack(">II", open(png, "rb").read()[16:24])
def psd(w, h, name, rgb):
    n = w * h
    extra = struct.pack(">II", 0, 0) + (bytes([len(name)]) + name).ljust((len(name) + 4) // 4 * 4, b"\0")
    record = struct.pack(">iiiiH", 0, 0, h, w, 3) + b"".join(struct.pack(">hI", i, 2 + n) for i in range(3))
    record += b"8BIMnorm" + bytes([255, 0, 0, 0]) + struct.pack(">I", len(extra)) + extra
    planes = b"".join(struct.pack(">H", 0) + bytes([c]) * n for c in rgb)
    info = struct.pack(">h", 1) + record + planes
    info += b"\0" * (len(info) % 2)
    layers = struct.pack(">I", len(info)) + info + struct.pack(">I", 0)
    return (b"8BPS" + struct.pack(">H6xHIIHH", 1, 3, h, w, 8, 3) + struct.pack(">II", 0, 0) + struct.pack(">I", len(layers)) + layers +
            struct.pack(">H", 0) + b"".join(bytes([c]) * n for c in rgb))
name = png.rsplit("/", 1)[1][:-4]
open(sys.argv[1] + "/art-source/textures/near/" + name + ".psd", "wb").write(psd(w, h, b"texture", (255, 0, 0)))
open(sys.argv[1] + "/small.psd", "wb").write(psd(w // 2 or 1, h, b"texture", (0, 0, 0)))
P
"$studio" car build "$kp" >"$work/log" 2>&1 || fail "car build of the painted kit: $(cat "$work/log")"
cmp -s "$p/SIMDATA/CARFAMS/KITCAR.CFM" "$kp/build/piece/SIMDATA/CARFAMS/KITCAR.CFM" && fail "painting a PSD changed nothing in the car"
[ ! -e "$kp/build/piece/car_masks/KITCAR/frnt_mask.png" ] || fail "a PSD with no mask layer paint left the old mask"
psd=$(ls "$kp/art-source/textures/near/"*_frnt.psd)
cp "$kp/small.psd" "$psd"
"$studio" car build "$kp" >"$work/log" 2>&1 && fail "a PSD of another size was built"
grep -q "_frnt.psd" "$work/log" || fail "the refusal does not name the PSD: $(cat "$work/log")"
mkdir -p "$kp/model/near/bank"
"$studio" car build "$kp" >"$work/log" 2>&1 && fail "a kit of the old layout was built"
grep -q "car migrate" "$work/log" || fail "the refusal does not name car migrate: $(cat "$work/log")"

[ "$failures" -eq 0 ] && echo "car_kit_cli: ok"
exit "$failures"
