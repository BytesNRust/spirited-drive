#!/bin/sh
# The Live view window as a modder uses it: started on an open track, the game's picture in it, a point raised and shown, the light made again, stopped, nothing left.
# usage: editor_live_view_panel.sh EDITOR GAME REPO
. "$(dirname "$0")/editor_headless_common.sh"
game=$2
repo=$3
[ -r "$repo/original/SIMDATA/MISC/AL1.TRI" ] || { echo "SKIP: no CD data"; exit 77; }
ws="$work/ws"
mkdir -p "$ws/tracks"
run() { "$editor" --workspace "$ws" --user "$work/u" --game "$game" --cd "$repo/original" --port-data "$repo/data" --frames 6 "$@" >"$work/log" 2>&1; }

run "$ws/tracks/loop" --save || fail "New track: $(cat "$work/log")"
run "$ws/tracks/loop" --steps 'ui-focus:Live view,patience:5,ui-click:live_start,live-wait,live-print,height:3,8,live-wait,live-print,ui-click:live_stop,patience:5,live-print' \
    || fail "Live view: $(tail -5 "$work/log")"
[ "$(grep -c '^live: ' "$work/log")" = 3 ] || fail "three live lines expected: $(grep '^live' "$work/log")"
sed -n 's/^live: //p' "$work/log" > "$work/live"
{ read -r first; read -r moved; read -r stopped; } < "$work/live"
case $first in "running picture=1 sent=0 settled=0 "*) ;; *) fail "started: $first" ;; esac
case $moved in "running picture=1 sent=1 settled=1 "*) ;; *) fail "a raised point: $moved" ;; esac
case $stopped in "off "*) ;; *) fail "stopped: $stopped" ;; esac
[ -z "$(find "$work/tmp" -maxdepth 1 -name 'studio-race-*')" ] || fail "the scratch folder is left behind"

exit $failures
