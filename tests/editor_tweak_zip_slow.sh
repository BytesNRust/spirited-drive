#!/bin/sh
# Deliver > Zip of the tweak is made off the window's thread: on a slow disk the window goes on drawing, the middle of it says so, and the zip is there once
# it ends.
# Needs the game's files (original/): skipped without them.
# usage: editor_tweak_zip_slow.sh EDITOR REPO
. "$(dirname "$0")/editor_headless_common.sh"
repo=$2
[ -f "$repo/original/SIMDATA/MISC/AL1.TRI" ] || [ -d "$repo/original/SIMDATA" ] || { echo "skip: no original/"; exit 77; }
export TNFS_STUDIO_PREFS="$work/prefs"
ws="$work/ws"
mkdir -p "$ws" "$work/prefs" "$work/art"
run() { HOME="$work/home" "$editor" --workspace "$ws" --game "$work/no-game" --user "$work/u" --cd "$repo/original" --port-data "$repo/data" --art-dir "$work/art" --frames 4 --steps "$1" >"$work/log" 2>&1; }

open="ui-click:door_tweak,ui-click:tweak_tab_track,ui-click:tweak_row_CY1,ui-click:tweak_open"
TNFS_JOB_SLOW_MS=4000 TNFS_STATUS_STALLS=1 run "$open,sun:120,30,70,save,ui-click:deliver,ui-click:tweak_pack,ui-hover:zip_preparing,0.5,patience:60,status,print-messages" || fail "Zip of the tweak over a slow disk: $(tail -5 "$work/log")"
grep -q "pack zip: " "$work/log" || fail "no zip was said: $(tail -5 "$work/log")"
[ -f "$ws/tweaks/cy1-tweak/build/cy1-tweak.zip" ] || fail "no zip was made: $(tail -5 "$work/log")"
grep -E "stopped( the window)? for ([4-9]|[1-9][0-9])" "$work/log" && fail "the window stopped drawing while the tweak was zipped"

[ "$failures" = 0 ] && echo "editor_tweak_zip_slow: ok"
