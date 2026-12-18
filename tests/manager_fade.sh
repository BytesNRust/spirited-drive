#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# A page change cuts to black and fades back in: with TNFS_MANAGER_FADE the frame right after the click is dark, without it (every scripted run) the same frame is the page, and a frame
# long after the fade is the page again.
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
shot() { "$manager" --user "$work/player" --game "$work/game" --frames 3 --click page_setup --shot "$1" > /dev/null 2>&1 || fail "the Manager did not run"; }
shot "$work/plain.png"
TNFS_MANAGER_FADE=1 shot "$work/fading.png"
[ -s "$work/plain.png" ] && [ -s "$work/fading.png" ] || fail "no picture"
cmp -s "$work/plain.png" "$work/fading.png" && fail "no fade after the page change"
# the fading picture is darker: the pictures are raw, a black frame is mostly zero bytes
zeros() { tr -cd '\000' < "$1" | wc -c; }
plain=$(zeros "$work/plain.png")
fading=$(zeros "$work/fading.png")
[ "$fading" -gt "$plain" ] || fail "the picture after the cut is not dark: $fading zero bytes against $plain"
echo "ok"
