#!/bin/sh
# The tweak's Check and Deliver > Game repo... make the tweak again off the window's thread: on a slow disk the window goes on drawing, the middle of it says so,
# and the answer is there once it ends.
# Needs the game's files (original/): skipped without them.
# usage: editor_tweak_check_slow.sh EDITOR REPO
. "$(dirname "$0")/editor_headless_common.sh"
repo=$2
[ -d "$repo/original/SIMDATA" ] || { echo "skip: no original/"; exit 77; }
export TNFS_STUDIO_PREFS="$work/prefs"
ws="$work/ws"
mkdir -p "$ws" "$work/prefs" "$work/art" "$work/r/core/formats"
cp -R "$repo/data" "$work/r/data" && cp "$repo/core/formats/car_paint.c" "$work/r/core/formats/car_paint.c"
run() { HOME="$work/home" "$editor" --workspace "$ws" --game "$work/no-game" --user "$work/u" --cd "$repo/original" --port-data "$work/r/data" --art-dir "$work/art" --frames 4 --steps "$1" >"$work/log" 2>&1; }
stopped() { grep -E "stopped( the window)? for ([4-9]|[1-9][0-9])" "$work/log"; }

run "ui-click:door_tweak,ui-click:tweak_tab_track,ui-click:tweak_row_CY1,ui-click:tweak_open,sun:120,30,70,save" || fail "no tweak to check: $(tail -5 "$work/log")"

# the panel's own making of the tweak (as it first shows) is off the window's thread too
TNFS_JOB_SLOW_MS=4000 TNFS_STATUS_STALLS=1 run "tweak-open-row:CY1,ui-hover:zip_preparing,0.5,patience:600,status" || fail "the Tweak panel over a slow disk: $(tail -5 "$work/log")"
stopped && fail "the window stopped drawing while the Tweak panel made the tweak"

TNFS_JOB_SLOW_MS=4000 TNFS_STATUS_STALLS=1 run "tweak-open-row:CY1,ui-click:tweak_check,ui-hover:zip_preparing,0.5,patience:60,print-check" || fail "Check over a slow disk: $(tail -5 "$work/log")"
grep -q '^check: No problems | green$' "$work/log" || fail "the bar does not say the tweak passed: $(grep check: "$work/log")"
stopped && fail "the window stopped drawing while the tweak was checked"

TNFS_JOB_SLOW_MS=4000 TNFS_STATUS_STALLS=1 run "tweak-open-row:CY1,ui-click:deliver,ui-click:tweak_apply,ui-hover:zip_preparing,0.5,patience:60,ui-click:tweak_confirm,ui-hover:zip_preparing,0.5,patience:60,status" || fail "Game repo... over a slow disk: $(tail -5 "$work/log")"
grep -q '^status: applied to the game repo' "$work/log" || fail "nothing says it was applied: $(grep status "$work/log")"
cmp -s "$work/r/data/track_light/CY1.txt" "$ws/tweaks/cy1-tweak/track_light/CY1.txt" || fail "the repo does not have the tweak's light file"
stopped && fail "the window stopped drawing while the tweak was applied"

[ "$failures" = 0 ] && echo "editor_tweak_check_slow: ok"
