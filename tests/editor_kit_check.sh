#!/bin/sh
# Check in Studio for a cloned track (a whole CD track): the bar's button builds the piece and says whether it can be; a refusal is red and in Problems.
# Usage: editor_kit_check.sh <tnfs-track-editor> <tnfs-studio>
# Runs on the synthetic disc of tests/track_kit_fixture.sh. Environment: TNFS_GENERATOR=<dir>, TNFS_TEST_DIR=<fresh scratch dir to keep>. Prints SKIP when the CD data or the python modules are missing.
set -u

editor=$1
studio=$2
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
mkdir "$work/tmp" && export TMPDIR="$work/tmp/"
export SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy SDL_AUDIODRIVER=dummy
fail() { echo "FAIL: $*" >&2; exit 1; }
. "$(dirname "$0")/track_kit_fixture.sh"   # makes $data and $port

mkdir -p "$work/ws/tracks" "$work/u"
kit=$work/ws/tracks/my-road
"$studio" track kit --data "$data" --port-data "$port" --from CL --id my-road --stem MYROAD --name "My Road" --out "$kit" >"$work/log" 2>&1 || fail "cannot make the clone: $(cat "$work/log")"

run() { perl -e 'alarm 120; exec @ARGV' "$editor" "$kit" --workspace "$work/ws" --user "$work/u" --game no-game --cd "$data" --port-data "$port" --window 1280x800 --frames 6 --steps "$1" >"$work/log" 2>&1; }

run "patience:5,print-check,ui-click:check_count,build-wait,patience:5,print-check" || fail "Check: $(tail -5 "$work/log")"
grep -q '^check: Check | plain$' "$work/log" || fail "the bar offers no Check before anything was checked: $(grep '^check:' "$work/log")"
grep -q '^check: No problems | green$' "$work/log" || fail "a good clone does not pass: $(grep -i 'check\|build' "$work/log")"
[ -f "$kit/build/my-road.zip" ] || fail "Check built nothing"

echo "not a row" >>"$kit/stage1/road/nodes.tsv"
run "patience:5,ui-click:check_count,build-wait,patience:5,print-check,ui-rect:kit_check_refused" || fail "Check of a broken clone: $(grep -v "^ld:" "$work/log" | tail -12)"
grep -q '^check: 1 problem | red$' "$work/log" || fail "a clone that cannot be built does not say so: $(grep -i 'check\|build' "$work/log")"
grep -q '^ui rect: kit_check_refused ' "$work/log" || fail "Problems does not say why: $(grep -i 'ui rect' "$work/log")"
echo OK
