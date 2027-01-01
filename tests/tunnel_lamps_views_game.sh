#!/bin/sh
# 2026-12-13: in the cockpit and the bumper views the car's lights stayed off in a tunnel (the player's car is not drawn in them, and its lamps were
# only lit as it was drawn). In every view the lamps light in Alpine's first tunnel (AL1 1596..1607) by day, and stay off on the open road.
# usage: tests/tunnel_lamps_views_game.sh <tnfs binary> <original/ dir>      (run from the repo's root)  Exit 77 (skipped) without the CD's data.
set -u
bin=$1
original=$2
[ -d "$original" ] || { echo "skipped: no $original"; exit 77; }
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_lamp_views.XXXXXX")
trap 'rm -rf "$work"' EXIT
drive() {   # view node: the lamps' flips of the player's car, from the game's log
    u="$work/u_$1_$2"
    mkdir -p "$u"
    . "$(dirname "$0")/../tools/capture_preset.sh" && capture_preset_files "$u" && printf 'psx_dir=\nlight_effects=1\n' >> "$u/port.cfg"
    printf 'light_effects=1\n' >> "$u/restomod.cfg"
    TNFS_FRAMES=${TNFS_FRAMES:-3} TNFS_LIGHT_TIME=day TNFS_WEATHER=clear TNFS_AUTOPILOT=1 TNFS_VIEW=$1 TNFS_START_NODE=$2 TNFS_NO_HUD=1 TNFS_NO_SEND=1 \
        SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy TNFS_PREF_DIR="$u/pref" \
        "$bin" --data "$original" --user "$u" --drive AL1 --car 3 --racers 1 --node "${TICKS:-20}" --screenshot "$u/shot.ppm" > /dev/null 2>&1 || { echo "FAIL: view $1 node $2: the game failed" >&2; : > "$work/failed"; }
    grep -h 'lamps: slot 0 .* ON:' "$u/logs/spirited-drive.log" 2>/dev/null
}
# the views: 0 the cockpit, 1 the bumper, 2 and 3 outside
views() {   # VIEW...: in the tunnel the lamps light, on the open road by day they do not
    for view in "$@"; do
        [ -n "$(drive $view 1600)" ] || { echo "FAIL: view $view: the lamps stay off in the tunnel"; : > "$work/failed"; }
        [ -z "$(drive $view 1500)" ] || { echo "FAIL: view $view: the lamps are on in the open road by day"; : > "$work/failed"; }
    done
}
# out of the tunnel the lamps hold 12 frames before they go out, as many in an outside view (which draws the car) as in the cockpit
off_tick() {   # view: the race tick the player's lamps went out on, the car driving out of the tunnel (tick 468 of the drive)
    TICKS=500 TNFS_FRAMES=500 drive "$1" 1605 > /dev/null
    grep -h 'lamps: player OFF at tick' "$work/u_$1_1605/logs/spirited-drive.log" 2>/dev/null | head -n 1 | sed 's/.* tick //'
}
# two lanes side by side, each drive in its own user folder (CMakeLists gives the test two processors)
{ views 0 1; off_tick 0 > "$work/inside"; } &
{ views 2 3; off_tick 2 > "$work/outside"; } &
wait
inside=$(cat "$work/inside")
outside=$(cat "$work/outside")
[ -n "$inside" ] && [ "$inside" = "$outside" ] || { echo "FAIL: out of the tunnel the lamps go off on tick ${inside:-none} in the cockpit and ${outside:-none} outside"; : > "$work/failed"; }
[ ! -e "$work/failed" ]
