#!/bin/sh
# «Add texture…» and «Resize…» (M6 PR3), headless: in a new car's Look step a texture is added from a PNG, a name already there is refused, a texture is given another size,
# and Undo takes each back. Needs the player's game files (original/): skipped without them.
# usage: editor_model_textures.sh EDITOR REPO
. "$(dirname "$0")/editor_headless_common.sh"
repo=$2
[ -f "$repo/original/SIMDATA/CARFAMS/DVIPER.CFM" ] || { echo "skip: no original/"; exit 77; }
ws="$work/ws"
mkdir -p "$ws" "$work/m"
cd "$work" || exit 1   # a step holds 48 characters: the typed paths are short, from here
run() { "$editor" --workspace "$ws" --user "$work/u" --cd "$repo/original" --port-data "$repo/data" --window 1280x800 "$@"; }
mtl() { grep -c "^newmtl .*_badg$" "$kit/art-source/mesh/near.mtl" || true; }
pic() { ls "$kit/art-generated/model/near/bank"/*_"$1".png; }
size() { python3 -I -c 'import struct,sys; d=open(sys.argv[1],"rb").read(24); print("%dx%d" % struct.unpack(">II", d[16:24]))' "$1"; }

out=$(run --frames 10 --steps new-car:0 2>&1) || fail "New car: $out"
kit="$ws/cars/car-supra"
[ -f "$kit/art-source/mesh/near.mtl" ] || fail "the new car has no Blender model"
cp "$(pic frnt)" "$work/m/a.png"
[ "$(mtl)" = 0 ] || fail "the new car already has badg"

add="ui-click:step_Look,ui-click:tex_add,ui-click:tex_add_name,ui-text:badg,ui-click:tex_add_png,ui-text:m/a.png,ui-click:tex_add_ok,build-wait"
run --frames 30 "$kit" --steps "ui-click:step_Look,ui-click:tex_add" --shot "$work/add.png" > "$work/log" 2>&1 || fail "the Add texture window did not draw: $(cat "$work/log")"
out=$(run --frames 120 "$kit" --steps "$add" 2>&1) || fail "Add: $out"
echo "$out" | grep -q 'build-wait: added the texture badg' || fail "the status of the add: $out"
ls "$kit/art-generated/model/near/bank"/*_badg.png > /dev/null 2>&1 || fail "no badg in the bank"
[ "$(mtl)" = 1 ] || fail "badg is not a material of the near OBJ"
[ -d "$kit/build/import-undo" ] || fail "no copy to take the add back"

# a name already there: refused, said in the status
out=$(run --frames 120 "$kit" --steps "$add" 2>&1) || fail "Add again: $out"
echo "$out" | grep -q 'the texture was not added: .*badg' || fail "no word of a name already there: $out"

# Resize: the texture picked in the window is the one selected in the list, else the first of the list
first=$(sed -n '2p' "$kit/art-generated/model/near/bank/bank.tsv" | cut -f1)
resize="ui-click:step_Look,ui-click:tex_resize,ui-click:tex_resize_size,ui-text:452x150,ui-click:tex_resize_ok,build-wait"
out=$(run --frames 120 "$kit" --steps "$resize,status" 2>&1) || fail "Resize: $out"
name=$(echo "$out" | sed -n 's/.*build-wait: resized the texture \([^:]*\): .*/\1/p')
[ -n "$name" ] || fail "the status of the resize (first of the list: $first): $out"
[ -n "$name" ] && { [ "$(size "$(pic "$name")")" = 452x150 ] || fail "$name is $(size "$(pic "$name")"), not 452x150"; }

# Undo belongs to the window that did it: resize again in this run, take it back
cp "$(pic "$name")" "$work/before.png"
out=$(run --frames 200 "$kit" --steps "ui-click:step_Look,ui-click:tex_resize,ui-click:tex_resize_size,ui-text:64x64,ui-click:tex_resize_ok,build-wait,undo,build-wait,status" 2>&1) || fail "Undo: $out"
echo "$out" | grep -q 'built the car' || fail "the car was not built again after Undo: $out"
cmp -s "$(pic "$name")" "$work/before.png" || fail "Undo did not bring the texture's size back"
[ "$failures" = 0 ] || exit 1
