#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# tools/light_ab.sh with a made-up tnfs: it writes a small PPM and the two lines the tool reads (the engine that ran, the frames' times). No game, no CD data.
# usage: light_ab.sh REPO
set -u
repo=${1:?usage: light_ab.sh REPO}
work=$(mktemp -d)
trap 'rm -rf "${work:?}"' EXIT
failures=0
fail() { echo "FAIL: $*"; failures=$((failures + 1)); }

mkdir -p "$work/build" "$work/data"
cat > "$work/build/tnfs" <<'SH'
#!/bin/sh
track= out= user=
while [ $# -gt 0 ]; do
    case $1 in --drive) track=$2; shift ;; --screenshot) out=$2; shift ;; --user) user=$2; shift ;; esac
    shift
done
grep -q '^profile=restomod$' "$user/port.cfg" || { echo "not a Restomod folder"; exit 3; }
grep -q '^format=16:9$' "$user/restomod.cfg" && [ "${TNFS_VIEW:-}" = 2 ] || { echo "not the capture setup"; exit 3; }
engine=${TNFS_LIGHT_ENGINE:-1}
[ "${FAKE:-}" = missing ] && [ "$engine" = 2 ] && exit 1
[ "${FAKE:-}" = noseam ] || echo "light engine: $engine"
pixel=abc
[ "${FAKE:-}" = differ ] && [ "$engine" = 2 ] && pixel=abd
printf 'P6\n2 1\n255\n%s%s' abc "$pixel" > "$out"
: > "$out".run$$
[ "${TNFS_FRAME_TIMES:-}" = 1 ] && echo "total ${TNFS_FRAMES}: mean 9 us, p50 ${engine}00$(ls "$out".run* 2>/dev/null | wc -l | tr -d " ") us, p95 9 us, max 9 us"
exit 0
SH
chmod +x "$work/build/tnfs"

# run NAME EXPECTED_STATUS [FAKE]: the tool over two tracks, its output in $work/NAME.txt, its pictures in $work/NAME
run() {
    TNFS_DATA="$work/data" TRACKS="AL1 TR1" REPEAT=3 FAKE="${3:-}" sh "$repo/tools/light_ab.sh" "$work/build" "$work/$1" > "$work/$1.txt" 2>&1
    status=$?
    [ "$status" = "$2" ] || { fail "$1: status $status, not $2"; cat "$work/$1.txt"; }
}
has() { grep -qF -- "$2" "$work/$1.txt" || { fail "$1: no line «$2»"; cat "$work/$1.txt"; }; }

run same 0
has same "AL1: 0 pixels differ, frame p50 1: 1001 us, 2: 2001 us"
has same "TR1: 0 pixels differ"
has same "2 tracks, 0 differ, 0 failed"
[ -s "$work/same/AL1_1.ppm" ] && [ -s "$work/same/AL1_2.ppm" ] || fail "same: the two pictures are not kept"

run differ 1 differ
has differ "AL1: 1 pixels differ"
has differ "2 tracks, 2 differ, 0 failed"
[ -s "$work/differ/AL1_diff.png" ] || fail "differ: no diff picture"

run noseam 2 noseam
has noseam "AL1: FAILED: this build does not say «light engine: 1»"
run missing 2 missing
has missing "AL1: FAILED: no picture with engine 2"

[ "$failures" -eq 0 ] || exit 1
echo "light_ab: ok"
