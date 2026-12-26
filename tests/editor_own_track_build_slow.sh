#!/bin/sh
# Deliver > Zip of an own track builds it off the window's thread: on a slow disk the window goes on drawing, says it is building, and the zip is there once
# it ends.
# usage: editor_own_track_build_slow.sh EDITOR
. "$(dirname "$0")/editor_headless_common.sh"

export TNFS_STUDIO_PREFS="$work/prefs"
ws="$work/ws"
mkdir -p "$ws/tracks" "$work/prefs"
HOME="$work/home" "$editor" "$ws/tracks/alps" --user "$work/u" --frames 2 --save >"$work/log" 2>&1 || fail "the project was not made: $(tail -3 "$work/log")"

TNFS_JOB_SLOW_MS=4000 TNFS_STATUS_STALLS=1 HOME="$work/home" "$editor" "$ws/tracks/alps" --user "$work/u" --workspace "$ws" --frames 6 \
    --steps "ui-click:deliver,ui-click:track_build,ui-hover:build_waiting,0.5,status,print-messages" >"$work/log" 2>&1 || fail "Zip of an own track over a slow disk: $(tail -5 "$work/log")"
grep -q "built " "$work/log" || fail "no build was said: $(tail -5 "$work/log")"
ls "$ws/tracks/alps/build/"*.zip >/dev/null 2>&1 || fail "no zip was made: $(tail -5 "$work/log")"
grep -E "stopped( the window)? for ([4-9]|[1-9][0-9])" "$work/log" && fail "the window stopped drawing while the track was built"

[ "$failures" = 0 ] && echo "editor_own_track_build_slow: ok"
