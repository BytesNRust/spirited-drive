#!/bin/sh
# A dashboard mask with a run outside the screen is not used (the race runs without that cockpit, the log says so); the CD's is.
# usage: tests/dash_mask_game.sh <tnfs binary> <original/ dir>      (run from the repo's root)  Exit 77 (skipped) without the CD's data.
set -u
bin=$1
original=$(cd "$2" 2>/dev/null && pwd) || { echo "skipped: no $2"; exit 77; }
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_dashmask.XXXXXX")
# a data folder of links, with its own copy of the one mask
mkdir -p "$work/data/SIMDATA/DASH" "$work/data/SIMDATA/MISC"
for e in "$original"/*; do [ "${e##*/}" = SIMDATA ] || ln -s "$e" "$work/data/"; done
for e in "$original"/SIMDATA/*; do [ "${e##*/}" = DASH ] || [ "${e##*/}" = MISC ] || ln -s "$e" "$work/data/SIMDATA/"; done
for d in DASH MISC; do for e in "$original/SIMDATA/$d"/*; do ln -s "$e" "$work/data/SIMDATA/$d/"; done; done
run() {
  mkdir -p "$work/$1"
  . "$(dirname "$0")/../tools/capture_preset.sh" && capture_preset_files "$work/$1" && printf 'psx_dir=\n' >> "$work/$1/port.cfg"
  TNFS_VIEW=0 TNFS_FRAMES=1 SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy TNFS_PREF_DIR="$work/pref" \
    timeout -k 5 300 "$bin" --data "$work/data" --user "$work/$1" --drive CL1 --car 3 --node 30 --screenshot "$work/$1.ppm" > "$work/$1.log" 2>&1
}
status=0
run good
[ -s "$work/good.ppm" ] || { echo "FAIL: no screenshot"; status=1; }
! grep -q "no dashboard" "$work/good/logs/spirited-drive.log" || { echo "FAIL: the CD's mask was refused"; status=1; }
mask="$work/data/SIMDATA/DASH/CZR1DH.FMM"
rm "$mask"
cat "$original/SIMDATA/DASH/CZR1DH.FMM" > "$mask"   # a writable copy
# the first run's source, far outside the screen (the first list's offset is the word at +8, its first run 0x16 further)
python3 -I - "$mask" << 'PY'
import struct, sys
d = bytearray(open(sys.argv[1], "rb").read())
struct.pack_into("<I", d, struct.unpack_from("<I", d, 8)[0] + 0x16, 0x10000000)
open(sys.argv[1], "wb").write(d)
PY
run bad
[ -s "$work/bad.ppm" ] || { echo "FAIL: no screenshot with the damaged mask"; status=1; }
grep -q "no dashboard" "$work/bad/logs/spirited-drive.log" || { echo "FAIL: the damaged mask was used"; status=1; }
# the outside view's mask: a damaged MASKHI.MMB leaves the race without that HUD, a damaged part falls back to the .MMB
cat "$original/SIMDATA/DASH/CZR1DH.FMM" > "$mask"
spoil() {   # <file under SIMDATA/MISC> <offset of its first list>
  f="$work/data/SIMDATA/MISC/$1"
  rm "$f"
  cat "$original/SIMDATA/MISC/$1" > "$f"
  python3 -I - "$f" "$2" << 'PY'
import struct, sys
d = bytearray(open(sys.argv[1], "rb").read())
at = struct.unpack_from("<I", d, 8)[0] if sys.argv[2] == "word" else 0
struct.pack_into("<I", d, at + 0x16, 0x10000000)
open(sys.argv[1], "wb").write(d)
PY
}
spoil MASKHI.B00 0
run part
[ -s "$work/part.ppm" ] || { echo "FAIL: no screenshot with a damaged part"; status=1; }
grep -q "the mask from" "$work/part/logs/spirited-drive.log" || { echo "FAIL: the damaged part was used"; status=1; }
spoil MASKHI.MMB word
run mmb
[ -s "$work/mmb.ppm" ] || { echo "FAIL: no screenshot with a damaged .MMB"; status=1; }
grep -q "drive_hud: no SIMDATA/MISC" "$work/mmb/logs/spirited-drive.log" || { echo "FAIL: the damaged .MMB was used"; status=1; }
[ $status -eq 0 ] && echo "dash_mask_game: ok" && rm -rf "${work:?}"
exit $status
