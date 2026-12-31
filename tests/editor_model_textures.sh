#!/bin/sh
# «Add texture…» and «Resize…» (M6 PR3), headless: in a new car's Look step a texture is added from a PNG, a name already there is refused, a texture is given another size,
# and Undo takes each back. Needs the player's game files (original/): skipped without them.
# usage: editor_model_textures.sh EDITOR REPO
. "$(dirname "$0")/editor_headless_common.sh"
repo=$2
[ -f "$repo/original/SIMDATA/CARFAMS/DVIPER.CFM" ] || { echo "skip: no original/"; exit 77; }
ws="$work/ws"
mkdir -p "$ws" "$work/m"
cd "$work" || exit 1   # a step holds 48 characters: the typed paths are short, from here
run() { "$editor" --workspace "$ws" --user "$work/u" --cd "$repo/original" --port-data "$repo/data" --window 1280x800 "$@"; }
mtl() { grep -c "^newmtl .*_badg$" "$kit/art-source/mesh/near.mtl" || true; }
pic() { ls "$kit/art-generated/model/near/bank"/*_"$1".png; }
size() { python3 -I -c 'import struct,sys; d=open(sys.argv[1],"rb").read(24); print("%dx%d" % struct.unpack(">II", d[16:24]))' "$1"; }

out=$(run --frames 10 --steps new-car:0 2>&1) || fail "New car: $out"
kit="$ws/cars/car-supra"
[ -f "$kit/art-source/mesh/near.mtl" ] || fail "the new car has no Blender model"
cp "$(pic frnt)" "$work/m/a.png"
[ "$(mtl)" = 0 ] || fail "the new car already has badg"

add="ui-click:step_Look,ui-click:tex_add,ui-click:tex_add_name,ui-text:badg,ui-click:tex_add_png,ui-text:m/a.png,ui-click:tex_add_ok,build-wait"
run --frames 30 "$kit" --steps "ui-click:step_Look,ui-click:tex_add" --shot "$work/add.png" > "$work/log" 2>&1 || fail "the Add texture window did not draw: $(cat "$work/log")"
out=$(run --frames 120 "$kit" --steps "$add" 2>&1) || fail "Add: $out"
echo "$out" | grep -q 'build-wait: added the texture badg' || fail "the status of the add: $out"
ls "$kit/art-generated/model/near/bank"/*_badg.png > /dev/null 2>&1 || fail "no badg in the bank"
[ "$(mtl)" = 1 ] || fail "badg is not a material of the near OBJ"
[ -d "$kit/build/import-undo" ] || fail "no copy to take the add back"

# a name already there: refused, said in the status
out=$(run --frames 120 "$kit" --steps "$add" 2>&1) || fail "Add again: $out"
echo "$out" | grep -q 'the texture was not added: .*badg' || fail "no word of a name already there: $out"

# Resize: the texture picked in the window is the one selected in the list, else the first of the list
first=$(sed -n '2p' "$kit/art-generated/model/near/bank/bank.tsv" | cut -f1)
resize="ui-click:step_Look,ui-click:tex_resize,ui-click:tex_resize_size,ui-text:452x150,ui-click:tex_resize_ok,build-wait"
out=$(run --frames 120 "$kit" --steps "$resize,status" 2>&1) || fail "Resize: $out"
name=$(echo "$out" | sed -n 's/.*build-wait: resized the texture \([^:]*\): .*/\1/p')
[ -n "$name" ] || fail "the status of the resize (first of the list: $first): $out"
[ -n "$name" ] && { [ "$(size "$(pic "$name")")" = 452x150 ] || fail "$name is $(size "$(pic "$name")"), not 452x150"; }

# Undo belongs to the window that did it: resize again in this run, take it back
cp "$(pic "$name")" "$work/before.png"
out=$(run --frames 200 "$kit" --steps "ui-click:step_Look,ui-click:tex_resize,ui-click:tex_resize_size,ui-text:64x64,ui-click:tex_resize_ok,build-wait,undo,build-wait,status" 2>&1) || fail "Undo: $out"
echo "$out" | grep -q 'built the car' || fail "the car was not built again after Undo: $out"
cmp -s "$(pic "$name")" "$work/before.png" || fail "Undo did not bring the texture's size back"

# a headless capture of a large window (--shot, the software renderer) shows the whole Model picture, as --model-shot writes it: it was cut along a diagonal
cat > "$work/same.py" <<'PY'
import struct, sys, zlib
def rows(path):
    d = open(path, "rb").read()
    w, h, depth, ctype = struct.unpack(">IIBB", d[16:26])
    assert depth == 8 and ctype in (2, 6), (depth, ctype)
    bpp, i, idat = 4 if ctype == 6 else 3, 8, b""
    while i < len(d):
        n, t = struct.unpack(">I4s", d[i:i + 8])
        if t == b"IDAT": idat += d[i + 8:i + 8 + n]
        i += 12 + n
    raw, stride, prev, p = zlib.decompress(idat), w * bpp, bytearray(w * bpp), 0
    for y in range(h):
        f, line = raw[p], bytearray(raw[p + 1:p + 1 + stride])
        p += 1 + stride
        for x in range(stride) if f else ():
            a = line[x - bpp] if x >= bpp else 0; b = prev[x]; c = prev[x - bpp] if x >= bpp else 0
            if f == 1: line[x] = (line[x] + a) & 255
            elif f == 2: line[x] = (line[x] + b) & 255
            elif f == 3: line[x] = (line[x] + (a + b) // 2) & 255
            elif f == 4:
                pa, pb, pc = abs(b - c), abs(a - c), abs(a + b - 2 * c)
                line[x] = (line[x] + (a if pa <= pb and pa <= pc else b if pb <= pc else c)) & 255
        prev = line
        yield y, w, h, bpp, line
def shape(found):   # width over height of the car's box, and how much of the box it covers
    xs = [x for x, _ in found]; ys = [y for _, y in found]
    bw, bh = max(xs) - min(xs) + 1, max(ys) - min(ys) + 1
    return bw / bh, len(found) / (bw * bh)
buf = [(x, y) for y, w, h, bpp, line in rows(sys.argv[2]) for x in range(w) if line[4 * x + 3] != 0]
shot, bg = [], None
for y, w, h, bpp, line in rows(sys.argv[1]):
    left, right, top, bottom = w * 41 // 100, w * 99 // 100, h * 10 // 100, h * 39 // 100   # the Model picture at 2560x1600 in a new layout, between its toolbar and the words under it
    if y >= bottom: break
    if y < top: continue
    if bg is None: bg = line[bpp * left:bpp * left + 3]
    shot += [(x, y) for x in range(left, right) if max(abs(line[bpp * x + k] - bg[k]) for k in range(3)) > 4]
if not buf or not shot: sys.exit("no car in the picture (%d) or in the capture (%d)" % (len(buf), len(shot)))
(ba, bf), (sa, sf) = shape(buf), shape(shot)
print("picture: aspect %.2f fill %.2f; capture: aspect %.2f fill %.2f" % (ba, bf, sa, sf))
sys.exit(0 if abs(sa / ba - 1) < 0.1 and abs(sf / bf - 1) < 0.15 else 1)
PY
mkdir -p "$work/u13"
out=$(run --user "$work/u13" --window 2560x1600 --orbit 90,2 --frames 20 "$kit" --steps psd-wait:3 --shot "$work/big.png" --model-shot "$work/big_picture.png" 2>&1) || fail "large window capture: $out"
python3 -I "$work/same.py" "$work/big.png" "$work/big_picture.png" || fail "the Model picture is cut in a large window's capture"

[ "$failures" = 0 ] || exit 1
