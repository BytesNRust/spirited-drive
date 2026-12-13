#!/bin/sh
# A whole track opens in the plan view (read only), with no CD (tests/track_kit_fixture.sh): editor/kit_plan.h against a kit and its CD, then the
# window as the author uses it, headless: the Card step shows the plan, the stage radio shows the next stage.
# usage: editor_kit_plan.sh EDITOR STUDIO TEST_PROGRAM
set -u
editor=$1
studio=$2
unit=$3
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
mkdir "$work/tmp" && export TMPDIR="$work/tmp/"
export SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy SDL_AUDIODRIVER=dummy
failures=0
fail() { echo "FAIL: $*" >&2; failures=$((failures + 1)); }
. "$(dirname "$0")/track_kit_fixture.sh"

kit="$work/ws/tracks/my-road"
mkdir -p "$work/ws/tracks"
"$studio" track kit --data "$data" --port-data "$port" --from CL --id my-road --stem MYROAD --name "My Road" --out "$kit" >"$work/log" 2>&1 || { fail "track kit: $(cat "$work/log")"; exit 1; }

"$unit" "$kit" "$data" || fail "kit_plan against the CD's TRI"

run() { "$editor" "$kit" --workspace "$work/ws" --user "$work/u" --cd "$data" --port-data "$port" --frames 6 --steps "$1" >"$work/log" 2>&1; }
run "patience:5,ui-rect:kit_plan,kit-plan,ui-click:kit_plan_stage2,patience:5,kit-plan" || fail "the plan view: $(tail -5 "$work/log")"
grep -q "^kit plan: stage 1 nodes [1-9][0-9]* " "$work/log" || fail "no plan of stage 1: $(grep -i plan "$work/log")"
grep -q "^kit plan: stage 2 nodes [1-9][0-9]* " "$work/log" || fail "the radio did not show stage 2: $(grep -i plan "$work/log")"

[ "$failures" -eq 0 ] || exit 1
echo "ok"
