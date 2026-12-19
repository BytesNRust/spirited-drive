#!/bin/sh
# Single Race's rival card of the Warrior carries its name, as Head to Head's does (Restomod): the card in the opponent's box in Single
# Race is the very picture Head to Head shows for the Warrior. One game session: Control Central, the opponent arrow to the Warrior (11)
# in Single Race (a shot), the race type on to Head to Head (a shot); the two shots' opponent box must not differ. The shots are also
# kept in SHOT_OUT when set, for a capture.
# usage: central_warrior_single.sh TNFS ORIGINAL_DIR
set -u
abs() { case $1 in /* | [A-Za-z]:/*) echo "$1" ;; *) echo "$PWD/$1" ;; esac; }
tnfs=$(abs "$1")
orig=$(abs "$2")
[ -f "$orig/SIMDATA/CARSPECS/DVIPER.PBS" ] || { echo "skip: no CD in $orig"; exit 77; }
work=$(mktemp -d)
trap '[ -n "${KEEP:-}" ] || find "$work" -delete' EXIT
export SDL_VIDEO_DRIVER=dummy SDL_RENDER_DRIVER=software SDL_AUDIO_DRIVER=dummy SDL_AUDIODRIVER=dummy ASAN_OPTIONS=detect_leaks=0
step=60
user=$work/user
mkdir -p "$user/logs" "$work/shots"
printf 'profile=restomod\n' > "$user/port.cfg"
printf 'warrior=1\nwarrior_rival=1\n' > "$user/restomod.cfg"   # the Warrior on offer as a rival
wait_for() { printf '0:WAIT:mark:%s:%s' "$1" "$step"; }
click() { printf '0:CLICK:%s:%s' "$1" "$2"; }
shot() { printf '0:SHOT:%s' "$1"; }
to_central="0:ELSE:LEFT:1,$(wait_for movie=),300:ESC,$(wait_for screen=title),0:ELSE:LEFT:1,$(wait_for screen=game_mode)"
to_central="$to_central,$(click 310 215),$(wait_for screen=name_box),300:TEXT:R,300:ENTER,$(wait_for screen=central)"
# a fresh player is in Head to Head, opponent 7: the arrow's right is the Warrior (11); the race type's right is Single Race (the opponent
# 8 there, one more arrow is the Warrior again)
script="$to_central,$(click 614 156),$(wait_for opponent=11),$(shot head),$(click 317 352),$(wait_for opponent=8),$(click 614 156),$(wait_for opponent=11),$(shot single),0:WAIT:mark:walk_end:1"
(cd "$work" && TNFS_VERBOSE=1 TNFS_INPUT_SETTLE=300 TNFS_SHOT_DIR="$work/shots" TNFS_INPUT_SCRIPT="$script" \
    timeout -k 5 600 "$tnfs" --data "$orig" --user "$user" >"$user.out" 2>&1)
log() { grep -v "^input script" "$user/logs/spirited-drive.log" 2>/dev/null; }
[ -s "$work/shots/head.ppm" ] && [ -s "$work/shots/single.ppm" ] || { echo "FAIL: the walk took no shots: $(grep "^input script: step.*\(timed out\|not written\)" "$user/logs/spirited-drive.log" | head -1); $(tail -2 "$user.out")" >&2; exit 1; }
[ -n "${SHOT_OUT:-}" ] && cp "$work/shots/head.ppm" "$work/shots/single.ppm" "$SHOT_OUT"
python3 -I - "$work/shots/head.ppm" "$work/shots/single.ppm" <<'PY' || { echo "FAIL: Single Race's Warrior rival card is not Head to Head's (its name is missing)" >&2; exit 1; }
import sys
def pixels(path):
    data = open(path, "rb").read(); fields, at = [], 0
    while len(fields) < 4:
        while data[at:at + 1].isspace(): at += 1
        start = at
        while not data[at:at + 1].isspace(): at += 1
        fields.append(data[start:at])
    return int(fields[1]), data[at + 1:]
x0, x1, y0, y1 = 0x153, 0x271, 0x61, 0xda   # the opponent's card
(wa, pa), (wb, pb) = pixels(sys.argv[1]), pixels(sys.argv[2])
rows = lambda w, p: [p[(y * w + x0) * 3:(y * w + x1 + 1) * 3] for y in range(y0, y1 + 1)]
sys.exit(0 if rows(wa, pa) == rows(wb, pb) else 1)
PY
echo ok
