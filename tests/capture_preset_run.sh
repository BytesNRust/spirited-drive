#!/bin/sh
# tools/capture_preset.sh on one CD track: a 16:9 frame at render scale 2 (1708 x 960), Restomod's settings taken from the folder it wrote; a variable already set stays.
# Needs the CD's data (original/): the test is only registered when it is there. usage: capture_preset_run.sh TNFS REPO WORK [DATA]
set -u
TNFS=$1 REPO=$2 WORK=$3 DATA=${4:-$2/original}
mkdir -p "$WORK"
WORK=$(mktemp -d "$WORK/run.XXXXXX")
trap 'rc=$?; if [ "$rc" -ne 0 ] && [ "${TNFS_KEEP_RUN:-0}" = 1 ]; then echo "kept: $WORK" >&2; else find "$WORK" -delete; fi' EXIT
. "$REPO/tools/capture_preset.sh"
# the folder alone, for a test that names its own hour and camera: the same settings files, no variable set
(unset TNFS_VIEW TNFS_LIGHT_TIME TNFS_WEATHER TNFS_FRAMES; capture_preset_files "$WORK/files" && [ -z "${TNFS_VIEW+x}${TNFS_LIGHT_TIME+x}${TNFS_WEATHER+x}${TNFS_FRAMES+x}" ]) \
    && grep -qx 'profile=restomod' "$WORK/files/port.cfg" && grep -qx 'format=16:9' "$WORK/files/restomod.cfg" || { echo "FAIL: capture_preset_files" >&2; exit 1; }
TNFS_LIGHT_TIME=dusk
capture_preset "$WORK/user" || { echo "FAIL: capture_preset failed" >&2; exit 1; }
[ "$TNFS_LIGHT_TIME" = dusk ] && [ "$TNFS_VIEW" = 2 ] || { echo "FAIL: hour $TNFS_LIGHT_TIME, camera $TNFS_VIEW" >&2; exit 1; }
TNFS_VERBOSE=1 "$TNFS" --data "$DATA" --user "$WORK/user" --drive CY1 --node 4 --screenshot "$WORK/a.ppm" > "$WORK/log" 2>&1 || { cat "$WORK/log" >&2; echo "FAIL: the run failed" >&2; exit 1; }
size=$(head -2 "$WORK/a.ppm" | tail -1)
[ "$size" = "1708 960" ] || { echo "FAIL: the frame is $size, not 1708 960" >&2; exit 1; }
grep -a -q 'generated sky' "$WORK/log" || { echo "FAIL: no generated sky: not the menus' look" >&2; exit 1; }
echo "capture_preset_run: ok"
