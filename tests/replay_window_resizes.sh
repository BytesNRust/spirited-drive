#!/bin/bash
# A replay opened from the menus resizes the window only when the picture's shape changes, once on the way in and once back: Stock (4:3) opening a Restomod replay on a 16:9
# desktop (two resizes: in and back), and the same on a 4:3 desktop where both modes' pictures have the same shape (none). The game logs "platform: window resized to WxH (was WxH)" at each size it asks
# the window for; the walk is Game Mode to the replay list in Stock, the first replay, "Yes" to "Load ... replay ?", the replay's first moments, Esc, back at the list.
# Before the fix every reconfigure of the framebuffer (the mode's menus, the race's render scale, the menus again, the player's mode) asked again: four.
# usage: replay_window_resizes.sh TNFS REPO WORK stock_to_restomod|same_shape      Exit 77 (skipped) without the CD's data.
set -u
. "$(dirname "$0")/../tools/link_or_copy.sh"
bin=$1 repo=$2 base=$3 case_=$4
orig=${DATA:-$repo/original}
[ -f "$orig/GAMEDATA/REPLAY/REPLAY1.RPL" ] || { echo "skip (no CD replays in $orig)"; exit 77; }
command -v python3 > /dev/null 2>&1 || { echo "skip (no python3)"; exit 77; }
mkdir -p "$base"
work=$(mktemp -d "$base/run.XXXXXX")
trap 'rc=$?; [ -z "${game:-}" ] || kill "$game" 2> /dev/null; if [ "$rc" -ne 0 ] && [ "${TNFS_KEEP_RUN:-0}" = 1 ]; then echo "kept: $work" >&2; else find "$work" -delete; fi' EXIT
fail() { echo "FAIL: $1"; echo "GATE-LOG: replay_window_resizes $case_: $1" | tr -d '\n'; echo; exit 1; }
case $case_ in
stock_to_restomod) record=3 wanted=2 desktop=1920x1080 ;;   # byte 15: mode Restomod (2) + 1, no wet grip; a 16:9 desktop makes Restomod's picture 16:9
same_shape) record=3 wanted=0 desktop=1024x768 ;;   # Restomod on a 4:3 desktop: the same shape as Stock's, so the window is not sized at all
*) fail "no case $case_" ;;
esac
# the CD's folder with its replays copied, REPLAY (the pick Enter takes) and REPLAY1 both a copy of REPLAY1 carrying a record of the mode
data=$work/data
mkdir -p "$data/GAMEDATA/REPLAY" "$work/user" "$work/mods"
for e in "$orig"/*; do [ "$(basename "$e")" = GAMEDATA ] || link_or_copy "$e" "$data/"; done
for e in "$orig"/GAMEDATA/*; do [ "$(basename "$e")" = REPLAY ] || link_or_copy "$e" "$data/GAMEDATA/"; done
for e in "$orig"/GAMEDATA/REPLAY/*; do cp "$e" "$data/GAMEDATA/REPLAY/"; chmod u+w "$data/GAMEDATA/REPLAY/$(basename "$e")"; done
python3 -I - "$orig/GAMEDATA/REPLAY/REPLAY1.RPL" "$data/GAMEDATA/REPLAY" "$record" << 'PY'
import sys
d = open(sys.argv[1], "rb").read()
d += b"TNFSPNT1" + bytes([0xff] * 8) + b"TNFSSNW1" + bytes(8) + b"TNFSCND1" + bytes([0, 0, 0, 0, 0, 0, 0, int(sys.argv[3])])
for name in ("REPLAY.RPL", "REPLAY1.RPL"):
    open(sys.argv[2] + "/" + name, "wb").write(d)
PY
printf 'profile=stock\npsx_dir=\nfullscreen=0\n' > "$work/user/port.cfg"
w() { printf '0:WAIT:mark:%s:60' "$1"; }
click() { printf '300:CLICK:%s:%s' "$1" "$2"; }
# the way in as menu_walk.sh goes (boot, EA's movie, Game Mode, Single, the name box, Control Central, Options, Load/Save, View replay); the question's Yes is at 232,262.
# The title's 5 s hold is cut by a LEFT when Game Mode has not come 1 s on; a click waits for 0.5 s of a still screen (TNFS_INPUT_SETTLE); the replay runs 1 s
# before its Esc (the window is sized as it starts)
script="0:ESC,$(w movie=),500:ESC,$(w screen=title),0:ELSE:LEFT:1,$(w screen=game_mode),500:ENTER,$(w screen=name_box),500:TEXT:R,500:ENTER,$(w screen=central),$(click 215 450),$(w screen=options),$(click 240 324),300:MOUSE:155:280,$(click 155 280),$(w screen=game_list)"
script="$script,1000:ENTER,$(w yes_no),500:MOUSE:232:262,$(click 232 262),0:WAIT:replay mode:60,1000:ESC,$(w screen=game_list)"
# the game is left running once the player's mode is back and its window followed (the log says so): only that process is stopped, so the test is not as long as the walk's own timeout
cd "$work" || fail "no $work"
env SDL_VIDEO_DRIVER=dummy SDL_RENDER_DRIVER=software SDL_AUDIO_DRIVER=dummy SDL_AUDIODRIVER=dummy TNFS_NO_SEND=1 TNFS_DESKTOP_SIZE=$desktop TNFS_INPUT_SETTLE=500 \
    TNFS_INPUT_SCRIPT="$script,500:ESC" timeout -k 5 150 "$bin" --data "$data" --mods "$work/mods" --user "$work/user" > "$work/out" 2>&1 &
game=$!
log=$work/user/logs/spirited-drive.log
waited=0
while kill -0 "$game" 2> /dev/null && [ "$waited" -lt 150 ]; do
    grep -aq '^mode: back to stock' "$log" 2> /dev/null && grep -aq '^platform: window reconfigured' "$log" && [ "$(grep -ac '^platform: window reconfigured' "$log")" -ge 4 ] && { sleep 2; break; }
    sleep 1
    waited=$((waited + 1))
done
kill "$game" 2> /dev/null
wait "$game" 2> /dev/null
grep -aq '^mark:screen=game_list' "$log" || fail "the walk did not reach the replay list: $(tail -2 "$work/out")"
grep -aq '^replay mode: ' "$log" || fail "the replay did not start"
grep -aq '^mode: back to stock' "$log" || fail "the player's mode did not come back"
n=$(grep -ac '^platform: window resized to ' "$log")
[ "$n" -eq "$wanted" ] || fail "the window was asked for a size $n times, expected $wanted: $(grep -a '^platform: window resized\|^mode: \|reconfigured' "$log" | cut -c1-90 | tr '\n' '|')"
echo PASS
