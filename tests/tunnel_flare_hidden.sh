#!/bin/sh
# Vertigo Ridge (TR3), the bend at node 290 by day: the tunnel ahead is behind the mountain, and its lamps' halos were drawn on the bare rock, six in a row. The halo's test was by colour (the rock's texels share
# the lamps' palette entries and are as bright), so it is now by what was drawn over the lamp (view_lamps_probe): the mountain's side is the same picture with and without lamp_flares.
# usage: tests/tunnel_flare_hidden.sh <tnfs binary> <original/ dir>      (run from the repo's root)  Exit 77 (skipped) without the CD's data.
set -u
bin=$(cd "$(dirname "$1")" && pwd)/$(basename "$1")
original=$(cd "$2" 2> /dev/null && pwd) || original=$2
[ -d "$original" ] || { echo "skipped: no $original"; exit 77; }
command -v python3 > /dev/null 2>&1 || { echo "skipped: no python3"; exit 77; }
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_hidden.XXXXXX")
for flares in 1 0; do   # a user folder each: the two runs go side by side, and each keeps its own log
  mkdir -p "$work/user$flares"
  . "$(dirname "$0")/../tools/capture_preset.sh" && capture_preset_files "$work/user$flares" && printf 'psx_dir=\n' >> "$work/user$flares/port.cfg"
  echo "extra_liveries=0" >> "$work/user$flares/restomod.cfg"
done
# the two runs side by side; each stops at tick 244, past the last tick checked (243): the drive is the same tick by tick however long it runs;
# every frame drawn (a halo fades in and out frame to frame), the pictures saved at the four ticks checked only (CASES below)
for flares in 1 0; do
  mkdir -p "$work/f$flares"
  # TNFS_SHOTS is relative to $work (the cd below): the game splits it at its last ':', and MSYS2 turns an absolute "/tmp/x/f1/s:3" into "C:\...\s;3", whose colon is the drive's
  (cd "$work" && TNFS_LAMP_FLARES=$flares TNFS_START_NODE=290 TNFS_AUTOPILOT=1 TNFS_FRAMES=244 TNFS_SHOTS="f$flares/s:63,165,222,243" TNFS_LIGHT_TIME=day TNFS_WEATHER=clear SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy \
    TNFS_PREF_DIR="$work/pref$flares" timeout -k 5 300 "$bin" --data "$original" --user "$work/user$flares" --drive TR3 --node 244 --screenshot "$work/last$flares.ppm" > /dev/null 2>&1) &
done
wait
python3 -I - "$work/f1" "$work/f0" << 'PY'
import os, sys
def load(p):
    d = open(p, 'rb').read()
    parts = d.split(None, 4)
    return int(parts[1]), int(parts[2]), parts[4]
# ticks and the rectangles (in a 1280 x 960 frame) that hold nothing but the mountain's side, where the halos were
CASES = {63: (790, 282, 880, 308), 165: (815, 282, 900, 308), 222: (800, 282, 885, 308), 243: (870, 286, 940, 312)}
fails = 0
for tick, box in CASES.items():
    name = 's_%05d.ppm' % tick
    try:
        w, h, on = load(os.path.join(sys.argv[1], name))
        w2, h2, off = load(os.path.join(sys.argv[2], name))
    except OSError:
        print("FAIL: no picture at tick %d" % tick); sys.exit(1)
    if (w, h) != (w2, h2):
        print("FAIL: the pictures' sizes differ"); sys.exit(1)
    sx, sy = w / 1280.0, h / 960.0
    x0, y0, x1, y1 = int(box[0] * sx), int(box[1] * sy), int(box[2] * sx), int(box[3] * sy)
    lit = sum(on[(y * w + x) * 3:(y * w + x) * 3 + 3] != off[(y * w + x) * 3:(y * w + x) * 3 + 3] for y in range(y0, y1) for x in range(x0, x1))
    if lit:
        print("FAIL: tick %d: a tunnel lamp's halo changes %d pixels of the mountain in front of it" % (tick, lit)); fails = 1
if not fails:
    print("tunnel_flare_hidden: ok")
sys.exit(fails)
PY
rc=$?
find "$work" -delete
exit $rc
