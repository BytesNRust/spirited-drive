#!/bin/sh
# The headless --drive frame is the menus' race: under the light effects the menus keep the midday art at every time of day (only the light changes), so a
# capture without TNFS_MIDDAY must be the same frame as one with it. Without the light effects --drive keeps the exe's art (the golden frames).
# Needs the CD's data (original/): the test is only registered when it is there. usage: capture_like_menus.sh TNFS REPO WORK [DATA]
set -u
TNFS=$1 REPO=$2 WORK=$3 DATA=${4:-$2/original}
mkdir -p "$WORK"
WORK=$(mktemp -d "$WORK/run.XXXXXX")
trap 'rc=$?; if [ "$rc" -ne 0 ] && [ "${TNFS_KEEP_RUN:-0}" = 1 ]; then echo "kept: $WORK" >&2; else find "$WORK" -delete; fi' EXIT
mkdir -p "$WORK/lit" "$WORK/plain"
printf 'profile=restomod\nlight_effects=1\n' > "$WORK/lit/port.cfg"


shot() {   # user time name [extra env]
    user=$1 time=$2 name=$3
    shift 3
    env TNFS_AUTOPILOT=1 TNFS_FRAMES=1 TNFS_WEATHER=clear TNFS_VIEW=0 TNFS_LIGHT_TIME="$time" TNFS_START_NODE=70 SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy SDL_AUDIODRIVER=dummy "$@" \
        "$TNFS" --data "$DATA" --user "$WORK/$user" --drive CY1 --node 4 --screenshot "$WORK/$name.ppm" > "$WORK/$name.log" 2>&1 \
        || { cat "$WORK/$name.log" >&2; echo "FAIL: the $name run failed" >&2; exit 1; }
}

fail=0
for time in day dawn dusk night; do
    shot lit "$time" "$time"
    shot lit "$time" "$time-midday" TNFS_MIDDAY=1
    cmp -s "$WORK/$time.ppm" "$WORK/$time-midday.ppm" || { echo "FAIL: at $time --drive is not the menus' midday art" >&2; fail=1; }
done
shot lit day cd-art TNFS_MIDDAY=0
cmp -s "$WORK/day.ppm" "$WORK/cd-art.ppm" && { echo "FAIL: TNFS_MIDDAY=0 does not keep the CD's art" >&2; fail=1; }
shot plain day plain TNFS_LIGHT_EFFECTS=0
shot plain day plain-midday TNFS_LIGHT_EFFECTS=0 TNFS_MIDDAY=1
cmp -s "$WORK/plain.ppm" "$WORK/plain-midday.ppm" && { echo "FAIL: without the light effects --drive no longer takes the exe's art" >&2; fail=1; }
[ "$fail" = 0 ] && echo "capture_like_menus: ok"
exit $fail
