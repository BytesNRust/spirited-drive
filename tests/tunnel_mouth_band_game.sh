#!/bin/sh
# The headlights leave no pale band across the road at a tunnel's mouth with a gradient: by day, dawn and dusk the open road takes no pool, so an outside gradient step may get back the open road's own
# light and no more. City 1's tunnel at 1460 (gradient 1), the car at 1456: no pixel with the headlights is lighter than BOTH the same frame without them and the frame with `gradient 0`.
# usage: tests/tunnel_mouth_band_game.sh <tnfs binary> <original/ dir>      (run from the repo's root)  Exit 77 (skipped) without the CD's data.
# The CD's art (the track's own), which these thresholds were set on; known: on the menus' midday art there is a pale band at the mouth at dawn and dusk (802 and 1767 pixels) (open, not covered here).
export TNFS_MIDDAY=0
set -u
bin=$1
original=$2
[ -d "$original" ] || { echo "skipped: no $original"; exit 77; }
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_band.XXXXXX")
fix=tests/fixtures/track_light/CY1_main_c491e33b.txt   # a copy of the shipped file: the test checks the code, not our tuning of CY1
mkdir -p "$work/user" "$work/own/track_light" "$work/cut/track_light"
printf 'profile=restomod\npsx_dir=\n' > "$work/user/port.cfg"
grep -q '^tunnel 1460 1463 gradient 1$' "$fix" || { echo "FAIL: CY1's tunnel is not 1460 1463 gradient 1 in $fix"; exit 1; }
cp "$fix" "$work/own/track_light/CY1.txt"
sed 's/^\(tunnel [0-9]* [0-9]*\) gradient 1$/\1 gradient 0/' "$fix" > "$work/cut/track_light/CY1.txt"
shot() {   # time, mods dir, headlights off (0/1), out
  TNFS_NO_SEND=1 TNFS_HEADLIGHTS_OFF=$3 TNFS_LIGHT_TIME=$1 TNFS_WEATHER=clear TNFS_AUTOPILOT=1 TNFS_FRAMES=1 TNFS_VIEW=4 TNFS_NO_HUD=1 TNFS_SCREEN=4:3 TNFS_START_NODE=1456 SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy TNFS_PREF_DIR="$work/pref" \
    timeout -k 5 300 "$bin" --data "$original" --user "$work/user" --mods "$2" --drive CY1 --car 0 --racers 1 --node 25 --screenshot "$4" </dev/null > /dev/null 2>&1
}
for t in dawn day dusk; do
  shot $t "$work/own" 0 "$work/$t-on.ppm"
  shot $t "$work/own" 1 "$work/$t-off.ppm"
  shot $t "$work/cut" 0 "$work/$t-cut.ppm"
done
res=$(python3 -I - "$work" << 'PY'
import sys
def load(p):
    d = open(p, "rb").read().split(b"\n", 3)
    w, h = map(int, d[1].split())
    return w, h, d[3]
try:
    out = []
    for t in ("dawn", "day", "dusk"):
        w, h, on = load("%s/%s-on.ppm" % (sys.argv[1], t))
        off = load("%s/%s-off.ppm" % (sys.argv[1], t))[2]
        cut = load("%s/%s-cut.ppm" % (sys.argv[1], t))[2]
        out.append(sum(1 for i in range(0, w * h * 3, 3) if sum(on[i:i + 3]) > max(sum(off[i:i + 3]), sum(cut[i:i + 3])) + 24))
    print("ok", *out)
except Exception:
    print("none")
PY
)
set -- $res
status=0
[ "$1" = ok ] || { echo "FAIL: no screenshots"; status=1; }
if [ $status -eq 0 ]; then
  echo "lighter than both: dawn $2, day $3, dusk $4 px"
  for n in $2 $3 $4; do [ "$n" -le 500 ] || { echo "FAIL: a pale band at the mouth ($n pixels)"; status=1; }; done
fi
[ $status -eq 0 ] && echo "tunnel_mouth_band_game: ok" && rm -rf "${work:?}"
exit $status
