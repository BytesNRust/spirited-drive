#!/bin/bash
# A race with More traffic (thirteen cars) saves its replay as Replay.rpx with the cars past the ninth in its last block (race_replay_more.h), and the
# saved file loads with the same field and plays the same race twice. The race with the original traffic keeps the original's Replay.rpl and no block.
# A race of eight does the same with More (fourteen cars: the police and five of traffic) and has neither with the original's setting.
# usage: replay_more.sh TNFS REPO WORK [DATA [grid]]   (grid: the race of eight, a test of its own)
set -u
TNFS=$1 REPO=$2 WORK=$3 DATA=${4:-$2/original}
[ -f "$DATA/GAMEDATA/REPLAY/REPLAY1.RPL" ] || { echo "skip (no data in $DATA)"; exit 77; }
mkdir -p "$WORK"
WORK=$(mktemp -d "$WORK/run.XXXXXX")
trap 'rc=$?; if [ "$rc" -ne 0 ] && [ "${TNFS_KEEP_RUN:-0}" = 1 ]; then echo "kept: $WORK" >&2; else find "$WORK" -delete; fi' EXIT
mkdir -p "$WORK/mods" "$WORK/user"
fail() { echo "FAIL: $1"; exit 1; }

user_race() {   # the setting line $1, the race type ${3:-1}: a race given up from the pause menu; its kept replay's name into $KEPT, the file into $2
    rm -rf "${WORK:?}/user" && mkdir -p "$WORK/user" && printf 'profile=restomod\n' > "$WORK/user/port.cfg" && printf '%s\n' "$1" > "$WORK/user/restomod.cfg"
    local script="0:WAIT:mark:spray_v4=1:120,0:WAIT:mark:trace=900:120,0:ESC,0:WAIT:mark:race_menu:60,300:UP,300:ENTER,0:WAIT:mark:yes_no:60,300:Y,0:WAIT:mark:results=segment:120,300:ENTER,300:ENTER"
    env TNFS_NO_SEND=1 TNFS_BANDS=0 TNFS_VERBOSE=1 TNFS_INPUT_SETTLE=300 TNFS_AUTOPILOT=1 TNFS_CLOCK_RATE=8 TNFS_TRACE_PLAYER=30 TNFS_INPUT_SCRIPT="$script" \
        SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy SDL_AUDIODRIVER=dummy \
        timeout -k 5 300 "$TNFS" --data "$DATA" --user "$WORK/user" --mods "$WORK/mods" --drive AL1 --car 5 --type "${3:-1}" > "$WORK/race.out" 2>&1
    [ $? -eq 0 ] || fail "the race ended with a bad status: $(tail -3 "$WORK/race.out")"
    KEPT=$(find "$WORK/user" -iname 'replay.rp?' | head -1)
    [ -n "$KEPT" ] || fail "the race kept no replay"
    cp "$KEPT" "$2"
}

trace_of() {   # the replay file $1: its trace lines to tick 900 into $2, its field line checked
    env TNFS_NO_SEND=1 TNFS_CLOCK_RATE=8 TNFS_REPLAY_EXIT=1 TNFS_BANDS=0 TNFS_VERBOSE=1 TNFS_TRACE_PLAYER=30 TNFS_INPUT_SETTLE=300 \
        TNFS_INPUT_SCRIPT="0:WAIT:mark:spray_v4=1:120,0:WAIT:mark:trace=900:120,300:ESC" \
        SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy SDL_AUDIODRIVER=dummy \
        timeout -k 5 100 "$TNFS" --data "$DATA" --user "$WORK/user" --mods "$WORK/mods" --replay "$1" > "$WORK/out" 2>&1
    [ $? -eq 0 ] || fail "the replay of $1 did not end by itself: $(tail -3 "$WORK/out")"
    grep -a "^trace 1 " "$WORK/out" | awk '{ t = $3; sub(":", "", t); if (t + 0 <= 900) print }' | head -n 28 > "$2"
    [ "$(wc -l < "$2")" -ge 10 ] || fail "the replay of $1 traced $(wc -l < "$2") lines"
}

if [ "${5:-}" != grid ]; then
user_race traffic_amount=3 "$WORK/more.rpx"
case "$KEPT" in *.[rR][pP][xX]) ;; *) fail "More traffic kept $KEPT, not a .rpx" ;; esac
grep -a "race field" "$WORK/race.out" | grep -q "traffic 10" || fail "the race was not filled with ten traffic cars"
grep -aq "TNFSMOR1" "$WORK/more.rpx" || fail "the replay has no block of the cars past the ninth"
trace_of "$WORK/more.rpx" "$WORK/one.trace"
grep -a "race field" "$WORK/out" | grep -q "traffic 10" || fail "the replay was not filled with ten traffic cars"
trace_of "$WORK/more.rpx" "$WORK/two.trace"
cmp -s "$WORK/one.trace" "$WORK/two.trace" || fail "the same replay played two races"
[ "$(grep -vc "speed 0$" "$WORK/one.trace")" -ge 5 ] || fail "the recorded car never moved"
user_race traffic_amount=0 "$WORK/plain.rpl"
case "$KEPT" in *.[rR][pP][lL]) ;; *) fail "the original traffic kept $KEPT, not a .rpl" ;; esac
grep -aq "TNFSMOR1" "$WORK/plain.rpl" && fail "a race of nine cars saved the block"
else
user_race single_race_traffic=1 "$WORK/grid.rpx" 2
case "$KEPT" in *.[rR][pP][xX]) ;; *) fail "a race of eight with traffic kept $KEPT, not a .rpx" ;; esac
grep -a "race field" "$WORK/race.out" | grep -q "8 racers, police 1, traffic 5" || fail "the race of eight has no police and five of traffic: $(grep -a 'race field' "$WORK/race.out")"
trace_of "$WORK/grid.rpx" "$WORK/one.trace"
grep -a "race field" "$WORK/out" | grep -q "8 racers, police 1, traffic 5" || fail "the replay of the race of eight: $(grep -a 'race field' "$WORK/out")"
trace_of "$WORK/grid.rpx" "$WORK/two.trace"
cmp -s "$WORK/one.trace" "$WORK/two.trace" || fail "the same replay of the race of eight played two races"
user_race traffic_amount=3 "$WORK/eight.rpl" 2   # More is the head-to-head's: the single race stays the original's
grep -a "race field" "$WORK/race.out" | grep -q "8 racers, police 0, traffic 0" || fail "the original's race of eight: $(grep -a 'race field' "$WORK/race.out")"
case "$KEPT" in *.[rR][pP][lL]) ;; *) fail "the original race of eight kept $KEPT, not a .rpl" ;; esac
fi
echo ok
