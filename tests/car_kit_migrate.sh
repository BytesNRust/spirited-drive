#!/bin/sh
# BYTES-350: `tnfs-studio car migrate` brings a kit of the layout with the banks at its top (model/) to PSDs in art-source/textures. No CD needed:
# the old kit is the empty car put back into that layout, with what a person's kit can hold that a plain one does not.
# usage: car_kit_migrate.sh STUDIO EMPTY_CAR_DIR
set -u
studio=$1
empty=$2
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
P
rm "$k/art-generated/car_masks/frnt_lo_mask.png"   # that PSD was never made into a mask
mkdir -p "$k/skins/red" && cp "$k/model/near/bank/"*_topv.png "$k/skins/red/topv.png"

before=$(all "$k")
"$studio" car build "$k" >"$work/log" 2>&1 && fail "the old layout was built"
"$studio" car migrate "$k" --check >"$work/log" 2>&1 || fail "car migrate --check: $(cat "$work/log")"
[ "$(all "$k")" = "$before" ] || fail "--check changed the kit"
[ ! -e "$k.migrating" ] && [ ! -e "$k.before-textures" ] || fail "--check left a folder"

"$studio" car migrate "$k" >"$work/log" 2>&1 || fail "car migrate: $(cat "$work/log")"
grep -q "frnt_lo.psd" "$work/log" || fail "the PSD with no mask file is not reported: $(cat "$work/log")"
[ -d "$k.before-textures" ] && [ "$(all "$k.before-textures")" = "$before" ] || fail "the kit as it was is not beside it"
[ ! -e "$k.migrating" ] && [ ! -e "$k/model" ] && [ ! -e "$k/art-source/masks/frnt_lo.psd" ] || fail "the old places are still there"
[ -f "$k/art-source/textures/far/0001_frnt.unused-mask.psd" ] || fail "the unused mask's PSD is not kept"
[ ! -e "$k/art-generated/car_masks/frnt_lo_mask.png" ] || fail "migrating made a mask the kit had not"
cmp -s "$k.before-textures/skins/red/topv.png" "$k/skins/red/topv.png" || fail "the skin is not as it was"
grep -q 'map_Kd \.\./\.\./art-generated/model/near/bank/' "$k/art-source/mesh/near.mtl" || fail "near.mtl still names model/"
[ -z "$(find "$k/art-source/mesh" -name '*.png')" ] || fail "art-source/mesh still holds preview PNGs"
"$studio" car build "$k" >"$work/log" 2>&1 || fail "car build of the migrated kit: $(cat "$work/log")"
grep -q "moved to the nearest" "$work/log" && fail "the migrated kit moves pixels: $(cat "$work/log")"
"$studio" car migrate "$k" >"$work/log" 2>&1 && fail "a migrated kit was migrated again"

"$studio" car migrate "$k" --undo >"$work/log" 2>&1 || fail "car migrate --undo: $(cat "$work/log")"
[ "$(all "$k")" = "$before" ] || fail "--undo did not give the kit back as it was"
[ -d "$k.after-textures/art-source/textures" ] || fail "--undo did not keep the migrated kit"

[ "$failures" -eq 0 ] && echo "car_kit_migrate: ok"
exit "$failures"
