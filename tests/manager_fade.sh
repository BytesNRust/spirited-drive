#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# A page change fades the old page out to black and the new one in: with TNFS_MANAGER_FADE the frame after the click has the black over it ("fade: A", A > 0, printed per frame), none before the click, and without it
# (every scripted run) no black at all. The alpha is read from the run's own lines, not the picture: a headless picture can be empty.
# usage: manager_fade.sh <tnfs-launcher>
set -eu
manager=$1
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_manager.XXXXXX")
trap 'rm -rf "${work:?}"' EXIT
export SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy
mkdir -p "$work/player/gamedata"
: > "$work/player/gamedata/NFS_WIN.EXE"   # a copy of the CD: the Manager opens on Drive, so the click changes the page
: > "$work/player/gamedata/.accepted"
fail() { echo "FAIL: $1" >&2; exit 1; }
run() { "$manager" --user "$work/player" --game "$work/game" --frames 3 "$@" > "$work/out" 2>&1 || fail "the Manager did not run"; }
run --click page_setup
! grep -q '^fade: ' "$work/out" || fail "a scripted run fades"
TNFS_MANAGER_FADE=1 run --click page_setup
grep -q '^fade: [1-9]' "$work/out" || fail "no black after the page change: $(grep '^fade:' "$work/out" | tr '\n' ' ')"
# the old page fades out first (its opacity falls from 255: "fade out: A"), then the new one fades in
grep -q '^fade out: [1-9]' "$work/out" || fail "the old page does not fade out: $(grep '^fade' "$work/out" | tr '\n' ' ')"
# the fade's clock is stepped per frame, not the machine's: the same run gives the same alphas, however loaded the machine is
TNFS_MANAGER_FADE=1 run --click page_setup
grep '^fade' "$work/out" > "$work/first"
TNFS_MANAGER_FADE=1 run --click page_setup
grep '^fade' "$work/out" | cmp -s - "$work/first" || fail "two runs fade differently: $(tr '\n' ' ' < "$work/first") / $(grep '^fade' "$work/out" | tr '\n' ' ')"
TNFS_MANAGER_FADE=1 run
! grep -q '^fade out: ' "$work/out" || fail "an old page fading out with no page change"
! grep -q '^fade: [1-9]' "$work/out" || fail "black with no page change: $(grep '^fade:' "$work/out" | tr '\n' ' ')"
echo "ok"
