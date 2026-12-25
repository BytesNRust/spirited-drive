#!/bin/sh
# The time trial's ghost against the real binary and the CD data, the path a player takes: a lap driven (the harness's autopilot) and the race given up
# in the second keeps the lap's ghost and the replay; the next race of the track loads it, in the colour the lap was driven in whatever the player
# wears now, and the same drive lies exactly on it; hiding it changes nothing in the race; Stock neither records nor loads.
# usage: ghost_race.sh TNFS ORIGINAL_DIR. Exit 77 (skipped) without the CD's data.
set -u
tnfs=$1
orig=$2
[ -f "$orig/SIMDATA/CARSPECS/DVIPER.PBS" ] || { echo "skip: no CD in $orig"; exit 77; }
work=$(mktemp -d)
trap 'find "$work" -delete' EXIT
failures=0
fail() { echo "FAIL: $*" >&2; failures=$((failures + 1)); }
export SDL_VIDEO_DRIVER=dummy SDL_RENDER_DRIVER=software SDL_AUDIO_DRIVER=dummy SDL_AUDIODRIVER=dummy ASAN_OPTIONS=detect_leaks=0
log=$work/user/logs/spirited-drive.log

user_in() {
    [ -d "$work/user" ] && find "$work/user" -delete
    mkdir -p "$work/user" && echo "profile=$1" > "$work/user/port.cfg"
}
# colour N: the player's cars wear paint N from the next race on (2: the catalogue's first)
colour() { printf 'extra_liveries=1\ncar_paint=%s\n' "$1$1$1$1$1$1$1$1$1$1$1$1" >> "$work/user/restomod.cfg"; }
wears() { sed -n "s/^.*car_paint: slot $1 .* painted \\([0-9,]*\\) .*/\\1/p" "$log" | tail -1; }
# race LAPS SCRIPT [RATE]: a time trial on TR1, the race's clock RATE times as fast (8); the player's trace in $work/trace
race() {
    rm -f "$log"
    TNFS_NO_SEND=1 TNFS_CLOCK_RATE=${3:-8} TNFS_BANDS=0 TNFS_VERBOSE=1 TNFS_VIEW=0 TNFS_AUTOPILOT=1 TNFS_LAPS=$1 TNFS_TRACE_PLAYER=30 TNFS_INPUT_SETTLE=300 TNFS_INPUT_SCRIPT=$2 \
        timeout -k 5 300 "$tnfs" --data "$orig" --user "$work/user" --drive TR1 --type 0 >"$work/out" 2>"$work/err"
    rc=$?
    [ "$rc" -eq 0 ] || fail "a race ended with status $rc: $(tail -3 "$work/err")"
    sed -n 's/^\(trace 0 .*\) seed [0-9]*$/\1/p' "$work/out" > "$work/trace"   # each race has its own random seed
}
# Enter on each results screen once it has faded in, then on the after-race menu
through() {
    first=1
    for name in "$@"; do
        printf ',0:WAIT:mark:results=%s:120,300:ENTER' "$name"
        [ $first -eq 1 ] && printf ',300:ENTER'
        first=0
    done
    printf ',0:ELSE:ENTER:5,0:WAIT:mark:screen=after_race:120,300:ENTER,0:ELSE:ENTER:5,0:WAIT:mark:music close:60'
}
whole="0:WAIT:mark:ghost_lap=1:200$(through circuit best_totals)"
# the hotkey twice (the second only once the first has shown, and well after it: on a slow frame it would read as the first still held), then, the first lap done
# and its ghost seen in the mirror, given up from the pause menu. The ghost is behind for some two seconds of the race: at a slow rate, so that a loaded machine draws it
give_up="0:WAIT:mark:race_keys:90,300:G,0:WAIT:hidden:60,2000:G,0:WAIT:shown:60,0:WAIT:mark:ghost_lap=1:200,0:WAIT:in the mirror:60,0:ESC,0:WAIT:mark:race_menu:60,300:UP,300:ENTER,0:WAIT:mark:yes_no:60,300:Y$(through circuit)"

# 1. given up in lap 2: lap 1 is the ghost, with its replay
user_in restomod
colour 3
race 2 "$give_up" 2
driven=$(wears 0)
[ -n "$driven" ] || fail "the player's car was not painted: $(grep 'car colours' "$log")"
[ "$(wears 8)" = "$driven" ] || fail "with no ghost yet, its car is not in the player's colour: '$(wears 8)' not '$driven'"
[ -s "$work/user/ghosts/TR1.GHO" ] || fail "no ghost after a lap and a race given up"
grep -q "ghost: TR1.GHO saved, lap 1, .*replay kept" "$log" || fail "the log does not say lap 1 was saved with its replay: $(grep ghost "$log")"
cmp -s "$work/user/ghosts/TR1.GHR" "$work/user/replays/Replay.rpl" || fail "the ghost's replay is not the race's"
grep -q "ghost: in the mirror, lap 2" "$log" || fail "lap 2, begun at speed, left the ghost of lap 1 behind and the mirror did not show it: $(grep ghost "$log")"
grep -q "ghost: hidden" "$log" && grep -q "ghost: shown" "$log" || fail "G did not hide and show the ghost"
grep -q "^ghost=0$" "$work/user/restomod.cfg" 2>/dev/null && fail "the ghost shown again is still remembered as hidden"
cp "$work/user/ghosts/TR1.GHO" "$work/first.gho"

# 2. the same drive again: it lies on the ghost, and an equal time does not replace it
colour 4
race 1 "$whole"
[ "$(wears 0)" != "$driven" ] || fail "the player's new colour did not show: $(grep 'car colours' "$log")"
[ "$(wears 8)" = "$driven" ] || fail "the ghost is not in the colour its lap was driven in: '$(wears 8)' not '$driven'"
grep -q "ghost: TR1.GHO, best [1-9][0-9]* ticks .*car loaded" "$log" || fail "the ghost was not loaded: $(grep ghost "$log")"
grep -q "ghost: lap 1, at most 0 from the car" "$log" || fail "the recorded lap did not reproduce: $(grep 'ghost: lap' "$log")"
cmp -s "$work/user/ghosts/TR1.GHO" "$work/first.gho" || fail "an equal lap replaced the ghost"
cp "$work/trace" "$work/trace.shown"
[ -s "$work/trace.shown" ] || fail "no trace of the player"

# 3. hidden in Customize Spirited Drive, Driving (Options), by a click on its row, saved by both Dones: the same race to the tick
rm -f "$log"
click() { printf ',500:CLICK:%s:%s,0:WAIT:mark:screen=%s:60' "$1" "$2" "$3"; }
menus="0:ELSE:LEFT:1,0:WAIT:mark:movie=:60,300:ESC,0:WAIT:mark:screen=title:60,0:ELSE:LEFT:1,0:WAIT:mark:screen=game_mode:60"
menus="$menus$(click 310 215 name_box),300:TEXT:R,300:ENTER,0:WAIT:mark:screen=central:60$(click 215 450 options)$(click 100 392 extras)$(click 100 166 extras_driving)"
menus="$menus,500:CLICK:100:229$(click 100 455 extras),500:CLICK:100:455,0:WAIT:mark:options=shown:60,0:WAIT:mark:walk_end:1"
TNFS_NO_SEND=1 TNFS_VERBOSE=1 TNFS_INPUT_SETTLE=500 TNFS_INPUT_SCRIPT=$menus \
    timeout -k 5 300 "$tnfs" --data "$orig" --user "$work/user" >"$work/out" 2>"$work/err"
grep -q "WAIT mark:walk_end timed out" "$log" || fail "the walk to Customize did not come to its end: $(tail -3 "$log")"
[ "$(sed -n 's/^ghost=//p' "$work/user/restomod.cfg" | tail -1)" = 0 ] || fail "Ghost car, turned off in Customize, was not saved"
race 1 "$whole"
grep -q "ghost: TR1.GHO (hidden), " "$log" || fail "ghost=0 did not hide it: $(grep ghost "$log")"
grep -q "ghost: in the mirror" "$log" && fail "hidden, it was in the mirror"
cmp -s "$work/trace" "$work/trace.shown" || fail "the race differs with the ghost hidden: $(diff "$work/trace" "$work/trace.shown" | head -6)"

# 4. Stock: no ghost is read or written
user_in stock
race 1 "0:WAIT:mark:race_keys:90$(through circuit best_totals)"
[ -e "$work/user/ghosts" ] && fail "Stock wrote a ghost"
grep -q "ghost:" "$log" && fail "Stock has ghost lines: $(grep ghost: "$log")"

[ "$failures" -eq 0 ] && echo "ghost_race: ok"
exit $((failures > 0))
