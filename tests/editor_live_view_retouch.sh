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
run "$open,print-panels"
grep -q "Light photo" "$work/log" && fail "a track Retouch still has the Light photo: $(grep "Light photo" "$work/log")"
[ "$failures" = 0 ] && echo "editor_live_view_retouch: ok"
