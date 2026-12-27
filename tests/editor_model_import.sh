#!/bin/sh
# Import a model (M6 PR2), headless: a new car's Model window, the box car's OBJ typed into "Import a model..." and Import pressed; the car is imported, checked and built
# (the piece validates), the Problems say to paint the masks again, and Undo brings the old model back and builds it again. Needs the player's game files (original/):
# skipped without them.
# usage: editor_model_import.sh EDITOR REPO
. "$(dirname "$0")/editor_headless_common.sh"
repo=$2
[ -f "$repo/original/SIMDATA/CARFAMS/DVIPER.CFM" ] || { echo "skip: no original/"; exit 77; }
ws="$work/ws"
mkdir -p "$ws" "$work/m"
cp "$repo"/tests/car_import/box* "$work/m/"
cd "$work" || exit 1   # a step holds 48 characters: the typed paths are short, from here
run() { "$editor" --workspace "$ws" --user "$work/u" --cd "$repo/original" --port-data "$repo/data" --window 1280x800 "$@"; }

out=$(run --frames 10 --steps new-car:0 2>&1) || fail "New car: $out"
kit="$ws/cars/car-supra"
[ -f "$kit/art-source/mesh/near.obj" ] || fail "the new car has no Blender model"
before=$(cksum < "$kit/art-source/mesh/near.obj")
pdn=$(cksum < "$kit/specs/pdn.tsv")

# the dialog: nothing to import yet, so Import is off and Cancel leaves the car as it was
open="ui-click:step_Model,ui-click:model_import"
run --frames 30 "$kit" --steps "$open" --shot "$work/dialog.png" > "$work/log" 2>&1 || fail "the Import a model window did not draw: $(cat "$work/log")"
[ -s "$work/dialog.png" ] || fail "no picture of the Import a model window"
out=$(run --frames 30 "$kit" --steps "$open,ui-click:import_ok,ui-click:import_cancel,status" 2>&1) || fail "Cancel: $out"
[ "$(cksum < "$kit/art-source/mesh/near.obj")" = "$before" ] || fail "Cancel changed the model"

# a path that is not there: said in the status, the car stays
out=$(run --frames 60 "$kit" --steps "$open,ui-click:import_obj,ui-text:none.obj,ui-click:import_ok,build-wait" 2>&1)
echo "$out" | grep -q 'the model was not imported: .*none.obj' || fail "no word of a missing OBJ: $out"
[ "$(cksum < "$kit/art-source/mesh/near.obj")" = "$before" ] || fail "a refused import changed the model"

# the import, then Check (the Problems), then Undo
out=$(run --frames 80 "$kit" --steps "$open,ui-click:import_obj,ui-text:m/box.obj,ui-click:import_ok,build-wait,check" 2>&1) || fail "Import: $out"
echo "$out" | grep -q 'build-wait: imported the model: 0 errors' || fail "the status of the import: $out"
echo "$out" | grep -q 'check warning: the model was imported: .*paint them again' || fail "the Problems do not say to paint the masks again: $out"
[ "$(cksum < "$kit/art-source/mesh/near.obj")" != "$before" ] || fail "the model is the old one"
[ "$(cksum < "$kit/specs/pdn.tsv")" != "$pdn" ] || fail "the body size was not measured"
[ -s "$kit/build/car-supra.zip" ] || fail "the imported car was not built"
[ -d "$kit/build/import-undo" ] || fail "no copy to take the import back"
# Undo belongs to the window that imported: a run of its own imports once more over the first, then takes that one back
cp "$kit/art-source/mesh/near.obj" "$work/first.obj"
out=$(run --frames 120 "$kit" --steps "$open,ui-click:import_obj,ui-text:m/box.obj,ui-click:import_keep,ui-click:import_ok,build-wait,undo,build-wait,status" 2>&1) || fail "Undo: $out"
echo "$out" | grep -q 'built the car' || fail "the car was not built again after Undo: $out"
cmp -s "$kit/art-source/mesh/near.obj" "$work/first.obj" || fail "Undo did not bring back the model before the import"
[ ! -e "$kit/build/import-undo" ] || fail "the copy stayed after Undo"

# Model files: the OBJ opened in the system's 3D program or shown in its folder; an OBJ saved after the last build is said so
files="ui-click:step_Model,ui-click:model_files"
out=$(run --frames 40 "$kit" --steps "$files,ui-click:model_open_3d" 2>&1) || fail "Open in 3D editor: $out"
echo "$out" | grep -q '^open file: .*/art-source/mesh/near.obj$' || fail "Open in 3D editor did not ask for near.obj: $out"
out=$(run --frames 40 "$kit" --steps "$files,ui-click:model_show_folder" 2>&1) || fail "Show folder: $out"
echo "$out" | grep -q '^reveal: .*/art-source/mesh/near.obj$' || fail "Show folder did not ask for near.obj: $out"
out=$(run --frames 40 "$kit" --steps "ui-click:step_Model,ui-rect:model_newer" 2>&1) && fail "a car just built says its OBJ is newer: $out"
touch -t 203001010000 "$kit/art-source/mesh/near.obj"
out=$(run --frames 40 "$kit" --steps "ui-click:step_Model,ui-rect:model_newer" 2>&1) || fail "an OBJ newer than the build is not said: $out"
touch "$kit/art-source/mesh/near.obj"

# Wheels: the four tyre frames from one picture, on the car that is in the projects already; then the size alone
tyre() { cksum < "$(ls "$kit"/art-generated/model/near/bank/*_tyr1.png)"; }
cp "$repo/tests/car_import/box_paint.png" "$work/m/w.png"
wheels="ui-click:step_Model,ui-click:model_wheelset"
was=$(tyre)
out=$(run --frames 80 "$kit" --steps "$wheels,ui-click:wheel_png,ui-text:m/w.png,ui-click:wheel_ok,build-wait" 2>&1) || fail "Wheels: $out"
echo "$out" | grep -q 'build-wait: changed the wheels: 0 errors' || fail "the status of the wheels: $out"
[ "$(tyre)" != "$was" ] || fail "the tyre frames are the old ones"
[ -d "$kit/build/import-undo" ] || fail "no copy to take the wheels back"
obj=$(cksum < "$kit/art-source/mesh/near.obj")
out=$(run --frames 80 "$kit" --steps "$wheels,ui-at:wheel_size,0.8,ui-click:wheel_ok,build-wait" 2>&1) || fail "Wheel size: $out"
[ "$(cksum < "$kit/art-source/mesh/near.obj")" != "$obj" ] || fail "the wheels kept their size: $out"
[ "$failures" = 0 ] || exit 1
