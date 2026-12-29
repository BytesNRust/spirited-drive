#!/bin/sh
# The pictures of a whole track, with no CD (tests/track_kit_fixture.sh): editor/kit_art.h against a kit, then the window as the author
# uses it, headless: the Look step lists the pictures, a painted one is marked, Open asks for its file, Revert puts it back.
# usage: editor_kit_art.sh EDITOR STUDIO TEST_PROGRAM PSD_TEST_PROGRAM
set -u
editor=$1
studio=$2
unit_bin=$3
psds=$4
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
mkdir "$work/tmp" && export TMPDIR="$work/tmp/"
export SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy SDL_AUDIODRIVER=dummy
failures=0
# a failure also says why in the public log (tests/gate_note.sh): which check and the last run's steps; the unit program's own failed checks by their line
. "$(dirname "$0")/gate_note.sh"
fail() { echo "FAIL: $*" >&2; failures=$((failures + 1)); gate_note editor_kit_art "$1" 1 "$work/log"; }
unit_run() {
    "$unit_bin" "$@" 2>"$work/unit.err"; unit_status=$?
    cat "$work/unit.err" >&2
    [ "$unit_status" = 0 ] || LC_ALL=C grep -E '[.]c:[0-9]+:|runtime error|Sanitizer' "$work/unit.err" | head -5 | LC_ALL=C sed 's#[^ "(=]*[/\\]##g; s/^/GATE-LOG: editor_kit_art: /' >&2
    return "$unit_status"
}
unit=unit_run
KIT_SCENERY="1 2"   # the stage has two scenery textures, a bank each
. "$(dirname "$0")/track_kit_fixture.sh"

kit="$work/ws/tracks/my-road"
mkdir -p "$work/ws/tracks"
"$studio" track kit --data "$data" --port-data "$port" --from CL --id my-road --stem MYROAD --name "My Road" --out "$kit" >"$work/log" 2>&1 || { fail "track kit: $(cat "$work/log")"; exit 1; }

cp "$work/p.png" "$work/red.png"
png "$work/red.png" 200 0
"$unit" "$kit" "$work/red.png" || fail "kit_art against the kit"
"$unit" --add "$kit" "$work/red.png" many || fail "adding pictures to the kit"
"$unit" --add-road "$kit" "$work/red.png" || fail "adding a road texture to the kit"
# an added road texture reaches the built track
cp -R "$kit" "$work/road-kit"
made=$("$unit" --keep-road "$work/road-kit" "$work/red.png") || fail "keeping a road texture"
"$studio" track build "$work/road-kit" >"$work/log" 2>&1 || fail "build with an added road texture: $(cat "$work/log")"
"$unit" --size "$work/road-kit/build/piece/SIMDATA/ETRACKFM"/*1_001.FAM "c0/c11/$made" >/dev/null || fail "the built track has no c0/c11/$made"

run() { gate_start; "$editor" "$kit" --workspace "$work/ws" --user "$work/u" --cd "$data" --port-data "$port" --frames 6 --steps "$1" >"$work/log" 2>&1; }
picture=$(cd "$kit/stage1/art/day-english" && find . -name '*.png' | sed 's|^\./||' | LC_ALL=C sort | head -1)
[ -n "$picture" ] || fail "the fixture kit has no picture"
file="$kit/stage1/art/day-english/$picture"
cp "$file" "$work/made.png"
cp "$file" "$work/made1.png"

run "ui-click:step_Look,patience:10,ui-focus:Pictures,patience:5,ui-click:kit_art_picture_0,patience:5,ui-click:kit_art_open,patience:5,ui-rect:kit_art_preview" || fail "the Look step: $(tail -5 "$work/log")"
grep -q "^open file: .*/stage1/art/day-english/$picture\$" "$work/log" || fail "Open asked for no file: $(grep -i open "$work/log")"

echo painted >>"$file"
run "ui-click:step_Look,patience:10,ui-focus:Pictures,patience:5,ui-click:kit_art_picture_0,patience:5,ui-rect:kit_art_changed,ui-click:kit_art_revert,patience:10" || fail "Revert: $(tail -5 "$work/log")"
cmp -s "$file" "$work/made.png" || fail "Revert did not put the picture back"

# Read again keeps the place: the stage, the bank and the picture picked (the second picture of stage 2, then the file is asked for again)
second=$(cd "$kit/stage2/art/day-english" && find . -name '*.png' | sed 's|^\./||' | LC_ALL=C sort | sed -n 2p)
[ -n "$second" ] || fail "the fixture kit has one picture only"
run "ui-click:step_Look,patience:10,ui-focus:Pictures,patience:5,ui-click:kit_art_stage,patience:5,ui-click:kit_art_stage_2,patience:5,ui-click:kit_art_picture_1,patience:5,ui-click:kit_art_reload,patience:10,ui-click:kit_art_open,patience:5,ui-rect:kit_art_preview" || fail "Read again: $(tail -5 "$work/log")"
grep -q "^open file: .*/stage2/art/day-english/$second\$" "$work/log" || fail "Read again lost the place: $(grep -i 'open file' "$work/log")"

# the Look step's masks: the stage's own folder, listed over the kit's art; Create PSD writes the texture's PSD from the kit's pictures, not into the built folder
run "ui-click:step_Look,patience:10,ui-focus:Track masks,patience:10,ui-rect:tmask_stage,ui-rect:tmask0_row" || fail "the masks of a whole track: $(tail -5 "$work/log")"
[ -f "$kit/stage1/masks/scenery_00.png" ] || fail "the fixture kit has no mask"
j=0; made=
while [ $j -lt 3 ] && [ -z "$made" ]; do
    run "ui-click:step_Look,patience:10,ui-focus:Track masks,patience:10,mask-select:$j,ui-click:tmask_create_psd,patience:5" || true
    made=$(ls "$kit/stage1/art-source/textures/"*.psd 2>/dev/null | head -1)
    j=$((j + 1))
done
[ -n "$made" ] || fail "Create PSD made nothing in stage1/art-source/textures: $(tail -5 "$work/log")"
[ ! -d "$kit/stage1/art-source/masks" ] || fail "an original track's folders appeared in a kit"
"$studio" track build "$kit" >"$work/log" 2>&1 || fail "build with a PSD beside the masks: $(cat "$work/log")"
[ -z "$(find "$kit/build/piece" -name '*.psd')" ] || fail "a PSD went into the built piece"

# the Look step makes a PSD of every texture of the stage; a PSD untouched leaves the pictures as they are
cp -R "$kit/stage1/art" "$work/art-before"
run "ui-click:step_Look,patience:10,ui-focus:Pictures,patience:5,ui-click:kit_art_psds,patience:20,ui-rect:kit_art_psds" || fail "Make texture PSDs: $(tail -5 "$work/log")"
[ "$(ls "$kit/stage1/art-source/textures/"*.psd 2>/dev/null | wc -l)" -gt 1 ] || fail "Make texture PSDs made no PSDs: $(grep -i psd "$work/log" | tail -3)"
"$studio" track build "$kit" >"$work/log" 2>&1 || fail "build with every texture PSD: $(cat "$work/log")"
diff -r "$work/art-before" "$kit/stage1/art" >/dev/null || fail "a PSD nobody painted changed a picture"
painted=$("$psds" --repaint "$kit") || fail "no texture PSD to paint"
run "ui-click:step_Look,patience:20" || fail "opening a kit with a painted PSD: $(tail -5 "$work/log")"
cmp -s "$work/art-before/day-english/$painted" "$kit/stage1/art/day-english/$painted" && fail "the painted PSD did not reach $painted"
cp -R "$work/art-before/." "$kit/stage1/art/"
rm -rf "${kit:?}/stage1/art-source"

# a kit of before: its masks-psd comes into the texture PSD, and the build makes its PNG, also for a stage that is not on show
mkdir -p "$kit/stage2/masks-psd" && "$unit" --paint-psd "$kit/stage2/masks-psd/scenery_00.psd" || fail "no painted PSD"
rm -rf "$kit/build"
run "build" || fail "the build with a PSD of stage 2: $(tail -5 "$work/log")"
[ -f "$kit/stage2/masks/scenery_00.png" ] || fail "the build left stage 2's PSD without its PNG: $(grep '^build' "$work/log")"
[ -f "$kit/build/piece/track_masks/MYROAD2/scenery_00.png" ] || fail "stage 2's mask is not in the piece: $(find "$kit/build/piece" -name '*.png' | grep -i mask | head)"

# a resized picture reaches the built track, and a bank too big for the game's buffer is refused at the build
"$unit" "$kit" "$work/red.png" >/dev/null || fail "the kit after the runs"
first=$(cd "$kit/stage1/art/day-english" && find . -name '*.png' | sed 's|^\./||' | LC_ALL=C sort | head -1)
run "ui-click:step_Look,patience:10,ui-focus:Pictures,patience:5,ui-click:kit_art_picture_0,patience:5,ui-click:kit_art_size_w,key:Cmd+A,ui-text:64,key:Tab,ui-click:kit_art_size_h,key:Cmd+A,ui-text:48,key:Tab,ui-click:kit_art_resize,patience:10,ui-rect:kit_art_size_note" || fail "Resize in the window, then Problems names the picture: $(tail -5 "$work/log")"
grep -q "^ui rect: kit_art_size_note " "$work/log" || fail "no size warning in Problems: $(grep -i 'ui rect' "$work/log" | tail -2)"
rm -rf "$kit/build"
"$studio" track build "$kit" >"$work/log" 2>&1 || fail "build with a resized picture: $(cat "$work/log")"
built=$("$unit" --size "$kit/build/piece/SIMDATA/ETRACKFM/MYROAD1_001.FAM" "$first")
[ "$built" = 64x48 ] || fail "the built track's picture is $built, not 64x48"
run "ui-click:step_Look,patience:10,ui-focus:Pictures,patience:5,ui-click:kit_art_picture_0,patience:5,ui-click:kit_art_revert,patience:10" || fail "Revert after Resize: $(tail -5 "$work/log")"
# from $work: a step holds 47 characters, too few for the whole path
(cd "$work" && run "ui-click:step_Look,patience:10,ui-focus:Pictures,patience:5,ui-click:kit_art_picture_0,patience:5,ui-click:kit_art_replace_png,ui-text:red.png,ui-click:kit_art_replace,patience:10") || fail "Replace in the window: $(tail -5 "$work/log")"
cmp -s "$kit/stage1/art/day-english/$first" "$work/made1.png" && fail "Replace changed nothing"

# Replace with "In every bank" ticked reaches the same picture of the other banks of the stage; Revert is still one bank at a time
for bank in day-german dusk; do cp "$kit/stage1/art/$bank/$first" "$work/before-$bank.png"; done
(cd "$work" && run "ui-click:step_Look,patience:10,ui-focus:Pictures,patience:5,ui-click:kit_art_picture_0,patience:5,ui-click:kit_art_all_banks,ui-click:kit_art_replace_png,ui-text:red.png,ui-click:kit_art_replace,patience:10") || fail "Replace in every bank: $(tail -5 "$work/log")"
for bank in day-german dusk; do
    [ -f "$kit/stage1/art/$bank/$first" ] || fail "the other bank $bank has no $first"
    cmp -s "$kit/stage1/art/$bank/$first" "$work/before-$bank.png" && fail "In every bank left $bank's $first as it was"
done
# Add picks the new picture, so Revert takes it out at once
(cd "$work" && run "ui-click:step_Look,patience:10,ui-focus:Pictures,patience:5,ui-click:kit_art_replace_png,ui-text:red.png,ui-click:kit_art_add,patience:10,ui-click:kit_art_revert,patience:10") || fail "Add then Revert: $(tail -5 "$work/log")"
[ ! -f "$kit/stage1/art/day-english/c1/c2/entries.tsv" ] || fail "the added picture was not the picked one: $(grep -i 'picture\|texture\|revert' "$work/log" | tail -3)"
# Add in the window, from $work: the picture becomes texture 2 at its own size, and the built track has it
(cd "$work" && run "ui-click:step_Look,patience:10,ui-focus:Pictures,patience:5,ui-click:kit_art_replace_png,ui-text:red.png,ui-click:kit_art_add,patience:10") || fail "Add in the window: $(tail -5 "$work/log")"
[ -f "$kit/stage1/art/day-english/c1/c2/entries.tsv" ] || fail "Add made no bank: $(grep -i 'picture\|texture' "$work/log" | tail -3)"
rm -rf "$kit/build"
"$studio" track build "$kit" >"$work/log" 2>&1 || fail "build with an added picture: $(cat "$work/log")"
added=$(cd "$kit/stage1/art/day-english" && find c1/c2 -name '*.png' | head -1)
built=$("$unit" --size "$kit/build/piece/SIMDATA/ETRACKFM/MYROAD1_001.FAM" "$added")
[ "$built" = 32x32 ] || fail "the built track's added picture is $built, not 32x32"

# Add road texture in the window: picture 0 is a road picture; the new group is picked, so Revert takes it out again
(cd "$work" && run "ui-click:step_Look,patience:10,ui-focus:Pictures,patience:5,ui-click:kit_art_picture_0,patience:5,ui-click:kit_art_replace_png,ui-text:red.png,ui-click:kit_art_add_road,patience:10,ui-click:kit_art_revert,patience:10") || fail "Add road texture then Revert: $(tail -5 "$work/log")"
[ ! -f "$kit/stage1/art/day-english/c0/c11/entries.tsv" ] || fail "the added road texture was not the picked one: $(grep -i 'picture\|texture\|revert' "$work/log" | tail -3)"
(cd "$work" && run "ui-click:step_Look,patience:10,ui-focus:Pictures,patience:5,ui-click:kit_art_picture_0,patience:5,ui-click:kit_art_replace_png,ui-text:red.png,ui-click:kit_art_add_road,patience:10") || fail "Add road texture in the window: $(tail -5 "$work/log")"
[ -f "$kit/stage1/art/day-english/c0/c11/entries.tsv" ] || fail "Add road texture made no bank: $(grep -i 'picture\|texture' "$work/log" | tail -3)"

# a stage with one scenery bank, as a circuit's: the new picture is one more entry of it
single="$work/one"
mkdir -p "$single/ws/tracks"
( work="$single"; KIT_SCENERY=1; . "$(dirname "$0")/track_kit_fixture.sh"
  "$studio" track kit --data "$data" --port-data "$port" --from CL --id one-road --stem ONEROAD --name "One Road" --out "$single/ws/tracks/one-road" >"$work/log" 2>&1 || { fail "track kit: $(cat "$work/log")"; exit 1; }
  "$unit" --add "$single/ws/tracks/one-road" "$work/p.png" single || exit 1
  "$unit" --keep "$single/ws/tracks/one-road" "$work/p.png" >/dev/null || exit 1
  "$studio" track build "$single/ws/tracks/one-road" >"$work/log" 2>&1 || { fail "build of a single bank with an added entry: $(cat "$work/log")"; exit 1; }
  built=$(cd "$single/ws/tracks/one-road/stage1/art/day-english" && "$unit" --size "$single/ws/tracks/one-road/build/piece/SIMDATA/ETRACKFM/ONEROAD1_001.FAM" "$(find c1/c0 -name '*0100.png' | head -1)")
  [ "$built" = 40x48 ] || { fail "the single bank's added picture is $built, not 40x48"; exit 1; }
) || fail "the single bank"

"$unit" --oversize "$kit" || fail "no oversize bank"
"$unit" --add-road-full "$kit" "$work/red.png" || fail "a road texture past the game's file size"
rm -rf "$kit/build"
"$studio" track build "$kit" >"$work/log" 2>&1 && fail "a bank past the game's buffer was built"
grep -q "FAM" "$work/log" || fail "the refusal names no file: $(tail -3 "$work/log")"

[ "$failures" = 0 ] || exit 1
echo ok
