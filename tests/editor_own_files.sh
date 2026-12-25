#!/bin/sh
# Studio's Files panel on a track made from scratch, headless: the project's own files are listed and shown in their folder, on the first layout and on a step.
# usage: editor_own_files.sh EDITOR
. "$(dirname "$0")/editor_headless_common.sh"

"$editor" "$work/p" --user "$work/u0" --frames 2 --save >"$work/log" 2>&1 || fail "New project: $(cat "$work/log")"
p=$(cd "$work/p" && pwd -P)   # the editor names its files by the folder's real path
run() { "$editor" "$p" --user "$work/$1" --window 1440x900 --frames 10 --steps "$2" 2>&1; }
show="ui-focus:Files,patience:5,ui-click:files_show_project.ini,patience:3"

out=$(run u "$show") || fail "Files: $out"
echo "$out" | grep -qx "reveal: $p/project.ini" || fail "Show does not point at project.ini: $(echo "$out" | grep '^reveal')"
out=$(run u1 "ui-click:step_Card,layout-settled:30,$show") || fail "Files on a step: $out"
echo "$out" | grep -qx "reveal: $p/project.ini" || fail "a step has no Files: $(echo "$out" | grep '^reveal')"

[ "$failures" = 0 ] || exit 1
echo "ok: the Files panel of an own track"
