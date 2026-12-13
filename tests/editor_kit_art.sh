#!/bin/sh
# The pictures of a whole track, with no CD (tests/track_kit_fixture.sh): editor/kit_art.h against a kit, then the window as the author
# uses it, headless: the Look step lists the pictures, a painted one is marked, Open asks for its file, Revert puts it back.
# usage: editor_kit_art.sh EDITOR STUDIO TEST_PROGRAM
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

"$unit" "$kit" || fail "kit_art against the kit"

run() { "$editor" "$kit" --workspace "$work/ws" --user "$work/u" --cd "$data" --port-data "$port" --frames 6 --steps "$1" >"$work/log" 2>&1; }
picture=$(cd "$kit/stage1/art/day-english" && find . -name '*.png' | sed 's|^\./||' | LC_ALL=C sort | head -1)
[ -n "$picture" ] || fail "the fixture kit has no picture"
file="$kit/stage1/art/day-english/$picture"
cp "$file" "$work/made.png"

run "ui-click:step_Look,patience:10,ui-click:kit_art_picture_0,patience:5,ui-click:kit_art_open,patience:5,ui-rect:kit_art_preview" || fail "the Look step: $(tail -5 "$work/log")"
grep -q "^open file: .*/stage1/art/day-english/$picture\$" "$work/log" || fail "Open asked for no file: $(grep -i open "$work/log")"

echo painted >>"$file"
run "ui-click:step_Look,patience:10,ui-click:kit_art_picture_0,patience:5,ui-rect:kit_art_changed,ui-click:kit_art_revert,patience:10" || fail "Revert: $(tail -5 "$work/log")"
cmp -s "$file" "$work/made.png" || fail "Revert did not put the picture back"

# Read again keeps the place: the stage, the bank and the picture picked (the second picture of stage 2, then the file is asked for again)
second=$(cd "$kit/stage2/art/day-english" && find . -name '*.png' | sed 's|^\./||' | LC_ALL=C sort | sed -n 2p)
[ -n "$second" ] || fail "the fixture kit has one picture only"
run "ui-click:step_Look,patience:10,ui-click:kit_art_stage,patience:5,ui-click:kit_art_stage_2,patience:5,ui-click:kit_art_picture_1,patience:5,ui-click:kit_art_reload,patience:10,ui-click:kit_art_open,patience:5,ui-rect:kit_art_preview" || fail "Read again: $(tail -5 "$work/log")"
grep -q "^open file: .*/stage2/art/day-english/$second\$" "$work/log" || fail "Read again lost the place: $(grep -i 'open file' "$work/log")"

# the Look step's masks: the stage's own folder, listed over the kit's art; Create PSD writes beside them, not into the built folder
run "ui-click:step_Look,patience:10,ui-focus:Track masks,patience:10,ui-rect:tmask_stage,ui-rect:tmask0_row" || fail "the masks of a whole track: $(tail -5 "$work/log")"
[ -f "$kit/stage1/masks/scenery_00.png" ] || fail "the fixture kit has no mask"
j=0; made=
while [ $j -lt 3 ] && [ -z "$made" ]; do
    run "ui-click:step_Look,patience:10,ui-focus:Track masks,patience:10,mask-select:$j,ui-click:tmask_create_psd,patience:5" || true
    made=$(ls "$kit/stage1/masks-psd/"*.psd 2>/dev/null | head -1)
    j=$((j + 1))
done
[ -n "$made" ] || fail "Create PSD made nothing in stage1/masks-psd: $(tail -5 "$work/log")"
[ ! -d "$kit/stage1/art-source" ] || fail "an original track's folders appeared in a kit"
"$studio" track build "$kit" >"$work/log" 2>&1 || fail "build with a PSD beside the masks: $(cat "$work/log")"
[ -z "$(find "$kit/build/piece" -name '*.psd')" ] || fail "a PSD went into the built piece"

# the build makes every stage's PNGs from its PSDs, also a stage that is not on show (stage 1 is, after an open)
mkdir -p "$kit/stage2/masks-psd" && "$unit" --paint-psd "$kit/stage2/masks-psd/scenery_00.psd" || fail "no painted PSD"
rm -rf "$kit/build"
run "build" || fail "the build with a PSD of stage 2: $(tail -5 "$work/log")"
[ -f "$kit/stage2/masks/scenery_00.png" ] || fail "the build left stage 2's PSD without its PNG: $(grep '^build' "$work/log")"
[ -f "$kit/build/piece/track_masks/MYROAD2/scenery_00.png" ] || fail "stage 2's mask is not in the piece: $(find "$kit/build/piece" -name '*.png' | grep -i mask | head)"

[ "$failures" = 0 ] || exit 1
echo ok
