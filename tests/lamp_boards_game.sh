#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The street lamps come from the boards' masks (yellow) and data/track_masks/<TRACK>/lamps.txt: each track's night lights the lamps it had, texel for texel, TR3's and TR7's
# own are lit by day too, and a mask of one's own adds a lamp.
# usage: tests/lamp_boards_game.sh <tnfs binary> <original/ dir>      (run from the repo's root)  Exit 77 (skipped) without the CD's data.
set -u
bin=$(cd "$(dirname "$1")" && pwd)/$(basename "$1")
original=$(cd "$2" 2> /dev/null && pwd) || original=$2
[ -d "$original" ] || { echo "skipped: no $original"; exit 77; }
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_lamp_boards.XXXXXX")
trap 'rm -rf "${work:?}"' EXIT
mkdir -p "$work/user" "$work/masks/CY1"
printf 'profile=restomod\npsx_dir=\n' > "$work/user/port.cfg"
lamps() {   # $1 track, $2 time, $3 TNFS_TRACK_MASKS: "board:lens/halo ..." sorted
    TNFS_NO_SEND=1 TNFS_VERBOSE=1 TNFS_WEATHER=clear TNFS_LIGHT_TIME="$2" TNFS_SCREEN=4:3 TNFS_AUTOPILOT=1 TNFS_FRAMES=1 TNFS_TRACK_MASKS="$3" SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy \
        TNFS_PREF_DIR="$work/pref" timeout -k 5 120 "$bin" --data "$original" --user "$work/user" --drive "$1" --car 0 --racers 1 --screenshot "$work/a.ppm" > "$work/log" 2>&1 || { tail -3 "$work/log" >&2; return 1; }
    sed -n 's/.*street_lamps: board \([0-9]*\): \([0-9]*\) lens texels and \([0-9]*\) halo.*/\1:\2\/\3/p' "$work/log" | sort | tr '\n' ' '
}
failed=0
want() {   # $1 track, $2 time, $3 what
    got=$(lamps "$1" "$2" "")
    [ "$got" = "$3" ] || { echo "FAIL: $1 $2: '$got', want '$3'"; failed=1; }
}
want CY1 night "10:37/52 "
want CY2 night "7:37/55 "
want CY3 night "7:37/52 "
want CL1 night "10:16/53 "
want TR2 night "5:442/38 "
want TR3 night "33:214/15 34:56/106 "
want TR3 day "33:214/0 34:56/18 "
want TR4 night "29:0/88 31:0/98 "
want TR7 night "22:18/13 22:18/13 28:31/62 "
want TR7 day "22:18/1 22:18/1 "
# yellow painted on a board that had no lamp makes one
python3 - "$work/masks/CY1/scenery_40.png" <<'PY'
import struct, sys, zlib
def chunk(kind, data): return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))
png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", 1, 1, 8, 6, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(b"\0\xff\xff\x00\xff")) + chunk(b"IEND", b"")
open(sys.argv[1], "wb").write(png)
PY
got=$(lamps CY1 night "$work/masks")
case "$got" in *"40:"*) ;; *) echo "FAIL: a painted board is no lamp: '$got'"; failed=1;; esac
[ "$failed" = 0 ]
