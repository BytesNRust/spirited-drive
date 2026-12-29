#!/bin/sh
# The objects of a whole track's stage, edited in the window as the author does it (editor/kit_scenery.h), headless and with no CD
# (tests/track_kit_fixture.sh): the Scenery step, an object picked by its number, copied, taken back, turned, dragged in the plan, placed by a click,
# removed, and the result still there when the project is opened again.
# usage: editor_kit_scenery.sh EDITOR STUDIO
set -u
editor=$1
studio=$2
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
mkdir "$work/tmp" && export TMPDIR="$work/tmp/"
export SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy SDL_AUDIODRIVER=dummy
failures=0
fail() { echo "FAIL: $*" >&2; failures=$((failures + 1)); }
. "$(dirname "$0")/track_kit_fixture.sh"
# as a CD road has them (the fixture's compiled one has none): room for 1000 records (the header's scenery_slots) and three objects 8 m off the road
for n in 1 2; do
    python3 -I - "$data/SIMDATA/MISC/CL$n.TRI" <<'PY' || { fail "cannot put objects on the road"; exit 1; }
import struct, sys
f = open(sys.argv[1], "r+b")
f.seek(0x16218); f.write(struct.pack("<I", 1000))
f.seek(0x16228 + 64 * 16)   # after the 64 descriptors: the records, the rest of the list is -1 already
for node in (4, 8, 12): f.write(struct.pack("<iBB4shhh", node, 0, 0, bytes(4), 2048, 0, 0))
PY
done

kit="$work/ws/tracks/my-road"
mkdir -p "$work/ws/tracks"
"$studio" track kit --data "$data" --port-data "$port" --from CL --id my-road --stem MYROAD --name "My Road" --out "$kit" >"$work/log" 2>&1 || { fail "track kit: $(cat "$work/log")"; exit 1; }

run() { "$editor" "$kit" --workspace "$work/ws" --user "$work/u" --cd "$data" --port-data "$port" --frames 6 --steps "patience:5,ui-click:step_Edges and scenery,patience:5,$1" >"$work/log" 2>&1; }
line() { grep '^kit scenery:' "$work/log" | sed -n "$1p"; }
field() { line "$1" | sed -n "s/.* $2 \([^ ]*\).*/\1/p"; }

run "kit-scenery,ui-click:kit_object,ui-text:1,key:Return,patience:5,kit-scenery,ui-click:kit_copy,patience:5,kit-scenery,undo,patience:5,kit-scenery" || fail "the Scenery step: $(tail -5 "$work/log")"
count=$(field 1 count)
[ "$count" = 3 ] || { fail "the objects listed: $(grep -i scenery "$work/log")"; exit 1; }
[ "$(field 1 room)" = 4095 ] || fail "the table's room: $(line 1)"
[ "$(field 1 sel)" = 0 ] || fail "something is picked at the start: $(line 1)"
[ "$(field 2 sel)" = 1 ] || fail "the number did not pick the object: $(line 2)"
[ "$(field 3 count)" = $((count + 1)) ] || fail "no copy: $(line 3)"
[ "$(field 4 count)" = "$count" ] || fail "Undo did not take the copy back: $(line 4)"

run "ui-click:kit_object,ui-text:1,key:Return,patience:5,kit-scenery,ui-click:kit_turn,ui-text:90,key:Return,patience:5,kit-scenery,ui-span:kit_mark,0.5,2.0,patience:5,kit-scenery" ||
    fail "turning and dragging: $(tail -5 "$work/log")"
[ "$(field 2 turn)" = 90.0 ] || fail "the turn was not typed: $(line 2)"
[ "$(line 3 | sed 's/.* at //')" != "$(line 2 | sed 's/.* at //')" ] || fail "the drag did not move it: $(line 2) / $(line 3)"
[ "$(field 3 count)" = "$count" ] || fail "the drag changed the count: $(line 3)"

run "ui-click:kit_object,ui-text:1,key:Return,patience:5,ui-click:kit_place,ui-at:kit_plan,0.53,patience:5,kit-scenery" || fail "placing: $(tail -5 "$work/log")"
[ "$(field 1 count)" = $((count + 1)) ] || fail "the click placed nothing: $(line 1) / $(grep -i status "$work/log")"
[ "$(field 1 height)" != 0.00 ] || fail "the placed object stands at the road's height, not on the ground beside it: $(line 1)"
run "ui-click:kit_object,ui-text:1,key:Return,patience:5,ui-click:kit_remove,patience:5,kit-scenery" || fail "removing: $(tail -5 "$work/log")"
[ "$(field 1 count)" = "$count" ] || fail "Remove: $(line 1)"
run "kit-scenery" || fail "opening again: $(tail -5 "$work/log")"
[ "$(field 1 count)" = "$count" ] || fail "the change was not on disk: $(line 1)"

# a model of the author's own, added from the step: a kind no object uses shows it, it is placed like any other, and Undo takes both back
mkdir "$work/model"
cp "$work/p.png" "$work/model/wall.png"
printf 'newmtl wall\nmap_Kd wall.png\n' > "$work/model/shed.mtl"
printf 'mtllib shed.mtl\nv -1 0 0\nv 1 0 0\nv 1 2 0\nv -1 2 0\nvt 0 0\nvt 1 0\nvt 1 1\nvt 0 1\nusemtl wall\nf 1/1 2/2 3/3 4/4\n' > "$work/model/shed.obj"
cp "$kit/stage1/road/descriptors.tsv" "$work/descriptors.before"
cd "$work" || exit 1
run "ui-click:kit_object,ui-text:1,key:Return,patience:5,ui-click:kit_obj,ui-text:model/shed.obj,patience:5,ui-click:kit_add_model,patience:5,kit-scenery,ui-click:kit_place,ui-at:kit_plan,0.53,patience:5,kit-scenery,undo,patience:5,undo,patience:5,kit-scenery" ||
    fail "adding a model: $(tail -5 "$work/log")"
[ -f "$kit/stage1/objects/00.pair" ] || fail "no object kept in the kit: $(grep -i 'status\|objects' "$work/log")"
brush=$(field 1 brush)
[ "$brush" = 63 ] || fail "the new model is not the kind to place: $(line 1)"
[ "$(field 2 count)" = $((count + 1)) ] || fail "the model was not placed: $(line 2)"
[ "$(field 2 kind)" = "$brush" ] || fail "another kind was placed: $(line 2)"
[ "$(field 3 count)" = "$count" ] || fail "Undo did not take the object back: $(line 3)"
cmp -s "$kit/stage1/road/descriptors.tsv" "$work/descriptors.before" || fail "Undo did not take the new kind back"


# taken out again in a later session, with no Undo of the adding left: refused while an object is of its kind; Undo brings it back
table="$kit/stage1/road/descriptors.tsv"
take="ui-click:kit_new_kind,ui-text:63,key:Return,patience:5,ui-click:kit_take_out,patience:5"
run "ui-click:kit_object,ui-text:1,key:Return,patience:5,ui-click:kit_obj,ui-text:model/shed.obj,patience:5,ui-click:kit_add_model,patience:5,ui-click:kit_place,ui-at:kit_plan,0.53,patience:5,kit-scenery" ||
    fail "adding the model again: $(tail -5 "$work/log")"
cp "$table" "$work/descriptors.with"
placed=$(field 1 count)
[ "$placed" = $((count + 1)) ] || fail "the added model was not placed: $(line 1)"
run "$take,kit-scenery" || fail "taking out a model in use: $(tail -5 "$work/log")"
cmp -s "$table" "$work/descriptors.with" || fail "a model an object uses was taken out"
# the placed one of kind 63 goes first, then its model
n=1
while [ "$n" -le "$placed" ]; do
    run "ui-click:kit_object,ui-text:$n,key:Return,patience:5,kit-scenery" || fail "picking: $(tail -5 "$work/log")"
    [ "$(field 1 kind)" = 63 ] && break
    n=$((n + 1))
done
run "ui-click:kit_object,ui-text:$n,key:Return,patience:5,ui-click:kit_remove,patience:5" || fail "removing it: $(tail -5 "$work/log")"
run "$take,kit-scenery" || fail "taking the model out: $(tail -5 "$work/log")"
cmp -s "$table" "$work/descriptors.before" || fail "the model was not taken out: $(grep -i 'status\|objects\|model' "$work/log")"
cp "$work/descriptors.with" "$table"
run "$take,undo,patience:5,kit-scenery" || fail "Undo of Take out: $(tail -5 "$work/log")"
cmp -s "$table" "$work/descriptors.with" || fail "Undo did not bring the model back"
[ "$failures" -eq 0 ] || exit 1
echo "ok"
