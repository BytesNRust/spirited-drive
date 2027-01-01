#!/bin/sh
# A gradient step of a tunnel with no lamps (the beam's unlit tables) is not darker than its neighbours: City's underpass 500..503 by day, the chase view at node 501, with `gradient 1` the road beside
# the car (seen through the step of node 500) is as light as with `gradient 0` or lighter. The steps' unlit tables used to take the walls' gain out twice: the piece was 1/1.28 as bright.
# usage: tests/tunnel_step_unlit_game.sh <tnfs binary> <original/ dir>      (run from the repo's root)  Exit 77 (skipped) without the CD's data.
set -u
bin=$1
original=$2
[ -d "$original" ] || { echo "skipped: no $original"; exit 77; }
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_step_unlit.XXXXXX")
trap 'rm -rf "${work:?}"' EXIT
mkdir -p "$work/user"
. "$(dirname "$0")/../tools/capture_preset.sh" && capture_preset_files "$work/user" && printf 'psx_dir=\n' >> "$work/user/port.cfg"
shot() {   # gradient, out
  mkdir -p "$work/g$1/track_light"
  printf '# tnfs track light 2\ntrack CY1\ntunnel 500 503 gradient %s\ntunnel 1064 1172\n\ntime B\n  tunnel_look 70 lamps 0\n' "$1" > "$work/g$1/track_light/CY1.txt"
  TNFS_LIGHT_TIME=day TNFS_WEATHER=clear TNFS_AUTOPILOT=1 TNFS_VIEW=3 TNFS_NO_HUD=1 TNFS_NO_SEND=1 TNFS_START_NODE=501 SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy TNFS_PREF_DIR="$work/pref$1" \
    timeout -k 5 300 "$bin" --data "$original" --user "$work/user" --mods "$work/g$1" --drive CY1 --racers 1 --node 25 --screenshot "$2" > /dev/null 2>&1
}
shot 0 "$work/straight.ppm"
shot 1 "$work/step.ppm"
res=$(python3 -I - "$work" << 'PY'
import sys
w = sys.argv[1]
def mean(p):
    d = open(p, "rb").read().split(b"\n", 3)
    W, H = map(int, d[1].split())
    px = d[3]
    s = n = 0
    for y in range(int(H * .75), int(H * .98)):
        for x in range(int(W * .64), int(W * .78)):
            i = (y * W + x) * 3
            s += px[i] + px[i + 1] + px[i + 2]
            n += 3
    return s / n
try:
    print("%.2f %.2f" % (mean(w + "/step.ppm"), mean(w + "/straight.ppm")))
except Exception as e:
    print("ERR %s" % e)
PY
)
set -- $res
if [ "$1" = ERR ] || [ -z "${2:-}" ]; then echo "FAIL: $res"; exit 1; fi
echo "road beside the car: gradient 1 $1, gradient 0 $2"
python3 -I -c "import sys; step, straight = float('$1'), float('$2'); sys.exit(0 if straight > 8 and step >= 0.95 * straight else 1)" || { echo "FAIL: the gradient's step is darker than the tunnel ($1 against $2)"; exit 1; }
echo "ok"
