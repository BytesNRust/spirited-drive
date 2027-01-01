#!/bin/sh
# At night a tunnel with no lamps is as dark as its Light % says: Alpine 1's tunnel (nodes 1596-1607) seen from before its mouth, with the car's headlights off (TNFS_HEADLIGHTS_OFF=1, the captures' override),
# is darker with Light 10 than with Light 90; and the override does take the beam away (the road ahead is darker than with the lights on).
# usage: tests/tunnel_night_light_game.sh <tnfs binary> <original/ dir>      (run from the repo's root)  Exit 77 (skipped) without the CD's data.
set -u
bin=$1
original=$2
[ -d "$original" ] || { echo "skipped: no $original"; exit 77; }
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_night_tunnel.XXXXXX")
trap 'rm -rf "${work:?}"' EXIT
mkdir -p "$work/user"
. "$(dirname "$0")/../tools/capture_preset.sh" && capture_preset_files "$work/user" && printf 'psx_dir=\n' >> "$work/user/port.cfg"
shot() {   # name, Light %, headlights off (1) or not (0)
  mkdir -p "$work/$1/track_light"
  printf '# tnfs track light 2\ntrack AL1\ntunnel 1596 1607 gradient 1\n\ntime N\n  tunnel_look %s lamps 0\n' "$2" > "$work/$1/track_light/AL1.txt"
  TNFS_HEADLIGHTS_OFF=$3 TNFS_LIGHT_TIME=night TNFS_WEATHER=clear TNFS_AUTOPILOT=1 TNFS_VIEW=1 TNFS_NO_HUD=1 TNFS_NO_SEND=1 TNFS_START_NODE=1593 SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy TNFS_PREF_DIR="$work/pref_$1" \
    timeout -k 5 300 "$bin" --data "$original" --user "$work/user" --mods "$work/$1" --drive AL1 --racers 1 --node 2 --screenshot "$work/$1.ppm" > /dev/null 2>&1
}
shot dim 10 1
shot bright 90 1
shot lit 10 0
res=$(python3 -I - "$work" << 'PY'
import sys
w = sys.argv[1]
def mean(p):
    d = open(p, "rb").read().split(b"\n", 3)
    W, H = map(int, d[1].split())
    px = d[3]
    s = n = 0
    for y in range(int(H * .27), int(H * .48)):
        for x in range(int(W * .32), int(W * .68)):
            i = (y * W + x) * 3
            s += px[i] + px[i + 1] + px[i + 2]
            n += 3
    return s / n
try:
    print("%.3f %.3f %.3f" % tuple(mean(w + "/" + f + ".ppm") for f in ("dim", "bright", "lit")))
except Exception as e:
    print("ERR %s" % e)
PY
)
set -- $res
if [ "$1" = ERR ] || [ -z "${3:-}" ]; then echo "FAIL: $res"; exit 1; fi
echo "headlights off: Light 10 $1, Light 90 $2; Light 10 with headlights $3"
python3 -I -c "import sys; dim, bright, lit = float('$1'), float('$2'), float('$3'); sys.exit(0 if dim < 0.6 * bright and dim < 0.6 * lit else 1)" || { echo "FAIL: Light % does not darken the tunnel with the headlights off"; exit 1; }
echo "ok"
