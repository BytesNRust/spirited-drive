#!/bin/sh
# Clone, headless, as the author does it: the start screen's Clone... window makes a car from one of the game's, a track from an original's road, and a copy of a project of one's own, under the
# name typed, and opens it; New > Car (the empty car) is editor_empty_car.sh's, and "Whole track" cannot be chosen. Needs the player's game files (original/): skipped without them.
# usage: editor_clone.sh EDITOR REPO
. "$(dirname "$0")/editor_headless_common.sh"
repo=$2
[ -f "$repo/original/SIMDATA/CARFAMS/DVIPER.CFM" ] || { echo "skip: no original/"; exit 77; }
ws="$work/ws"
mkdir -p "$ws"
run() { "$editor" --workspace "$ws" --user "$work/u" --cd "$repo/original" --port-data "$repo/data" --frames 6 --steps "$1" >"$work/log" 2>&1; }
typed() { echo "ui-click:wizard_name,patience:5,ui-text:$1,patience:5,ui-click:wizard_create,patience:30,title"; }

# a car from one of the game's (the first: the Supra)
run "ui-click:origin_clone,patience:10,$(typed 'Red one')" || fail "Clone of a game car: $(tail -3 "$work/log")"
grep -q '^title: .*red-one' "$work/log" || fail "the cloned car is not the one open: $(tail -3 "$work/log")"
for line in id=red-one 'name=Red one' sound_from=supra type=car; do
    grep -qx "$line" "$ws/cars/red-one/mod.ini" 2>/dev/null || fail "mod.ini lacks $line"
done
grep -qx "base=TSUPRA" "$ws/cars/red-one/studio/origin.ini" 2>/dev/null || fail "the car does not say what it was made from"

# a track as the window offers it: the first original that can be copied (the open roads before TR1 are too long)
run "ui-click:origin_clone,patience:10,ui-click:wizard_track,patience:5,$(typed 'First')" || fail "Clone with the offered original: $(tail -3 "$work/log")"
grep -qx "base=TR1" "$ws/tracks/first/studio/origin.ini" 2>/dev/null || fail "the offered original cannot be copied: $(cat "$ws/tracks/first/studio/origin.ini" 2>&1)"

# another one from the list (the 11th base: TR2)
run "ui-click:origin_clone,patience:10,ui-click:wizard_track,patience:5,ui-click:wizard_base,patience:5,ui-click:wizard_base_10,patience:5,$(typed 'Coast')" || fail "Clone of an original's road: $(tail -3 "$work/log")"
grep -qx 'name=Coast' "$ws/tracks/coast/project.ini" 2>/dev/null || fail "the track was not made"
grep -qx "base=TR2" "$ws/tracks/coast/studio/origin.ini" 2>/dev/null || fail "the track does not say what it was made from: $(cat "$ws/tracks/coast/studio/origin.ini" 2>&1)"

# a project of one's own, track and car: its own name and id, the source untouched
before=$(cksum < "$ws/tracks/coast/project.ini")
run "ui-click:origin_clone,patience:10,ui-click:wizard_track,patience:5,ui-click:wizard_tab_mine,patience:5,ui-click:wizard_mine,patience:5,ui-click:wizard_mine_coast,patience:5,$(typed 'Coast two')" || fail "Clone of my track: $(tail -3 "$work/log")"
grep -q '^title: .*coast-two' "$work/log" || fail "the cloned track is not the one open: $(tail -3 "$work/log")"
grep -qx 'id=coast-two' "$ws/tracks/coast-two/project.ini" 2>/dev/null || fail "the clone has no id of its own"
grep -qx 'cloned_from=coast' "$ws/tracks/coast-two/studio/origin.ini" 2>/dev/null || fail "the clone does not say what it was cloned from"
grep -qx 'base=TR2' "$ws/tracks/coast-two/studio/origin.ini" 2>/dev/null || fail "the clone lost the original it comes from"
[ "$(cksum < "$ws/tracks/coast/project.ini")" = "$before" ] || fail "cloning changed the source"
run "ui-click:origin_clone,patience:10,ui-click:wizard_tab_mine,patience:5,ui-click:wizard_mine,patience:5,ui-click:wizard_mine_red-one,patience:5,$(typed 'Red two')" || fail "Clone of my car: $(tail -3 "$work/log")"
grep -q '^title: .*red-two' "$work/log" || fail "the cloned car is not the one open: $(tail -3 "$work/log")"
grep -qx 'base=TSUPRA' "$ws/cars/red-two/studio/origin.ini" 2>/dev/null || fail "the clone lost the game car it comes from"
[ "$(grep '^stem=' "$ws/cars/red-two/mod.ini")" != "$(grep '^stem=' "$ws/cars/red-one/mod.ini")" ] || fail "two cars share a stem"

# the same id again: refused in words, the window stays
run "ui-click:origin_clone,patience:10,ui-click:wizard_tab_mine,patience:5,ui-click:wizard_mine,patience:5,ui-click:wizard_mine_red-one,patience:5,ui-click:wizard_name,patience:5,ui-text:Red two,patience:5,ui-click:wizard_create,patience:10,ui-rect:wizard_create" || fail "a taken id: the window did not stay: $(tail -3 "$work/log")"

# New has no car yet: its car choice does nothing; Clone's road-only copy is the only kind of track
run "ui-click:origin_new,patience:10,ui-click:wizard_car,patience:5,ui-rect:wizard_base" && fail "New offers a game car"
grep -q "ui-rect:wizard_base: no such widget drawn" "$work/log" || fail "New car: the run did not end at the missing base: $(tail -3 "$work/log")"
run "ui-click:origin_clone,patience:10,ui-click:wizard_track,patience:5,ui-click:wizard_whole_track,patience:5,ui-rect:wizard_road_only" || fail "no road-only choice: $(tail -3 "$work/log")"

exit $failures
