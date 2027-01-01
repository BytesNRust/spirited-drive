#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The mirror fills its sky with a fixed grey where the stretch behind is covered (0044bddc): at night in Restomod that grey is darkened, by day it is the original's.
# AL1 from node 1601 in the cockpit view: the share of light grey pixels in the mirror, at night and by day.
# usage: tests/mirror_night_fill_game.sh <tnfs binary> <original/ dir>      (run from the repo's root)  Exit 77 (skipped) without the CD's data.
set -u
bin=$(cd "$(dirname "$1")" && pwd)/$(basename "$1")
original=$(cd "$2" 2> /dev/null && pwd) || original=$2
[ -d "$original" ] || { echo "skipped: no $original"; exit 77; }
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_mirror_night.XXXXXX")
trap 'rm -rf "${work:?}"' EXIT
mkdir -p "$work/user"
. "$(dirname "$0")/../tools/capture_preset.sh" && capture_preset_files "$work/user" && printf 'psx_dir=\n' >> "$work/user/port.cfg"
for t in night day; do
    TNFS_NO_SEND=1 TNFS_WEATHER=clear TNFS_LIGHT_TIME=$t TNFS_VIEW=0 TNFS_SCREEN=4:3 TNFS_START_NODE=1601 TNFS_AUTOPILOT=1 TNFS_FRAMES=1 SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy \
        TNFS_PREF_DIR="$work/pref" timeout -k 5 300 "$bin" --data "$original" --user "$work/user" --drive AL1 --car 0 --racers 1 --node 1 --screenshot "$work/$t.ppm" > "$work/log" 2>&1
    [ -s "$work/$t.ppm" ] || { echo "FAIL: no picture ($t)"; tail -3 "$work/log"; exit 1; }
done
python3 - "$work/night.ppm" "$work/day.ppm" <<'PY'
import sys
def grey(path):
    d = open(path, "rb").read()
    head, i = [], 0
    while len(head) < 4:
        while d[i:i + 1].isspace(): i += 1
        j = i
        while not d[j:j + 1].isspace(): j += 1
        head.append(d[i:j]); i = j
    w, h, px = int(head[1]), int(head[2]), d[i + 1:]
    at = [3 * (y * w + x) for y in range(h * 16 // 100, h * 20 // 100) for x in range(w * 85 // 100, w)]
    return 100.0 * sum(1 for k in at if min(px[k:k + 3]) >= 50 and max(px[k:k + 3]) - min(px[k:k + 3]) <= 32) / len(at)
night, day = grey(sys.argv[1]), grey(sys.argv[2])
print("mirror: %.1f %% light grey at night, %.1f %% by day" % (night, day))
sys.exit(0 if night < 2 and day > 10 else 1)
PY
