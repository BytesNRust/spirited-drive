#!/bin/sh
# An added track's pause menu draws its map from its TRI (game/frontend/pause_map.h): Esc in a race of a built piece logs the mark, and the
# picture has the road's red where the CD's maps stand. A CD track keeps its own picture (no mark).
# usage: pause_map_added.sh TNFS STUDIO ORIGINAL_DIR
set -u
tnfs=$1
studio=$2
orig=$3
src=$(cd "$(dirname "$0")/.." && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
failures=0
fail() { echo "FAIL: $*" >&2; failures=$((failures + 1)); }
export SDL_VIDEODRIVER=dummy SDL_RENDER_DRIVER=software SDL_AUDIODRIVER=dummy

[ -f "$orig/SIMDATA/MISC/AL1.TRI" ] || { echo "skip: no AL1.TRI"; exit 77; }
command -v python3 >/dev/null || { echo "skip: no python3"; exit 77; }
printf 'section 24\nsection 40 turn=90 grade=3 bank=6 width=50\nsection 30 turn=-120 grade=-3 bank=-6\nsection 30 bank=0 grade=0 width=40\n' > "$work/loop.trk"
"$studio" track new "$work/loop.trk" --template AL1 --piece --id map-loop --stem DEMOST --out "$work/piece" --data "$orig" >"$work/log" 2>&1 ||
    { echo "FAIL: track new --piece: $(cat "$work/log")" >&2; exit 1; }

# walk NAME ARGS...: a race, Esc, the pause menu's picture; it ends on a WAIT for a mark that never comes (status 3)
walk() {
    name=$1; shift
    mkdir -p "$work/$name/user" "$work/$name/shots" && echo "profile=restomod" > "$work/$name/user/port.cfg"
    TNFS_INPUT_SETTLE=300 TNFS_SHOT_DIR="$work/$name/shots" TNFS_INPUT_SCRIPT="0:WAIT:mark:race_keys:120,500:ESC,0:WAIT:mark:race_menu:60,1500:SHOT:menu,0:WAIT:mark:walk_end:1" \
        "$tnfs" --data "$orig" --user "$work/$name/user" "$@" --car 0 --racers 2 >"$work/$name/out" 2>&1
    log="$work/$name/user/logs/spirited-drive.log"
    grep -q "WAIT mark:walk_end timed out" "$log" || fail "$name: the walk did not end: $(tail -3 "$work/$name/out")"
}

# red NAME: the pixels of the road's colour in the map's box (312, 21, 300 x 427 on the 640 x 480 menu)
red() {
    python3 -I - "$src/tools" "$work/$1/shots" <<'PY'
import glob, sys
sys.path.insert(0, sys.argv[1])
from rgb_image import Image
pic = Image.open(glob.glob(sys.argv[2] + "/menu.*")[0]).convert("RGB")
w, h = pic.size
k = w / 640
count = 0
for y in range(int(21 * k), int(448 * k)):
    row = pic._rows[y]
    for x in range(int(312 * k), int(612 * k)):
        r, g, b = row[3 * x:3 * x + 3]
        count += r > 180 and g < 60 and b < 60
print(count)
PY
}

walk added --mods "$work/piece" --drive map-loop
grep -q "mark:pause_map" "$work/added/user/logs/spirited-drive.log" || fail "the added track's map was not drawn"
n=$(red added)
[ "${n:-0}" -gt 1000 ] || fail "no road in the added track's menu (${n:-no} red pixels)"

walk cd --drive al1
grep -q "mark:pause_map" "$work/cd/user/logs/spirited-drive.log" && fail "the CD's AL1 was given a drawn map"

[ "$failures" -eq 0 ] && echo "pause_map_added: ok"
exit $((failures != 0))
