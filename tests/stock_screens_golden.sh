#!/bin/sh
# Stock and Restored show the original's screens (owner 2026-11-23): nothing of the port may appear or change there. One game session per profile walks the front end and takes a picture
# (SHOT) of each screen: Game Mode, Control Central, the showcase of the player's car and of a rival's, the track screen (Stock also the two results screens of a one-lap race); each is compared pixel by pixel with its golden picture in
# tests/golden/screens/<profile>/<screen>.png (Restored at 16:9, format=16:9: <profile>-16x9). A difference fails the test: a port element that came into one of these screens, or a change of the art. When the change is meant (and looked at
# against the original), the goldens are made again with UPDATE=1 and reviewed one by one before they are committed. Needs the CD in ORIGINAL_DIR: skipped without it.
# EXCEPTIONS (owner 2026-11-23): three screens carry the port's own elements in Stock and Restored and are not held to the original: Game Mode (the mode selector and
# the version text: its goldens are taken as they are, and the footer's box is left out of the comparison), Options and Credits (not walked here). See docs/settings.md, "Stock and Restored keep the original's screens".
# usage: [UPDATE=1] stock_screens_golden.sh TNFS REPO ORIGINAL_DIR
set -u
abs() { case $1 in /* | [A-Za-z]:/*) echo "$1" ;; *) echo "$PWD/$1" ;; esac; }   # the walks run the game from the scratch folder
tnfs=$(abs "$1")
repo=$(abs "$2")
orig=$(abs "$3")
[ -f "$orig/SIMDATA/CARSPECS/DVIPER.PBS" ] || { echo "skip: no CD in $orig"; exit 77; }
work=$(mktemp -d)
trap 'find "$work" -delete' EXIT
export SDL_VIDEO_DRIVER=dummy SDL_RENDER_DRIVER=software SDL_AUDIO_DRIVER=dummy SDL_AUDIODRIVER=dummy ASAN_OPTIONS=detect_leaks=0
failures=0
fail() { echo "FAIL: $*" >&2; failures=$((failures + 1)); }
golden="$repo/tests/golden/screens"

step=3000
wait_for() { printf '0:WAIT:mark:%s:%s' "$1" "$step"; }
click() { printf '%s:CLICK:%s:%s' "${3:-300}" "$1" "$2"; }   # the delay before it, 300 ms unless a third argument says
park() { printf '300:MOUSE:%s:475' $((5 + ${dx:-0})); }                 # the pointer in the corner: the same in every picture, over nothing
shot() { printf '%s,300:SHOT:%s' "$(park)" "$1"; }   # the frame on screen once it is still, as shots/$1.ppm in the session's folder
# no Esc a fixed time after the start or after the title (both screens close themselves; a late Esc found the next screen already marked and its WAIT timed out): the movie is skipped once its mark is there,
# and the boot screen and the title each by a LEFT pressed only when the next mark has not come 1 s on (ELSE; on Game Mode, should it come late, LEFT moves the highlight, which its picture would show)
to_game_mode="0:ELSE:LEFT:1,$(wait_for movie=),500:ESC,$(wait_for screen=title),0:ELSE:LEFT:1,$(wait_for screen=game_mode)"
# the screens: the Game Mode screen is shot on the way to Control Central, then the showcases and the track screen. Stock's one-lap race (the harness's autopilot) on Rusty Springs to its two results screens
# is a second session (PART=race) that goes straight from Control Central to the track screen; it runs side by side with the screens' session.
# DX shifts the clicks: the 4:3 menus stand in the middle of a wider frame (16:9 is 854 wide, 107 more on each side)
# the showcase is shot once faded in (mark:showcase=shown: its keys are read from then on), and left by one Esc after the picture
back="300:ESC,$(wait_for car=)"
make_script() {
    dx=$1 part=$2
    c() { click $(($1 + dx)) "$2" "${3:-300}"; }
    sc="$to_game_mode,$(c 310 215),$(wait_for screen=name_box),300:TEXT:R,300:ENTER,$(wait_for screen=central)"
    if [ "$part" = screens ]; then
        sc="$to_game_mode,$(shot game_mode),$(c 310 215),$(wait_for screen=name_box),300:TEXT:R,300:ENTER,$(wait_for screen=central),$(shot central)"
        sc="$sc,$(c 180 200),$(wait_for showcase=shown),$(shot showcase_player),$back"
        sc="$sc,$(c 480 170),$(wait_for showcase=shown),$(shot showcase_rival),$back"
        printf '%s' "$sc,$(c 400 320),$(wait_for screen=track_select),$(shot track_select)"
        return
    fi
    sc="$sc,$(c 400 320),$(wait_for screen=track_select)"
    # Rusty Springs (a circuit: one race) by the Road/track arrow twice on that screen, Done, Race; each results screen is shot once it has faded in (headless one Enter wakes the pointer onto Done, the next takes it)
    sc="$sc,$(c 392 456 900),$(c 392 456 900),$(c 30 455),$(wait_for car=),$(c 40 450)"
    # results_totals is the Finish menu: the best totals are left with one Enter before the picture (as the golden was made, when a second Enter sent for the first screen did it)
    sc="$sc,0:WAIT:mark:results=circuit:90000,$(shot results_circuit),300:ENTER,0:ELSE:ENTER:5,$(wait_for results=best_totals),300:ENTER,$(shot results_totals)"
    printf '%s' "$sc"
}
screens="game_mode central showcase_player showcase_rival track_select"
results="results_circuit results_totals"

# The results screen's figures (the standing, the times and speeds of the race just driven: x 300.. of the 4:3 frame, y 95..235) change with the machine's load, so they are left out too
# compare SCREEN A B: 0 when the two pictures (PNG or PPM) have the same size and pixels. Game Mode's footer (the 4:3 frame's x 0..199, y 448..475, moved right in a wider frame: the version line and the update notice) is left out:
# TNFS_VERSION_TEXT only works in a development build, so a TNFS_RELEASE build (CI's, the gate's) draws the commit's hash there, and the update notice depends on the network
same() {
    python3 -I - "$repo/tools" "$1" "$2" "$3" <<'PY'
import sys
sys.path.insert(0, sys.argv[1])
from rgb_image import Image
a, b = Image.open(sys.argv[3]), Image.open(sys.argv[4])
if a.size != b.size: sys.exit(1)
w, h = a.size
def row(im, y):
    r = bytes(im._rows[y])
    if sys.argv[2] == "game_mode" and 448 <= y <= 475:   # the 4:3 menu stands in the middle of a wider frame: its footer is that much to the right
        x1 = 3 * (200 + (w - 640) // 2)
        r = bytes(x1) + r[x1:]
    if sys.argv[2] == "results_circuit" and 95 <= y <= 235:
        x0 = 3 * (300 + (w - 640) // 2)
        r = r[:x0] + bytes(len(r) - x0)
    return r
sys.exit(0 if all(row(a, y) == row(b, y) for y in range(h)) else 1)
PY
}

# walk PROFILE DX PART: one game session in its own folder $work/PROFILE-PART (user, pictures, the script's last step and the game's status)
walk() {
    d="$work/$1-$3"
    mkdir -p "$d/user" "$d/shots" && printf 'profile=%s\n' "${1%%-*}" > "$d/user/port.cfg"
    case $1 in *-16x9) printf 'format=16:9\n' > "$d/user/${1%%-*}.cfg" ;; esac
    full="$(make_script "$2" "$3"),0:WAIT:mark:walk_end:1"
    printf '%s' "$full" | tr ',' '\n' | grep -c . > "$d/last"
    # the race's clock runs eight times faster (TNFS_CLOCK_RATE, as car_card_menus.sh on the same track; 8 is the most the game takes): the autopilot's lap is the same steps, and its pictures are taken after it, on its marks
    (cd "$d" && env TNFS_CLOCK_RATE=8 TNFS_AUTOPILOT=1 TNFS_LAPS=1 TNFS_VERBOSE=1 TNFS_VERSION_TEXT=walk TNFS_INPUT_SETTLE=500 TNFS_SHOT_DIR="$d/shots" TNFS_INPUT_SCRIPT="$full" \
        timeout -k 5 ${WALK_TIMEOUT:-300} "$tnfs" --data "$orig" --user "$d/user" >"$d/out" 2>&1; echo $? > "$d/rc")
}
# check PROFILE PART SCREENS: the walk ran to its last step, and each of its pictures is its golden one
check() {
    d="$work/$1-$2" log="$work/$1-$2/user/logs/spirited-drive.log"
    rc=$(cat "$d/rc") last=$(cat "$d/last")
    if ! { [ "$rc" -eq 3 ] && grep -q "input script: step $last: WAIT mark:walk_end timed out" "$log" && ! grep -q "bad TNFS_INPUT_SCRIPT item" "$log"; }; then
        echo "walk $1 ($2): status $rc; $(grep "^input script: step.*\(timed out\|not written\)" "$log" | head -1)" >&2
        tail -12 "$log" >&2
        fail "$1: the walk ($2) through the front end did not finish"
        return
    fi
    for s in $3; do
        [ -f "$d/shots/$s.ppm" ] || { fail "$1: no picture of $s"; continue; }
        if [ "${UPDATE:-}" = 1 ]; then
            mkdir -p "$golden/$1" && python3 -I "$repo/tools/ppm2png.py" "$d/shots/$s.ppm" "$golden/$1/$s.png" && echo "golden: $1/$s"
        elif [ ! -f "$golden/$1/$s.png" ]; then
            fail "$1: no golden picture for $s (UPDATE=1 makes them)"
        elif ! same "$s" "$d/shots/$s.ppm" "$golden/$1/$s.png"; then
            fail "$1: $s differs from its golden picture: something of the port shows in the original's screen, or the art changed"
            [ -n "${KEEP:-}" ] && mkdir -p "$KEEP" && python3 -I "$repo/tools/ppm2png.py" "$d/shots/$s.ppm" "$KEEP/${1}_$s.png"
        fi
    done
}

# a session is a profile, and "-16x9" after it for the wide format (Restored's format key is free; Stock's is not: it draws 4:3 whatever its file says, so it has no 16:9 session).
# The race and its results screens are Stock's (the original's) only: a race is half a minute of a session. Stock's race session runs beside its screens' session (ctest's PROCESSORS 2)
for profile in ${PROFILES:-stock restored restored-16x9}; do
    dx=0
    case $profile in *-16x9) dx=107 ;; esac
    walk "$profile" $dx screens &
    [ "$profile" = stock ] && walk "$profile" $dx race &
    wait
    check "$profile" screens "$screens"
    [ "$profile" = stock ] && check "$profile" race "$results"
done

[ "$failures" = 0 ] || exit 1
echo "ok"
