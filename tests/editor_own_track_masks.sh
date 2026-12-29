#!/bin/sh
# The Masks panel on an own track (dep103's plug-in: TrackArtSource), headless: a track project's art-source/masks PSDs make art-generated/track_masks PNGs, the rows carry the sizes of the
# project's own art (its GENERIC.FAM), the panel is in the track room's list, and a PSD saved again makes its PNG again. No CD data.
# usage: editor_own_track_masks.sh EDITOR REPO MAKE_TEST_PSD
. "$(dirname "$0")/editor_headless_common.sh"
make_psd=$3
ws="$work/ws"
mkdir -p "$ws"
run() { "$editor" --workspace "$ws" --user "$work/u" --port-data "$work/data" "$@"; }
mkdir -p "$work/data"

out=$(run --frames 8 --steps new-track:1,title 2>&1) || fail "New track: $out"
dir="$ws/tracks/road-1"
[ -f "$dir/project.ini" ] || fail "no track project: $(ls "$ws/tracks")"

# the masks panel is in the room's panels, and an own track with no masks says so
out=$(run --frames 6 "$dir" --steps print-panels 2>&1) || fail "print-panels: $out"
echo "$out" | grep -q 'Track masks' || fail "the track room does not list the Track masks panel: $out"
out=$(run --frames 6 "$dir" --steps masks-print 2>&1)
echo "$out" | grep -q '^masks: 19 to_make 0' && [ "$(echo "$out" | grep -c ': no mask,')" = 19 ] || fail "a track with no masks lists its 19 textures, none with a mask: $out"

# two PSDs (one painted, one with lamps): the PNGs are made, sized by the project's art
mkdir -p "$dir/art-source/masks"
"$make_psd" "$dir/art-source/masks/slot_00.psd" paint
"$make_psd" "$dir/art-source/masks/slot_03.psd" lamps
out=$(run --frames 6 "$dir" --steps masks-print 2>&1) || fail "masks-print: $out"
echo "$out" | grep -q '^masks: 19 to_make 0' && [ "$(echo "$out" | grep -c ': no mask,')" = 17 ] || fail "the masks are not made and counted (19 textures, 17 with no mask): $out"
echo "$out" | grep -q '^mask slot_00: ok, 128x256' || fail "slot_00 is not ok at the art's size: $out"
echo "$out" | grep -q '^mask slot_03: ok, 128x256' || fail "slot_03 is not ok at the art's size: $out"
[ -s "$dir/art-generated/track_masks/slot_00.png" ] && [ -s "$dir/art-generated/track_masks/slot_03.png" ] || fail "the PNGs were not written: $(ls "$dir/art-generated/track_masks" 2>&1)"

# the shown mask is drawn over the project's texture
out=$(run --frames 6 "$dir" --steps mask-select:0 --shot "$work/mask.png" 2>&1) || fail "mask-select: $out"
[ -s "$work/mask.png" ] || fail "no picture of the Masks panel"

# a PSD with another mask: its PNG is made again on the next open
before=$(cksum < "$dir/art-generated/track_masks/slot_00.png")
sleep 1
"$make_psd" "$dir/art-source/masks/slot_00.psd" lamps
out=$(run --frames 6 "$dir" --steps masks-print 2>&1) || fail "masks-print after the change: $out"
[ "$(cksum < "$dir/art-generated/track_masks/slot_00.png")" != "$before" ] || fail "a PSD saved again did not make its PNG again: $out"

# a slow disk: the PNGs are made off the window's thread, the window goes on drawing and says so meanwhile
rm -rf "${dir:?}/art-generated/track_masks"
out=$(TNFS_JOB_SLOW_MS=4000 run --frames 30 "$dir" --steps "ui-hover:masks_making,0.5,poll-wait:6,status" 2>&1) || fail "slow disk: no window that says the masks are being made: $out"
echo "$out" | grep -q 'masks: 2 PNGs made from the PSDs' || fail "slow disk: the masks were not made: $out"
[ -s "$dir/art-generated/track_masks/slot_00.png" ] && [ -s "$dir/art-generated/track_masks/slot_03.png" ] || fail "slow disk: the PNGs were not written"

# Create PSD on a texture with no PSD: the PSD is made in art-source/masks (in C: no python, no tools folder), it is a PSD (the file's magic and the reader's own words), the row goes to "not painted yet",
# a second Create PSD never goes over it, and the same through the clicked button
out=$(run --frames 6 "$dir" --steps masks-print 2>&1)
i=$(echo "$out" | grep '^mask ' | grep -n ': no mask,' | head -1 | cut -d: -f1)
name=$(echo "$out" | grep '^mask ' | sed -n "${i}p" | sed 's/^mask \([^:]*\):.*/\1/')
i=$((i - 1))
[ -n "$name" ] && [ ! -e "$dir/art-source/masks/$name.psd" ] || fail "no texture without a PSD to try Create PSD on: $out"
out=$(run --frames 6 "$dir" --steps mask-psd:$i,status,masks-print 2>&1) || fail "Create PSD: $out"
[ -s "$dir/art-source/masks/$name.psd" ] && [ "$(head -c 4 "$dir/art-source/masks/$name.psd")" = 8BPS ] || fail "Create PSD did not make $name.psd: $out"
echo "$out" | grep -q "$name.psd made in art-source/masks" || fail "Create PSD says nothing: $out"
echo "$out" | grep "^mask $name:" | grep -q 'no mask painted' || fail "the new PSD's row is not the not-painted state: $(echo "$out" | grep "^mask $name:")"
[ "$(ls -A "$dir/art-source/masks" | grep -c '^\.')" = 0 ] || fail "Create PSD left a scratch file: $(ls -A "$dir/art-source/masks")"
made=$(cksum < "$dir/art-source/masks/$name.psd")
run --frames 6 "$dir" --steps mask-psd:$i >/dev/null 2>&1 && fail "Create PSD went over a PSD that is there"
[ "$(cksum < "$dir/art-source/masks/$name.psd")" = "$made" ] || fail "the PSD changed under a second Create PSD"

# the same through the clicked button, in the default window: Create PSD is beside the With mask only switch, above the table
j=$(echo "$out" | grep '^mask ' | grep -n ': no mask,' | head -1 | cut -d: -f1)
name2=$(echo "$out" | grep '^mask ' | sed -n "${j}p" | sed 's/^mask \([^:]*\):.*/\1/')
j=$((j - 1))
[ -n "$name2" ] && [ ! -e "$dir/art-source/masks/$name2.psd" ] || fail "no second texture without a PSD: $out"
out=$(run --frames 20 "$dir" --steps "mask-select:$j,ui-focus:Track masks,ui-click:tmask_create_psd,status" 2>&1) || fail "the clicked Create PSD: $out"
[ "$(head -c 4 "$dir/art-source/masks/$name2.psd" 2>/dev/null)" = 8BPS ] || fail "the clicked Create PSD did not make $name2.psd: $out"
echo "$out" | grep -q "$name2.psd made in art-source/masks" || fail "the clicked Create PSD says nothing: $out"

# a row with no PNG to lay over (a PSD with nothing painted, or one that cannot be read) still shows the game's texture, as a row with no mask does
out=$(run --frames 20 "$dir" --steps "mask-select:$j,ui-focus:Track masks,ui-rect:tmask_picture" 2>&1) || fail "a not-painted PSD's row shows no picture: $out"
printf 'not a psd' > "$dir/art-source/masks/$name2.psd"
out=$(run --frames 20 "$dir" --steps "masks-print,mask-select:$j,ui-focus:Track masks,ui-rect:tmask_picture" 2>&1) || fail "an unreadable PSD's row shows no picture: $out"
echo "$out" | grep -q "^mask $name2: .*unreadable" || fail "the junk PSD's row is not the unreadable state: $(echo "$out" | grep "^mask $name2:")"

# the game keeps four colours of the lit areas: four say nothing, a fifth is said in the panel
"$make_psd" "$dir/art-source/masks/slot_01.psd" lit4
out=$(run --frames 20 "$dir" --steps "masks-print,ui-focus:Track masks,ui-rect:tmask_colours" 2>&1) && fail "four lit colours are said not to fit: $out"
"$make_psd" "$dir/art-source/masks/slot_02.psd" lit1
out=$(run --frames 20 "$dir" --steps "masks-print,ui-focus:Track masks,ui-rect:tmask_colours" --shot "$work/colours.png" 2>&1) || fail "five lit colours and the panel does not say so: $out"

[ "$failures" = 0 ] || exit 1
