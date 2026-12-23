#!/bin/bash
# port: the pause menu's Replay starts the replay and it stays. The key table is read before the menu opens, so the Esc that
# opened it must not be read again after it: the replay's controls take Esc as "back to the race".
# Esc in a race, Down to Replay, Enter; the log says when a replay begins and when the race goes on again.
# usage: pause_replay.sh TNFS REPO WORK [DATA]
set -u
TNFS=$1 REPO=$2 WORK=$3 DATA=${4:-$2/original}
[ -f "$DATA/SIMDATA/MISC/AL1.TRI" ] || { echo "skip (no AL1.TRI in $DATA)"; exit 77; }
mkdir -p "$WORK"
WORK=$(mktemp -d "$WORK/run.XXXXXX")
trap 'rc=$?; if [ "$rc" -ne 0 ] && [ "${TNFS_KEEP_RUN:-0}" = 1 ]; then echo "kept: $WORK" >&2; else find "$WORK" -delete; fi' EXIT
mkdir -p "$WORK/user"
fail() { echo "FAIL: $1"; exit 1; }

printf 'profile=restomod\n' > "$WORK/user/port.cfg"
SCRIPT="0:WAIT:mark:race_keys:120,500:ESC,0:WAIT:mark:race_menu:60,500:DOWN,500:ENTER,0:WAIT:mark:replay_begin:60,0:WAIT:mark:walk_end:5"
env TNFS_NO_SEND=1 TNFS_INPUT_SETTLE=300 TNFS_INPUT_SCRIPT="$SCRIPT" SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy SDL_AUDIODRIVER=dummy \
    timeout -k 5 170 "$TNFS" --data "$DATA" --user "$WORK/user" --drive al1 --car 0 --racers 2 > "$WORK/run.out" 2>&1
LOG=$WORK/user/logs/spirited-drive.log
grep -a 'bad TNFS_INPUT_SCRIPT item' "$LOG" "$WORK/run.out" && fail "the script has a bad item"
grep -aq "WAIT mark:walk_end timed out" "$LOG" || fail "the walk did not end: $(grep -a 'input script' "$LOG" | tail -2) $(tail -2 "$WORK/run.out")"
grep -aq "mark:replay_begin" "$LOG" || fail "the pause menu's Replay did not begin a replay"
grep -aq "mark:replay_to_end" "$LOG" && fail "the replay ended at once: the race went on"
echo "pause_replay: ok"
