#!/bin/sh
# Lost Vegas (TR4) is raced at night whatever time of day was left set on another track: its time item is hidden and the card says Night, but the race took the
# saved light_time, so the light of that hour was loaded. With the light effects (Restomod) and light_time=day or dusk saved, the race's conditions are the
# night's (time 3); the original look (no light effects) stays by day, and another track keeps the saved time.
# usage: tests/vegas_night_game.sh <tnfs binary> <original/ dir>    Exit 77 (skipped) without the CD's data.
set -u
bin=$(cd "$(dirname "$1")" && pwd)/$(basename "$1")
original=$(cd "$2" 2> /dev/null && pwd) || original=$2
[ -d "$original" ] || { echo "skipped: no $original"; exit 77; }
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_vegas_night.XXXXXX")
mkdir -p "$work/user"
status=0
check() {   # TRACK PROFILE SAVED_TIME WANTED_TIME
  printf 'profile=%s\npsx_dir=\n' "$2" > "$work/user/port.cfg"
  printf 'light_time=%s\n' "$3" > "$work/user/$2.cfg"
  (cd "$work" && env TNFS_RENDER_SCALE=1 TNFS_AUTOPILOT=1 TNFS_FRAMES=1 SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy TNFS_NO_SEND=1 TNFS_PREF_DIR="$work/pref" timeout -k 5 600 "$bin" --data "$original" --user "$work/user" --drive "$1" --node 2 --screenshot "$work/s.ppm" --verbose > "$work/run.out" 2>&1) ||
    { echo "FAIL: $1 $2 $3: the run failed: $(tail -2 "$work/run.out")"; status=1; return; }
  got=$(grep '^race conditions: time ' "$work/run.out" | head -1)
  case $got in
    "race conditions: time $4,"*) ;;
    *) echo "FAIL: $1 $2 with $3 saved: wanted time $4, got '$got'"; status=1 ;;
  esac
}
check TR4 restomod day 3
check TR4 restomod dusk 3
check TR4 stock day 0
check TR1 restomod dusk 2
[ $status -eq 0 ] && echo "vegas_night_game: ok"
find "$work" -delete
exit $status
