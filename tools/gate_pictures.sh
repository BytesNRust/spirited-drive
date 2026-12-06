#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The picture checks of a gate: the golden frames against tests/golden/frames.md5, the render bands' frames against a run without bands, a window run with bands, and every menu
# target walked with the reference binary (the previous main's) and with this build's, the pictures compared.
# The CI log is public and the pictures, the game's logs and the tools' messages carry what they read from the CD: this script prints its own verdict lines only (a check or a
# target's name, same / DIFF / failed, counts; for a missing golden frame its name, the game's status and its log's line count, read from golden_frames' fixed line and checked against frames.md5). Everything else goes to files in WORKDIR, which the job deletes. To see why one failed, run it on a machine that has the data.
# usage: gate_pictures.sh REF_TNFS BUILD_DIR WORKDIR        (BUILD_DIR holds this build's tnfs and tnfs-studio; REF_TNFS "-": no menus, the Gate's Intel job and tools/local_checks.sh)
#   EXPECTED  menu targets whose difference is meant (words of a-z, 0-9, -)
#   GATE_TIMEOUT  the command that bounds the game's runs (default timeout, or gtimeout)
#   GATE_TOOLS, GATE_SH, GATE_DATA  the folder of the checks, the shell that runs them (default sh) and the CD data, for tests/gate_pictures.sh
set -u
ref=${1:?usage: gate_pictures.sh REF_TNFS BUILD_DIR WORKDIR}
build=${2:?usage: gate_pictures.sh REF_TNFS BUILD_DIR WORKDIR}
work=${3:?usage: gate_pictures.sh REF_TNFS BUILD_DIR WORKDIR}
abs() { case $1 in /* | [A-Za-z]:/*) echo "$1" ;; *) echo "$PWD/$1" ;; esac; }
[ "$ref" = - ] || ref=$(abs "$ref")
build=$(abs "$build")
work=$(abs "$work")
repo=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd) || exit 2
tools=${GATE_TOOLS:-$repo/tools}
sh=${GATE_SH:-sh}
data=${GATE_DATA:-$repo/original}
expected=${EXPECTED:-}
case $expected in *[!a-z0-9\ -]*) echo "gate_pictures: EXPECTED holds more than target names"; exit 2 ;; esac
[ "$ref" = - ] || [ -x "$ref" ] || { echo "gate_pictures: no reference binary"; exit 2; }
[ -x "$build/tnfs" ] || { echo "gate_pictures: no tnfs in the build"; exit 2; }
[ -d "$data" ] || { echo "gate_pictures: no CD data"; exit 2; }
# a system without coreutils has no timeout (GitHub's macOS): said here, not as a status 127 of every check that needs it
limit=${GATE_TIMEOUT:-$(command -v timeout || command -v gtimeout)}
command -v "$limit" >/dev/null 2>&1 || { echo "gate_pictures: no timeout or gtimeout (coreutils)"; exit 2; }
cd "$repo" || exit 2
mkdir -p "$work/window/mods" "$work/window/user" || exit 2
failures=0
bad() { echo "$*"; failures=$((failures + 1)); }

# the golden frames
"$sh" "$tools/golden_frames.sh" "$build" "$work/golden.md5" > "$work/golden.log" 2>&1
gstatus=$?
# both lists without carriage returns: a Windows checkout of frames.md5 has CRLF lines, and a name with a CR in it matched no frame (run 47662579359: 15 frames made, 15 "missing")
tr -d '\r' < "$repo/tests/golden/frames.md5" > "$work/frames.want" || exit 2
tr -d '\r' < "$work/golden.md5" > "$work/golden.got" 2>/dev/null
same=0 diff=0 missing=0
while read -r sum name; do
    got=$(awk -v n="$name" '$2 == n { print $1 }' "$work/golden.got" 2>/dev/null)
    if [ -z "$got" ]; then missing=$((missing + 1))
    elif [ "$got" = "$sum" ]; then same=$((same + 1))
    else diff=$((diff + 1)); echo "golden DIFF ${name%.ppm}"
    fi
done < "$work/frames.want"
echo "golden: $same same, $diff DIFF, $missing missing"
if [ "$missing" -gt 0 ]; then   # why a frame is missing, without the game's text (it can carry what it read from the CD): golden_frames' own status and its log's line count, its fixed lines (no tnfs, no data, the frames made) and, of a frame in frames.md5, the game's status and its log's line count
    echo "golden: golden_frames.sh status $gstatus, $(wc -l < "$work/golden.log" | tr -d ' ') log lines, $(cat "$work/golden.md5" 2>/dev/null | grep -c .) lines written"
    tr -d '\r' < "$work/golden.log" 2>/dev/null | sed -n \
        -e 's/^golden_frames\.sh: no tnfs in .*$/golden: golden_frames.sh found no tnfs in the build/p' \
        -e 's/^golden_frames\.sh: no data in .*$/golden: golden_frames.sh found no data folder/p' \
        -e 's/^golden_frames\.sh: \([0-9]*\) of 15 frames, nothing written to .*$/golden: \1 of 15 frames made/p'
    tr -d '\r' < "$work/golden.log" 2>/dev/null | sed -n 's/^golden_frames\.sh: no \([A-Za-z0-9_]*\.ppm\) (status \([0-9]*\), \([0-9]*\) log lines, see below)$/\1 \2 \3/p' | while read -r gname gcode glines; do
        awk -v n="$gname" '{ sub(/\r$/, "") } $2 == n { found = 1 } END { exit !found }' "$repo/tests/golden/frames.md5" && echo "golden: $gname missing, game status $gcode, $glines log lines"
    done
fi
[ "$same" -gt 0 ] && [ "$diff" -eq 0 ] && [ "$missing" -eq 0 ] || failures=$((failures + 1))

# the render bands: the same pictures with four as with none
TNFS_DATA=$data "$sh" "$tools/frame_compare.sh" "$build" "TNFS_BANDS=0" "TNFS_BANDS=4" > "$work/frames.log" 2> "$work/frames.err"
status=$?
sed -n 's/^DIFF  \([A-Za-z0-9_]*\)$/frame DIFF \1/p' "$work/frames.log"
same=$(grep -c '^same  ' "$work/frames.log")
diff=$(grep -c '^DIFF  ' "$work/frames.log")
echo "frame_compare: $same same, $diff DIFF of 90"
[ "$status" -eq 0 ] && [ "$same" -eq 90 ] || failures=$((failures + 1))

# a window run with bands: still running when its time is up (timeout's 124), neither crashed nor gone
SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy TNFS_BANDS=auto "$limit" -k 5 "${GATE_WINDOW_SECONDS:-15}" \
    "$build/tnfs" --data "$data" --mods "$work/window/mods" --user "$work/window/user" --drive TR1 > "$work/window.log" 2>&1
status=$?
if [ "$status" -eq 124 ]; then echo "window_bands: ok"; else bad "window_bands: FAILED (status $status)"; fi

if [ "$ref" = - ]; then
    echo "menus: not run (no reference)"
else
# the menus, the previous main's binary against this one
rm -rf "${work:?}/menus"   # a run before this one left its car piece there, which is not written twice
DATA=$data JOBS=${JOBS:-4} EXPECTED=$expected "$limit" -k 10 1500 "$sh" "$tools/menu_compare.sh" "$ref" "$build/tnfs" "$work/menus" > "$work/menus.log" 2> "$work/menus.err"
status=$?
sed -n \
    -e 's/^\([a-z0-9-]*\): same$/menu \1: same/p' \
    -e 's/^\([a-z0-9-]*\): differs \([0-9]*\) px (expected).*/menu \1: differs \2 px (expected)/p' \
    -e 's/^\([a-z0-9-]*\): differs \([0-9]*\) px (diff:.*/menu \1: differs \2 px/p' \
    -e 's/^\([a-z0-9-]*\): differs, no pixel count.*/menu \1: differs, no pixel count/p' \
    -e 's/^\([a-z0-9-]*\): walk failed (\([AB+]*\)).*/menu \1: walk failed (\2)/p' \
    -e 's/^\([a-z0-9-]*\): new in B .*/menu \1: new in B/p' \
    "$work/menus.log"
# a target left out for want of its car piece is coverage lost, not a pass
if grep -q '^added-setup: left out' "$work/menus.err"; then bad "menu added-setup: left out"; fi
summary=$(grep -xE 'menu_compare: [0-9]+ same, [0-9]+ differ, [0-9]+ failed(, [0-9]+ expected)?(, [0-9]+ new in B)?, of [0-9]+' "$work/menus.log")
if [ -n "$summary" ]; then echo "$summary"; fi
if [ "$status" -ne 0 ]; then bad "menu_compare: FAILED (status $status)"
elif [ -z "$summary" ]; then bad "menu_compare: FAILED (status 0, no summary)"
fi
fi

if [ "$failures" -eq 0 ]; then echo "gate_pictures: ok"; exit 0; fi
echo "gate_pictures: FAILED"
exit 1
