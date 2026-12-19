#!/bin/bash
# A replay keeps a wheel's fine steering beside its words (race_replay_fine.h): the CD's replay with our trailers and no fine block plays as it did bare (an older file
# is unchanged); the same file with a fine block steers by it (the car's trace differs) and the same block plays the same race twice.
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

trace_of() {   # the replay file $1: its trace lines to tick 600 into $2
    env TNFS_CLOCK_RATE=8 TNFS_REPLAY_EXIT=1 TNFS_BANDS=0 TNFS_VERBOSE=1 TNFS_TRACE_PLAYER=30 TNFS_INPUT_SETTLE=300 \
        TNFS_INPUT_SCRIPT="0:WAIT:mark:spray_v4=1:120,0:WAIT:mark:trace=600:120,300:ESC" \
        SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy SDL_AUDIODRIVER=dummy \
        timeout -k 5 100 "$TNFS" --data "$DATA" --user "$WORK/user" --mods "$WORK/mods" --replay "$1" > "$WORK/out" 2>&1
    rc=$?
    [ "$rc" -eq 0 ] || fail "the replay of $1 did not end by itself (status $rc): $(tail -3 "$WORK/out")"
    grep -a "^trace 1 " "$WORK/out" | awk '{ t = $3; sub(":", "", t); if (t + 0 <= 600) print }' > "$2"   # to the tick the run waits for: how far it gets before Esc depends on the machine's speed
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
echo ok
