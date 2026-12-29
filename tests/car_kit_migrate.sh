#!/bin/sh
# BYTES-350: `tnfs-studio car migrate` brings a kit of the layout with the banks at its top (model/) to PSDs in art-source/textures. No CD needed:
# the old kit is the empty car put back into that layout, with what a person's kit can hold that a plain one does not.
# usage: car_kit_migrate.sh STUDIO EMPTY_CAR_DIR ORIGINAL_DIR   (without the CD's files the dash PSD is not tried)
set -u
studio=$1
empty=$2
orig=${3:-}
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
failures=0
fail() { echo "FAIL: $*" >&2; failures=$((failures + 1)); }
if command -v sha256sum >/dev/null 2>&1; then sum=sha256sum; else sum='shasum -a 256'; fi
all() { (cd "$1" && find . -type f ! -path './build/*' | LC_ALL=C sort | xargs $sum) }

k="$work/kit"
cp -R "$empty" "$k"
for level in near far; do mkdir -p "$k/model/$level" && mv "$k/art-generated/model/$level/bank" "$k/model/$level/bank"; done
rm -r "$k/art-source/textures"
mkdir -p "$k/art-source/masks"
for level in near far; do
    sed -e 's#\.\./\.\./art-generated/model/#../../model/#' -e "s#\.\./\.\./art-generated/mesh-preview/##" "$k/art-source/mesh/$level.mtl" >"$work/mtl" &&
        cp "$work/mtl" "$k/art-source/mesh/$level.mtl"
done
cp "$k/art-generated/mesh-preview/"*.png "$k/art-source/mesh/" 2>/dev/null
rm -rf "${k:?}/art-generated/mesh-preview"

# a person's edits: a texture saved as RGB with a colour the palette has not; a PSD of a mask that no build has; a skin
python3 - "$k" <<'P'
import glob, struct, sys, zlib
kit = sys.argv[1]
def chunk(k, d): return struct.pack(">I", len(d)) + k + d + struct.pack(">I", zlib.crc32(k + d))
def rgb_png(path, w, h, colour):
    open(path, "wb").write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)) +
                           chunk(b"IDAT", zlib.compress((b"\0" + bytes(colour) * w) * h)) + chunk(b"IEND", b""))
frnt = glob.glob(kit + "/model/near/bank/*_frnt.png")[0]
w, h = struct.unpack(">II", open(frnt, "rb").read()[16:24])
rgb_png(frnt, w, h, (13, 201, 77))
def psd(path, w, h, name):
    n = w * h
    extra = struct.pack(">II", 0, 0) + (bytes([len(name)]) + name).ljust((len(name) + 4) // 4 * 4, b"\0")
    record = struct.pack(">iiiiH", 0, 0, h, w, 3) + b"".join(struct.pack(">hI", i, 2 + n) for i in range(3))
    record += b"8BIMnorm" + bytes([255, 0, 0, 0]) + struct.pack(">I", len(extra)) + extra
    info = struct.pack(">h", 1) + record + b"".join(struct.pack(">H", 0) + bytes([0]) * n for _ in range(3))
    info += b"\0" * (len(info) % 2)
    layers = struct.pack(">I", len(info)) + info + struct.pack(">I", 0)
    open(path, "wb").write(b"8BPS" + struct.pack(">H6xHIIHH", 1, 3, h, w, 8, 3) + struct.pack(">II", 0, 0) + struct.pack(">I", len(layers)) + layers +
                           struct.pack(">H", 0) + bytes([0]) * (3 * n))
psd(kit + "/art-source/masks/frnt_lo.psd", 8, 8, b"mask")
import os
os.makedirs(kit + "/art-generated/dash_masks", exist_ok=True)
rgb_png(kit + "/art-generated/dash_masks/dash_mask.png", 640, 480, (0, 255, 0))   # a dash mask with no dash.psd
open(kit + "/art-generated/.generated.tsv", "w").write("dash_mask.png\t" + "0" * 64 + "\n")   # an older Studio's list of what it made
P
rm "$k/art-generated/car_masks/frnt_lo_mask.png"   # that PSD was never made into a mask
mkdir -p "$k/skins/red" && cp "$k/model/near/bank/"*_topv.png "$k/skins/red/topv.png"

cp -R "$k" "$work/kit_cd"
# and a wide dash mask with no PSD (in the copy only: a car build wants the wide picture with it)
mkdir -p "$work/kit_cd/art-generated/dash_wide"
python3 - "$work/kit_cd/art-generated/dash_wide/supra_mask.png" <<'P'
import struct, sys, zlib
def chunk(k, d): return struct.pack(">I", len(d)) + k + d + struct.pack(">I", zlib.crc32(k + d))
open(sys.argv[1], "wb").write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", 1344, 576, 8, 2, 0, 0, 0)) +
                              chunk(b"IDAT", zlib.compress((b"\0" + bytes((0, 255, 0)) * 1344) * 576)) + chunk(b"IEND", b""))
P
before=$(all "$k")
"$studio" car build "$k" >"$work/log" 2>&1 && fail "the old layout was built"
"$studio" car migrate "$k" --check >"$work/log" 2>&1 || fail "car migrate --check: $(cat "$work/log")"
[ "$(all "$k")" = "$before" ] || fail "--check changed the kit"
[ ! -e "$k.migrating" ] && [ ! -e "$k.before-textures" ] || fail "--check left a folder"

"$studio" car migrate "$k" >"$work/log" 2>&1 || fail "car migrate: $(cat "$work/log")"
cp "$work/log" "$work/nocd"
[ -f "$k/art-generated/dash_masks/dash_mask.png" ] && [ ! -e "$k/art-source/masks/dash.psd" ] || fail "without the CD the dash mask PNG must stay as it is"
grep -q "frnt_lo.psd" "$work/log" || fail "the PSD with no mask file is not reported: $(cat "$work/log")"
[ -d "$k.before-textures" ] && [ "$(all "$k.before-textures")" = "$before" ] || fail "the kit as it was is not beside it"
[ ! -e "$k.migrating" ] && [ ! -e "$k/model" ] && [ ! -e "$k/art-source/masks/frnt_lo.psd" ] || fail "the old places are still there"
[ -f "$k/art-source/textures/far/0001_frnt.unused-mask.psd" ] || fail "the unused mask's PSD is not kept"
[ ! -e "$k/art-generated/car_masks/frnt_lo_mask.png" ] || fail "migrating made a mask the kit had not"
cmp -s "$k.before-textures/skins/red/topv.png" "$k/skins.before-psd/red/topv.png" || fail "the skin is not as it was"
ls "$k/art-source/skins/red/near/"*_topv.psd >/dev/null 2>&1 || fail "the skin was not brought over to a PSD"
grep -q 'map_Kd \.\./\.\./art-generated/model/near/bank/' "$k/art-source/mesh/near.mtl" || fail "near.mtl still names model/"
[ -z "$(find "$k/art-source/mesh" -name '*.png')" ] || fail "art-source/mesh still holds preview PNGs"
"$studio" car build "$k" >"$work/log" 2>&1 || fail "car build of the migrated kit: $(cat "$work/log")"
grep -q "moved to the nearest" "$work/log" && fail "the migrated kit moves pixels: $(cat "$work/log")"
"$studio" car migrate "$k" >"$work/log" 2>&1 && fail "a migrated kit was migrated again"

"$studio" car migrate "$k" --undo >"$work/log" 2>&1 || fail "car migrate --undo: $(cat "$work/log")"
[ "$(all "$k")" = "$before" ] || fail "--undo did not give the kit back as it was"
[ -d "$k.after-textures/art-source/textures" ] || fail "--undo did not keep the migrated kit"

# the dash masks: without the CD the PNG stays and is said; with it, the PNG goes into a dash.psd. The old list of generated files goes
grep -q "dash_mask.png has no dash.psd" "$work/nocd" || fail "no words about the dash mask with no PSD: $(cat "$work/nocd")"
"$studio" car migrate "$work/kit_cd" --check >"$work/log" 2>&1 || fail "car migrate --check of a kit with a wide mask: $(cat "$work/log")"
grep -q "supra_mask.png has no supra.psd" "$work/log" || fail "no words about the wide mask with no PSD: $(cat "$work/log")"
if [ -r "$orig/SIMDATA/DASH/TSUPRADH.FSH" ]; then
    "$studio" car migrate "$work/kit_cd" --cd "$orig" >"$work/log" 2>&1 || fail "car migrate --cd: $(cat "$work/log")"
    [ -f "$work/kit_cd/art-source/masks/dash.psd" ] || fail "no dash.psd made with the CD: $(cat "$work/log")"
    cmp -s "$work/kit_cd/art-generated/dash_masks/dash_mask.png" "$work/kit_cd.before-textures/art-generated/dash_masks/dash_mask.png" || fail "the migration changed dash_mask.png"
    [ -f "$work/kit_cd/art-source/dash_wide/supra.psd" ] || fail "no wide dash PSD made with the CD: $(cat "$work/log")"
    cmp -s "$work/kit_cd/art-generated/dash_wide/supra_mask.png" "$work/kit_cd.before-textures/art-generated/dash_wide/supra_mask.png" || fail "the migration changed supra_mask.png"
    [ ! -e "$work/kit_cd/art-generated/.generated.tsv" ] || fail "the list of generated files is still there"
fi

[ "$failures" -eq 0 ] && echo "car_kit_migrate: ok"
exit "$failures"
