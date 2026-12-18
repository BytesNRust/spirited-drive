#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# A page change cuts to black and fades back in: with TNFS_MANAGER_FADE the frame after the click has the black over it ("fade: A", A > 0, printed per frame), none before the click, and without it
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
TNFS_MANAGER_FADE=1 run
! grep -q '^fade: [1-9]' "$work/out" || fail "black with no page change: $(grep '^fade:' "$work/out" | tr '\n' ' ')"
echo "ok"
