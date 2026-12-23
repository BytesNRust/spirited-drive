#!/bin/bash
# port (#1254): in the Stock replay the pointer leaves no trail: the strip between the picture and the controls is not drawn
# every frame, so what the pointer covered there must be put back. The CD's demo replay is paused, a picture is taken with the
# pointer in the middle, the pointer goes along the strip and comes back: the two pictures are the same.
# TNFS_INPUT_SETTLE=1: the screen never stands still here.
# usage: replay_pointer_stock.sh TNFS REPO WORK [DATA]
set -u
TNFS=$1 REPO=$2 WORK=$3 DATA=${4:-$2/original}
RPL=$DATA/GAMEDATA/REPLAY/REPLAY1.RPL
[ -f "$RPL" ] || { echo "skip (no $RPL)"; exit 77; }
mkdir -p "$WORK"
WORK=$(mktemp -d "$WORK/run.XXXXXX")
trap 'rc=$?; if [ "$rc" -ne 0 ] && [ "${TNFS_KEEP_RUN:-0}" = 1 ]; then echo "kept: $WORK" >&2; else find "$WORK" -delete; fi' EXIT
mkdir -p "$WORK/mods" "$WORK/user" "$WORK/shots"
fail() { echo "FAIL: $1"; exit 1; }

printf 'profile=stock\n' > "$WORK/user/port.cfg"
# the pause button of the controls is at (419,462)
SCRIPT="0:WAIT:mark:replay_begin:40,1000:CLICK:419:462,1000:MOUSE:320:200,1000:SHOT:before,100:MOUSE:100:430,500:MOUSE:300:430"
SCRIPT="$SCRIPT,500:MOUSE:520:430,500:MOUSE:320:200,1000:SHOT:after,500:ESC"
env TNFS_REPLAY_EXIT=1 TNFS_RENDER_SCALE=1 TNFS_INPUT_CLICK_HOLD_MS=1500 TNFS_INPUT_SETTLE=1 TNFS_INPUT_SCRIPT="$SCRIPT" TNFS_SHOT_DIR="$WORK/shots" \
    SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy SDL_AUDIODRIVER=dummy TNFS_NO_SEND=1 \
    timeout -k 5 170 "$TNFS" --data "$DATA" --user "$WORK/user" --mods "$WORK/mods" --replay "$RPL" > "$WORK/run.out" 2>&1
rc=$?
LOG=$WORK/user/logs/spirited-drive.log
grep -a 'bad TNFS_INPUT_SCRIPT item' "$LOG" "$WORK/run.out" && fail "the script has a bad item"
[ "$rc" -eq 0 ] || fail "the replay did not end (status $rc): $(grep -a 'input script' "$LOG" | tail -2) $(tail -2 "$WORK/run.out")"

python3 - "$WORK/shots" <<'P' || fail "the pointer left a trail"
import sys
def picture(name):
    d = open(f"{sys.argv[1]}/{name}.ppm", "rb").read()
    head = d.split(b"\n", 3)
    assert head[0] == b"P6", head[0]
    w, h = map(int, head[1].split())
    assert (w, h) == (640, 480), (w, h)
    return head[3]
a, b = picture("before"), picture("after")
diff = [(i // 3 % 640, i // 3 // 640) for i in range(0, len(a), 3) if a[i:i + 3] != b[i:i + 3]]
if diff:
    xs, ys = [x for x, _ in diff], [y for _, y in diff]
    sys.exit(f"{len(diff)} pixels differ, x {min(xs)}..{max(xs)} y {min(ys)}..{max(ys)}")
P
echo "replay_pointer_stock: ok"
