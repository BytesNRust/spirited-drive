#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Spirited Drive Manager's Tournaments page, headless, on a scratch player folder: the game's own cannot be changed; Duplicate and New make
# the player's; a race is added, moved and given its conditions, a car left out, the rules switched; Rename and Delete; a change the game
# could not race is refused.
# The card's picture: a PNG dropped on the page is cropped and saved, Cancel keeps none, Default takes it away; one of ours takes none.
# usage: manager_tournaments.sh <tnfs-launcher> <tnfs> <source dir>
set -eu
manager=$1
tnfs=$2
source=$3
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_manager_tournaments.XXXXXX")
trap 'rm -rf "${work:?}"' EXIT
export SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy TNFS_PREF_DIR="$work/player" TNFS_NO_SEND=1
mkdir "$work/player"
printf 'profile=restomod\n' > "$work/player/port.cfg"
dir="$work/player/tournaments"

fail() { echo "FAIL: $1" >&2; cat "$work/out" >&2; [ -d "$dir" ] && head -50 "$dir"/*.ini >&2; exit 1; }
open() { "$manager" --data "$work" --user "$work/player" --game "$tnfs" --frames 3 --click page_tournaments "$@" > "$work/out" 2>&1 || fail "the Manager did not run ($*)"
    if grep -q 'share an ImGui ID' "$work/out"; then fail "two widgets answer the pointer as one ($*)"; fi; }

# the game's own are shown first and nothing in them changes
open --click trk0 --click tn_tab_cars --click car0 --click tn_tab_rules --click rule0
[ ! -d "$dir" ] || [ -z "$(ls "$dir")" ] || fail "one of ours wrote a file"

open --click tn_new
[ -f "$dir/tournament.ini" ] || fail "New made no tournament"
grep -qx "race=rusty" "$dir/tournament.ini" || fail "a new one does not start on Rusty Springs"

# the fourth on the list: City added as race 2 (a stage takes no reverse), moved first, at night in fog
open --click tourn3 --click trk0 --click race_up1 --click time0 --click weather0
grep -qx "race=city time=dawn weather=fog" "$dir/tournament.ini" || fail "the added race, its move or its conditions"
open --click tourn3 --click reverse0
grep -q "^why: " "$work/out" || fail "a stage reversed was not refused"
grep -q reverse "$dir/tournament.ini" && fail "the refused change was saved"

open --click tourn3 --click mirror1 --click laps_down1
grep -qx "race=rusty laps=7 mirror" "$dir/tournament.ini" || fail "the circuit's laps and mirror"

open --click tourn3 --click tn_tab_cars --click car0 --click tn_tab_rules --click rule0 --click rule1 --click rule2
grep -q "^cars=" "$dir/tournament.ini" || fail "a car was not left out"
grep -qx "order=fixed" "$dir/tournament.ini" && grep -qx "car_change=locked" "$dir/tournament.ini" && grep -qx "conditions=free" "$dir/tournament.ini" ||
    fail "the rules"

open --click tourn3 --click tn_rename --type Europa --click name_ok
grep -qx "name=Europa" "$dir/tournament.ini" || fail "Rename did not"
open --click tourn0 --click tn_duplicate
[ "$(ls "$dir"/*.ini | wc -l | tr -d ' ')" = 2 ] || fail "Duplicate of one of ours made no file"
open --click tourn3 --click tn_delete --click delete_ok
[ "$(ls "$dir"/*.ini | wc -l | tr -d ' ')" = 1 ] || fail "Delete did not"

rm -rf "${dir:?}"
picture="$work/photo.png"
cp "$source/data/tournament_cards/midnight-cup.png" "$picture"
open --click tn_new --click "drop:$picture" --click crop_cancel
[ ! -f "$dir/tournament.png" ] || fail "Cancel saved a picture"
open --click tourn3 --click "drop:$picture" --click crop_ok
[ -f "$dir/tournament.png" ] || fail "the dropped picture was not saved"
open --click tourn3 --click tn_default_picture
[ ! -f "$dir/tournament.png" ] || fail "Default picture did not remove it"
echo junk > "$work/junk.png"
open --click tourn3 --click "drop:$work/junk.png"
grep -q "^why: " "$work/out" || fail "a file that is no picture was not refused"
rm -f "${dir:?}/tournament.png"
open --click tourn3 --click "drop:$picture" --click "drop:$work/junk.png" --click crop_ok
[ -f "$dir/tournament.png" ] || fail "a file that is no picture, dropped on the crop, lost the picture being cropped"
rm -f "${dir:?}/tournament.png"
open --click tourn0 --click "drop:$picture"
grep -q "^why: " "$work/out" || fail "one of ours took a picture"
open --click tourn0 --click tn_duplicate
[ "$(ls "$dir"/*.png | wc -l | tr -d ' ')" = 1 ] || fail "the copy of one of ours has no picture"
# Make a mod (BYTES-685): the player's tournament as a zip in exports/
open --click tourn3 --click tn_mod --click mod_ok
[ "$(ls "$work/player/exports" | grep -c '\.zip$')" = 1 ] || fail "Make a mod wrote no zip"

echo OK
