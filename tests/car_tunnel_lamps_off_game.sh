#!/bin/sh
# Alpine 1's tunnel (nodes 1596-1607) by night: with the tunnel's lamps at their default the car's ratio alternates node to node (every second node 0.75 of the one before: the lamps' rhythm), and with
# `lamps 0` in every tunnel_look (an unlit tunnel) it is the same on every node: the car does not blink going through (TNFS_CAR_RATIO_DUMP in view_light.c; light_synth.c car_tunnel_look).
# The track's file is read from data/track_light/ of the working directory (data_path.h): a copy with the lamps changed is put there.
# usage: tests/car_tunnel_lamps_off_game.sh <tnfs binary> <original/ dir>      (run from the repo's root)  Exit 77 (skipped) without the CD's data.
set -u
bin=$(cd "$(dirname "$1")" && pwd)/$(basename "$1")
original=$(cd "$2" 2> /dev/null && pwd) || original=$2
src=$(pwd)/tests/fixtures/track_light/AL1_main_cd627f90.txt   # main as of cd627f90: the test checks the code, not our tuning of AL1
[ -d "$original" ] || { echo "skipped: no $original"; exit 77; }
[ -f "$src" ] || { echo "FAIL: no $src"; exit 1; }
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_lampsoff.XXXXXX")
# --node is the drive's length in ticks; TNFS_FRAMES draws its last ones. 140 frames to tick 5040 draw the same frames through the tunnel as 300 to 5200
# did (the dump's lines the same up to the last frame's), and end about 30 frames past node 1604
run() {   # FILE OUT: a run in its own folder (its data/track_light, user and pref), so the two run side by side
  dir=$work/run_$(basename "$2")
  mkdir -p "$dir/user" "$dir/data/track_light"
  . "$(dirname "$0")/../tools/capture_preset.sh" && capture_preset_files "$dir/user" && printf 'psx_dir=\n' >> "$dir/user/port.cfg"
  cp "$1" "$dir/data/track_light/AL1.txt"
  (cd "$dir" && TNFS_CAR_RATIO_DUMP="$2" TNFS_AUTOPILOT=1 TNFS_FRAMES=140 TNFS_LIGHT_TIME=night SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy TNFS_PREF_DIR="$dir/pref" \
    timeout -k 5 300 "$bin" --data "$original" --user "$dir/user" --drive AL1 --node 5040 --screenshot "$dir/s.ppm" > /dev/null 2>&1)
}
sed 's/^\(  tunnel_look .*\)$/\1 lamps 0/' "$src" > "$work/off.txt"
run "$src" "$work/on_ratios" & run "$work/off.txt" "$work/off_ratios" &
wait
# the red channel of the car's ratio at each node of the tunnel's middle (1599..1604, past the mouths' gradient steps): the spread of the nodes' values, over the highest (the car is the world's look now, small at night: the lamps' gap is a share of it, 0.25 of a node's)
spread() { awk '$1 >= 1599 && $1 <= 1604 { if (!($1 in v)) { v[$1] = $2 } } END { n = 0; for (k in v) { if (n == 0 || v[k] < lo) lo = v[k]; if (n == 0 || v[k] > hi) hi = v[k]; n++ } printf "%d %.3f\n", n, (hi > 0 ? (hi - lo) / hi : 0) }' "$1"; }
set -- $(spread "$work/on_ratios"); on_n=$1; on_spread=$2
set -- $(spread "$work/off_ratios"); off_n=$1; off_spread=$2
status=0
if [ "$on_n" -lt 6 ] || [ "$off_n" -lt 6 ]; then echo "FAIL: the run did not reach the tunnel (nodes seen: $on_n, $off_n)"; status=1
elif ! awk -v s="$on_spread" 'BEGIN { exit !(s >= 0.15) }'; then echo "FAIL: the lamps' default lost the alternation (spread $on_spread)"; status=1
elif ! awk -v s="$off_spread" 'BEGIN { exit !(s < 0.02) }'; then echo "FAIL: the unlit tunnel's car still alternates (spread $off_spread)"; status=1
else echo "car_tunnel_lamps_off_game: ok (spread $on_spread with the lamps, $off_spread at lamps 0)"; fi
find "$work" -delete
exit $status
