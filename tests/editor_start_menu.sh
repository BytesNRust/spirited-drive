#!/bin/sh
# Studio with no project given starts at its main menu (owner, 2026-11-30), whatever was open last; what was open is still under Recent, and a project given on the command line
# opens as before. Headless, with a settings folder of the test's own (TNFS_STUDIO_PREFS: where recent.txt is).
# usage: editor_start_menu.sh EDITOR
. "$(dirname "$0")/editor_headless_common.sh"

export TNFS_STUDIO_PREFS="$work/prefs"
mkdir "$work/prefs"

# a project opened by name: it opens, and is remembered
"$editor" "$work/proj" --frames 4 --save --steps title >"$work/log" 2>&1 || fail "open a project: $(cat "$work/log")"
grep -q "^title: .*proj" "$work/log" || fail "the project given did not open: $(cat "$work/log")"
grep -q "proj" "$work/prefs/recent.txt" || fail "the project is not in the recent list: $(cat "$work/prefs/recent.txt" 2>&1)"
cp "$work/prefs/recent.txt" "$work/recent.before"

# the next start, with nothing given: the main menu, not that project; the recent list as it was
"$editor" --frames 4 --steps title,print-panels >"$work/log" 2>&1 || fail "the next start: $(cat "$work/log")"
grep -q "^title: " "$work/log" || fail "no title printed: $(cat "$work/log")"
grep -q "^title: .*proj" "$work/log" && fail "the next start reopened the last project instead of the main menu: $(cat "$work/log")"
cmp -s "$work/prefs/recent.txt" "$work/recent.before" || fail "a start at the main menu changed the recent list: $(cat "$work/prefs/recent.txt")"

exit $failures
