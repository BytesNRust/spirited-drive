#!/bin/sh
# The SETUP tile of the car showcase is Restomod's and the PLAYER's car's (2026-11-23): in Restomod, on the page of the player's own car, it is there and a click on it opens the
# Car Setup panel; in Stock and Restored the screen is the original's (no tile); on the page of a rival (the opponent card's click in Control Central) it is not drawn and a click in its place opens nothing, the Color place as the original's.
# The same goes for the RECORDS face of the Video tile (its peek is logged). Checked in Restomod, Stock and Restored, against the real binary and the CD data, by the walk's own SHOTs (the frame on screen once it is still) and marks.
# usage: showcase_setup_tile.sh TNFS REPO ORIGINAL_DIR      PROFILES: the profiles to walk (all three when not given; CMake runs a test each, side by side)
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
mkdir -p "$work/shots"

step=3000
wait_for() { printf '0:WAIT:mark:%s:%s' "$1" "$step"; }
click() { printf '300:CLICK:%s:%s' "$1" "$2"; }
shot() { printf '0:SHOT:%s' "$1"; }   # the frame on screen once it is still (a SHOT waits for it), as $work/shots/$1.ppm
# no Esc a fixed time after the start or after the title (both screens close themselves; a late Esc found the next screen already marked and its WAIT timed out): the movie is skipped once its mark is there
# the boot screen and the title are each cut by a LEFT, sent by ELSE only if the next screen's mark has not come 1 s on (a late one falls on
# Game Mode, where LEFT only moves the highlight: the walk picks there by clicks), as car_card_menus
to_central="0:ELSE:LEFT:1,$(wait_for movie=),300:ESC,$(wait_for screen=title),0:ELSE:LEFT:1,$(wait_for screen=game_mode)"
to_central="$to_central,$(click 310 215),$(wait_for screen=name_box),300:TEXT:R,300:ENTER,$(wait_for screen=central)"
player_page="$(click 180 200),$(wait_for screen=showcase)"   # the player's card: its showcase
rival_page="$(click 480 170),$(wait_for screen=showcase)"    # the opponent card: the rival's showcase
over() { printf '300:MOUSE:135:130'; }                           # the pointer on the SETUP tile (VARIANT_LEFT..RIGHT 57..211, TOP..BOTTOM 97..160): the pointer is in both shots
tile() { click 135 130; }
blank() { click 320 283; }                               # in Restomod's open panel, between Done and Cancel (the other profiles' page starts the car's movie there)
# back PROFILE: to Control Central from the player's page. In Restomod the click opened the Car Setup panel: Escape closes it (mark:setup_panel=closed), a second Escape
# the showcase; in Stock and Restored the one Escape closes the showcase. Control Central's mark (mark:car=) is logged on its first frame
back() {
    if [ "$1" = restomod ]; then printf '300:ESC,0:WAIT:mark:setup_panel=closed:%s,300:ESC,0:WAIT:mark:car=:%s' "$step" "$step"
    else printf '300:ESC,0:WAIT:mark:car=:%s' "$step"; fi
}

# walk PROFILE SCRIPT: the game run with the input script, which ends on a WAIT for a mark that never comes: 0 when every step before it was taken
walk() {
    [ -d "$work/user" ] && find "$work/user" -delete
    mkdir -p "$work/user" && printf 'profile=%s\n' "$1" > "$work/user/port.cfg"
    script="$to_central,$2,0:WAIT:mark:walk_end:1"
    last=$(printf '%s' "$script" | tr ',' '\n' | grep -c .)
    (cd "$work" && env TNFS_VERBOSE=1 TNFS_INPUT_SETTLE=500 TNFS_SHOT_DIR="$work/shots" TNFS_INPUT_SCRIPT="$script" \
        timeout -k 5 600 "$tnfs" --data "$orig" --user "$work/user" >"$work/out" 2>&1)
    rc=$?
    if [ $rc -eq 3 ] && grep -q "input script: step $last: WAIT mark:walk_end timed out" "$work/user/logs/spirited-drive.log" &&
        ! grep -q "bad TNFS_INPUT_SCRIPT item" "$work/user/logs/spirited-drive.log"; then return 0; fi
    echo "walk $1: status $rc; $(grep "^input script: step.*\(timed out\|not written\)" "$work/user/logs/spirited-drive.log" | head -1)" >&2
    return 1
}
# differ A B: 0 when the two shots (PPM) differ inside the SETUP tile's box (ends included)
differ() {
    python3 -I - "$work/shots/$1.ppm" "$work/shots/$2.ppm" <<'PY'
import sys
def pixels(path):
    data = open(path, "rb").read()
    fields, at = [], 0
    while len(fields) < 4:   # P6, width, height, maximum, each after blanks
        while data[at:at + 1].isspace(): at += 1
        start = at
        while not data[at:at + 1].isspace(): at += 1
        fields.append(data[start:at])
    return int(fields[1]), data[at + 1:]
x0, x1, y0, y1 = 57, 211, 97, 160
(wa, pa), (wb, pb) = pixels(sys.argv[1]), pixels(sys.argv[2])
rows = lambda w, p: [p[(y * w + x0) * 3:(y * w + x1 + 1) * 3] for y in range(y0, y1 + 1)]
sys.exit(0 if rows(wa, pa) != rows(wb, pb) else 1)
PY
}

# peek PAGE N: the Video tile's second face (RECORDS) shows itself once a page (the log's mark:tile_peek=start), counted on the walk's Nth showcase page (the log
# split at the mark:screen=showcase lines the game writes, not the script's own "came" lines): Restomod's alone, on the player's page and on a rival's
peek() {
    awk -v n="$2" '/^mark:screen=showcase/ { page++ } page == n && /^mark:tile_peek=start/ { found = 1 } END { exit !found }' "$work/user/logs/spirited-drive.log"
    if [ $? = 0 ]; then
        [ $profile = restomod ] || fail "$profile: the RECORDS face of the Video tile peeked on the $1's page (the original screen has none)"
    else
        [ $profile != restomod ] || fail "$profile: the RECORDS face of the Video tile did not show on the $1's page"
    fi
}

for profile in ${PROFILES:-restomod stock restored}; do
    case $profile in restomod | stock | restored) ;; *) fail "PROFILES: '$profile' is no profile"; continue ;; esac
    # one session: the player's page, back to Control Central, the rival's page
    panel_blank=""
    [ $profile = restomod ] && panel_blank="$(blank),$(shot pl_c),"
    walk $profile "$player_page,$(over),$(shot pl_a),$(tile),$(shot pl_b),$panel_blank$(back $profile),$rival_page,$(over),$(shot rv_a),$(tile),$(shot rv_b)" ||
        { fail "$profile: the walk to the player's showcase and the rival's"; continue; }
    # no click of the walk starts the car's movie: the next Escape would end the movie and not the page, which then leaves only on its own idle time (two minutes)
    awk '/^mark:screen=showcase/ { page = 1 } page && /^mark:movie=/ { exit 1 }' "$work/user/logs/spirited-drive.log" || fail "$profile: a click of the walk started the car's movie"
    # the player's page: in Restomod the tile is there and a click on it opens the panel (the box changes); in Stock and Restored the screen is the original's: no tile, nothing opens
    if [ $profile = restomod ]; then
        differ pl_a pl_b || fail "$profile: a click on the SETUP tile of the player's page opened nothing"
        differ pl_a pl_c || fail "$profile: a click on blank space inside the panel closed it"
    else
        differ pl_a pl_b && fail "$profile: a click where SETUP was opened a panel on the player's page (the original screen has no tile)"
    fi
    peek player 1
    # the rival's page: no tile in any profile, so the click in its place changes nothing
    differ rv_a rv_b && fail "$profile: a click where SETUP was opened a panel on a rival's page"
    peek rival 2
done

# the open panel's rows moved by the keys (the pad's arrows are the same keys) sound as a row under the pointer does (0x47): opened by the mouse on the tile, as a player does
case ${PROFILES:-restomod} in *restomod*)
    if walk restomod "$player_page,$(tile),0:WAIT:mark:setup_panel=open:$step,500:DOWN,500:UP,$(back restomod)"; then
        n=$(awk '/^mark:setup_panel=open/ { open = 1 } /^mark:setup_panel=closed/ { open = 0 } open && /^mark:menu_sound=47$/ { n++ } END { print n + 0 }' "$work/user/logs/spirited-drive.log")
        [ "$n" = 2 ] || fail "Down and Up in the Car Setup panel sounded $n times, not 2"
    else fail "the walk through the Car Setup panel's rows"; fi
    # UP from the first row goes round to the foot; LEFT and RIGHT there change the button, with the sound the pointer makes moving between them
    if walk restomod "$player_page,$(tile),0:WAIT:mark:setup_panel=open:$step,500:UP,500:LEFT,500:RIGHT,$(back restomod)"; then
        n=$(awk '/^mark:setup_panel=open/ { open = 1 } /^mark:setup_panel=closed/ { open = 0 } open && /^mark:menu_sound=47$/ { n++ } END { print n + 0 }' "$work/user/logs/spirited-drive.log")
        [ "$n" = 3 ] || fail "Up to the foot, Left and Right there sounded $n times, not 3"
    else fail "the walk to the Car Setup panel's buttons"; fi ;;
esac

[ "$failures" = 0 ] || exit 1
echo "ok"
