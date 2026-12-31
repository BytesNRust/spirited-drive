#!/bin/sh
# One real run of tools/light_photo.sh on a CD track: the sheet is 1708x960 (four halved 16:9 pictures), and the four times of day give four different pictures.
# Needs the CD's data (original/): the test is only registered when it is there. usage: light_photo_run.sh TNFS REPO WORK [DATA]
set -u
TNFS=$1 REPO=$2 WORK=$3 DATA=${4:-$2/original}
mkdir -p "$WORK"
WORK=$(mktemp -d "$WORK/run.XXXXXX")
trap 'rc=$?; if [ "$rc" -ne 0 ] && [ "${TNFS_KEEP_RUN:-0}" = 1 ]; then echo "kept: $WORK" >&2; else find "$WORK" -delete; fi' EXIT
sh "$REPO/tools/light_photo.sh" "$TNFS" "$DATA" CY1 70 "$WORK/out" > "$WORK/run.out" 2>&1 || { cat "$WORK/run.out" >&2; echo "FAIL: light_photo.sh failed" >&2; exit 1; }
python3 -I - "$WORK/out" "$REPO/tools" <<'PY' || exit 1
import struct, sys
out = sys.argv[1]
def size(path):
    with open(path, "rb") as f:
        head = f.read(24)
    return struct.unpack(">II", head[16:24])
assert size(out + "/CY1_70_sheet.png") == (1708, 960), size(out + "/CY1_70_sheet.png")
pics = [open(out + "/CY1_70_%s.png" % t, "rb").read() for t in "ABCN"]
assert len({bytes(p) for p in pics}) == 4, "two times of day gave the same picture"
sys.path.insert(0, sys.argv[2])
import light_sheet, zlib
def rows(path):   # light_sheet.write_png's own PNG: 8-bit RGB, filter 0
    data = open(path, "rb").read()
    at, idat, w = 8, b"", 0
    while at < len(data):
        n, kind = struct.unpack(">I4s", data[at:at + 8])
        if kind == b"IHDR": w, h = struct.unpack(">II", data[at + 8:at + 16])
        if kind == b"IDAT": idat += data[at + 8:at + 8 + n]
        at += 12 + n
    raw = zlib.decompress(idat)
    return w, h, [raw[y * (w * 3 + 1) + 1:(y + 1) * (w * 3 + 1)] for y in range(h)]
w, h, day = rows(out + "/CY1_70_B.png")
bright = orange = 0
for y in range(h // 12, h // 5):   # the sky, above the mountains
    for x in range(w):
        r, g, b = day[y][3 * x:3 * x + 3]
        bright += min(r, g, b) > 150
        orange += r > b + 20
print("day sky: %d bright, %d orange" % (bright, orange))
# City's noon is overcast, near white: the other three times' skies are dim, orange or dark
assert bright > w * (h // 5 - h // 12) // 4 and bright > 8 * orange, "the Day picture's sky is not the day's"
print("light_photo_run: ok")
PY
