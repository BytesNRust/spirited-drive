#!/bin/sh
# The light on the car's body in tunnels, on the SHIPPED data/track_light files: inside a tunnel the car is darker than on the open road before it, under lamps its light changes along the tunnel,
# in an unlit one it is steady, and by day and dusk it is never brighter than on the open road. Properties, not hashes: a look the owner approves moves a number below by hand, in the same PR.
# Measured on v0.21.0 (the owner's reference), inside / open, spread of the nodes: CY2 long day 0.58, 0.25; CY2 long night 1.75 (the open road is in the dark: no "darker" there), 0.58;
# CY2 underpass day 0.70, 0; AL1 night 0.21, 0; TR3 dusk 0.21, 0. TNFS_CAR_RATIO_DUMP (view_light.c) gives the car's ratio, `node r g b` a draw. The second light engine (hidden) is not run yet.
# usage: tests/car_tunnel_light_game.sh <tnfs binary> <original/ dir>      (run from the repo's root)  Exit 77 (skipped) without the CD's data.
set -u
bin=$(cd "$(dirname "$1")" && pwd)/$(basename "$1")
original=$(cd "$2" 2> /dev/null && pwd) || original=$2
[ -d "$original" ] || { echo "skipped: no $original"; exit 77; }
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_carlight.XXXXXX")
trap 'find "$work" -delete' EXIT
. "$(dirname "$0")/gate_note.sh"
# The smallest picture: the car's light does not depend on it (the ratios are the same), and at Restomod's defaults the five drives did not end in time on a slow sanitizer runner
# NAME TRACK TIME START TICKS: the autopilot from node START for TICKS ticks, every frame drawn
run() {
  dir=$work/$1
  mkdir -p "$dir/user"
  printf 'profile=restomod\npsx_dir=\n' > "$dir/user/port.cfg"
  printf 'render_scale=1\nformat=4:3\nview_ultra=0\n' > "$dir/user/restomod.cfg"
  gate_start
  TNFS_CAR_RATIO_DUMP="$dir/ratios" TNFS_AUTOPILOT=1 TNFS_WEATHER=clear TNFS_MIDDAY=1 TNFS_FRAMES="$5" TNFS_START_NODE="$4" TNFS_LIGHT_TIME="$3" SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy TNFS_PREF_DIR="$dir/pref" \
    timeout -k 5 300 "$bin" --data "$original" --user "$dir/user" --drive "$2" --node "$5" --screenshot "$dir/s.ppm" > "$dir/log" 2>&1
  rc=$?
  [ "$rc" -eq 0 ] || gate_note car_tunnel_light_game "the drive $1 did not end" "$rc" "$dir/log"
}
run long_day CY2 day 570 800 & run long_night CY2 night 570 800 & run short_day CY2 day 315 500 & run al1_night AL1 night 1575 400 & run tr3_dusk TR3 dusk 305 600 &
wait
status=0
# NAME OPEN_FROM OPEN_TO MID_FROM MID_TO MOUTH_FROM MOUTH_TO DARKER SPREAD_MIN SPREAD_MAX CAPPED: the light L of a node is the mean of its draws' (r + g + b) / 3.
# FLOOR: no draw of the middle nodes is below this light (0: not asked): by night the car between two lamps (0.21.0's lowest there: 0.28; with the lamps narrowed to their written reach it was 0.21).
# DARKER: inside's mean is at most this x the open road's (0: not asked). SPREAD_*: (max - min) / max over the middle nodes. CAPPED 1: no node of the tunnel above the open road's highest.
check() {
  awk -v name="$1" -v o0="$2" -v o1="$3" -v i0="$4" -v i1="$5" -v m0="$6" -v m1="$7" -v darker="$8" -v smin="$9" -v smax="${10}" -v capped="${11}" -v floor="${12:-0}" '
    { sum[$1] += ($2 + $3 + $4) / 3; draws[$1]++ }
    { l = ($2 + $3 + $4) / 3; if ($1 >= i0 && $1 <= i1 && (!seen || l < least)) { least = l; seen = 1 } }
    END {
      for (node in sum) {
        k = node + 0; v = sum[node] / draws[node]
        if (k >= o0 && k <= o1) { open += v; opens++; if (v > top) top = v }
        if (k >= i0 && k <= i1) { inside += v; if (!mids || v < lo) lo = v; if (v > hi) hi = v; mids++ }
        if (k >= m0 && k <= m1 && v > peak) peak = v
      }
      if (opens < 5 || mids < 4) { printf "FAIL %s: the drive did not reach the nodes (open %d, inside %d)\n", name, opens, mids; exit 1 }
      ratio = (inside / mids) / (open / opens); spread = hi > 0 ? (hi - lo) / hi : 0; bad = 0
      if (darker > 0 && ratio > darker) { printf "FAIL %s: the car inside is %.2f of the open road (at most %.2f)\n", name, ratio, darker; bad = 1 }
      if (spread < smin) { printf "FAIL %s: the car light does not change under the lamps (spread %.3f, at least %.3f)\n", name, spread, smin; bad = 1 }
      if (spread > smax) { printf "FAIL %s: the car blinks in an unlit tunnel (spread %.3f)\n", name, spread; bad = 1 }
      if (capped && peak > top + 0.01) { printf "FAIL %s: the car is brighter in the tunnel (%.3f) than on the open road (%.3f)\n", name, peak, top; bad = 1 }
      if (floor > 0 && least < floor) { printf "FAIL %s: the car between two lamps is %.3f (at least %.3f)\n", name, least, floor; bad = 1 }
      if (!bad) printf "ok %s: inside %.2f of the open road, spread %.3f\n", name, ratio, spread
      exit bad
    }' "$work/$1/ratios" 2> /dev/null || { [ -s "$work/$1/ratios" ] || { echo "FAIL $1: no car was drawn"; tail -5 "$work/$1/log"; }; status=1; }
}
check long_day 570 588 610 690 592 767 0.68 0.15 1 1
check long_night 570 588 610 690 592 767 0 0.15 1 0 0.27
check short_day 318 332 338 345 336 347 0.80 0 0.02 1
check al1_night 1578 1592 1599 1604 1596 1607 0.31 0 0.02 1
check tr3_dusk 308 322 332 347 328 351 0.31 0 0.02 1
exit $status
