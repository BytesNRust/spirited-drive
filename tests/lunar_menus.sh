#!/bin/sh
# Lunar Springs from the menus (dep59 Lunar L9), in Restomod with the moon on, by the game's own marks (every WAIT's text under 32 bytes):
#   race         Control Central, the right arrow three times to Lunar's track screen, a lap with the autopilot, the circuit results, the totals
#                and Control Central again; the records written are Lunar's (race_records_tracks2.dat holds the id "lunar")
#   pause        a race on Lunar, Esc: the pause menu's map is Rusty's in greys (the moon's), not the desert's oranges
#   best_times   Lunar's track screen, its Best Times: the screen opens and the walk reaches its end; a picture is saved
# usage: lunar_menus.sh TNFS ORIGINAL_DIR [PART...]   (no PART: race pause best_times). KEEP=1 keeps the scratch folder.
set -u
abs() { case $1 in /* | [A-Za-z]:/*) echo "$1" ;; *) echo "$PWD/$1" ;; esac; }   # the game runs from the scratch folder
tnfs=$(abs "$1")
orig=$(abs "$2")
shift 2
parts=${*:-race abandon pause best_times}
[ -f "$orig/SIMDATA/MISC/AL1.TRI" ] || { echo "skip: no AL1.TRI in $orig"; exit 77; }
work=$(mktemp -d)
trap '[ -n "${KEEP:-}" ] && echo "kept $work" >&2 || find "$work" -delete' EXIT
failures=0
fail() { echo "FAIL: $*" >&2; failures=$((failures + 1)); }
export SDL_VIDEO_DRIVER=dummy SDL_RENDER_DRIVER=software SDL_AUDIO_DRIVER=dummy SDL_AUDIODRIVER=dummy ASAN_OPTIONS=detect_leaks=0

wf() { printf '0:WAIT:mark:%s:%s' "$1" "${2:-3000}"; }
click() { printf '%s:CLICK:%s:%s' "${3:-300}" "$1" "$2"; }
to_track_select() {   # the title to Lunar's track screen: three arrows past Rusty's list entry
    # neither hold (some 5 s each) is waited out, as in tools/menu_walk.sh: the boot screen gets an Esc if its let_go mark has not come 1 s in (the script's
    # first turn is the boot screen's first read of the keys, so the ELSE comes before the WAIT), the title a Left if Game Mode has not come 1 s after
    # the movie's Esc (the title takes a Left at once; an Esc there it sees as the movie's, still held, and it took 3 s); that ELSE has no WAIT for the
    # title's mark before it (under ASan that turn came only once Game Mode was up, and an Esc took the quit box; Game Mode, on Single Player, does
    # nothing with a Left); each ELSE presses only while its WAIT's mark is still to come
    printf '%s' "0:ELSE:ESC:1,$(wf let_go),$(wf 'movie=' 20000),500:ESC,0:ELSE:LEFT:1,$(wf screen=game_mode),$(click 310 215),$(wf screen=name_box),300:TEXT:R,300:ENTER,$(wf screen=central),$(click 400 320),$(wf screen=track_select),$(click 392 456),$(click 392 456),$(click 392 456)"
}
fresh_user() {
    mkdir -p "$work/user"
    printf "profile=%s\n" "${PROFILE:-restomod}" > "$work/user/port.cfg"
    printf 'lunar_springs=1\n' > "$work/user/restomod.cfg"
}
play() {   # the script; the game's log is left in $work/user/logs. The race's clock runs eight times faster (no key is sent while a race runs but pause's Esc, 3 s into a race of some 7 s)
    rm -rf "$work/user"
    fresh_user
    (cd "$work" && env TNFS_CLOCK_RATE=8 TNFS_AUTOPILOT=1 TNFS_LAPS=1 TNFS_NO_SEND=1 TNFS_VERBOSE=1 TNFS_INPUT_SETTLE=300 TNFS_SHOT_DIR="$work/shots" \
        TNFS_INPUT_SCRIPT="$1" timeout -k 5 400 "$tnfs" --data "$orig" --user "$work/user" >"$work/out" 2>&1)
}
log() { grep -a "" "$work/user/logs/spirited-drive.log" 2>/dev/null; }
# the walk's last WAIT (mark walk_end) never comes: it ends the game when it times out, so it is not a fault
no_script_fault() {
    bad=$(log | grep -a "input script: step.*\(timed out\|not written\)\|bad TNFS_INPUT_SCRIPT" | grep -av walk_end | head -2)
    [ -z "$bad" ] || fail "$1: the script faulted: $bad"
}

mkdir -p "$work/shots"
for part in $parts; do
    case $part in
    race)
        sc="$(to_track_select),$(click 30 455),$(wf 'car=' ),$(click 40 450),$(wf results=circuit 90000),300:ENTER,0:ELSE:ENTER:5,$(wf results=best_totals 20000),300:ENTER,0:ELSE:ENTER:5,$(wf screen=after_race),300:ENTER,0:ELSE:ENTER:5,$(wf 'car=' 60),0:WAIT:mark:walk_end:1"
        play "$sc"
        no_script_fault race
        for m in results=circuit results=best_totals screen=after_race; do log | grep -aq "mark:$m" || fail "race: no mark $m"; done
        # after the game Control Central still has Lunar picked (its card says track 10), not Rusty's desert
        last=$(log | grep -a "mark:card=" | tail -1)
        case $last in *"mark:card=10 "*) ;; *) fail "race: Control Central after the game does not hold Lunar: $last" ;; esac
        [ -f "$work/user/race_records_tracks2.dat" ] && grep -aq "lunar" "$work/user/race_records_tracks2.dat" || fail "race: no Lunar record under the id lunar"
        ;;
    abandon)
        # a game given up (Esc, End game, yes) from Lunar: Control Central still holds Lunar
        sc="$(to_track_select),$(click 30 455),$(wf 'car=' ),$(click 40 450),$(wf race_keys 90000),1500:ESC,$(wf race_menu 60000),300:UP,300:ENTER,$(wf yes_no 60000),300:Y,$(wf 'car=' 60000),2000:SHOT:after,0:WAIT:mark:walk_end:1"
        play "$sc"
        no_script_fault abandon
        last=$(log | grep -a "mark:card=" | tail -1)
        case $last in *"mark:card=10 "*) ;; *) fail "abandon: Control Central after a game given up does not hold Lunar: $last" ;; esac
        ;;
    pause)
        sc="$(to_track_select),$(click 30 455),$(wf 'car=' ),$(click 40 450),$(wf race_keys 90000),3000:ESC,$(wf race_menu 60000),1500:SHOT:pause,0:WAIT:mark:walk_end:1"
        play "$sc"
        no_script_fault pause
        [ -s "$work/shots/pause.ppm" ] || fail "pause: no picture saved"
        log | grep -aq "could not be made grey" && fail "pause: the map was not made grey"
        # the map's box (the picture is the window's, twice 640 x 480): Rusty's desert oranges gone, the moon's greys
        orange=$(python3 -I - "$work/shots/pause.ppm" <<'PY'
import sys
d = open(sys.argv[1], 'rb').read()
head = d.split(b'\n', 3)
w, h = map(int, head[1].split())
px = head[3]
sx, sy = w / 640, h / 480
n = 0
for y in range(int(100 * sy), int(375 * sy)):
    for x in range(int(325 * sx), int(605 * sx)):
        r, g, b = px[3 * (y * w + x):3 * (y * w + x) + 3]
        n += r > 80 and r > g + 40 and g > b + 15
print(n)
PY
)
        [ "${orange:-x}" -lt 2000 ] 2>/dev/null || fail "pause: the map is in Rusty's desert colours ($orange orange pixels)"
        ;;
    best_times)
        sc="$(to_track_select),$(click 560 460),$(wf screen=best_times),300:MOUSE:5:475,1500:SHOT:btlunar,0:WAIT:mark:walk_end:1"
        play "$sc"
        no_script_fault best_times
        log | grep -aq "mark:screen=best_times" || fail "best_times: the screen did not open"
        [ -s "$work/shots/btlunar.ppm" ] || fail "best_times: no picture saved"
        ;;
    *) fail "unknown part $part" ;;
    esac
done
[ "$failures" -eq 0 ] && echo PASS
exit "$failures"
