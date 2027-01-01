#!/bin/sh
# A street lamp's pool reaches a tunnel's mouth over the gradient's outside steps: at night, City 2's tunnel at 988 (gradient 1, a lamp at 982), the car at 981, headlights off. The steps darken the road
# toward the mouth a little, but no lamp-lit place goes under half of what it is with `gradient 0`; and a `tone` line over the lamp's stretch casts its colour and cuts nothing.
# The steps' own lamp tables are made at the race's load: a race run over the mouth builds none of them inside a frame.
# usage: tests/tunnel_mouth_lamp_game.sh <tnfs binary> <original/ dir>      (run from the repo's root)  Exit 77 (skipped) without the CD's data.
set -u
bin=$1
original=$2
[ -d "$original" ] || { echo "skipped: no $original"; exit 77; }
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_lamp.XXXXXX")
fix=tests/fixtures/track_light/CY2_main_c491e33b.txt   # a copy of the shipped file: the test checks the code, not our tuning of CY2
mkdir -p "$work/user" "$work/own/track_light" "$work/cut/track_light" "$work/tone/track_light"
. "$(dirname "$0")/../tools/capture_preset.sh" && capture_preset_files "$work/user" && printf 'psx_dir=\n' >> "$work/user/port.cfg"
grep -q '^tunnel 988 995 gradient 1$' "$fix" || { echo "FAIL: CY2's tunnel is not 988 995 gradient 1 in $fix"; exit 1; }
cp "$fix" "$work/own/track_light/CY2.txt"
sed 's/^\(tunnel 988 995\) gradient 1$/\1 gradient 0/' "$fix" > "$work/cut/track_light/CY2.txt"
awk '{print} /^time N$/ {print "  tone 975 987 ff8000:60"}' "$work/cut/track_light/CY2.txt" > "$work/tone/track_light/CY2.txt"
for v in own cut tone; do
  TNFS_NO_SEND=1 TNFS_HEADLIGHTS_OFF=1 TNFS_LIGHT_TIME=night TNFS_WEATHER=clear TNFS_AUTOPILOT=1 TNFS_FRAMES=1 TNFS_VIEW=4 TNFS_NO_HUD=1 TNFS_SCREEN=4:3 TNFS_START_NODE=981 SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy TNFS_PREF_DIR="$work/pref" \
    timeout -k 5 300 "$bin" --data "$original" --user "$work/user" --mods "$work/$v" --drive CY2 --car 0 --racers 1 --node 25 --screenshot "$work/$v.ppm" </dev/null > /dev/null 2>&1
done
late=$(TNFS_RUN=1 TNFS_FRAME_STATS=1 TNFS_NO_SEND=1 TNFS_LIGHT_TIME=night TNFS_WEATHER=clear TNFS_AUTOPILOT=1 TNFS_FRAMES=30 TNFS_VIEW=4 TNFS_START_NODE=981 SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy TNFS_PREF_DIR="$work/pref" \
    timeout -k 5 300 "$bin" --data "$original" --user "$work/user" --mods "$work/own" --drive CY2 --car 0 --racers 1 --node 25 --screenshot "$work/run.ppm" </dev/null 2>/dev/null | sed -n 's/^lamp tables after the prime: //p')
res=$(python3 -I - "$work" << 'PY'
import sys
def load(p):
    d = open(p, "rb").read().split(b"\n", 3)
    w, h = map(int, d[1].split())
    return w, h, d[3]
try:
    w, h, own = load("%s/own.ppm" % sys.argv[1])
    cut = load("%s/cut.ppm" % sys.argv[1])[2]
    tone = load("%s/tone.ppm" % sys.argv[1])[2]
    def under(a):   # pixels of `a` under half of the cut's red (the channel a warm cast keeps)
        return sum(1 for i in range(0, w * h * 3, 3) if cut[i] - a[i] > 6 and 2 * a[i] < cut[i])
    print("ok", under(own), under(tone))
except Exception:
    print("none")
PY
)
set -- $res
status=0
[ "$1" = ok ] || { echo "FAIL: no screenshots"; status=1; }
if [ $status -eq 0 ]; then
  echo "under half of the cut: gradient $2 px, tone line $3 px"
  [ "$2" -le 1500 ] || { echo "FAIL: the lamp's light is cut before the mouth ($2 pixels)"; status=1; }
  [ "$3" -le 1500 ] || { echo "FAIL: a tone line cuts the lamp's light ($3 pixels)"; status=1; }
fi
[ "${late:-none}" = 0 ] || { echo "FAIL: ${late:-no count of} lamp tables made after the race's load"; status=1; }
[ $status -eq 0 ] && echo "tunnel_mouth_lamp_game: ok" && rm -rf "${work:?}"
exit $status
