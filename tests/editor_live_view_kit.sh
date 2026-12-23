#!/bin/sh
# The Live view of a whole track: a copy of a CD track and an imported one have the window too. Started, the game's picture in it, the camera moved along the road, the files
# changed and shown again with Show changes, stopped, nothing left. The copy needs the player's game files (original/): skipped without them.
# usage: editor_live_view_kit.sh EDITOR GAME TEST_IMPORT REPO
. "$(dirname "$0")/editor_headless_common.sh"
game=$2
import=$3
repo=$4
[ -r "$repo/original/SIMDATA/MISC/AL1.TRI" ] || { echo "SKIP: no CD data"; exit 77; }
ws="$work/ws"
mkdir -p "$ws/tracks" "$work/u"
run() { "$editor" --workspace "$ws" --user "$work/u" --game "$game" --cd "$repo/original" --port-data "$repo/data" --window 1440x900 --frames 6 "$@" >"$work/log" 2>&1; }

run --steps "ui-click:origin_clone,patience:10,ui-click:wizard_track,patience:5,ui-click:wizard_whole_track,patience:5,ui-click:wizard_base,patience:5,ui-click:wizard_base_0,patience:5,ui-click:wizard_name,patience:5,ui-text:My copy,patience:5,ui-click:wizard_create,patience:30" ||
    fail "Clone: $(tail -3 "$work/log")"
[ -f "$ws/tracks/my-copy/mod.ini" ] || fail "no copy made"

look="ui-focus:Live view,patience:5,ui-click:live_start,live-wait,patience:10,live-wait,live-print"
run "$ws/tracks/my-copy" --steps "$look,ui-at:live_along,0.5,patience:5,live-wait,live-print,ui-click:live_reload,patience:5,live-wait,patience:10,live-wait,live-print,ui-click:live_stop,patience:5,live-print" ||
    fail "Live view of a copy: $(tail -5 "$work/log")"
sed -n 's/^live: //p' "$work/log" >"$work/live"
[ "$(wc -l <"$work/live" | tr -d ' ')" = 4 ] || fail "four live lines expected: $(cat "$work/live")"
{ read -r first; read -r along; read -r again; read -r stopped; } <"$work/live"
case $first in "running picture=1 "*) ;; *) fail "started: $first" ;; esac
case $along in *" node=0 "*|*" node=-1 "*) fail "the camera did not move along the road: $along" ;; "running picture=1 "*) ;; *) fail "along: $along" ;; esac
[ "${along##* frames=}" != "${first##* frames=}" ] || fail "moving drew no new picture: $along"
case $again in "running picture=1 "*) ;; *) fail "shown again: $again" ;; esac
case $stopped in "off "*) ;; *) fail "stopped: $stopped" ;; esac
[ -z "$(find "$work/tmp" -maxdepth 1 -name 'studio-race-*')" ] || fail "the scratch folder is left behind"

mkdir "$work/disc"
"$import" --make "$work/disc" "$repo" >"$work/dir" 2>"$work/log" || fail "import: $(cat "$work/log")"
run "$(tr -d '\r' <"$work/dir")" --steps "$look,ui-click:live_stop" || fail "Live view of an import: $(tail -5 "$work/log")"
grep -q '^live: running picture=1 ' "$work/log" || fail "an imported track: $(grep '^live' "$work/log")"

[ "$failures" = 0 ] || exit 1
