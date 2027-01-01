#!/bin/sh
# The light's tables made at the race's load (light_tables_prime) are the ones the first frame would have made: Alpine's tunnel (AL1) and AL3 at night and by day, a race run to tick 30 at a few
# nodes, drawn with the prime and with TNFS_NO_LIGHT_PRIME=1 (the tables made inside the frames, as before), give the same picture byte for byte. The two drives of a
# node run side by side, each with its own user folder. The tunnels' light files are main's of cd627f90.
# usage: tests/light_prime_game.sh <tnfs binary> <original/ dir>      (run from the repo's root)  Exit 77 (skipped) without the CD's data.
set -u
bin=$1
original=$2
[ -d "$original" ] || { echo "skipped: no $original"; exit 77; }
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_light_prime.XXXXXX")
fx=tests/fixtures/track_light
fail=0
shot() {   # track time node out env user
  u="$work/$6"; rm -rf "${u:?}"; mkdir -p "$u"
  . "$(dirname "$0")/../tools/capture_preset.sh" && capture_preset_files "$u" && printf 'psx_dir=\nlight_effects=1\n' >> "$u/port.cfg"
  printf 'light_effects=1\n' >> "$u/restomod.cfg"
  env $5 TNFS_RUN=1 TNFS_FRAMES=30 TNFS_LIGHT_TIME=$2 TNFS_WEATHER=clear TNFS_AUTOPILOT=1 TNFS_VIEW=3 TNFS_NO_HUD=1 TNFS_START_NODE=$3 SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy TNFS_PREF_DIR="$u/pref" TNFS_NO_SEND=1 \
    timeout -k 5 300 "$bin" --data "$original" --user "$u" --mods "$work/mods_$1" --drive "$1" --car 3 --racers 1 --node 20 --screenshot "$4" > /dev/null 2>&1
}
for track in AL1 AL3; do
  mkdir -p "$work/mods_$track/track_light"
  cp "$fx/${track}_main_cd627f90.txt" "$work/mods_$track/track_light/$track.txt"
  case $track in AL1) nodes="300 1590 1600" ;; *) nodes="300 620 630" ;; esac
  for time in day night; do
    for node in $nodes; do
      shot $track $time $node "$work/a.ppm" "TNFS_NO_LIGHT_PRIME=1" user_a &
      shot $track $time $node "$work/b.ppm" "TNFS_X=1" user_b &
      wait
      if [ ! -s "$work/a.ppm" ] || [ ! -s "$work/b.ppm" ]; then echo "FAIL: $track $time node $node: no picture"; fail=1
      elif ! cmp -s "$work/a.ppm" "$work/b.ppm"; then echo "FAIL: $track $time node $node: the primed tables draw another picture"; fail=1
      fi
      rm -f "$work/a.ppm" "$work/b.ppm"
    done
  done
done
rm -rf "$work"
[ $fail = 0 ] && echo "ok: the primed light tables draw the first frames' pictures"
exit $fail
