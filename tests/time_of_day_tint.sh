#!/bin/bash
# port: the track screen's time of day tints the race's colours as the original's does (004471dc: the track, its sky, the scenery's models and the cars), in Stock too (#1262).
# TR1's morning is red 292/256, green 216/256, no blue at all; its midday is 255/256 each. `--drive --screenshot` takes the morning, TNFS_MIDDAY=1 the midday.
# usage: time_of_day_tint.sh TNFS REPO WORK [DATA]
set -u
TNFS=$1 REPO=$2 WORK=$3 DATA=${4:-$2/original}
[ -f "$DATA/SIMDATA/MISC/TR1INFO" ] || { echo "skip (no $DATA)"; exit 77; }
mkdir -p "$WORK"
WORK=$(mktemp -d "$WORK/run.XXXXXX")
trap 'rc=$?; if [ "$rc" -ne 0 ] && [ "${TNFS_KEEP_RUN:-0}" = 1 ]; then echo "kept: $WORK" >&2; else find "$WORK" -delete; fi' EXIT
mkdir -p "$WORK/mods" "$WORK/user"
fail() { echo "FAIL: $1"; exit 1; }
printf 'profile=stock\n' > "$WORK/user/port.cfg"

shoot() {   # shoot NAME [VAR=VALUE]
    local name=$1
    shift
    env TNFS_NO_SEND=1 "$@" SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy SDL_AUDIODRIVER=dummy \
        timeout -k 5 60 "$TNFS" --data "$DATA" --user "$WORK/user" --mods "$WORK/mods" --drive TR1 --screenshot "$WORK/$name.ppm" > "$WORK/$name.out" 2>&1 ||
        fail "$name: no picture: $(tail -2 "$WORK/$name.out")"
}
shoot morning
shoot midday TNFS_MIDDAY=1

python3 - "$WORK" <<'P' || fail "the time of day's tint"
import sys
def picture(name):
    d = open(f"{sys.argv[1]}/{name}.ppm", "rb").read()
    head = d.split(b"\n", 3)
    assert head[0] == b"P6", head[0]
    w, h = map(int, head[1].split())
    return w, h, head[3]
def blue_share(name):   # of the colours' sum, over the whole picture
    w, h, p = picture(name)
    r, g, b = sum(p[0::3]), sum(p[1::3]), sum(p[2::3])
    share = b / (r + g + b)
    print(f"{name} {w}x{h}: red {r}, green {g}, blue {b}: {share:.3f} of it blue")
    return share
morning, midday = blue_share("morning"), blue_share("midday")
sys.exit(0 if morning < midday * 0.5 else 1)
P
echo "ok"
