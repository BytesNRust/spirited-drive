#!/bin/sh
# In a file's tunnel the time's hue is taken back: with a white tunnel_look Colour at dawn and dusk, CY1 node 1110 (lamps, inside 1064-1172) shows road and walls about
# as neutral as at day, though the open road is tinted; a photo each.
# usage: tests/tunnel_time_hue_game.sh <tnfs binary> <original/ dir> <repo root>    Exit 77 (skipped) without the CD's data.
set -u
bin=$(cd "$(dirname "$1")" && pwd)/$(basename "$1")
original=$(cd "$2" 2> /dev/null && pwd) || original=$2
root=$(cd "$3" && pwd)
[ -d "$original" ] || { echo "skipped: no $original"; exit 77; }
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_hue.XXXXXX")
mkdir -p "$work/user" "$work/mods/track_light"
. "$(dirname "$0")/../tools/capture_preset.sh" && capture_preset_files "$work/user" && printf 'psx_dir=\n' >> "$work/user/port.cfg"
cp "$work/user/port.cfg" "$work/mods/port.cfg"
sed -E 's|^( *tunnel_look .*)[[:space:]][0-9.]+/[0-9.]+/[0-9.]+|\1 ffffff|' "$root/data/track_light/CY1.txt" > "$work/mods/track_light/CY1.txt"
for t in dawn day dusk; do
  env TNFS_LIGHT_EDIT=1 TNFS_AUTOPILOT=1 TNFS_FRAMES=1 TNFS_MIDDAY=1 TNFS_NO_HUD=1 TNFS_VIEW=1 TNFS_WEATHER=clear TNFS_LIGHT_TIME=$t TNFS_START_NODE=1110 SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy SDL_AUDIODRIVER=dummy \
    timeout -k 5 200 "$bin" --data "$original" --user "$work/user" --mods "$work/mods" --drive CY1 --node 4 --screenshot "$work/$t.ppm" > "$work/$t.log" 2>&1 || { echo "FAIL: the game did not run ($t): $(tail -3 "$work/$t.log")"; exit 1; }
done
# R/B of the road (the lamps' pools) and of the left wall
python3 -I - "$work" <<'P'
import sys
def ratios(p):
    d = open(p, 'rb').read()
    w, h = (int(x) for x in d.split(None, 4)[1:3])
    base = len(d) - w * h * 3
    out = []
    for a, b, c, e in ((0.20, 0.65, 0.45, 0.90), (0.02, 0.25, 0.22, 0.55)):
        r = bl = 0
        for y in range(int(b * h), int(e * h), 3):
            for x in range(int(a * w), int(c * w), 3):
                o = base + (y * w + x) * 3
                r += d[o]; bl += d[o + 2]
        out.append(r / max(bl, 1))
    return out
road = {}; status = 0
for t in ('day', 'dawn', 'dusk'):
    road[t] = ratios('%s/%s.ppm' % (sys.argv[1], t))
    print('%s: R/B road %.2f wall %.2f' % (t, road[t][0], road[t][1]))
for t in ('dawn', 'dusk'):
    for i, name, most in ((0, 'road', 2.2), (1, 'wall', 2.4)):
        if road[t][i] > road['day'][i] * most:
            print('FAIL: %s: the %s keeps the time\'s hue (R/B %.2f, day %.2f)' % (t, name, road[t][i], road['day'][i])); status = 1
sys.exit(status)
P
status=$?
[ $status -eq 0 ] && echo "tunnel_time_hue_game: ok"
find "$work" -delete
exit $status
