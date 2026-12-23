#!/bin/bash
# port: the in-race menu has its clicks, and so do the option screens opened from it (#1256). The log says which menu sound
# was asked for and whether a voice played it: a sound whose bank is not loaded is silent.
# Esc in a race, Down, Down to Audio, Enter, Down in the audio screen, Esc back, Esc to the race; then the menu again.
# usage: pause_menu_sounds.sh TNFS REPO WORK [DATA]
set -u
TNFS=$1 REPO=$2 WORK=$3 DATA=${4:-$2/original}
[ -f "$DATA/SIMDATA/MISC/AL1.TRI" ] || { echo "skip (no AL1.TRI in $DATA)"; exit 77; }
mkdir -p "$WORK"
WORK=$(mktemp -d "$WORK/run.XXXXXX")
trap 'rc=$?; if [ "$rc" -ne 0 ] && [ "${TNFS_KEEP_RUN:-0}" = 1 ]; then echo "kept: $WORK" >&2; else find "$WORK" -delete; fi' EXIT
mkdir -p "$WORK/user"
fail() { echo "FAIL: $1"; exit 1; }

printf 'profile=restomod\n' > "$WORK/user/port.cfg"
SCRIPT="0:WAIT:mark:race_keys:120,500:ESC,0:WAIT:mark:race_menu:60,500:DOWN,500:DOWN,500:ENTER,1500:DOWN,500:DOWN,500:ESC,1500:ESC,2000:ESC,1500:DOWN,0:WAIT:mark:walk_end:3"
env TNFS_NO_SEND=1 TNFS_INPUT_SETTLE=300 TNFS_INPUT_SCRIPT="$SCRIPT" SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy SDL_AUDIODRIVER=dummy \
    timeout -k 5 170 "$TNFS" --data "$DATA" --user "$WORK/user" --drive al1 --car 0 --racers 2 > "$WORK/run.out" 2>&1
LOG=$WORK/user/logs/spirited-drive.log
grep -a 'bad TNFS_INPUT_SCRIPT item' "$LOG" "$WORK/run.out" && fail "the script has a bad item"
grep -aq "WAIT mark:walk_end timed out" "$LOG" || fail "the walk did not end: $(grep -a 'input script' "$LOG" | tail -2) $(tail -2 "$WORK/run.out")"
# the race menu's own: moving and picking
sed -n '/^mark:race_menu/,/^mark:menu_voice=48/p' "$LOG" | grep -aq '^mark:menu_voice=47 played$' || fail "moving in the race menu is silent"
grep -aq '^mark:menu_voice=48 played$' "$LOG" || fail "picking in the race menu is silent"
# the audio screen opened from it
sed -n '/^mark:menu_voice=48/,$p' "$LOG" | grep -a '^mark:menu_voice=' | sed 1d | grep -q 'played$' || fail "the audio screen opened from the race is silent"
grep -a '^mark:menu_voice=' "$LOG" | grep -q silent && fail "a menu sound was asked for and not played"
# the menu's bank is loaded again the second time the menu opens, and no bank was refused
[ "$(grep -ac '^drive_audio: bank front_mw.bnk loaded' "$LOG")" -ge 2 ] || fail "the menu did not open a second time with its sounds"
grep -a '^drive_audio: bank .* not loaded' "$LOG" && fail "a sound bank was refused"
echo "pause_menu_sounds: ok"
