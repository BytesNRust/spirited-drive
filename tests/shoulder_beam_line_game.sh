#!/bin/sh
# With the second light engine a `brightness` line of the light file changes only the nodes it names: by night, headlights on, it must not take the beam's light off the road's shoulder on the rest of the track.
# Rusty Springs (TR1) at node 200 with a line at node 56 and with none: the same picture.
# usage: tests/shoulder_beam_line_game.sh <tnfs binary> <original/ dir>      (run from the repo's root)  Exit 77 (skipped) without the CD's data.
set -u
bin=$1
original=$2
[ -d "$original" ] || { echo "skipped: no $original"; exit 77; }
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_shoulder.XXXXXX")
. tools/capture_preset.sh
for name in none line near; do
    capture_preset_files "$work/$name/user" || exit 1
    mkdir -p "$work/$name/mods/track_light"
    { printf '# tnfs track light 2\ntrack TR1\n\ntime N\n  tunnel_look 100\n'
      case $name in line) echo '  brightness 56 56 71' ;; near) echo '  brightness 200 210 71' ;; esac; } > "$work/$name/mods/track_light/TR1.engine2.txt"
    TNFS_NO_SEND=1 TNFS_LIGHT_ENGINE=2 TNFS_LIGHT_TIME=night TNFS_WEATHER=clear TNFS_AUTOPILOT=1 TNFS_FRAMES=1 TNFS_VIEW=3 TNFS_NO_HUD=1 TNFS_START_NODE=200 SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy TNFS_PREF_DIR="$work/$name/pref" \
      timeout -k 5 250 "$bin" --data "$original" --user "$work/$name/user" --mods "$work/$name/mods" --drive TR1 --car 1 --node 40 --screenshot "$work/$name.ppm" < /dev/null > /dev/null 2>&1 &
done
wait
python3 -I - "$work" << 'PY'
import sys
def frame(name):
    try:
        return open("%s/%s.ppm" % (sys.argv[1], name), "rb").read().split(b"\n", 3)[3]
    except Exception:
        sys.exit("FAIL: no screenshot (%s)" % name)
none, line, near = frame("none"), frame("line"), frame("near")
if none == near: sys.exit("FAIL: a line at the car changes nothing: the file is not read")
off = [abs(a - b) for a, b in zip(none, line) if a != b]
if off: sys.exit("FAIL: a brightness line at node 56 changes the picture at node 200: %d values, by %d at most" % (len(off), max(off)))
PY
status=$?
[ $status -eq 0 ] && echo "shoulder_beam_line_game: ok" && rm -rf "${work:?}"
exit $status
