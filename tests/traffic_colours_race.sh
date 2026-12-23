#!/bin/sh
# Restored Mod with Car Colours on paints the traffic by its masks: each car its own colour of the list, the same race the same colours; the police, Stock and
# Car Colours off are untouched.
# usage: traffic_colours_race.sh TNFS ORIGINAL_DIR
set -u
tnfs=$1
orig=$2
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
failures=0
fail() { echo "FAIL: $*" >&2; failures=$((failures + 1)); }
export SDL_VIDEODRIVER=dummy SDL_RENDER_DRIVER=software SDL_AUDIODRIVER=dummy TNFS_NO_SEND=1 TNFS_VERBOSE=1

[ -f "$orig/SIMDATA/MISC/CY1.TRI" ] || { echo "skip: no CY1.TRI"; exit 77; }

race() {   # NAME PROFILE KEYS: the traffic's paint lines of a head-to-head, in $work/NAME.paint
    mkdir -p "$work/$1"
    echo "profile=$2" > "$work/$1/port.cfg"
    [ -z "$3" ] || printf '%b' "$3" > "$work/$1/$2.cfg"
    timeout -k 5 200 "$tnfs" --data "$orig" --user "$work/$1" --drive CY1 --racers 2 --type 1 --node 500 --screenshot "$work/$1.ppm" >"$work/out" 2>"$work/err" ||
        fail "$1 did not race: $(tail -3 "$work/err")"
    grep "traffic_paint: " "$work/$1/logs/spirited-drive.log" | sed 's/^.*traffic_paint: //' > "$work/$1.paint"
}

race first restomod ""
painted=$(grep -c . "$work/first.paint")
[ "$painted" -ge 3 ] || fail "most of the 6 traffic cars are painted, got $painted: $(cat "$work/first.paint")"
[ "$(sed 's/.* painted \([0-9,]*\).*/\1/' "$work/first.paint" | sort -u | grep -c .)" -eq "$painted" ] || fail "two traffic cars of one race alike: $(cat "$work/first.paint")"
grep -qi copmust "$work/first.paint" && fail "the police car was painted"
grep -q " (0 body texels)" "$work/first.paint" && fail "a traffic car's masks painted nothing: $(cat "$work/first.paint")"

race again restomod ""
cmp -s "$work/first.paint" "$work/again.paint" || fail "the same race, other colours: $(diff "$work/first.paint" "$work/again.paint")"

race off restomod 'extra_liveries=0\n'
[ -s "$work/off.paint" ] && fail "Car Colours off still paints: $(cat "$work/off.paint")"
race stock stock ""
[ -s "$work/stock.paint" ] && fail "Stock paints the traffic: $(cat "$work/stock.paint")"

[ "$failures" -eq 0 ] && echo "traffic_colours_race: ok"
exit $((failures != 0))
