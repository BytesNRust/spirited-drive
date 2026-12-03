#!/bin/sh
# The first start's black window (a new install once sat black for eight seconds before the boot picture): the game draws the boot picture before the work of its first
# seconds (the link, the pads, the menus' files), so that work is not a black window. A fresh user folder (no art cache, no settings) and the headless drivers: the log's
# "startup:" lines say where the start stood when the picture was up, and the marks keep their order (intro, then boot).
# usage: tests/first_start_boot_picture.sh <tnfs binary> <original/ dir>      (run from the repo's root)  Exit 77 (skipped) without the CD's data.
set -u
bin=$1
original=$2
[ -d "$original" ] || { echo "skipped: no $original"; exit 77; }
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_firststart.XXXXXX")
printf 'profile=restored\npsx_dir=\n' > "$work/port.cfg"
log="$work/logs/spirited-drive.log"
# the game is stopped a second after it logs the boot screen's hold, not after a fixed time: with the sanitizers on a slow machine the picture alone takes 9 s
# (14 s ended before the hold on the Mac). The 90 s are only a bound against a hang.
SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy TNFS_VERBOSE=1 TNFS_PREF_DIR="$work/pref" timeout -k 3 90 "$bin" --data "$original" --user "$work" > /dev/null 2>&1 &
game=$!
while kill -0 "$game" 2> /dev/null && ! grep -aq 'mark:hold screen=boot' "$log" 2> /dev/null; do sleep 1; done
sleep 1
kill "$game" 2> /dev/null
wait "$game" 2> /dev/null
line() { grep -an "$1" "$log" | head -1 | cut -d: -f1; }
status=0
fail() { echo "FAIL: $1"; status=1; }
picture=$(line 'startup: boot picture at'); link=$(line 'startup: link at'); pads=$(line 'startup: pads at'); intro=$(line 'mark:screen=intro'); boot=$(line 'mark:screen=boot'); hold=$(line 'mark:hold screen=boot')
settled=$(line 'boot: window size settled'); firstwin=$(line 'platform: window at the first boot picture')
for n in picture link pads intro boot hold settled firstwin; do eval "v=\$$n"; [ -n "$v" ] || fail "the log has no line for $n"; done
[ "$status" = 0 ] || { tail -20 "$log"; rm -rf "$work"; exit 1; }
[ "$picture" -lt "$link" ] || fail "the boot picture came after the link's start (the work of the first seconds runs behind a black window)"
[ "$settled" -lt "$picture" ] && [ "$firstwin" -lt "$picture" ] || fail "the first picture did not wait for the window's size (settled, sizes logged, then the picture)"
[ "$link" -lt "$pads" ] || fail "the start's steps are out of order"
[ "$pads" -lt "$intro" ] && [ "$intro" -lt "$boot" ] && [ "$boot" -lt "$hold" ] || fail "the marks are out of order (intro, boot, hold)"
[ "$(grep -ac 'mark:screen=boot' "$log")" = 1 ] || fail "the boot screen was marked more than once"
[ "$status" = 0 ] && echo "ok: the boot picture is up before the link, the pads and the menus"
rm -rf "$work"
exit $status
