#!/bin/sh
# Studio's Files panel on a kit car, headless: the project's own files as a tree, Studio's folders left out; a file is shown in its folder and opened in the system's program for it.
# Needs the player's game files (original/): skipped without them.
# usage: editor_files_panel.sh EDITOR REPO
. "$(dirname "$0")/editor_headless_common.sh"
repo=$2
[ -f "$repo/original/SIMDATA/CARFAMS/TSUPRA.CFM" ] || { echo "skip: no original/"; exit 77; }
ws="$work/ws"
mkdir -p "$ws"
ws=$(cd "$ws" && pwd -P)   # the editor names its files by the folder's real path
run() { "$editor" --workspace "$ws" --user "$work/u" --cd "${CD:-$repo/original}" --port-data "$repo/data" --window 1280x800 --frames 10 "$@"; }

out=$(run --steps new-car:0 2>&1) || fail "New car: $out"
kit="$ws/cars/car-supra"
front="ui-focus:Files,patience:5"

out=$(run "$kit" --steps "$front,ui-absent:files_row_build,ui-absent:files_row_studio,ui-click:files_show_mod.ini,patience:3" 2>&1) || fail "Show in the folder: $out"
echo "$out" | grep -qx "reveal: $kit/mod.ini" || fail "Show does not point at mod.ini: $(echo "$out" | grep '^reveal')"

out=$(run "$kit" --steps "$front,ui-click:files_open_mod.ini,patience:3" 2>&1) || fail "Open: $out"
echo "$out" | grep -qx "open file: $kit/mod.ini" || fail "Open does not open mod.ini: $(echo "$out" | grep '^open file')"

# a project can be someone else's: a script is shown in its folder, never opened
printf 'echo x\n' >"$kit/run.bat"
out=$(run "$kit" --steps "$front,ui-absent:files_open_run.bat,ui-click:files_show_run.bat,patience:3" 2>&1) || fail "A script in the project: $out"
echo "$out" | grep -qx "reveal: $kit/run.bat" || fail "Show does not point at the script: $(echo "$out" | grep '^reveal')"

# a folder is closed until it is clicked
out=$(run "$kit" --steps "$front,ui-absent:files_open_specs/pdn.tsv,ui-click:files_row_specs,patience:3,ui-click:files_open_specs/pdn.tsv,patience:3" 2>&1) || fail "A folder opened: $out"
echo "$out" | grep -qx "open file: $kit/specs/pdn.tsv" || fail "the file in the folder is not opened: $(echo "$out" | grep '^open file')"

[ "$failures" = 0 ] || exit 1
echo "ok: the Files panel"
