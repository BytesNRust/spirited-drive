#!/bin/sh
# The Look step of a car made by New > Car, as a new modder meets it: its Drive panel has a button that opens the Drive window, not a note that only the game's cars can.
# usage: editor_kit_look_drive.sh EDITOR REPO
. "$(dirname "$0")/editor_headless_common.sh"
repo=$2
mkdir -p "$work/ws" "$work/nocd"
"$editor" --workspace "$work/ws" --user "$work/u" --game no-game --cd "$work/nocd" --port-data "$repo/data" --frames 6 \
    --steps 'ui-click:origin_new,patience:10,ui-click:wizard_car,patience:5,ui-click:wizard_name,patience:5,ui-text:My box,patience:5,ui-click:wizard_create,patience:30,ui-click:step_Look,patience:10,ui-click:race_drive_kit,patience:10,ui-rect:drive_close' \
    >"$work/log" 2>&1 || fail "New car, Look, Drive: $(tail -3 "$work/log")"
grep -q '^ui rect: drive_close ' "$work/log" || fail "the Drive window did not open: $(tail -3 "$work/log")"

exit $failures
