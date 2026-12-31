#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# light_ab.sh BUILD [OUT_DIR]: the same race and frame with the light engine 1 (the old light) and 2 (TNFS_LIGHT_ENGINE), in Restomod, headless.
# Per track: both pictures (TRACK_1.ppm, TRACK_2.ppm), how many pixels differ (TRACK_diff.png marks them) and each engine's frame time:
# the lowest p50 of TNFS_FRAME_TIMES in REPEAT runs, the two engines taken in turns (a loaded machine only adds time). Exit 0 all identical, 1 some differ, 2 something failed.
#   TRACKS=...  (default: the 16)     TICKS=400 (the race tick of the picture)     FRAMES=200 (frames timed, the last ticks)     REPEAT=3
# The setup is tools/capture_preset.sh's; a TNFS_VIEW, TNFS_WEATHER, TNFS_LIGHT_TIME, TNFS_SCREEN... in the environment replaces its value, for both engines alike.
# DATA: $TNFS_DATA or $PWD/original. POSIX sh and python3 (tools/png_diff.py), so it runs on any of the machines.
set -u
build=${1:?usage: light_ab.sh BUILD [OUT_DIR]}
here=$(cd "$(dirname "$0")" && pwd -P)
. "$here/capture_preset.sh"   # the one setup of a capture, for both engines alike
bin=$(cd "$build" 2>/dev/null && pwd -P)/tnfs
data=${TNFS_DATA:-$PWD/original}
[ -x "$bin" ] || { echo "light_ab.sh: no tnfs in $build" >&2; exit 2; }
[ -d "$data" ] || { echo "light_ab.sh: no data in $data" >&2; exit 2; }
out=${2:-$(mktemp -d "${TMPDIR:-/tmp}/light_ab.XXXXXX")}
mkdir -p "$out" || exit 2
out=$(cd "$out" && pwd -P)

TRACKS=${TRACKS:-AL1 AL2 AL3 CL1 CL2 CL3 CY1 CY2 CY3 TR1 TR2 TR3 TR4 TR5 TR6 TR7}
TICKS=${TICKS:-400}
FRAMES=${FRAMES:-200}
REPEAT=${REPEAT:-3}

# one run: render TRACK ENGINE; leaves TRACK_ENGINE.ppm, TRACK_ENGINE.log and the p50 in $p50
render() {
    r_dir=$out/run_$1_$2
    rm -rf "${r_dir:?}"
    rm -f "$out/$1_$2.ppm"
    mkdir -p "$r_dir/user" "$r_dir/mods/user" "$r_dir/pref" || return 1
    capture_preset "$r_dir/user" || return 1
    env TNFS_PREF_DIR="$r_dir/pref" TNFS_LIGHT_ENGINE="$2" TNFS_FRAME_TIMES=1 TNFS_FRAMES="$FRAMES" \
        "$bin" --data "$data" --user "$r_dir/user" --mods "$r_dir/mods" --drive "$1" --entry "$TICKS" --screenshot "$out/$1_$2.ppm" >"$out/$1_$2.log" 2>&1
    [ -s "$out/$1_$2.ppm" ] || { why="no picture with engine $2 (see $out/$1_$2.log)"; return 1; }
    # the engine that really ran, from the game's own line (its output or its log file): without it the two pictures would compare one light with itself
    grep -rq "light engine: $2" "$out/$1_$2.log" "$r_dir" || { why="this build does not say «light engine: $2»"; return 1; }
    p50=$(sed -n 's/^total .* p50 \([0-9]*\) us.*/\1/p' "$out/$1_$2.log" | head -n 1)
    [ -n "$p50" ] || { why="no frame times with engine $2 (see $out/$1_$2.log)"; return 1; }
    rm -rf "${r_dir:?}"
}

# the lowest of the numbers given
lowest() { printf '%s\n' "$@" | sort -n | head -n 1; }

tracks=0 differ=0 failed=0
for track in $TRACKS; do
    tracks=$((tracks + 1))
    why= times1= times2= i=0
    while [ "$i" -lt "$REPEAT" ]; do
        render "$track" 1 || break
        times1="$times1 $p50"
        render "$track" 2 || break
        times2="$times2 $p50"
        i=$((i + 1))
    done
    if [ -z "$why" ]; then
        count=$(python3 "$here/png_diff.py" "$out/${track}_1.ppm" "$out/${track}_2.ppm" "$out/${track}_diff.png" 2>&1)
        [ $? -le 1 ] || why=$count
    fi
    if [ -n "$why" ]; then
        echo "$track: FAILED: $why"
        failed=$((failed + 1))
        continue
    fi
    # shellcheck disable=SC2086
    echo "$track: $count pixels differ, frame p50 1: $(lowest $times1) us, 2: $(lowest $times2) us"
    if [ "$count" = 0 ]; then rm -f "$out/${track}_diff.png"; else differ=$((differ + 1)); fi
done

echo "light_ab.sh: $tracks tracks, $differ differ, $failed failed (pictures in $out)"
[ "$failed" -eq 0 ] || exit 2
[ "$differ" -eq 0 ] || exit 1
exit 0
