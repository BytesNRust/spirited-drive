#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# A lamp's pool reaches the road where the lamp is strongest: there the lamps lift all four corners of a polygon to full light, and it must still take the pool's light and colour, not the plain
# night palette of a polygon that needs no light tables (TR4 node 460: one lane black beside the lit one). TR4 at night from node 460, on a scratch copy of data/ whose TR4 light file is this
# test's own (lamps on every node there, or none): the lane under the car's left is lighter with the lamps than without.
# usage: tests/lamp_full_light_game.sh <tnfs binary> <original/ dir>      (run from the repo's root)  Exit 77 (skipped) without the CD's data.
set -u
. "$(dirname "$0")/../tools/link_or_copy.sh"
bin=$(cd "$(dirname "$1")" && pwd)/$(basename "$1")
original=$(cd "$2" 2> /dev/null && pwd) || original=$2
[ -d "$original" ] || { echo "skipped: no $original"; exit 77; }
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_lamp_full.XXXXXX")
trap 'rm -rf "${work:?}"' EXIT
mkdir -p "$work/user" "$work/run/data/track_light"
. "$(dirname "$0")/../tools/capture_preset.sh" && capture_preset_files "$work/user" && printf 'psx_dir=\n' >> "$work/user/port.cfg"
root=$(pwd)
for d in "$root"/data/*; do [ "$(basename "$d")" = track_light ] || link_or_copy "$d" "$work/run/data/$(basename "$d")"; done
shot() {   # $1 the picture, the rest the lamps' nodes (none: no lamp)
    out=$1; shift
    { printf '# tnfs track light 2\ntrack TR4\n\ntime N\n'; for n in "$@"; do printf '  lamp %s 100\n' "$n"; done; } > "$work/run/data/track_light/TR4.txt"
    (cd "$work/run" && TNFS_NO_SEND=1 TNFS_WEATHER=clear TNFS_LIGHT_TIME=night TNFS_VIEW=1 TNFS_NO_HUD=1 TNFS_SCREEN=4:3 TNFS_START_NODE=460 TNFS_AUTOPILOT=1 TNFS_FRAMES=1 \
        SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy TNFS_PREF_DIR="$work/pref" timeout -k 5 300 "$bin" --data "$original" --user "$work/user" --drive TR4 --car 0 --racers 1 --node 1 --screenshot "$out" > "$work/log" 2>&1)
    [ -s "$out" ] || { echo "FAIL: no picture"; tail -3 "$work/log"; exit 1; }
}
shot "$work/dark.ppm"
shot "$work/lit.ppm" 450 452 454 456 457 458 459 460 461 462 463 464 466 468 470
# the mean level of a patch of the lane left of the centre line, under the car (a P6 picture)
python3 - "$work/dark.ppm" "$work/lit.ppm" <<'PY'
import sys
def patch(path):
    d = open(path, "rb").read()
    head, i = [], 0
    while len(head) < 4:
        while d[i:i + 1].isspace(): i += 1
        j = i
        while not d[j:j + 1].isspace(): j += 1
        head.append(d[i:j]); i = j
    w, h, px = int(head[1]), int(head[2]), d[i + 1:]
    vals = [px[3 * (y * w + x) + c] for y in range(h * 70 // 100, h * 90 // 100) for x in range(w * 10 // 100, w * 35 // 100) for c in range(3)]
    return sum(vals) / len(vals)
dark, lit = patch(sys.argv[1]), patch(sys.argv[2])
print("lane: %.1f without lamps, %.1f with" % (dark, lit))
sys.exit(0 if lit > dark + 8 else 1)
PY
