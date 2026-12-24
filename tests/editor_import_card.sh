#!/bin/sh
# The Card step of an imported track: its name, description and times of day are changed there; Save keeps them in project.ini and the build writes them in the piece's mod.ini.
# The author stays: it is not typed there. The disc and the CD are synthetic (test_editor_aw6_import writes them).
# usage: editor_import_card.sh EDITOR TEST_IMPORT REPO
. "$(dirname "$0")/editor_headless_common.sh"
import=$2
repo=$3

mkdir "$work/disc"
"$import" --make "$work/disc" "$repo" >"$work/dir" 2>"$work/log" || { echo "FAIL: import: $(cat "$work/log")" >&2; exit 1; }
dir=$(tr -d '\r' <"$work/dir")   # text stdout on Windows ends its lines with CR
id=$(basename "$dir")
author=$(grep '^author=' "$dir/project.ini")
licence=licence=LicenseRef-third-party
echo "$licence" >>"$dir/project.ini"
run() { "$editor" "$dir" --user "$work/u" --game no-game --window 1440x900 --frames 4 --steps "$1" 2>&1; }
line() { grep -qx "$1" "$dir/project.ini" || fail "project.ini lacks '$1': $(cat "$dir/project.ini") -- $out"; }

# the author is the imported track's: no box to type in, and a (?) that says where it comes from
out=$(run "ui-click:step_Card,ui-rect:import_author_help") || fail "no help beside the author: $out"
if out=$(run "ui-click:step_Card,ui-rect:card_author"); then fail "an imported track has an Author box: $out"; fi

# its windows: the card, Changes, Files, Problems and Log, all in the Window menu's list
out=$(run "print-panels") || fail "the panels: $out"
for panel in "Whole track" Changes Files Problems Log; do
    echo "$out" | grep -qE "^panel [0-9]+: $panel: open, " || fail "an imported track's windows lack $panel: $(echo "$out" | grep '^panel')"
done

# the synthetic stage has dusk art, so it starts with all three: dawn and day are taken off
out=$(run "ui-click:step_Card,ui-click:import_name,ui-text:My import,key:Return,ui-click:import_description,ui-text:Seen from the sea,key:Return,ui-click:import_dawn,ui-click:import_day,save,build")
line "name=My import"
line "description=Seen from the sea"
line "times=dusk"
line "$author"
echo "$out" | grep -q '^build: built ' || fail "the edits do not build: $out"
card=$(unzip -p "$dir/build/$id.zip" mod.ini)
for l in "name=My import" "description=Seen from the sea" "times=dusk" "$licence"; do
    echo "$card" | grep -qx "$l" || fail "the piece's mod.ini lacks '$l': $card"
done

# the last time of day taken off: Save says why and writes nothing
out=$(run "ui-click:step_Card,ui-click:import_dusk,save,status")
line "times=dusk"
echo "$out" | grep -q 'not saved' || fail "a save with no time of day does not say so: $out"

# Deliver > Zip: the table, Write zip, and the zip to share is in the project's build, at the version offered
out=$("$editor" "$dir" --user "$work/u" --game no-game --cd "$work/disc/cd" --window 1440x900 --frames 4 --steps "ui-click:deliver,patience:5,ui-click:track_build,patience:60,ui-click:zip_write,patience:60,status" 2>&1)
[ -f "$dir/build/$id-0.1.zip" ] || fail "no zip to share: $out"
unzip -p "$dir/build/$id-0.1.zip" files.ini | grep -q '= patch ' || fail "the converted road is not a patch over the CD's: $out"

# the zip to share keeps the credits: the author on the card, and the README with the contact
unzip -p "$dir/build/$id-0.1.zip" mod.ini | grep -qx "$author" || fail "the zip's card lacks '$author'"
unzip -p "$dir/build/$id-0.1.zip" mod.ini | grep -qx "$licence" || fail "the zip's card lacks '$licence', without which the catalogue takes no zip"
unzip -p "$dir/build/$id-0.1.zip" README.txt | grep -q . || fail "the zip has no README.txt"

exit $failures
