#!/bin/sh
# golden_frames.sh BUILD OUT.md5: writes one "md5  <track>_v<view>.ppm" line per frame of the reference
# set, in a fixed order, so the following tasks can diff their own frames against it.
#
# The frame of each run: TNFS_VIEW=v --drive TRACK --entry 400 --screenshot (track_viewer's headless frame
# path: 400 steps at full throttle and then one picture), headless with the SDL dummy drivers and timeout -k,
# in a temp dir of its own that is deleted at the end (also when a frame is missing). rc != 0 and nothing
# written to OUT.md5 if any of the 15 frames is missing.
#
# The captures are deterministic, so the same build gives the same 15 hashes every time.
#
# BUILD: the dir holding tnfs (as `nix develop -c cmake --build build/release` leaves it); the game's data
#        (original/) is taken from $PWD/original, as tnfs's default is.
# OUT.md5: where the lines go; "-" writes them to stdout.
# POSIX sh (it runs under MSYS2 too, where zsh is not installed).
set -u
export PATH=/nix/var/nix/profiles/default/bin:$PATH   # timeout (coreutils), as the other tools/*.sh do

build=${1:?usage: golden_frames.sh BUILD OUT.md5}
out=${2:?usage: golden_frames.sh BUILD OUT.md5}
bin=$(cd "$build" 2>/dev/null && pwd -P)/tnfs
data=${PWD}/original

TRACKS="TR1 CY1 AL1"
VIEWS="0 1 2 5 9"
ticks=400
secs=60

if [ ! -x "$bin" ]; then echo "golden_frames.sh: no tnfs in $build" >&2; exit 1; fi
if [ ! -d "$data" ]; then echo "golden_frames.sh: no data in $data" >&2; exit 1; fi

# `md5 -q` is macOS's; md5sum prints the hash and the name itself, so its output is cut down to the hash.
# `md5 -q` is asked of /dev/null rather than read off a help text: on a box whose md5 is a coreutils md5sum
# under the name, the help lists --quiet but the option is not there.
md5_probe=$(md5 -q /dev/null 2>/dev/null)
if [ -n "${MD5_CMD:-}" ]; then
  md5of() { eval "$MD5_CMD"; }
elif [ "${#md5_probe}" -eq 32 ] && [ -z "$(printf '%s' "$md5_probe" | tr -d '0-9a-f')" ]; then
  md5of() { md5 -q "$1"; }
else
  md5of() { md5sum "$1" | cut -d' ' -f1; }
fi

tmp=$(mktemp -d "${TMPDIR:-/tmp}/golden_frames.XXXXXX") || exit 1
trap 'rm -rf "${tmp:?}"' EXIT
trap 'exit 1' INT TERM
# the player's own files stay out: an empty --user dir holds them, so the frames are Stock '96's, the exe's
mkdir -p "$tmp/mods" || exit 1
missing=0
count=0
: > "$tmp/lines"

for track in $TRACKS; do
  for view in $VIEWS; do
    ppm=$tmp/${track}_v${view}.ppm
    log=$tmp/${track}_v${view}.log
    SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy TNFS_VERBOSE=1 TNFS_VIEW=$view timeout -k 5 $secs \
      "$bin" --user "$tmp/mods" --drive "$track" --entry $ticks --screenshot "$ppm" >"$log" 2>&1
    rc=$?
    if [ ! -s "$ppm" ]; then
      # the first line is fixed words and numbers only (gate_pictures.sh prints it in a public log and nothing else of this output): the game's status (124 timeout, 137 killed) and how many lines it logged
      echo "golden_frames.sh: no ${track}_v${view}.ppm (status $rc, $(wc -l < "$log" | tr -d ' ') log lines, see below)" >&2
      cat "$log" >&2
      missing=1
      continue
    fi
    printf '%s\n' "$(md5of "$ppm")  ${track}_v${view}.ppm" >> "$tmp/lines"
    count=$((count + 1))
  done
done

if [ "$missing" -eq 0 ]; then
  if [ "$out" = - ]; then
    cat "$tmp/lines"
  else
    mkdir -p "$(dirname "$out")" || exit 1
    cat "$tmp/lines" > "$out"
  fi
  echo "golden_frames.sh: $count frames -> $out" >&2
else
  echo "golden_frames.sh: $count of 15 frames, nothing written to $out" >&2
fi
exit $missing
