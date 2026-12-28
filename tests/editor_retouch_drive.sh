#!/bin/sh
# The one Drive of a track Retouch: the Drive window with car, race, time, weather and look; it starts at the node looked at and follows the edits.
# Needs the player's game files (original/): skipped without them.
# usage: editor_retouch_drive.sh EDITOR GAME REPO
. "$(dirname "$0")/editor_headless_common.sh"
game=$2
repo=$3
[ -r "$repo/original/SIMDATA/MISC/AL1.TRI" ] || { echo "SKIP: no CD data"; exit 77; }
export TNFS_STUDIO_PREFS="$work/prefs"
ws="$work/ws"
mkdir -p "$ws" "$work/prefs" "$work/art"
# the game of a drive (TNFS_LIGHT_EDIT) only records what it was given and stays up; any other run is the real game
printf '#!/bin/sh\nif [ "$TNFS_LIGHT_EDIT" = 1 ]; then\n  u=; p=\n  for a in "$@"; do [ "$p" = --user ] && u=$a; p=$a; done\n  { echo "args: $*"; env | grep "^TNFS_"; cat "$u/restomod.cfg"; } >"%s"\n  exec sleep 30\nfi\nexec "%s" "$@"\n' "$work/record" "$game" > "$work/drive_game"
chmod +x "$work/drive_game"
run() { rm -f "$work/record"; HOME="$work/home" "$editor" --workspace "$ws" --game "$work/drive_game" --user "$work/u" --cd "$repo/original" --port-data "$repo/data" --art-dir "$work/art" --window 1440x900 --frames 6 --steps "$1" >"$work/log" 2>&1; }
open="ui-click:door_tweak,patience:10,ui-click:tweak_tab_track,ui-click:tweak_row_AL1,ui-click:tweak_open,patience:60,ui-click:step_Light,patience:10,ui-focus:Drive,patience:5"
up="patience:60,drive-ready:100,print-drive,ui-click:drive_panel_go,patience:5,print-drive"

# as it opens: today's picture (time trial, every effect on)
run "$open,ui-click:drive_panel_go,patience:30,print-drive,ui-click:drive_panel_go,patience:5,print-drive" || fail "Drive of a track Retouch: $(tail -5 "$work/log")"
[ "$(grep -E '^drive: (idle|running|ended|failed) ' "$work/log" | awk '{print $2}' | tr '\n' ' ')" = "running failed " ] || fail "Drive then Stop: $(grep '^drive' "$work/log")"
grep -q '^args: .*--drive AL1 .*--car [0-9]* --type 0' "$work/record" || fail "a time trial with the picked car: $(head -1 "$work/record")"
[ "$(grep '^body_shine=' "$work/record" | tail -1)" = body_shine=4 ] || fail "the look as it opens is not the whole one: $(cat "$work/record")"

# every choice reaches the game
run "$open,ui-click:drive_panel_race_2,ui-click:drive_panel_time_N,ui-click:look_reflections,ui-click:drive_panel_weather,ui-click:drive_panel_weather_Rain,ui-click:drive_panel_go,patience:30,print-drive" ||
    fail "Drive with choices: $(tail -5 "$work/log")"
grep -q '^args: .*--type 2' "$work/record" || fail "the single race: $(head -1 "$work/record")"
grep -q '^TNFS_LIGHT_TIME=night$' "$work/record" || fail "night: $(cat "$work/record")"
grep -q '^TNFS_WEATHER=rain$' "$work/record" || fail "rain: $(cat "$work/record")"
[ "$(grep '^body_shine=' "$work/record" | tail -1)" = body_shine=0 ] || fail "reflections off: $(cat "$work/record")"
grep -q '^ui-click: no such widget' "$work/log" && fail "a widget is missing"

# a player at render scale 3 keeps it on an untouched drive
mkdir -p "$work/u"
printf 'render_scale=3\n' >"$work/u/restomod.cfg"
run "$open,ui-click:drive_panel_go,patience:30" || fail "Drive of a player at scale 3: $(tail -5 "$work/log")"
[ "$(grep '^render_scale=' "$work/record" | tail -1)" = render_scale=3 ] || fail "the player's render scale 3 is not the drive's: $(grep '^render_scale=' "$work/record")"

[ "$failures" = 0 ] && echo "editor_retouch_drive: ok"
exit "$failures"
