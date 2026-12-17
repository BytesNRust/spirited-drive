#!/bin/sh
# The Changes panel of a car clone (editor/changes_panel.cpp): an untouched clone of a game car is the same as its base; a card field and a handling value changed list
# exactly those two, and a click on a row goes to the step that edits it. A project without a base lists none of it. Needs the game's files (original/), else 77.
# usage: editor_changes_base.sh EDITOR SOURCE_DIR
. "$(dirname "$0")/editor_headless_common.sh"
[ -d "$2/original" ] || { echo "no game files: skipped"; exit 77; }
cd_dir=$(cd "$2/original" && pwd -P)
ws=$work/ws
mkdir -p "$ws"
port=$2/data
run() { TNFS_NO_SEND=1 perl -e 'alarm 90; exec @ARGV' "$editor" "$@" --workspace "$ws" --user "$work/u" --cd "$cd_dir" --port-data "$port" --window 1440x900 --frames 10 >"$work/log" 2>&1; }

run --steps "ui-click:origin_clone,patience:10,ui-click:wizard_name,patience:5,ui-text:Hot Supra,patience:5,ui-click:wizard_create,patience:60,title"
kit=$ws/cars/hot-supra
grep -q '^base=' "$kit/studio/origin.ini" || { fail "the clone was not made: $(tail -3 "$work/log")"; exit 1; }
cp "$kit/specs/specs.tsv" "$work/specs.orig"
front="ui-focus:Changes,patience:5"
on() { run "$kit" --steps "$1"; }
row() { echo "ui-rect:base_row_$1"; }

on "$front,ui-rect:base_same,ui-rect:changes_compare" || fail "an untouched clone is not the same as its base: $(tail -2 "$work/log")"

change="ui-click:step_Card,ui-click:card_Year,ui-text:1995,ui-click:card_Version,ui-click:step_Handling,ui-at:handling_idle_rpm,0.9,patience:5,$front"
on "$change,$(row card_year),$(row handling_idle_rpm)" || fail "the two changes are not listed: $(tail -2 "$work/log")"
cp "$work/specs.orig" "$kit/specs/specs.tsv"
on "$change,ui-rect:base_same" && fail "a changed clone still says it is the same as the base"
cp "$work/specs.orig" "$kit/specs/specs.tsv"
for other in handling_power handling_mass handling_curve card_paints card_abs; do
    on "$change,$(row $other)" && fail "$other is listed, nothing changed it"
    cp "$work/specs.orig" "$kit/specs/specs.tsv"
done
on "$change,ui-click:step_Card,$front,ui-click:base_row_handling_idle_rpm,patience:10,ui-rect:handling_idle_rpm" || fail "the row does not go to Handling: $(tail -2 "$work/log")"
cp "$work/specs.orig" "$kit/specs/specs.tsv"

rm "$kit/studio/origin.ini"
on "$front,ui-rect:base_same" && fail "a project without a base compares with one"
on "$front,ui-rect:changes_compare" || fail "a project without a base lost its Compare: $(tail -2 "$work/log")"

[ "$failures" = 0 ] && echo "editor_changes_base: ok"
exit "$failures"
