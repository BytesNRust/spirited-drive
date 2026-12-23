#!/bin/sh
# The Library's Origin filter (design §3): each value shows only its rows, with one project of each origin in the workspace, and it combines with the search box.
# Headless, with a workspace and settings of the test's own.
# usage: editor_library_filter.sh EDITOR
. "$(dirname "$0")/editor_headless_common.sh"

export TNFS_STUDIO_PREFS="$work/prefs"
ws="$work/ws"
mkdir -p "$work/prefs" "$ws/cars/fresh" "$ws/cars/copied/studio" "$ws/tracks/brought" "$ws/tweaks/changed-tweak"
printf 'name=Fresh\n' >"$ws/cars/fresh/mod.ini"
printf 'name=Copied\n' >"$ws/cars/copied/mod.ini"
printf 'origin=clone\n' >"$ws/cars/copied/studio/origin.ini"
printf 'source=aw6\n' >"$ws/tracks/brought/project.ini"
printf 'name=Changed\n' >"$ws/tweaks/changed-tweak/mod.ini"

lib() { HOME="$work/home" "$editor" --user "$work/u" --workspace "$ws" --frames 6 --steps "$1" >"$work/log" 2>&1; }
# $1: a filter value's probe, $2: the row it keeps, the rest: rows it must not show
only() {
    pick="ui-click:library_origin,patience:10,ui-click:library_origin_$1,patience:10"
    keep=$2
    lib "$pick,ui-rect:library_row_$keep" || fail "$1 does not show $keep: $(tail -3 "$work/log")"
    value=$1
    shift 2
    for row in "$@"; do
        if lib "$pick,ui-rect:library_row_$row"; then fail "$value shows $row"
        else grep -q "no such widget drawn" "$work/log" || fail "$value, $row: $(tail -3 "$work/log")"; fi
    done
}

only new fresh copied brought changed-tweak
only clone copied fresh brought changed-tweak
only imported brought fresh copied changed-tweak
only retouch changed-tweak fresh copied brought

# back to All origins, every row again
for row in fresh copied brought changed-tweak; do
    lib "ui-click:library_origin,patience:10,ui-click:library_origin_clone,patience:10,ui-click:library_origin,patience:10,ui-click:library_origin_all,patience:10,ui-rect:library_row_$row" ||
        fail "All origins does not show $row: $(tail -3 "$work/log")"
done

# with the search box: a match of another origin stays hidden
pick="ui-click:library_origin,patience:10,ui-click:library_origin_clone,patience:10,ui-click:library_search,ui-text:fresh,patience:10"
if lib "$pick,ui-rect:library_row_fresh"; then fail "the search brings back a row the origin filter hides"; fi
grep -q "no such widget drawn" "$work/log" || fail "search with a filter: $(tail -3 "$work/log")"

# a chosen row that a filter hides takes its Open / Duplicate / Delete buttons with it
choose="ui-click:library_row_fresh,patience:10"
lib "$choose,ui-rect:library_detail" || fail "a chosen row says nothing of itself: $(tail -3 "$work/log")"
lib "$choose,ui-rect:library_delete" || fail "a chosen row has no buttons: $(tail -3 "$work/log")"
if lib "$choose,ui-click:library_origin,patience:10,ui-click:library_origin_clone,patience:10,ui-rect:library_delete"; then fail "a hidden row keeps its buttons"; fi
grep -q "no such widget drawn" "$work/log" || fail "hidden row: $(tail -3 "$work/log")"

# the kind chips say how many the workspace holds of each, and each shows only its kind
for chip in all_4 cars_3 tracks_1; do
    lib "ui-rect:library_count_$chip" || fail "the chips do not count $chip: $(tail -3 "$work/log")"
done
lib "ui-click:library_kind_tracks,patience:10,ui-rect:library_row_brought" || fail "Tracks does not show the track: $(tail -3 "$work/log")"
if lib "ui-click:library_kind_tracks,patience:10,ui-rect:library_row_fresh"; then fail "Tracks shows a car"; fi
grep -q "no such widget drawn" "$work/log" || fail "Tracks chip: $(tail -3 "$work/log")"
if lib "ui-click:library_kind_cars,patience:10,ui-rect:library_row_brought"; then fail "Cars shows a track"; fi
grep -q "no such widget drawn" "$work/log" || fail "Cars chip: $(tail -3 "$work/log")"
lib "ui-click:library_kind_tracks,patience:10,ui-click:library_kind_all,patience:10,ui-rect:library_row_fresh" || fail "All does not bring the cars back: $(tail -3 "$work/log")"

[ "$failures" = 0 ] && echo "editor_library_filter: ok"
