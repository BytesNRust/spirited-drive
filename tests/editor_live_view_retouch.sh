#!/bin/sh
# The Live view of a track Retouch: the game draws the original track, and an edit of its light shows there without Save, as does the node picked on the slider.
# Needs the player's game files (original/): skipped without them.
# usage: editor_live_view_retouch.sh EDITOR GAME REPO
. "$(dirname "$0")/editor_headless_common.sh"
game=$2
repo=$3
[ -r "$repo/original/SIMDATA/MISC/AL1.TRI" ] || { echo "SKIP: no CD data"; exit 77; }
export TNFS_STUDIO_PREFS="$work/prefs"
ws="$work/ws"
mkdir -p "$ws" "$work/prefs" "$work/art"
run() { HOME="$work/home" "$editor" --workspace "$ws" --game "$game" --user "$work/u" --cd "$repo/original" --port-data "$repo/data" --art-dir "$work/art" --window 1440x900 --frames 6 --steps "$1" >"$work/log" 2>&1; }

open="ui-click:door_tweak,patience:10,ui-click:tweak_tab_track,ui-click:tweak_row_AL1,ui-click:tweak_open,patience:60,ui-click:step_Light,patience:10"
run "$open,live-wait,patience:10,live-wait,live-print,light-rows,light-bright:40,patience:5,live-wait,patience:10,live-wait,live-print,ui-at:live_along,0.5,patience:5,live-wait,patience:10,live-wait,live-print,ui-click:live_stop,patience:5" ||
    fail "Live view of a track Retouch: $(tail -5 "$work/log")"
sed -n 's/^live: //p' "$work/log" >"$work/live"
{ read -r first; read -r edited; read -r moved; } <"$work/live"
value() { echo "$2" | sed -n "s/.* $1=\([^ ]*\).*/\1/p"; }
case $first in "running picture=1 "*) ;; *) fail "started: $first" ;; esac
[ "$(value lights "$first")" = 1 ] || fail "the working light was not sent at the start: $first"
[ "$(value lights "$edited")" = 2 ] || fail "an edit of the light was not sent: $edited"
[ "$(value frames "$edited")" != "$(value frames "$first")" ] || fail "an edit drew no new picture: $edited"
[ "$(value node "$moved")" != "$(value node "$edited")" ] || fail "the slider did not move along the road: $moved"
[ "$(value lights "$moved")" = 2 ] || fail "moving along the road sent the light again: $moved"

grep -q "^light rows: node 0 made yes:" "$work/log" || fail "the Live view did not give the rows the game made: $(grep "^light rows" "$work/log")"
# after a change of the time of day the rows are the new time's, never the one before's (no edit needed)
run "$open,live-wait,patience:10,live-wait,light-rows,ui-click:time_A,patience:5,live-wait,patience:10,live-wait,light-rows,ui-click:live_stop,patience:5" ||
    fail "rows after a time change: $(tail -5 "$work/log")"
day=$(grep "^light rows:" "$work/log" | sed -n 1p)
dawn=$(grep "^light rows:" "$work/log" | sed -n 2p)
case $dawn in "light rows: node 0 made yes:"*) ;; *) fail "no rows for the new time: $dawn" ;; esac
[ "$day" != "$dawn" ] || fail "the old time's rows were kept after a time change: $dawn"
# to the night and back the game starts again by itself (the lamps' bulbs and the lit windows are painted as it loads), with the camera where it was; other changes of time do not start it
run "$open,live-wait,patience:10,live-wait,ui-span:live_picture,0.3,0.45,patience:5,live-wait,patience:10,live-wait,live-print,ui-click:time_C,patience:5,live-wait,patience:10,live-wait,live-print,ui-click:time_N,patience:5,live-wait,patience:10,live-wait,live-print,ui-click:time_B,patience:5,live-wait,patience:10,live-wait,live-print,ui-click:live_stop,patience:5" ||
    fail "a change to and from the night: $(tail -5 "$work/log")"
sed -n 's/^live: //p' "$work/log" >"$work/live"
{ read -r day; read -r dusk; read -r night; read -r back; } <"$work/live"
[ "$(value starts "$dusk")" = "$(value starts "$day")" ] || fail "a change from Day to Dusk started the game again: $dusk"
[ "$(value starts "$night")" != "$(value starts "$dusk")" ] || fail "a change to Night did not start the game again, its bulbs stay off: $night"
[ "$(value starts "$back")" != "$(value starts "$night")" ] || fail "a change from Night to Day did not start the game again: $back"
for line in "$night" "$back"; do
    case $line in "running picture=1 "*) ;; *) fail "not running after the new start: $line" ;; esac
    [ "$(value cam "$line") $(value yaw "$line") $(value eye "$line")" = "free $(value yaw "$day") $(value eye "$day")" ] || fail "the camera was not kept: $day / $line"
done

# the Night chosen in the Live view's own list stays, though the Track light window is at Day
run "$open,live-wait,patience:10,live-wait,ui-click:live_time,patience:5,ui-click:live_time_3,patience:5,live-wait,patience:10,live-wait,live-print,ui-click:live_stop,patience:5" ||
    fail "Night from the Live view's list: $(tail -5 "$work/log")"
night=$(sed -n 's/^live: //p' "$work/log")
[ "$(value time "$night") $(value starts "$night")" = "3 2" ] || fail "the Night of the Live view's list did not stay: $night"

run "$open,print-panels"
grep -q "Light photo" "$work/log" && fail "a track Retouch still has the Light photo: $(grep "Light photo" "$work/log")"
[ "$failures" = 0 ] && echo "editor_live_view_retouch: ok"
