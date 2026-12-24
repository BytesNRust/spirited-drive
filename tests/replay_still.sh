#!/bin/bash
# port: a paused Restomod replay is still: the smoke off the tyres at the start and the rain stay as they were, so two
# frames taken one after the other are the same.
# usage: replay_still.sh TNFS REPO WORK [DATA]
set -u
TNFS=$1 REPO=$2 WORK=$3 DATA=${4:-$2/original}
[ -f "$DATA/SIMDATA/MISC/CL1.TRI" ] || { echo "skip (no CL1.TRI in $DATA)"; exit 77; }
mkdir -p "$WORK"
WORK=$(mktemp -d "$WORK/run.XXXXXX")
trap 'rc=$?; if [ "$rc" -ne 0 ] && [ "${TNFS_KEEP_RUN:-0}" = 1 ]; then echo "kept: $WORK" >&2; else find "$WORK" -delete; fi' EXIT
mkdir -p "$WORK/user" "$WORK/mods" "$WORK/shots"
fail() { echo "FAIL: $1"; exit 1; }

printf 'profile=restomod\nlight_effects=1\nweather=rain\n' > "$WORK/user/port.cfg"
# a race off the line, then the pause menu's Replay; the replay is paused while the tyres still smoke (the panel's pause button, 419,462)
S="0:WAIT:mark:trace=30:120,0:WAIT:mark:trace=600:200,0:ESC,0:WAIT:mark:race_menu:60,300:DOWN,300:ENTER,0:WAIT:mark:replay_begin:60"
S="$S,4000:CLICK:419:462,1500:SHOT:a,700:SHOT:b,300:SHOT:c,500:ESC,0:WAIT:mark:walk_end:2"
env TNFS_NO_SEND=1 TNFS_BANDS=0 TNFS_VERBOSE=1 TNFS_RENDER_SCALE=1 TNFS_AUTOPILOT=1 TNFS_TRACE_PLAYER=30 TNFS_INPUT_SETTLE=300 \
    TNFS_INPUT_CLICK_HOLD_MS=300 TNFS_INPUT_SCRIPT="$S" TNFS_SHOT_DIR="$WORK/shots" SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy SDL_AUDIODRIVER=dummy \
    timeout -k 5 170 "$TNFS" --data "$DATA" --user "$WORK/user" --mods "$WORK/mods" --drive CL1 --car 5 --racers 4 > "$WORK/run.out" 2>&1
LOG=$WORK/user/logs/spirited-drive.log
grep -a 'bad TNFS_INPUT_SCRIPT item' "$LOG" "$WORK/run.out" && fail "the script has a bad item"
for shot in a b c; do [ -f "$WORK/shots/$shot.ppm" ] || fail "no picture $shot: $(grep -a 'input script' "$LOG" | tail -2) $(tail -2 "$WORK/run.out")"; done
cmp -s "$WORK/shots/a.ppm" "$WORK/shots/b.ppm" && cmp -s "$WORK/shots/a.ppm" "$WORK/shots/c.ppm" || fail "the paused replay's picture moves"
echo "replay_still: ok"
