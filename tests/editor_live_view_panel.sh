#!/bin/sh
# The Live view window as a modder uses it: started on an open track, the game's picture in it, a point raised and shown, the light made again, a click that selects, the camera dragged and wheeled and back, stopped, nothing left.
# usage: editor_live_view_panel.sh EDITOR GAME REPO
. "$(dirname "$0")/editor_headless_common.sh"
game=$2
repo=$3
[ -r "$repo/original/SIMDATA/MISC/AL1.TRI" ] || { echo "SKIP: no CD data"; exit 77; }
ws="$work/ws"
mkdir -p "$ws/tracks"
run() { "$editor" --workspace "$ws" --user "$work/u" --game "$game" --cd "$repo/original" --port-data "$repo/data" --frames 6 "$@" >"$work/log" 2>&1; }

run "$ws/tracks/loop" --save || fail "New track: $(cat "$work/log")"
run "$ws/tracks/loop" --steps 'ui-focus:Live view,patience:5,ui-click:live_start,live-wait,live-print,height:3,8,live-wait,live-print,ui-click:live_picture,live-wait,live-print,ui-span:live_picture,0.3,0.45,live-wait,live-print,ui-click:live_picture,live-wait,live-print,ui-wheel:live_picture,2,live-wait,live-print,ui-click:live_follow,live-wait,live-print,ui-click:live_stop,patience:5,live-print' \
    || fail "Live view: $(tail -5 "$work/log")"
[ "$(grep -c '^live: ' "$work/log")" = 8 ] || fail "eight live lines expected: $(grep '^live' "$work/log")"
sed -n 's/^live: //p' "$work/log" > "$work/live"
{ read -r first; read -r moved; read -r picked; read -r turned; read -r aimed; read -r closer; read -r followed; read -r stopped; } < "$work/live"
case $first in "running picture=1 sent=0 settled=0 "*) ;; *) fail "started: $first" ;; esac
case $moved in "running picture=1 sent=1 settled=1 "*) ;; *) fail "a raised point: $moved" ;; esac
# a click in the middle of the picture, on the road ahead: that node is selected, and the camera goes there
case $picked in *" picks=1 "*) ;; *) fail "a click on the picture: $picked" ;; esac
case $picked in *" node=0 "*) fail "a click on the road ahead selected no other node: $picked" ;; esac
# a drag turns the camera around the selected point, which stays in the middle: a click there hits the road, not the sky
case $turned in *" cam=free picks=1 "*) ;; *) fail "a drag turns, it does not click: $turned" ;; esac
case $aimed in *" picks=2 kind=0 "*) fail "the turned camera does not look at the road: $aimed" ;; *" picks=2 "*) ;; *) fail "a click with the camera turned: $aimed" ;; esac
case $closer in *" cam=free "*) ;; *) fail "the wheel: $closer" ;; esac
[ "${closer##* frames=}" != "${aimed##* frames=}" ] || fail "the wheel drew no new picture: $closer"
case $followed in *" cam=follow "*) ;; *) fail "back to the point: $followed" ;; esac
[ "${followed##* frames=}" != "${closer##* frames=}" ] || fail "Follow the point drew no new picture: $followed"
case $stopped in "off "*) ;; *) fail "stopped: $stopped" ;; esac
[ -z "$(find "$work/tmp" -maxdepth 1 -name 'studio-race-*')" ] || fail "the scratch folder is left behind"

# the camera changes, the car shows and hides, another car is taken: each draws a new picture
run "$ws/tracks/loop" --steps 'ui-focus:Live view,patience:5,ui-click:live_start,live-wait,live-print,ui-click:live_camera,live-wait,live-print,ui-click:live_show_car,live-wait,live-print,ui-click:live_headlights,live-wait,live-print,ui-click:live_car,patience:5,ui-click:live_car_1,patience:5,live-wait,live-print,ui-click:live_stop,patience:5' \
    || fail "Live view's camera and car: $(tail -5 "$work/log")"
sed -n 's/^live: //p' "$work/log" > "$work/look"
{ read -r first; read -r camera; read -r shown; read -r dark; read -r other; } < "$work/look"
case $first in "running picture=1 "*" view=0 car=0 shown=0 drawn=7 "*) ;; *) fail "as it starts: $first" ;; esac
case $camera in "running picture=1 "*" view=1 car=0 shown=0 "*) ;; *) fail "the next camera: $camera" ;; esac
case $shown in "running picture=1 "*" view=1 car=0 shown=1 "*) ;; *) fail "the car shown: $shown" ;; esac
# its headlights, on as the car shows, turned off: a new picture
case $shown in *" headlights=1 "*) ;; *) fail "the headlights of a car shown: $shown" ;; esac
case $dark in "running picture=1 "*" shown=1 "*" headlights=0 "*) ;; *) fail "the headlights turned off: $dark" ;; esac
[ "${dark##* frames=}" != "${shown##* frames=}" ] || fail "the headlights off drew no new picture: $dark"
case $other in "running picture=1 "*" view=1 car=1 shown=1 drawn=6 "*) ;; *) fail "another car: $other" ;; esac
[ "${camera##* frames=}" != "${first##* frames=}" ] || fail "the camera drew no new picture: $camera"
[ "${shown##* frames=}" != "${camera##* frames=}" ] || fail "the car drew no new picture: $shown"

# a right drag and a middle drag move the camera without turning it; the first gesture of all moves it as far as one made with the camera already free
run "$ws/tracks/loop" --steps 'ui-focus:Live view,patience:5,ui-click:live_start,live-wait,ui-rspan:live_picture,0.3,0.6,live-wait,patience:20,live-wait,live-print,ui-click:live_follow,live-wait,ui-wheel:live_picture,1,ui-wheel:live_picture,-1,live-wait,patience:20,live-wait,live-print,ui-rspan:live_picture,0.3,0.6,live-wait,patience:20,live-wait,live-print,ui-click:live_follow,live-wait,ui-wheel:live_picture,1,ui-wheel:live_picture,-1,live-wait,ui-mspan:live_picture,0.3,0.6,live-wait,patience:20,live-wait,live-print,ui-click:live_stop,patience:5' \
    || fail "Live view's pan: $(tail -5 "$work/log")"
sed -n 's/^live: //p' "$work/log" > "$work/pan"
{ read -r panned; read -r free; read -r later; read -r middle; } < "$work/pan"
eye() { echo "$1" | sed -n 's/.* eye=\([^ ]*\) .*/\1/p'; }
yaw() { echo "$1" | sed -n 's/.* yaw=\([^ ]*\) .*/\1/p'; }
case $panned in *" cam=free "*) ;; *) fail "a right drag frees the camera: $panned" ;; esac
[ "$(eye "$later")" != "$(eye "$free")" ] || fail "a right drag did not move the camera: $later"
[ "$(yaw "$later")" = "$(yaw "$free")" ] || fail "a right drag turned the camera: $later"
[ "$(eye "$panned")" = "$(eye "$later")" ] || fail "the first gesture moved the camera $(eye "$panned"), the same later $(eye "$later"), from $(eye "$free")"
[ "$(eye "$middle")" = "$(eye "$later")" ] || fail "a middle drag: $(eye "$middle"), the right: $(eye "$later")"

# Shift and a right drag down raise the camera, its angle and its place on the ground kept; another point selected, and it is back on the road
run "$ws/tracks/loop" --steps 'ui-focus:Live view,patience:5,ui-click:live_start,live-wait,ui-wheel:live_picture,1,ui-wheel:live_picture,-1,live-wait,patience:20,live-wait,live-print,ui-lift:live_picture,0.3,0.7,live-wait,patience:20,live-wait,live-print,row:8,live-wait,patience:20,live-wait,live-print,ui-click:live_stop,patience:5' \
    || fail "Live view's lift: $(tail -5 "$work/log")"
sed -n 's/^live: //p' "$work/log" > "$work/lift"
{ read -r level; read -r lifted; read -r elsewhere; } < "$work/lift"
up() { echo "$1" | sed -n 's/.* up=\([^ ]*\) .*/\1/p'; }
[ "$(up "$lifted")" -gt "$(up "$level")" ] || fail "Shift and a right drag down did not raise the camera: $lifted, before: $level"
[ "$(echo "$lifted" | sed -n 's/.* \(yaw=[^ ]* eye=[^ ]*\) .*/\1/p')" = "$(echo "$level" | sed -n 's/.* \(yaw=[^ ]* eye=[^ ]*\) .*/\1/p')" ] || fail "the lift turned or moved the camera: $lifted, before: $level"
[ "$(up "$elsewhere")" = "$(up "$level")" ] || fail "another point selected, the camera stays lifted: $elsewhere, at first: $level"

# with the camera turned, the car goes to the point selected; its sliders move it across the road and turn it; Straighten puts it back
run "$ws/tracks/loop" --steps 'ui-focus:Live view,patience:5,ui-click:live_start,live-wait,ui-click:live_show_car,live-wait,ui-span:live_picture,0.3,0.45,live-wait,live-print,row:8,live-wait,patience:20,live-print,ui-at:live_across,0.9,patience:20,live-wait,live-print,ui-at:live_turn,0.75,patience:20,live-wait,live-print,ui-click:live_straighten,patience:20,live-wait,live-print,ui-click:live_stop,patience:5' \
    || fail "Live view's car placed: $(tail -5 "$work/log")"
sed -n 's/^live: //p' "$work/log" > "$work/place"
{ read -r here; read -r there; read -r across; read -r turned; read -r back; } < "$work/place"
stands() { echo "$1" | sed -n 's/.* stands=\([^ ]*\) .*/\1/p'; }
heading() { echo "$1" | sed -n 's/.* heading=\([^ ]*\) .*/\1/p'; }
case $there in *" cam=free "*) ;; *) fail "the camera stays the turned one: $there" ;; esac
[ "$(stands "$here")" != "$(stands "$there")" ] || fail "the car stayed at the point before: $there"
[ "$(stands "$across")" != "$(stands "$there")" ] || fail "the car did not move across the road: $across"
[ "$(stands "$turned")" = "$(stands "$across")" ] || fail "turning moved the car: $turned"
[ "$(heading "$turned")" != "$(heading "$across")" ] || fail "the car did not turn: $turned"
[ "$(stands "$back") $(heading "$back")" = "$(stands "$there") $(heading "$there")" ] || fail "Straighten: $back, before: $there"

# the time of day chosen in the Track light window (the Light step) is the live view's
run "$ws/tracks/loop" --steps 'ui-click:step_Light,patience:5,ui-click:time_C,patience:5,ui-click:step_Layout,patience:5,ui-focus:Live view,patience:5,ui-click:live_start,live-wait,patience:5,live-wait,live-print' \
    || fail "Live view at dusk: $(tail -5 "$work/log")"
dusk=$(sed -n 's/^live: //p' "$work/log")
case $dusk in "running picture=1 "*" time=2 "*) ;; *) fail "dusk chosen in Track light: $dusk" ;; esac

# the time, the weather and the mirror of the window itself (Rally is shaded, the track has no art for it): the point selected stays through each new start; mirrored, a drag to the right turns the camera the other way on the road
run "$ws/tracks/loop" --steps 'ui-focus:Live view,patience:5,ui-click:live_start,live-wait,row:8,live-wait,ui-span:live_picture,0.3,0.45,live-wait,live-print,ui-click:live_mirror,patience:5,live-wait,ui-span:live_picture,0.3,0.45,live-wait,live-print,ui-click:live_weather,patience:5,ui-click:live_weather_2,patience:5,live-wait,live-print,ui-click:live_rally,patience:5,live-wait,live-print,ui-click:live_time,patience:5,ui-click:live_time_3,patience:5,live-wait,live-print' \
    || fail "Live view's conditions: $(tail -5 "$work/log")"
sed -n 's/^live: //p' "$work/log" > "$work/conditions"
{ read -r plain; read -r mirrored; read -r rain; read -r rally; read -r night; } < "$work/conditions"
node=$(echo "$plain" | sed -n 's/.* \(node=[^ ]*\) .*/\1/p')
[ "$node" != node=0 ] || fail "the point selected: $plain"
case $plain in "running picture=1 "*" time=0 "*" weather=0 mirror=0 rally=0 "*) ;; *) fail "it starts at day, clear: $plain" ;; esac
case $mirrored in "running picture=1 "*" $node "*" weather=0 mirror=1 rally=0 "*) ;; *) fail "mirrored: $mirrored" ;; esac
case $rain in "running picture=1 "*" $node "*" weather=2 mirror=1 rally=0 "*) ;; *) fail "rain: $rain" ;; esac
case $rally in "running picture=1 "*" $node "*" weather=2 mirror=1 rally=0 "*) ;; *) fail "a track with no rally art has no Rally: $rally" ;; esac
case $night in "running picture=1 "*" $node time=3 "*" weather=2 mirror=1 rally=0 "*) ;; *) fail "night: $night" ;; esac
off_road() { yaw=$(echo "$1" | sed -n 's/.* yaw=\([^ ]*\) .*/\1/p'); echo $(( (yaw - $(heading "$1") + 720) % 360 )); }
[ "$(off_road "$plain")" -gt 2 ] && [ "$(off_road "$plain")" -lt 180 ] || fail "a drag to the right: $plain"
[ "$(off_road "$mirrored")" -gt 180 ] && [ "$(off_road "$mirrored")" -lt 358 ] || fail "a drag to the right, mirrored: $mirrored"

# the Light step has the Live view beside Track light, and the light being edited goes to it without Save
run "$ws/tracks/loop" --steps 'ui-click:step_Light,patience:10,print-panels,ui-focus:Live view,patience:5,ui-click:live_start,live-wait,patience:10,live-wait,live-print,light-bright:40,patience:5,live-wait,patience:10,live-wait,live-print,ui-click:live_stop,patience:5' ||
    fail "Live view in the Light step: $(tail -5 "$work/log")"
grep -q '^panel [0-9]*: Live view: open, drawn, docked' "$work/log" || fail "the Light step has no Live view: $(grep ': Live view:' "$work/log")"
sed -n 's/^live: //p' "$work/log" > "$work/light"
{ read -r first; read -r edited; } < "$work/light"
sent() { echo "$1" | sed -n 's/.* lights=\([0-9]*\) .*/\1/p'; }
[ "$(sent "$first")" = 1 ] || fail "the working light was not sent at the start: $first"
[ "$(sent "$edited")" = 2 ] || fail "an edit of the light was not sent: $edited"

exit $failures
