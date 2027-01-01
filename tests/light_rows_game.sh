#!/bin/sh
# A file's `rows` and `paint` lines in the game and the two dumps Studio reads (drive_light.c): AL1 at dusk with `rows 1590 1595` of 200 in the underpass. TNFS_LIGHT_ROWS_BEFORE has the rows the game made, without
# the file's own `rows` lines (dark at the outer points there); TNFS_LIGHT_ROWS_DUMP has the light of the run, where the line's nodes are lit at every point.
# usage: tests/light_rows_game.sh <tnfs binary> <original/ dir>      (run from the repo's root)  Exit 77 (skipped) without the CD's data.
set -u
bin=$1
original=$2
[ -d "$original" ] || { echo "skipped: no $original"; exit 77; }
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_rows.XXXXXX")
mkdir -p "$work/user" "$work/mods/track_light"
. "$(dirname "$0")/../tools/capture_preset.sh" && capture_preset_files "$work/user" && printf 'psx_dir=\n' >> "$work/user/port.cfg"
awk '{ print } $1 == "time" && $2 == "C" { print "  rows 1590 1595 200 200 200 200 200 200 200 200 200 200 200"; print "  paint 1600 255 255 255 255 255 255 255 255 255 255 255" }' data/track_light/AL1.txt > "$work/mods/track_light/AL1.txt"
TNFS_LIGHT_TIME=dusk TNFS_WEATHER=clear TNFS_LIGHT_ROWS_DUMP="$work/after" TNFS_LIGHT_ROWS_BEFORE="$work/before" TNFS_AUTOPILOT=1 TNFS_FRAMES=1 SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy TNFS_PREF_DIR="$work/pref" \
  timeout -k 5 300 "$bin" --data "$original" --user "$work/user" --mods "$work/mods" --drive AL1 --node 30 --screenshot "$work/s.ppm" > /dev/null 2>&1
points() {   # file node: its eleven values
  awk -v n="$2" '$1 == "node" && $2 == n { for (i = 3; i <= 13; i++) printf "%s%s", $i, (i < 13 ? " " : "\n") }' "$work/$1" 2> /dev/null
}
status=0
[ "$(head -1 "$work/before" 2> /dev/null)" = "time C" ] || { echo "FAIL: the dump of the made rows does not say its time of day: $(head -1 "$work/before" 2> /dev/null)"; status=1; }
for n in 1590 1592 1595; do
  after=$(points after $n); before=$(points before $n)
  [ -n "$after" ] && [ -n "$before" ] || { echo "FAIL: node $n is not in both dumps"; status=1; continue; }
  case " $after " in *" 0 "*) echo "FAIL: node $n has a dark point though the file's rows light it: $after"; status=1 ;; esac
  [ "$before" != "$after" ] || { echo "FAIL: node $n: the made rows are the file's: $before"; status=1; }
done
dark=0
for n in 1596 1600 1605; do case " $(points before $n) " in *" 0 "*) dark=1 ;; esac; done
[ "$(points after 1600)" = "255 255 255 255 255 255 255 255 255 255 255" ] || { echo "FAIL: node 1600's paint did not reach the light: $(points after 1600) (made: $(points before 1600))"; status=1; }
[ $dark = 1 ] || { echo "FAIL: the made rows of the underpass are not dark anywhere: is this the right place?"; status=1; }
# made in code with no track light file: the underpass stays dark beyond the wall foot (the floor for steep faces must not lift a tunnel's walls)
TNFS_TRACK_LIGHT_FILE=0 TNFS_LIGHT_TIME=day TNFS_WEATHER=clear TNFS_LIGHT_ROWS_BEFORE="$work/code_before" TNFS_LIGHT_ROWS_DUMP="$work/code" TNFS_AUTOPILOT=1 TNFS_FRAMES=1 SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy TNFS_PREF_DIR="$work/pref" \
  timeout -k 5 300 "$bin" --data "$original" --user "$work/user" --drive AL1 --node 30 --screenshot "$work/s.ppm" > /dev/null 2>&1
[ "$(head -1 "$work/code_before" 2> /dev/null)" = "time B" ] && [ -n "$(points code_before 1600)" ] || { echo "FAIL: a light with no file gave Studio no made rows: $(head -2 "$work/code_before" 2> /dev/null)"; status=1; }
for n in 1596 1600; do
  set -- $(points code $n)
  [ "${4:-}" = 0 ] || { echo "FAIL: node $n of the made underpass is lit beyond the wall foot: $(points code $n)"; status=1; }
done
[ $status -eq 0 ] && echo "light_rows_game: ok"
find "$work" -delete
exit $status
