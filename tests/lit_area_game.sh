#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# A green mark in a track mask is a lit area: it keeps its light at night. CY1 at night, with a scratch mask that paints every road texture green (TNFS_TRACK_MASKS): the road
# ahead keeps its colours, far beyond the headlights, where it is dark without the mask.
# usage: tests/lit_area_game.sh <tnfs binary> <original/ dir>      (run from the repo's root)  Exit 77 (skipped) without the CD's data.
set -u
bin=$(cd "$(dirname "$1")" && pwd)/$(basename "$1")
original=$(cd "$2" 2> /dev/null && pwd) || original=$2
[ -d "$original" ] || { echo "skipped: no $original"; exit 77; }
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_lit_area.XXXXXX")
trap 'rm -rf "${work:?}"' EXIT
mkdir -p "$work/user" "$work/masks/CY1" "$work/none"
printf 'profile=restomod\npsx_dir=\n' > "$work/user/port.cfg"
# a 1 x 1 opaque green PNG, scaled by the game to each texture's size
python3 - "$work/masks/CY1" <<'PY'
import struct, sys, zlib
def chunk(kind, data): return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))
png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", 1, 1, 8, 6, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(b"\0\x00\xff\x00\xff")) + chunk(b"IEND", b"")
for slot in range(128): open("%s/slot_%02d.png" % (sys.argv[1], slot), "wb").write(png)
PY
shot() {   # $1 the picture, $2 the masks' folder
    TNFS_NO_SEND=1 TNFS_VERBOSE=1 TNFS_WEATHER=clear TNFS_LIGHT_TIME=night TNFS_VIEW=1 TNFS_NO_HUD=1 TNFS_SCREEN=4:3 TNFS_AUTOPILOT=1 TNFS_FRAMES=1 TNFS_TRACK_MASKS="$2" \
        SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy TNFS_PREF_DIR="$work/pref" timeout -k 5 300 "$bin" --data "$original" --user "$work/user" --drive CY1 --car 0 --racers 1 --node 1 --screenshot "$1" > "$1.log" 2>&1
    [ -s "$1" ] || { echo "FAIL: no picture"; tail -3 "$1.log"; exit 1; }
}
shot "$work/dark.ppm" "$work/none"
shot "$work/lit.ppm" "$work/masks"
[ -z "${KEEP:-}" ] || cp "$work/dark.ppm" "$work/lit.ppm" "$KEEP"
grep -q 'lit_areas: [1-9]' "$work/lit.ppm.log" || { echo "FAIL: no lit texels in the log"; grep -i 'lit_areas\|night_lamps' "$work/lit.ppm.log"; exit 1; }
# the mean brightness of the lower part of the picture (the road ahead), P6
python3 - "$work/dark.ppm" "$work/lit.ppm" <<'PY'
import sys
def mean(path):
    d = open(path, "rb").read()
    head, i = [], 0
    while len(head) < 4:
        while d[i:i + 1].isspace(): i += 1
        j = i
        while not d[j:j + 1].isspace(): j += 1
        head.append(d[i:j]); i = j
    w, h, px = int(head[1]), int(head[2]), d[i + 1:]
    at = [3 * (y * w + x) for y in range(h * 55 // 100, h * 75 // 100) for x in range(w * 35 // 100, w * 65 // 100)]
    return sum(px[k] + px[k + 1] + px[k + 2] for k in at) / (3.0 * len(at))
dark, lit = mean(sys.argv[1]), mean(sys.argv[2])
print("road ahead: %.1f without the mask, %.1f with it" % (dark, lit))
sys.exit(0 if lit > dark * 1.3 else 1)
PY
