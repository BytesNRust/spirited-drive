#!/bin/sh
# Restomod with Car Colours on paints the traffic by its masks: each car its own colour of the list, the same race the same colours; the police, Stock and
# Car Colours off are untouched. A car painted anew shows that paint through the race palette, as one painted at the start (not its file's indices).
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

race() {   # NAME PROFILE KEYS [TICKS]: the traffic's paint lines of a head-to-head, in $work/NAME.paint
    mkdir -p "$work/$1"
    echo "profile=$2" > "$work/$1/port.cfg"
    [ -z "$3" ] || printf '%b' "$3" > "$work/$1/$2.cfg"
    TNFS_AUTOPILOT=1 timeout -k 5 200 "$tnfs" --data "$orig" --user "$work/$1" --drive CY1 --racers 2 --type 1 --node "${4:-500}" --screenshot "$work/$1.ppm" >"$work/out" 2>"$work/err" ||
        fail "$1 did not race: $(tail -3 "$work/err")"
    grep "traffic_paint: " "$work/$1/logs/spirited-drive.log" | sed 's/^.*traffic_paint: //' > "$work/$1.paint"
}

race first restomod ""
awk '/body texels/ && !seen[$2]++' "$work/first.paint" > "$work/first.grid"   # as they line up: the ones that came back since are painted anew
painted=$(grep -c . "$work/first.grid")
[ "$painted" -ge 3 ] || fail "most of the 6 traffic cars are painted, got $painted: $(cat "$work/first.paint")"
[ "$(sed 's/.* painted \([0-9,]*\).*/\1/' "$work/first.grid" | sort -u | grep -c .)" -eq "$painted" ] || fail "two traffic cars of one race alike: $(cat "$work/first.grid")"
grep -qi copmust "$work/first.paint" && fail "the police car was painted"
grep -q " (0 body texels)" "$work/first.paint" && fail "a traffic car's masks painted nothing: $(cat "$work/first.paint")"

# a car of the road that is left behind and comes back ahead is another one: another colour (the player driven, far enough for the slots to come round)
race far restomod "" 6000
awk '/body texels/ { if (($2 in last) && last[$2] != $5) n++; last[$2] = $5 } END { exit n == 0 }' "$work/far.paint" || fail "no traffic car came back in another colour: $(cat "$work/far.paint")"

# each repaint is mapped into the race palette, and what the texels then show stays near what the car's own palette says (unmapped, it is noise)
repaints=$(awk '/body texels/ { if ($2 in seen) n++; seen[$2] = 1 } END { print n + 0 }' "$work/far.paint")
mapped=$(grep -c " mapped, off " "$work/far.paint")
[ "$repaints" -gt 0 ] && [ "$mapped" -ge "$repaints" ] || fail "$repaints traffic cars painted anew, $mapped mapped into the race palette"
awk '/ mapped, off / && $NF > 6 { print "FAIL: far from its own colours: " $0; bad = 1 } END { exit bad }' "$work/far.paint" >&2 || failures=$((failures + 1))

race again restomod ""
cmp -s "$work/first.paint" "$work/again.paint" || fail "the same race, other colours: $(diff "$work/first.paint" "$work/again.paint")"

race off restomod 'extra_liveries=0\n'
[ -s "$work/off.paint" ] && fail "Car Colours off still paints: $(cat "$work/off.paint")"
race stock stock ""
[ -s "$work/stock.paint" ] && fail "Stock paints the traffic: $(cat "$work/stock.paint")"

[ "$failures" -eq 0 ] && echo "traffic_colours_race: ok"
exit $((failures != 0))
