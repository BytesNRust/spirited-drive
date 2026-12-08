#!/bin/sh
# Escape on the car showcase's video stops the video and nothing else: the showcase is still there (its music goes on and no screen is left). The key that stopped the movie
# was still down when the showcase read keys again, and its own timer had armed it by then: it read the same press as its Quit (game/sys/input.c: input_swallow_held).
# usage: showcase_video_esc.sh TNFS REPO ORIGINAL_DIR
set -u
abs() { case $1 in /* | [A-Za-z]:/*) echo "$1" ;; *) echo "$PWD/$1" ;; esac; }
tnfs=$(abs "$1")
orig=$(abs "$3")
[ -f "$orig/SIMDATA/CARSPECS/DVIPER.PBS" ] || { echo "skip: no CD in $orig"; exit 77; }
work=$(mktemp -d)
trap 'find "$work" -delete' EXIT
export SDL_VIDEO_DRIVER=dummy SDL_RENDER_DRIVER=software SDL_AUDIO_DRIVER=dummy SDL_AUDIODRIVER=dummy ASAN_OPTIONS=detect_leaks=0

step=60
wait_for() { printf '0:WAIT:mark:%s:%s' "$1" "$step"; }
click() { printf '0:CLICK:%s:%s' "$1" "$2"; }   # no fixed wait: a click goes once the screen has been still, and reading the pointer, for TNFS_INPUT_SETTLE
# the boot screen and the title are cut short by a Left sent only when the next mark has not come within 1 s (ELSE), as in content_menus: a key ends either hold
to_central="0:ELSE:LEFT:1,$(wait_for movie=),300:ESC,$(wait_for screen=title),0:ELSE:LEFT:1,$(wait_for screen=game_mode)"
to_central="$to_central,$(click 310 215),$(wait_for screen=name_box),300:TEXT:R,300:ENTER,$(wait_for screen=central)"
player_page="$(click 180 200),$(wait_for screen=showcase)"
# the pointer on the Video tile, Enter plays the movie, Escape stops it; the walk ends on a WAIT that never comes, 3 s after the movie's end
script="$to_central,$player_page,500:MOUSE:376:265,1000:ENTER,$(wait_for movie=),1500:ESC,$(wait_for movie_end),0:WAIT:mark:walk_end:3"
mkdir -p "$work/user" && printf 'profile=restomod\n' > "$work/user/port.cfg"
(cd "$work" && env TNFS_VERBOSE=1 TNFS_INPUT_SETTLE=300 TNFS_INPUT_SCRIPT="$script" \
    timeout -k 5 600 "$tnfs" --data "$orig" --user "$work/user" >"$work/out" 2>&1)
rc=$?
log="$work/user/logs/spirited-drive.log"
failures=0
fail() { echo "FAIL: $*" >&2; failures=$((failures + 1)); }
[ $rc -eq 3 ] && grep -q "WAIT mark:walk_end timed out" "$log" || fail "the walk did not reach its end (status $rc: $(grep 'input script: step.*timed out' "$log" | head -1))"
grep -q "mark:movie_end skipped=1" "$log" || fail "the movie was not stopped by the key"
# after the movie's end the showcase's own music starts again; a showcase that quit would fade it out and go back to Central
after=$(awk '/^mark:movie_end skipped=1/ { text = "" } { text = text "\n" $0 } END { print text }' "$log")   # from the last movie's end (the first one is the intro's)
printf '%s\n' "$after" | grep -q "mark:music play=showcase.asf" || fail "the showcase's music did not come back after the movie"
printf '%s\n' "$after" | grep -q "mark:music fade" && fail "the showcase was left after the movie: its music faded out"
[ $failures -eq 0 ] || { echo "GATE-LOG: showcase_video_esc: $failures checks failed"; exit 1; }
echo "ok: Escape on the showcase's video leaves the showcase up"
