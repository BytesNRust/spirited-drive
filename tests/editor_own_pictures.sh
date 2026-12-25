#!/bin/sh
# The pictures of a track made from scratch, in the window, headless: the Look step lists them (the art unpacked in the project), an untouched one builds
# the same zip; Add puts one in that an object can take, Add road texture puts one in that a point of the road can take, and Revert takes each out
# only while nothing shows it.
# usage: editor_own_pictures.sh EDITOR
. "$(dirname "$0")/editor_headless_common.sh"

p="$work/p"
"$editor" "$p" --user "$work/u0" --frames 2 --save >"$work/log" 2>&1 || fail "New project: $(cat "$work/log")"
run() { "$editor" "$p" --user "$work/u" --window 1280x800 --frames 60 --steps "$1" >"$work/log" 2>&1; }
build() { rm -rf "$p/build"; "$editor" "$p" --user "$work/u" --frames 4 --build >"$work/log" 2>&1 || fail "build: $(cat "$work/log")"; cp "$p"/build/*.zip "$1" || fail "no zip"; }
art="$p/stage1/art/day-english"
pictures="ui-click:step_Look,patience:10,ui-focus:Pictures,patience:5"

build "$work/before.zip"
[ ! -d "$art" ] || fail "a build unpacked the art"

run "$pictures,ui-click:kit_art_picture_0,patience:5,ui-click:kit_art_open,patience:5,ui-rect:kit_art_preview" || fail "the Look step: $(tail -5 "$work/log")"
[ -d "$art" ] || fail "the Pictures tab unpacked nothing: $(tail -5 "$work/log")"
grep -q '^open file: .*/stage1/art/day-english/c0/' "$work/log" || fail "Open asked for no picture: $(grep -i 'open file' "$work/log")"
run "$pictures,ui-absent:kit_art_stage,ui-absent:kit_art_bank,ui-absent:kit_art_all_banks" || fail "one road, one bank: no pickers: $(tail -5 "$work/log")"
build "$work/opened.zip"
cmp -s "$work/before.zip" "$work/opened.zip" || fail "unpacking alone changed the build"

banks() { find "$art/c1" -mindepth 1 -maxdepth 1 -type d | wc -l | tr -d ' '; }
had=$(banks)

# Add: a picture of the author's (a copy of one of the art's, so no picture maker is needed)
cp "$art/$(cd "$art" && find . -name '*.png' | sed 's|^\./||' | LC_ALL=C sort | grep '^c1/' | head -1)" "$work/new.png"
(cd "$work" && run "$pictures,ui-click:kit_art_replace_png,ui-text:new.png,ui-click:kit_art_add,patience:10") || fail "Add: $(tail -5 "$work/log")"
[ "$(banks)" = $((had + 1)) ] || fail "Add made no new bank: $(tail -5 "$work/log")"
build "$work/added.zip"
cmp -s "$work/before.zip" "$work/added.zip" && fail "the added picture is not in the build"

# an object takes it
objects="ui-click:step_Edges and scenery,layout-settled:30"
run "$objects,ui-click:scenery_picture,ui-click:scenery_picture_$had,ui-click:scenery_place,plan-click:12,200,save" || fail "placing: $(tail -5 "$work/log")"
grep -q "\"picture\": $had[,} ]" "$p/trace.json" || fail "no object shows the added picture $had: $(cat "$p/trace.json")"
# Revert is refused while the object shows it, and takes it out once the object is gone
(cd "$work" && run "$pictures,ui-click:kit_art_replace_png,ui-text:new.png,ui-click:kit_art_add,patience:10,$objects,ui-click:scenery_picture,ui-click:scenery_picture_$((had + 1)),ui-click:scenery_place,plan-click:-20,400,$pictures,ui-click:kit_art_revert,patience:10,status") || fail "Revert while placed: $(tail -5 "$work/log")"
[ "$(banks)" = $((had + 2)) ] || fail "a picture an object shows was taken out: $(tail -5 "$work/log")"
grep -qi "object" "$work/log" || fail "the refusal does not say why: $(tail -5 "$work/log")"
(cd "$work" && run "$pictures,ui-click:kit_art_replace_png,ui-text:new.png,ui-click:kit_art_add,patience:10,ui-click:kit_art_revert,patience:10") || fail "Revert: $(tail -5 "$work/log")"
[ "$(banks)" = $((had + 2)) ] || fail "Revert did not take the added picture out: $(tail -5 "$work/log")"

# Window > Pictures (its 17th item) shows the tab on any step, not only on Look
(cd "$work" && run "$objects,panel:16,patience:10,ui-rect:kit_art_picture_0") || fail "Window > Pictures on another step: $(tail -5 "$work/log")"

# Add road texture, set it on a point of the road (Road profile's Road picture row, choice 1: the first added), build; Revert is refused while a
# point uses it, and takes it out once the point is back on the default
groups() { find "$art/c0" -mindepth 1 -maxdepth 1 -type d | wc -l | tr -d ' '; }
roads=$(groups)
build "$work/before_road.zip"
add_road="$pictures,ui-click:kit_art_picture_0,ui-click:kit_art_replace_png,ui-text:new.png,ui-click:kit_art_add_road,patience:10"
(cd "$work" && run "$add_road,road-picture:1,1,print-road,save") || fail "Add road texture: $(tail -5 "$work/log")"
[ "$(groups)" = $((roads + 1)) ] || fail "Add road texture made no new texture: $(tail -5 "$work/log")"
grep -q "\"road_picture\": $roads[,} ]" "$p/trace.json" || fail "the point does not name road texture $roads: $(cat "$p/trace.json")"
grep -q "^road 1: .* picture $roads\$" "$work/log" || fail "print-road: $(grep '^road 1' "$work/log")"
build "$work/road.zip"
cmp -s "$work/before_road.zip" "$work/road.zip" && fail "the point's road texture is not in the build"
# the new texture's first picture is the one Add road texture leaves picked
(cd "$work" && run "$add_road,road-picture:2,2,ui-click:kit_art_revert,patience:10,status") || fail "Revert while used: $(tail -5 "$work/log")"
[ "$(groups)" = $((roads + 2)) ] || fail "a road texture a point uses was taken out: $(tail -5 "$work/log")"
grep -q "point 3:" "$work/log" || fail "the refusal does not say which point: $(tail -5 "$work/log")"
(cd "$work" && run "$add_road,ui-click:kit_art_revert,patience:10,status") || fail "Revert: $(tail -5 "$work/log")"
[ "$(groups)" = $((roads + 2)) ] || fail "Revert did not take the unused road texture out: $(tail -5 "$work/log")"

# painted outside, then Read again: the Scenery step's pictures are read again too (a picture that reads no more shows it)
png="$art/$(cd "$art" && find . -name '*.png' | sed 's|^\./||' | LC_ALL=C sort | grep '^c1/' | head -1)"
run "$objects,ui-rect:scenery_picture,$pictures,print-step,stall:8000,ui-click:kit_art_reload,patience:5,$objects,ui-absent:scenery_picture" &
editor_pid=$!
n=0
while ! grep -q 'Look \*' "$work/log" 2>/dev/null && [ "$n" -lt 600 ]; do sleep 0.1; n=$((n + 1)); done
echo "no picture" >"$png"
wait "$editor_pid" || fail "Read again left the Scenery step's old pictures: $(tail -5 "$work/log")"

[ "$failures" = 0 ] || exit 1
echo ok
