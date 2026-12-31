#!/bin/bash
# port: a paused saved Restomod replay is still: the smoke off the tyres at the start and the rain stay as they were, so two
# frames taken one after the other are the same. Then the replay is wound to its start (|<): on release the picture is that
# moment's, still again, and the play button plays on from it.
# usage: replay_still.sh TNFS REPO WORK [DATA]
set -u
TNFS=$1 REPO=$2 WORK=$3 DATA=${4:-$2/original}
[ -f "$DATA/SIMDATA/MISC/CL1.TRI" ] || { echo "skip (no CL1.TRI in $DATA)"; exit 77; }
mkdir -p "$WORK"
WORK=$(mktemp -d "$WORK/run.XXXXXX")
trap 'rc=$?; if [ "$rc" -ne 0 ] && [ "${TNFS_KEEP_RUN:-0}" = 1 ]; then echo "kept: $WORK" >&2; else find "$WORK" -delete; fi' EXIT
mkdir -p "$WORK/user" "$WORK/mods" "$WORK/shots"
. "$(dirname "$0")/gate_note.sh"   # which check failed, in the public CI log
fail() {
    echo "FAIL: $1"
    gate_note replay_still "$1" "${rc_run:-0}" "$WORK/run.out" "$WORK/user/logs/spirited-drive.log"
    [ ! -s "$WORK/check.err" ] || grep -a 'AssertionError' "$WORK/check.err" | sed 's/^/GATE-LOG: replay_still: /'
    exit 1
}

export TNFS_NO_SEND=1 TNFS_BANDS=0 TNFS_VERBOSE=1 TNFS_RENDER_SCALE=1 TNFS_TRACE_PLAYER=30 TNFS_INPUT_SETTLE=300 TNFS_INPUT_CLICK_HOLD_MS=300 \
    SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy SDL_AUDIODRIVER=dummy

# a Restomod race in the rain, given up from the pause menu: its Replay.rpl (the television cameras are a saved replay's)
printf 'profile=restomod\nlight_effects=1\nweather=rain\n' > "$WORK/user/port.cfg"
script="0:WAIT:mark:trace=30:120,0:WAIT:mark:trace=2400:240,0:ESC,0:WAIT:mark:race_menu:60,300:UP,300:ENTER,0:WAIT:mark:yes_no:60,300:Y,0:WAIT:mark:results=segment:120,300:ENTER,0:ELSE:ENTER:5,0:WAIT:mark:results=track:120,300:ENTER,0:WAIT:mark:results=best_totals:120,300:ENTER,0:ELSE:ENTER:5,0:WAIT:mark:screen=after_race:120,300:ENTER,0:ELSE:ENTER:5,0:WAIT:mark:music close:60"
env TNFS_AUTOPILOT=1 TNFS_LAPS=1 TNFS_CLOCK_RATE=8 TNFS_INPUT_SCRIPT="$script" timeout -k 5 300 "$TNFS" --data "$DATA" --user "$WORK/user" --mods "$WORK/mods" --drive CL1 --car 5 --type 1 > "$WORK/race.out" 2>&1 ||
    fail "the race ended with a bad status: $(tail -3 "$WORK/race.out")"
replay=$(find "$WORK/user" -iname 'replay.rpl' | head -1)
[ -n "$replay" ] || fail "the race kept no Replay.rpl"
cp "$replay" "$WORK/still.rpl"

# paused while the tyres still smoke (the panel's pause button, 419,462)
# the camera button (520,463) first: TV PAN stands by the road and has no easing, so a paused picture is exact
# A click on a playing replay never finds the screen still and goes after the settle cap: a short cap here, and the second pause
# waits for a tick of the replay, so no pause lands by the wall clock (the recording is 2400 ticks; at its end it starts over)
S="0:WAIT:mark:trace=30:120,0:CLICK:520:463,0:CLICK:419:462,4000:SHOT:a,700:SHOT:b,300:SHOT:c,300:CLICK:345:462"
# played on until the cars are at speed, paused again, then wound to the start (|<) and played
# after the wind the replay takes a few frames more to come to rest, and the script counts in milliseconds: a slow runner's first shot (d) can still
# be on the way there, so what must be still is the pair taken well after it (e, e2)
S="$S,0:WAIT:mark:trace=900:120,0:CLICK:419:462,1500:SHOT:g,700:SHOT:h,300:CLICK:166:459,4000:SHOT:d,4000:SHOT:e,700:SHOT:e2,300:CLICK:345:462,4000:SHOT:f,500:ESC"
gate_start
TNFS_INPUT_SETTLE_CAP_MS=1000 TNFS_REPLAY_EXIT=1 TNFS_INPUT_SCRIPT="$S" TNFS_SHOT_DIR="$WORK/shots" \
    timeout -k 5 290 "$TNFS" --data "$DATA" --user "$WORK/user" --mods "$WORK/mods" --replay "$WORK/still.rpl" > "$WORK/run.out" 2>&1
rc_run=$?
grep -aq "replay: camera pan" "$WORK/run.out" || fail "the camera button did not reach TV PAN"
LOG=$WORK/user/logs/spirited-drive.log
grep -a 'bad TNFS_INPUT_SCRIPT item' "$LOG" "$WORK/run.out" && fail "the script has a bad item"
for shot in a b c d e e2 f g h; do [ -f "$WORK/shots/$shot.ppm" ] || fail "no picture $shot: $(grep -a 'input script' "$LOG" | tail -2) $(tail -2 "$WORK/run.out")"; done
python3 - "$WORK/shots" 2>"$WORK/check.err" <<'P' || { cat "$WORK/check.err" >&2; fail "the paused replay is not right"; }
import sys
def view(name, x0, y0, x1, y1):
    d = open(f"{sys.argv[1]}/{name}.ppm", "rb").read().split(b"\n", 3)
    w = int(d[1].split()[0])
    return b"".join(d[3][(y * w + x0) * 3:(y * w + x1) * 3] for y in range(y0, y1))
def differ(a, b):   # how many pixels are not the same (a failure says it: a few thousand is the rain alone, most of the view is another picture)
    return sum(a[i:i + 3] != b[i:i + 3] for i in range(0, len(a), 3))
# the world only (the map's own marker below blinks): paused, at the start and later in the spray, nothing moves
for p, q in (("a", "b"), ("a", "c"), ("g", "h")):
    one, two = view(p, 0, 40, 640, 330), view(q, 0, 40, 640, 330)
    assert one == two, f"the paused replay's picture moves: {p} to {q}, {differ(one, two)} pixels"
# the road ahead (no HUD, no panel): the paused car is far down the road, the wound one stands on the grid
def changed(a, b):   # the share of pixels that differ: rain drops alone are a few in a hundred, another place is most of them
    return differ(a, b) * 3 / len(a)
assert changed(view("g", 100, 60, 540, 390), view("d", 100, 60, 540, 390)) > 0.25, "the picture still shows the old moment"
e, e2 = view("e", 0, 40, 640, 330), view("e2", 0, 40, 640, 330)
assert e == e2, f"the picture moves after winding: {differ(e, e2)} pixels"
assert view("f", 100, 60, 540, 390) != view("e", 100, 60, 540, 390), "the wound replay does not play on"
P
echo "replay_still: ok"
