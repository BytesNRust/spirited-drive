#!/bin/sh
# The Card step of an own track: its name, author, description and licence are typed there, Save keeps them in project.ini and Zip writes them in the piece's mod.ini.
# usage: editor_card_fields.sh EDITOR
. "$(dirname "$0")/editor_headless_common.sh"

"$editor" "$work/loop" --user "$work/u0" --game no-game --frames 2 --save >"$work/log" 2>&1 || fail "New project: $(cat "$work/log")"
run() { "$editor" "$work/loop" --user "$work/u" --game no-game --window 1440x900 --frames 4 --steps "$1" 2>&1; }

out=$(run "ui-click:step_Card,ui-click:card_name,ui-text:My road,key:Return,ui-click:card_author,ui-text:Ed Q,key:Return,ui-click:card_description,ui-text:A short loop by the sea,key:Return,ui-click:card_licence,ui-click:card_lic_0,save,build")
echo "$out" | grep -q '^build: built ' || fail "the Card edits do not build: $out"
card=$(unzip -p "$work"/loop/build/loop.zip mod.ini)
for l in "name=My road" "author=Ed Q" "description=A short loop by the sea" "licence=CC0-1.0"; do
    grep -qx "$l" "$work/loop/project.ini" || fail "project.ini lacks '$l': $(cat "$work/loop/project.ini")"
    echo "$card" | grep -qx "$l" || fail "the piece's mod.ini lacks '$l': $card"
done

# Undo takes back a picked licence
out=$(run ui-click:step_Card,ui-click:card_licence,ui-click:card_lic_1,ui-click:undo,save)
grep -qx "licence=CC0-1.0" "$work/loop/project.ini" || fail "Undo does not take back the licence: $(cat "$work/loop/project.ini")"

# 'Not given' takes the licence off the card
out=$(run ui-click:step_Card,ui-click:card_licence,ui-click:card_lic_none,save,build)
card=$(unzip -p "$work"/loop/build/loop.zip mod.ini)
echo "$card" | grep -q '^licence=' && fail "a licence not given is still on the card: $card"

# the name is printable ASCII, as mod.ini takes it: other characters are not typed
out=$(run "ui-click:step_Card,ui-click:card_name,ui-text:Cañón,key:Return,save,build")
grep -qx "name=Can" "$work/loop/project.ini" || fail "the name took characters mod.ini refuses: $(grep '^name' "$work/loop/project.ini") $out"

# an empty name is refused before anything is written, in words that name the field
out=$(run "ui-click:step_Card,ui-click:card_name,key:Backspace,key:Return,ui-click:card_author,ui-text: Junior,key:Return,save")
grep -qx "name=Can" "$work/loop/project.ini" || fail "an empty name was written: $(cat "$work/loop/project.ini")"
grep -q 'Junior' "$work/loop/project.ini" && fail "a save with no name wrote part of the card: $(cat "$work/loop/project.ini")"
echo "$out" | grep -q 'the track needs a name' || fail "a save with no name does not say so: $out"

exit $failures
