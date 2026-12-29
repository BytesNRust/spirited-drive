#!/bin/bash
# The television cameras of a Restomod replay (tv_camera.h): a race recorded in Restomod plays with them by itself, the
# camera button goes on to the other shots and to the original's cameras, and whatever is watched the replay is the
# recorded race, tick by tick: the player's car and the race's random seed.
# A race recorded in Stock shows none of it.
# usage: replay_tv.sh TNFS REPO WORK [DATA]
set -u
TNFS=$1 REPO=$2 WORK=$3 DATA=${4:-$2/original}
[ -d "$DATA/GAMEDATA" ] || { echo "skip (no $DATA/GAMEDATA)"; exit 77; }
mkdir -p "$WORK/mods"
WORK=$(mktemp -d "$WORK/run.XXXXXX")
trap 'rc=$?; if [ "$rc" -ne 0 ] && [ "${TNFS_KEEP_RUN:-0}" = 1 ]; then echo "kept: $WORK" >&2; else find "$WORK" -delete; fi' EXIT
mkdir -p "$WORK/mods" "$WORK/user"
# a failure also says why in the public log: the run it was looking at (tests/gate_note.sh)
. "$REPO/tests/gate_note.sh"
rc=0 log=$WORK/none
fail() { echo "FAIL: $1"; gate_note replay_tv_flow "$1" "$rc" "$log"; exit 1; }
export TNFS_BANDS=0 TNFS_VERBOSE=1 TNFS_INPUT_SETTLE=300 TNFS_CLOCK_RATE=8 TNFS_TRACE_PLAYER=30 TNFS_RENDER_SCALE=1 TNFS_INPUT_CLICK_HOLD_MS=300 SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy SDL_AUDIODRIVER=dummy

ticks() {   # the lines of $2 for race $1 (0 recorded, 1 replayed) up to tick 600, each tick once (a replay begins again at its end)
    grep -a "^trace $1 " "$2" | sed "s/^trace $1 //" | awk '{ t = $1; sub(":", "", t); if (t + 0 <= 600 && !seen[t]++) print }'
}

record() {   # the mode $1: a race given up from the pause menu, its Replay.rpl into $2, what the race traced into $2.trace
    rm -rf "${WORK:?}/user" && mkdir -p "$WORK/user" && printf 'profile=%s\n' "$1" > "$WORK/user/port.cfg"
    local script="0:WAIT:mark:trace=30:120,0:WAIT:mark:trace=2400:200,0:ESC,0:WAIT:mark:race_menu:60,300:UP,300:ENTER,0:WAIT:mark:yes_no:60,300:Y,0:WAIT:mark:results=segment:120,300:ENTER,0:ELSE:ENTER:5,0:WAIT:mark:results=track:120,300:ENTER,0:WAIT:mark:results=best_totals:120,300:ENTER,0:ELSE:ENTER:5,0:WAIT:mark:screen=after_race:120,300:ENTER,0:ELSE:ENTER:5,0:WAIT:mark:music close:60"
    log="$WORK/race.out"; gate_start
    env TNFS_AUTOPILOT=1 TNFS_LAPS=1 TNFS_INPUT_SCRIPT="$script" timeout -k 5 300 "$TNFS" --data "$DATA" --user "$WORK/user" --mods "$WORK/mods" --drive CL1 --car 5 --type 1 > "$WORK/race.out" 2>&1
    rc=$?; [ "$rc" -eq 0 ] || fail "the race ended with a bad status: $(tail -3 "$WORK/race.out")"
    local kept; kept=$(find "$WORK/user" -iname 'replay.rpl' | head -1)
    [ -n "$kept" ] || fail "the race kept no Replay.rpl"
    cp "$kept" "$2"
    ticks 0 "$WORK/race.out" > "$2.trace"
}

watch() {   # the replay $1, the script's steps $2 between the start and tick 600: the log into $3.out, its trace into $3
    log="$3.out"; gate_start
    TNFS_REPLAY_EXIT=1 TNFS_INPUT_SETTLE=1 TNFS_INPUT_SCRIPT="0:WAIT:mark:trace=30:120,$2 0:WAIT:mark:trace=600:120,300:ESC" \
        timeout -k 5 100 "$TNFS" --data "$DATA" --user "$WORK/user" --mods "$WORK/mods" --replay "$1" > "$3.out" 2>&1
    rc=$?; [ "$rc" -eq 0 ] || fail "the replay of $1 did not end by itself: $(tail -3 "$3.out")"
    ticks 1 "$3.out" > "$3"
    [ "$(wc -l < "$3")" -ge 10 ] || fail "the replay of $1 traced $(wc -l < "$3") lines"
}

record restomod "$WORK/restomod.rpl"
watch "$WORK/restomod.rpl" "" "$WORK/tv"
grep -aq "replay: tv shot " "$WORK/tv.out" || fail "a Restomod replay did not start on the television cameras"

press="100:CLICK:520:463,"   # the panel's camera button
# the panel reads the button's name when it is next drawn: a press before that leaves a name never read, so each press waits for its name (classic has none)
named=
for label in "TV PAN" "TV FIXED" "HELI SIDE" "HELI FRONT"; do named="$named${press}0:WAIT:replay: button $label:60,"; done
watch "$WORK/restomod.rpl" "$named$press" "$WORK/classic"
for name in pan fixed heli-side heli-front classic; do
    grep -aq "replay: camera $name" "$WORK/classic.out" || fail "the camera button never reached $name: $(grep -a 'replay: camera' "$WORK/classic.out")"
done
for label in AUTO "TV PAN" "TV FIXED" "HELI SIDE" "HELI FRONT"; do
    grep -aq "replay: button $label\$" "$WORK/classic.out" || fail "the camera button never read $label: $(grep -a 'replay: button' "$WORK/classic.out")"
done
for watched in tv classic; do
    cmp -s "$WORK/restomod.rpl.trace" "$WORK/$watched" || fail "the race watched with the $watched cameras is not the recorded one: $(diff "$WORK/restomod.rpl.trace" "$WORK/$watched" | head -3)"
done

record stock "$WORK/stock.rpl"
watch "$WORK/stock.rpl" "$press" "$WORK/stock"
grep -aq "replay: tv \|replay: camera \|replay: button " "$WORK/stock.out" && fail "a Stock replay shows the television cameras"
echo OK
