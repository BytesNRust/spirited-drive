#!/bin/bash
# A replay keeps a wheel's fine steering beside its words (race_replay_fine.h): the CD's replay with our trailers and no fine block plays as it did bare (an older file
# is unchanged); the same file with a fine block steers by it (the car's trace differs) and the same block plays the same race twice.
# A race recorded with a wheel value (TNFS_FINE_TEST, harness only) is saved with a fine block last (out_close), loads, and plays the same race twice; without the
# value the race saves no block. Replay.rpl and, for an added car, Replay.rpx are written by the same out_close.
# usage: replay_fine.sh TNFS REPO WORK [DATA]
set -u
TNFS=$1 REPO=$2 WORK=$3 DATA=${4:-$2/original}
RPL=$DATA/GAMEDATA/REPLAY/REPLAY1.RPL
[ -f "$RPL" ] || { echo "skip (no $RPL)"; exit 77; }
mkdir -p "$WORK"
WORK=$(mktemp -d "$WORK/run.XXXXXX")
trap 'rc=$?; if [ "$rc" -ne 0 ] && [ "${TNFS_KEEP_RUN:-0}" = 1 ]; then echo "kept: $WORK" >&2; else find "$WORK" -delete; fi' EXIT
mkdir -p "$WORK/mods" "$WORK/user"
fail() { echo "FAIL: $1"; exit 1; }
printf 'profile=restomod\n' > "$WORK/user/port.cfg"

make_files() {   # $1 the file with our neutral trailers, $2 the same with a fine block: human 0 steering hard left at every slot
    python3 - "$RPL" "$1" "$2" <<'P'
import struct, sys
d = open(sys.argv[1], "rb").read()
d += b"TNFSPNT1" + bytes([0xff] * 8)
d += b"TNFSSNW1" + bytes(8)
d += b"TNFSCND1" + bytes(16 - 8)
open(sys.argv[2], "wb").write(d)
slots = 0x1c20
vals = [-20000] * slots + [-32768] * slots
open(sys.argv[3], "wb").write(d + b"TNFSFIN1" + struct.pack("<%dh" % len(vals), *vals))
P
}

trace_of() {   # the replay file $1: its trace lines to tick $3 (600) into $2
    env TNFS_CLOCK_RATE=8 TNFS_REPLAY_EXIT=1 TNFS_BANDS=0 TNFS_VERBOSE=1 TNFS_TRACE_PLAYER=30 TNFS_INPUT_SETTLE=300 \
        TNFS_INPUT_SCRIPT="0:WAIT:mark:spray_v4=1:120,0:WAIT:mark:trace=${3:-600}:120,300:ESC" \
        SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy SDL_AUDIODRIVER=dummy \
        timeout -k 5 100 "$TNFS" --data "$DATA" --user "$WORK/user" --mods "$WORK/mods" --replay "$1" > "$WORK/out" 2>&1
    rc=$?
    [ "$rc" -eq 0 ] || fail "the replay of $1 did not end by itself (status $rc): $(tail -3 "$WORK/out")"
    grep -a "^trace 1 " "$WORK/out" | awk -v lim="${3:-600}" '{ t = $3; sub(":", "", t); if (t + 0 <= lim) print }' > "$2"   # to the tick the run waits for: how far it gets before Esc depends on the machine's speed
    [ "$(wc -l < "$2")" -ge 10 ] || fail "the replay of $1 traced $(wc -l < "$2") lines"
}

make_files "$WORK/old.rpl" "$WORK/fine.rpl"
trace_of "$RPL" "$WORK/bare.trace"
trace_of "$WORK/old.rpl" "$WORK/old.trace"
trace_of "$WORK/fine.rpl" "$WORK/fine1.trace"
trace_of "$WORK/fine.rpl" "$WORK/fine2.trace"
cmp -s "$WORK/bare.trace" "$WORK/old.trace" || fail "our trailers without a fine block changed the replay's race"
cmp -s "$WORK/fine1.trace" "$WORK/fine2.trace" || fail "the same fine replay played two races"
cmp -s "$WORK/old.trace" "$WORK/fine1.trace" && fail "the fine block did not steer the car"

# 4. recorded, saved, loaded: a race given up from the pause menu (the whole race to the results) with a wheel value on every word
user_race() {   # the harness value $1 ("" none): a race of the original's first car, given up; its Replay.rpl into $2 (none: the race kept none)
    rm -rf "$WORK/user" && mkdir -p "$WORK/user" && printf 'profile=restomod\n' > "$WORK/user/port.cfg"
    local script="0:WAIT:mark:spray_v4=1:120,0:WAIT:mark:trace=900:120,0:ESC,0:WAIT:mark:race_menu:60,300:UP,300:ENTER,0:WAIT:mark:yes_no:60,300:Y,0:WAIT:mark:results=circuit:120,300:ENTER,300:ENTER"
    env ${1:+TNFS_FINE_TEST=$1} TNFS_BANDS=0 TNFS_VERBOSE=1 TNFS_INPUT_SETTLE=300 TNFS_AUTOPILOT=1 TNFS_CLOCK_RATE=8 TNFS_LAPS=1 TNFS_TRACE_PLAYER=30 TNFS_INPUT_SCRIPT="$script" \
        SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy SDL_AUDIODRIVER=dummy \
        timeout -k 5 300 "$TNFS" --data "$DATA" --user "$WORK/user" --mods "$WORK/mods" --drive TR1 --car 5 --type 0 > "$WORK/race.out" 2>&1
    [ $? -eq 0 ] || fail "the race ended with a bad status: $(tail -3 "$WORK/race.out")"
    local kept; kept=$(find "$WORK/user" -iname 'replay.rpl' | head -1)
    [ -n "$kept" ] || fail "the race kept no Replay.rpl"
    cp "$kept" "$2"
}
user_race "" "$WORK/kept_plain.rpl"
tail -c 8 "$WORK/kept_plain.rpl" > /dev/null
grep -aq "TNFSFIN1" "$WORK/kept_plain.rpl" && fail "a race without a wheel value saved a fine block"
user_race 12000 "$WORK/kept_fine.rpl"
python3 - "$WORK/kept_fine.rpl" <<'P' || fail "the saved replay does not end with the fine block of the wheel value"
import struct, sys
d = open(sys.argv[1], "rb").read()
i = d.rfind(b"TNFSFIN1")
ok = i >= 0 and len(d) - i == 8 + 2 * 2 * 0x1c20
v = struct.unpack("<%dh" % (2 * 0x1c20), d[i + 8:]) if ok else ()
sys.exit(0 if ok and any(x == 12000 for x in v[:0x1c20]) else 1)
P
trace_of "$WORK/kept_fine.rpl" "$WORK/kept1.trace" 900
trace_of "$WORK/kept_fine.rpl" "$WORK/kept2.trace" 900
head -n 28 "$WORK/kept1.trace" > "$WORK/k1" && head -n 28 "$WORK/kept2.trace" > "$WORK/k2"   # a given-up race is short: past its end the replay's run goes on by the machine's speed
cmp -s "$WORK/k1" "$WORK/k2" || fail "the saved fine replay played two races"
trace_of "$WORK/kept_plain.rpl" "$WORK/plain.trace" 900
head -n 28 "$WORK/plain.trace" > "$WORK/p1"
[ "$(grep -vc "speed 0$" "$WORK/k1")" -ge 5 ] || fail "the recorded car never moved"
cmp -s "$WORK/p1" "$WORK/k1" && fail "the saved fine block did not steer the replay"
echo ok
