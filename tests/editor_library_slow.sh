#!/bin/sh
# The main screen on a slow disk: the window draws at once and says it is reading the workspace, and the projects show when they are read. The slow disk is a project whose
# mod.ini is a named pipe: reading it waits until this test writes to it.
# usage: editor_library_slow.sh EDITOR
. "$(dirname "$0")/editor_headless_common.sh"

export TNFS_STUDIO_PREFS="$work/prefs"
ws="$work/ws"
mkdir -p "$work/prefs" "$ws/cars/quick" "$ws/cars/slow"
printf 'name=Quick\n' >"$ws/cars/quick/mod.ini"
mkfifo "$ws/cars/slow/mod.ini"

# the editor in the background, ended if it does not end by itself: a window held by the disk is the failure looked for
lib() {
    HOME="$work/home" "$editor" --user "$work/u" --workspace "$ws" --frames 6 --steps "$1" >"$work/log" 2>&1 &
    pid=$!
    waited=0
    while kill -0 "$pid" 2>/dev/null && [ "$waited" -lt "$2" ]; do sleep 1; waited=$((waited + 1)); done
    if kill -0 "$pid" 2>/dev/null; then kill -9 "$pid"; wait "$pid" 2>/dev/null; return 124; fi
    wait "$pid"
}

# nothing writes to the pipe: the screen draws, says so, and Studio closes
lib "ui-rect:library_reading" 60
rc=$?
[ "$rc" = 0 ] || fail "with the disk held the window did not draw 'reading', or did not close (status $rc): $(tail -3 "$work/log")"

# the pipe is answered later: the rows arrive on the same screen
(sleep 3; printf 'name=Slow\n' >"$ws/cars/slow/mod.ini") &
writer=$!
lib "ui-rect:library_row_slow,ui-rect:library_row_quick" 90
rc=$?
[ "$rc" = 0 ] || fail "the projects did not show once read (status $rc): $(tail -3 "$work/log")"
kill "$writer" 2>/dev/null

# a card's picture the disk holds: the cards draw and can be used, the picture shows when it is read
ws="$work/pictures"
mkdir -p "$ws/cars/held"
printf 'name=Held\n' >"$ws/cars/held/mod.ini"
mkfifo "$ws/cars/held/card.png"
lib "ui-rect:library_row_held" 60
rc=$?
[ "$rc" = 0 ] || fail "with a picture held the window did not draw the card, or did not close (status $rc): $(tail -3 "$work/log")"
(sleep 3; cat "$(dirname "$0")/../editor/art/empty_car/card.png" >"$ws/cars/held/card.png") &
writer=$!
lib "ui-rect:library_thumb_held" 90
rc=$?
[ "$rc" = 0 ] || fail "the picture did not show once read (status $rc): $(tail -3 "$work/log")"
kill "$writer" 2>/dev/null

# a card hidden by the search while its picture is read: the read still ends, and Studio is at rest again (a step looking for a missing widget gives up)
ws="$work/hidden"
mkdir -p "$ws/cars/held" "$ws/cars/quick"
printf 'name=Held\n' >"$ws/cars/held/mod.ini"
printf 'name=Quick\n' >"$ws/cars/quick/mod.ini"
mkfifo "$ws/cars/held/card.png"
(sleep 3; cat "$(dirname "$0")/../editor/art/empty_car/card.png" >"$ws/cars/held/card.png") &
writer=$!
lib "ui-click:library_search,ui-text:Quick,ui-rect:nothing_here" 90
rc=$?
[ "$rc" = 1 ] && grep -q "ui-rect:nothing_here: no such widget drawn" "$work/log" || fail "a hidden card's picture kept Studio busy (status $rc): $(tail -3 "$work/log")"
kill "$writer" 2>/dev/null
[ "$failures" = 0 ]
