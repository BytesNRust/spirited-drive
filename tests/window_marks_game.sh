#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# A track whose boards have lit marks is lit from the marks, not from the code's tables of windows and matrix sign. CY1 at night with a scratch mask that paints one
# board green (TNFS_TRACK_MASKS): neither table is painted, the marks are.
# usage: tests/window_marks_game.sh <tnfs binary> <original/ dir>      (run from the repo's root)  Exit 77 (skipped) without the CD's data.
set -u
bin=$(cd "$(dirname "$1")" && pwd)/$(basename "$1")
original=$(cd "$2" 2> /dev/null && pwd) || original=$2
[ -d "$original" ] || { echo "skipped: no $original"; exit 77; }
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_window_marks.XXXXXX")
trap 'rm -rf "${work:?}"' EXIT
mkdir -p "$work/user" "$work/masks/CY1"
printf 'profile=restomod\npsx_dir=\n' > "$work/user/port.cfg"
python3 - "$work/masks/CY1/scenery_40.png" <<'PY'
import struct, sys, zlib
def chunk(kind, data): return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))
png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", 1, 1, 8, 6, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(b"\0\x00\xff\x00\xff")) + chunk(b"IEND", b"")
open(sys.argv[1], "wb").write(png)
PY
TNFS_NO_SEND=1 TNFS_VERBOSE=1 TNFS_WEATHER=clear TNFS_LIGHT_TIME=night TNFS_SCREEN=4:3 TNFS_AUTOPILOT=1 TNFS_FRAMES=1 TNFS_TRACK_MASKS="$work/masks" \
    SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy TNFS_PREF_DIR="$work/pref" timeout -k 5 300 "$bin" --data "$original" --user "$work/user" --drive CY1 --car 0 --racers 1 --screenshot "$work/a.ppm" > "$work/log" 2>&1
[ -s "$work/a.ppm" ] || { echo "FAIL: no picture"; tail -3 "$work/log"; exit 1; }
grep -q 'lit_areas: [1-9]' "$work/log" || { echo "FAIL: the marks are not lit"; grep -i 'lit_areas' "$work/log"; exit 1; }
if grep -E 'windows: board|sign_glow: board' "$work/log"; then echo "FAIL: the code's tables were painted over a marked track"; exit 1; fi
# TR7 with the repo's marks looks as with the tables (TNFS_WINDOW_MARKS paints them): the lamps' halos and the boards' own light tables know the marked boards too
night() {   # $1 the picture, $2 TNFS_WINDOW_MARKS
    TNFS_NO_SEND=1 TNFS_WEATHER=clear TNFS_LIGHT_TIME=night TNFS_NO_HUD=1 TNFS_SCREEN=4:3 TNFS_AUTOPILOT=1 TNFS_FRAMES=1 TNFS_WINDOW_MARKS="$2" SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy \
        TNFS_PREF_DIR="$work/pref" timeout -k 5 300 "$bin" --data "$original" --user "$work/user" --drive TR7 --car 0 --racers 1 --screenshot "$1" > "$1.log" 2>&1
    [ -s "$1" ] || { echo "FAIL: no picture"; tail -3 "$1.log"; exit 1; }
}
night "$work/tables.ppm" "$work/dump"
night "$work/marks.ppm" ""
cmp -s "$work/tables.ppm" "$work/marks.ppm" || { echo "FAIL: TR7 does not look the same from the marks as from the tables"; exit 1; }
# sign_glow=0 leaves CY1's matrix sign dark, marked or not (the repo's marks: fewer texels are lit than with the setting on)
texels() {   # $1 TNFS_SIGN_GLOW
    TNFS_NO_SEND=1 TNFS_VERBOSE=1 TNFS_SIGN_GLOW="$1" TNFS_WEATHER=clear TNFS_LIGHT_TIME=night TNFS_SCREEN=4:3 TNFS_AUTOPILOT=1 TNFS_FRAMES=1 SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy \
        TNFS_PREF_DIR="$work/pref" timeout -k 5 300 "$bin" --data "$original" --user "$work/user" --drive CY1 --car 0 --racers 1 --screenshot "$work/sign$1.ppm" > "$work/sign$1.log" 2>&1
    sed -n 's/.*lit_areas: \([0-9]*\) texels.*/\1/p' "$work/sign$1.log" | head -1
}
on=$(texels 1)
off=$(texels 0)
[ -n "$on" ] && [ -n "$off" ] && [ "$off" -lt "$on" ] || { echo "FAIL: sign_glow=0 lights the matrix sign ($off texels, $on with it on)"; exit 1; }
# Stock stays the original: its night lights no window, marks or not
printf 'profile=stock\npsx_dir=\n' > "$work/user/port.cfg"
TNFS_VERBOSE=1
export TNFS_VERBOSE
night "$work/stock.ppm" ""
if grep -q 'lit_areas: [1-9]' "$work/stock.ppm.log"; then echo "FAIL: Stock's night lights the marks"; exit 1; fi
