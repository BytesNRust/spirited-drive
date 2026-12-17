#!/bin/sh
# "A/B with the original" of a retouched track's light (the game's files needed): the Track light window's button photographs the working light and the game's own at the same node,
# the same pair until the light is changed, a different one after.
# usage: editor_retouch_ab.sh EDITOR TNFS ORIGINAL_DIR PORT_DATA
. "$(dirname "$0")/editor_headless_common.sh"
tnfs=$2
orig=$3
data=$4
[ -r "$orig/SIMDATA/CARFAMS/DVIPER.CFM" ] || { echo "skip: no game files in $orig"; exit 77; }
export TNFS_STUDIO_PREFS="$work/prefs"
mkdir -p "$work/ws" "$work/prefs" "$work/art"
open='ui-click:door_tweak,patience:10,ui-click:tweak_tab_track,ui-click:tweak_row_AL1,ui-click:tweak_open,patience:60'
run() { HOME="$work/home" "$editor" --workspace "$work/ws" --game "$tnfs" --user "$work/u" --cd "$orig" --port-data "$data" --art-dir "$work/art" --window 1600x900 --frames 6 --steps "$1" >"$work/log" 2>&1; }
differ() { awk '/^ab diff: / { ok = ($3 * 100 >= $5) } END { exit !ok }' "$work/log"; }
same() { awk '/^ab diff: / { ok = ($3 * 100 < $5) } END { exit !ok }' "$work/log"; }

run "$open,ui-click:light_ab,ab,print-ab,print-ab-diff,ui-click:ab_flip,patience:3,print-ab" || fail "A/B of the retouch: $(tail -15 "$work/log")"
[ "$(grep '^ab: ' "$work/log" | tr '\n' ' ')" = "ab: project ab: original " ] || fail "the window does not show the project and flip to the original: $(grep '^ab' "$work/log")"
grep "^ab diff" "$work/log"
same || fail "an untouched retouch does not look as the original: $(grep '^ab diff' "$work/log")"
run "$open,light-bright:30,patience:10,ui-click:light_ab,ab,print-ab-diff" || fail "A/B after a change: $(tail -15 "$work/log")"
grep "^ab diff" "$work/log"
differ || fail "a changed light gives the same photo as the original: $(grep '^ab diff' "$work/log")"
[ "$failures" = 0 ] && echo "editor_retouch_ab: ok"
exit "$failures"
