#!/bin/sh
# The Showcase photos' rows: each has a small view of its picture, which follows its file (Down, Up, Undo), opens large on a click, and leaves its place empty when the file is not there.
# The pictures have different proportions, so the drawn height says which one a row shows: a.png 450x254 (80x45), b.png 200x120 (80x48).
# usage: editor_photo_thumbs.sh EDITOR
. "$(dirname "$0")/editor_headless_common.sh"
mkdir -p "$work/kit/art-generated/model/near/bank" "$work/kit/art-generated/car_masks" "$work/kit/photos"
printf 'id=k1\nname=Kit One\nversion=1\ntype=car\nstem=K1\nsound_from=911\nphotos=a.png,b.png,gone.png\n' > "$work/kit/mod.ini"
printf 'x' > "$work/kit/art-generated/car_masks/rsid_mask.png"
printf 'x' > "$work/kit/art-generated/model/near/bank/0010_rsid.png"
picture() {
    python3 -c "
import struct, sys, zlib
w, h = int(sys.argv[2]), int(sys.argv[3])
raw = b''.join(b'\\x00' + b'\\x30\\x60\\xc0\\xff' * w for _ in range(h))
def chunk(t, d): return struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d) & 0xffffffff)
open(sys.argv[1], 'wb').write(b'\\x89PNG\\r\\n\\x1a\\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 6, 0, 0, 0)) + chunk(b'IDAT', zlib.compress(raw)) + chunk(b'IEND', b''))
" "$1" "$2" "$3" || fail "could not write a showcase picture"
}
picture "$work/kit/photos/a.png" 450 254
picture "$work/kit/photos/b.png" 200 120
picture "$work/added.png" 300 300

run() { "$editor" "$work/kit" --window 960x900 --frames 3 "$@" >"$work/log" 2>&1 || fail "the run failed: $(tail -3 "$work/log")"; }
rects() { awk '$1 == "ui" && $2 == "rect:" { printf "%s %sx%s\n", $3, $6, $7 }' "$work/log"; }
expect() { got=$(rects | tr '\n' ' '); [ "$got" = "$1 " ] || fail "$2: expected '$1', got '$got'"; }

run --steps "ui-rect:photo0_thumb,ui-rect:photo1_thumb,ui-absent:photo2_thumb"
expect "photo0_thumb 80x45 photo1_thumb 80x48" "each row shows its own picture, a missing file none"
# (the hover only gives the frame after an Undo step, whose widgets are still the old ones, the time to draw)
run --steps "ui-click:photo0_down,ui-rect:photo0_thumb,ui-rect:photo1_thumb,undo,ui-hover:photo0_down,0.5,ui-rect:photo0_thumb"
expect "photo0_thumb 80x48 photo1_thumb 80x45 photo0_thumb 80x45" "the picture goes with its file, Down and Undo"
run --add-photo "$work/added.png" --steps "ui-rect:photo3_thumb"
expect "photo3_thumb 80x80" "a picture added and not saved yet has its view"
run --steps "ui-absent:showcase_photo,ui-click:photo1_thumb,ui-rect:showcase_photo"
awk '$1 == "ui" && $2 == "rect:" && $3 == "showcase_photo" { found = 1; if ($6 <= 200 || $7 * 200 < $6 * 110 || $7 * 200 > $6 * 130) bad = 1 } END { exit !(found && !bad) }' "$work/log" \
    || fail "a click on a row's view opens that picture large: $(grep '^ui rect' "$work/log")"

[ $failures -eq 0 ] && echo "editor_photo_thumbs: ok"
exit $failures
