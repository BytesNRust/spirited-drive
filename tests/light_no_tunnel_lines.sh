#!/bin/bash
# A light file with no `tunnel` line (only `snow`) or with lit halls over them leaves the road's own roof over its tunnels: a race in the rain on AL1 must not report roofed nodes the file leaves open.
# usage: light_no_tunnel_lines.sh TNFS REPO WORK [DATA]
set -u
TNFS=$1 REPO=$2 WORK=$3 DATA=${4:-$2/original}
mkdir -p "$WORK"
WORK=$(mktemp -d "$WORK/run.XXXXXX")
trap 'rc=$?; if [ "$rc" -ne 0 ] && [ "${TNFS_KEEP_RUN:-0}" = 1 ]; then echo "kept: $WORK" >&2; else find "$WORK" -delete; fi' EXIT
mkdir -p "$WORK/mods/track_light" "$WORK/user"
printf 'profile=restomod\nlight_effects=1\n' > "$WORK/user/port.cfg"
LOG="$WORK/user/logs/spirited-drive.log"
race() {   # the light file's text: a race on AL1 in the rain with it, until its light is made
    printf "$1" > "$WORK/mods/track_light/AL1.txt"
    rm -f "$LOG"
    env TNFS_FRAMES=100000 TNFS_WEATHER=rain SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy \
        "$TNFS" --data "$DATA" --user "$WORK/user" --mods "$WORK/mods" --drive AL1 --type 1 --car 2 > "$WORK/run.out" 2>&1 &
    GAME=$!
    for _ in $(seq 1 90); do   # the line of the made light comes after the wet zones are made
        grep -a -q "light_effects: AL1" "$LOG" 2>/dev/null && break
        kill -0 "$GAME" 2>/dev/null || break
        sleep 1
    done
    kill -9 "$GAME" 2>/dev/null
    wait "$GAME" 2>/dev/null
    grep -a -q "light_effects: AL1" "$LOG" || { echo "FAIL: the race did not start"; tail -5 "$LOG"; exit 1; }
    grep -a -q "track light: .*AL1.txt" "$LOG" || { echo "FAIL: the file was not read"; tail -5 "$LOG"; exit 1; }
}
race 'track AL1\nsnow 0\n'
if grep -a "wet zones: AL1: the road's own roof covers" "$LOG"; then echo "FAIL: the file took the roof off the road's tunnels"; exit 1; fi
# halls over the road's roofed nodes (1596..1607, 1836..1847) are dry, though the file's plain tunnel is elsewhere
race 'track AL1\ntunnel 100 150\ntunnel 1590 1615 lit\ntunnel 1830 1855 lit\n'
if grep -a "wet zones: AL1: the road's own roof covers" "$LOG"; then echo "FAIL: the halls are rained on"; exit 1; fi
echo PASS
