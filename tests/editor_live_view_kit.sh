#!/bin/sh
# The Live view of a whole track: a copy of a CD track and an imported one have the window too. Started, the game's picture in it, the camera moved along the road, turned and wheeled with the mouse, the files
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
# the mouse moves the camera here as on a track drawn in Studio: a drag turns it (no click), it stays free along the road, and Follow the point goes back
run "$ws/tracks/my-copy" --steps "$look,ui-span:live_picture,0.3,0.45,live-wait,patience:10,live-wait,live-print,ui-at:live_along,0.5,patience:5,live-wait,patience:10,live-wait,live-print,ui-wheel:live_picture,2,live-wait,patience:10,live-wait,live-print,ui-click:live_follow,live-wait,patience:10,live-wait,live-print,ui-click:live_stop,patience:5" ||
    fail "Camera on a copy: $(tail -5 "$work/log")"
sed -n 's/^live: //p' "$work/log" >"$work/live"
{ read -r _; read -r turned; read -r moved; read -r closer; read -r followed; } <"$work/live"
case $turned in *" cam=free picks=0 "*) ;; *) fail "a drag turns the camera: $turned" ;; esac
case $moved in *" cam=free "*) ;; *) fail "the camera stays free along the road: $moved" ;; esac
[ "${moved##* frames=}" != "${turned##* frames=}" ] || fail "moving the free camera along drew no new picture: $moved"
case $closer in *" cam=free "*) ;; *) fail "the wheel: $closer" ;; esac
[ "${closer##* frames=}" != "${moved##* frames=}" ] || fail "the wheel drew no new picture: $closer"
case $followed in *" cam=follow "*) ;; *) fail "back to the road: $followed" ;; esac
[ "${followed##* frames=}" != "${closer##* frames=}" ] || fail "Follow drew no new picture: $followed"

# Shift and the wheel go along the road's middle, a node a notch (a Mac sends it sideways); a stage stops at its ends. From a free camera it goes back behind the node first. The wheel alone still zooms.
step="live-wait,patience:10,live-wait,live-print"
run "$ws/tracks/my-copy" --steps "$look,ui-wheel-shift:live_picture,1,$step,ui-wheel-mac:live_picture,2,$step,ui-wheel-shift:live_picture,-1,$step,ui-wheel-shift:live_picture,-9,$step,ui-span:live_picture,0.3,0.45,$step,ui-wheel-shift:live_picture,1,$step,ui-wheel:live_picture,1,$step,ui-click:live_stop,patience:5" ||
    fail "Rail on a copy: $(tail -5 "$work/log")"
sed -n 's/^live: //p' "$work/log" >"$work/live"
{ read -r _; read -r one; read -r three; read -r two; read -r first; read -r free; read -r on; read -r zoom; } <"$work/live"
on_road() { case $1 in *" cam=follow "*" node=$2 "*) ;; *) fail "$3: $1" ;; esac; }
on_road "$one" 1 "Shift and the wheel up"
on_road "$three" 3 "two notches as a Mac sends them"
on_road "$two" 2 "Shift and the wheel down"
on_road "$first" 0 "the start of a stage"
case $free in *" cam=free "*) ;; *) fail "a drag turns the camera: $free" ;; esac
on_road "$on" 1 "from the free camera"
case $zoom in *" cam=free "*) ;; *) fail "the wheel alone zooms: $zoom" ;; esac

# a right drag moves the free camera without turning it; the slider takes the car (shown) to the point with the camera still free
run "$ws/tracks/my-copy" --steps "$look,ui-click:live_show_car,live-wait,ui-wheel:live_picture,1,live-wait,patience:10,live-wait,live-print,ui-rspan:live_picture,0.3,0.6,live-wait,patience:20,live-wait,live-print,ui-at:live_along,0.5,patience:5,live-wait,patience:20,live-wait,live-print,ui-click:live_stop,patience:5" ||
    fail "Pan on a copy: $(tail -5 "$work/log")"
sed -n 's/^live: //p' "$work/log" >"$work/live"
{ read -r _; read -r free; read -r panned; read -r there; } <"$work/live"
value() { echo "$2" | sed -n "s/.* $1=\([^ ]*\) .*/\1/p"; }
case $panned in *" cam=free picks=0 "*) ;; *) fail "a right drag on a copy: $panned" ;; esac
[ "$(value eye "$panned")" != "$(value eye "$free")" ] || fail "a right drag did not move the camera: $panned"
[ "$(value yaw "$panned")" = "$(value yaw "$free")" ] || fail "a right drag turned the camera: $panned"
case $there in *" cam=free "*) ;; *) fail "the camera stays free: $there" ;; esac
[ "$(value stands "$there")" != "$(value stands "$panned")" ] || fail "the car stayed at the point before: $there"

# Rally: the copy has the CD's rally art, so the view starts again in it, at the same place of the road
run "$ws/tracks/my-copy" --steps "$look,ui-at:live_along,0.5,patience:5,live-wait,patience:10,live-wait,live-print,ui-click:live_rally,patience:10,live-wait,patience:10,live-wait,live-print" ||
    fail "Rally on a copy: $(tail -5 "$work/log")"
sed -n 's/^live: //p' "$work/log" >"$work/live"
{ read -r _; read -r day; read -r rally; } <"$work/live"
node=$(echo "$day" | sed -n 's/.* \(node=[^ ]*\) .*/\1/p')
case $day in "running picture=1 "*" rally=0 "*) ;; *) fail "before Rally: $day" ;; esac
case $rally in "running picture=1 "*" $node "*" rally=1 "*) ;; *) fail "Rally: $rally, before: $day" ;; esac

# The panel's size: the line under it is dragged (the bottom row's top edge, y=628 in a 1440x900 window) and the size stays through the other steps; Reset layout gives it back
size="ui-rect:live_picture"
back="ui-focus:Live view,patience:30,live-wait,$size"
run "$ws/tracks/my-copy" --steps "$look,$size,win-drag:700,628,700,750,patience:10,live-wait,$size,ui-click:step_Edges and scenery,patience:10,$back,ui-click:step_Card,patience:10,$back,reset-layout,layout-settled:600,patience:10,$back,ui-click:live_stop,patience:5" ||
    fail "The panel's size: $(tail -5 "$work/log")"
sed -n 's/^ui rect: live_picture [0-9]* [0-9]* //p' "$work/log" >"$work/sizes"
{ read -r as_made; read -r dragged; read -r scenery; read -r card; read -r reset; } <"$work/sizes"
[ "${dragged#* }" -gt "${as_made#* }" ] || fail "dragging the line down did not make the picture bigger: $as_made -> $dragged"
[ "${scenery#* }" -gt "${as_made#* }" ] || fail "the size was lost on another step (its side column takes width): $dragged -> $scenery"
[ "$card" = "$dragged" ] || fail "the size was lost coming back: $dragged -> $card"
[ "$reset" = "$as_made" ] || fail "Reset layout did not give the size back: $as_made -> $reset"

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

# the Light step has the Live view beside Track light, and the light being edited goes to it without Save
run "$ws/tracks/my-copy" --steps 'ui-click:step_Light,patience:10,print-panels,ui-focus:Live view,patience:5,ui-click:live_start,live-wait,patience:10,live-wait,live-print,light-bright:40,patience:5,live-wait,patience:10,live-wait,live-print,ui-click:live_stop,patience:5' ||
    fail "Live view in the Light step: $(tail -5 "$work/log")"
grep -q '^panel [0-9]*: Live view: open, drawn, docked' "$work/log" || fail "the Light step has no Live view: $(grep ': Live view:' "$work/log")"
sed -n 's/^live: //p' "$work/log" > "$work/light"
{ read -r first; read -r edited; } < "$work/light"
sent() { echo "$1" | sed -n 's/.* lights=\([0-9]*\) .*/\1/p'; }
[ "$(sent "$first")" = 1 ] || fail "the working light was not sent at the start: $first"
[ "$(sent "$edited")" = 2 ] || fail "an edit of the light was not sent: $edited"

# an edit of the road goes to the running view at once: no Show changes, no restart (the frames go on counting)
run "$ws/tracks/my-copy" --steps "$look,ui-click:step_Edges and scenery,patience:5,ui-click:kit_road_edges,patience:5,ui-at:kit_road_from,0.2,ui-text:10,key:Return,ui-click:kit_road_to,ui-text:20,key:Return,ui-click:kit_road_left_wall,ui-text:9.5,key:Return,patience:5,ui-focus:Live view,patience:10,live-wait,patience:10,live-wait,live-print,undo,patience:10,live-wait,patience:10,live-wait,live-print,ui-click:live_stop,patience:5" ||
    fail "A road edit: $(tail -5 "$work/log")"
sed -n 's/^live: //p' "$work/log" >"$work/live"
{ read -r first; read -r walled; read -r undone; } <"$work/live"
sent() { echo "$1" | sed -n 's/.* sent=\([0-9]*\) .*/\1/p'; }
case $walled in "running picture=1 "*) ;; *) fail "after a wall: $walled" ;; esac
[ "$(sent "$walled")" -gt "$(sent "$first")" ] || fail "the edited road was not sent: $first -> $walled"
[ "$(sent "$undone")" -gt "$(sent "$walled")" ] || fail "Undo's road was not sent: $walled -> $undone"
[ "${walled##* frames=}" -gt "${first##* frames=}" ] || fail "the game started again for the edit: $first -> $walled"

mkdir "$work/disc"
"$import" --make "$work/disc" "$repo" >"$work/dir" 2>"$work/log" || fail "import: $(cat "$work/log")"
run "$(tr -d '\r' <"$work/dir")" --steps "$look,ui-wheel:live_picture,1,live-wait,patience:10,live-wait,live-print,ui-rspan:live_picture,0.3,0.6,live-wait,patience:20,live-wait,live-print,ui-click:live_stop" || fail "Live view of an import: $(tail -5 "$work/log")"
sed -n 's/^live: //p' "$work/log" >"$work/live"
{ read -r first; read -r free; read -r panned; } <"$work/live"
case $first in "running picture=1 "*) ;; *) fail "an imported track: $first" ;; esac
case $panned in *" cam=free "*) ;; *) fail "a right drag on an import: $panned" ;; esac
[ "$(value eye "$panned")" != "$(value eye "$free")" ] || fail "a right drag did not move the camera of an import: $panned"

# a texture, mask or sky change starts the view again by itself, once for several, and the camera stays where it was
run "$ws/tracks/my-copy" --steps "ui-click:step_Light,patience:10,$look,ui-at:live_along,0.5,patience:5,live-wait,patience:10,ui-span:live_picture,0.3,0.45,live-wait,patience:10,ui-click:live_time,patience:5,ui-click:live_time_3,patience:5,live-wait,patience:10,live-wait,live-print,ui-click:step_Look,patience:10,ui-focus:Sky,patience:10,ui-click:kit_sky_horizon,key:Cmd+A,ui-text:42,key:Tab,patience:5,ui-click:kit_sky_red,key:Cmd+A,ui-text:64,key:Tab,patience:5,ui-focus:Live view,patience:10,live-wait,patience:10,live-wait,live-print,ui-click:live_stop,patience:5" ||
    fail "A sky change: $(tail -5 "$work/log")"
sed -n 's/^live: //p' "$work/log" >"$work/live"
{ read -r _; read -r before; read -r after; } <"$work/live"
case $after in "running picture=1 "*) ;; *) fail "after the sky change: $after" ;; esac
[ "$(value starts "$after")" = "$(($(value starts "$before") + 1))" ] || fail "two sky changes are one start: $before -> $after"
case $after in *" cam=free "*) ;; *) fail "the camera was lost: $after" ;; esac
[ "$(value node "$after")" = "$(value node "$before")" ] || fail "the point was lost: $before -> $after"
[ "$(value yaw "$after")" = "$(value yaw "$before")" ] || fail "the camera turned: $before -> $after"
[ "$(value time "$after")" = 3 ] || fail "the Night chosen in the view was lost: $after"

[ "$failures" = 0 ] || exit 1
