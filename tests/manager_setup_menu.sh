#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Setup's switch for the applications-menu entries an AppImage makes for itself, headless: they are there after a start, REMOVE takes
# them away, they stay away on the next start, ADD brings them back. Anywhere else the row has no such line.
# usage: manager_setup_menu.sh <tnfs-launcher>
set -eu
manager=$1
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_manager.XXXXXX")
trap 'rm -rf "${work:?}"' EXIT
export SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy TNFS_NO_SEND=1
unset APPIMAGE APPDIR RECOMPLAUNCHER
cd "$work"

fail() { echo "FAIL: $1" >&2; cat "$work/out" >&2; exit 1; }
last() { sed -n "s/^$1: //p" "$work/out" | tail -1; }
run() {
    clicks=
    for w in "$@"; do clicks="$clicks --click $w"; done
    # shellcheck disable=SC2086
    "$manager" --user "$work/player" --game "$work/no-game" --frames 3 $clicks > "$work/out" 2>&1 || fail "the Manager did not run ($*)"
}
mkdir -p "$work/player" "$work/mount/usr/bin"
# an installed game: the rows are not the first-start assistant's
mkdir "$work/player/gamedata"
: > "$work/player/gamedata/NFS_WIN.EXE"
: > "$work/player/gamedata/.accepted"
: > "$work/mount/usr/bin/tnfs-launcher"
entries="$work/share/applications"

run page_setup
[ -z "$(last menu)" ] || fail "a line about menu entries outside an AppImage"

export APPIMAGE="$work/Spirited.AppImage" APPDIR="$work/mount" XDG_DATA_HOME="$work/share"
run page_setup
[ "$(last menu)" = "added" ] || fail "at start: menu '$(last menu)'"
[ -e "$entries/spirited-drive-appimage.desktop" ] || fail "no game entry"

run page_setup setup_menu
[ "$(last menu)" = "removed" ] || fail "after REMOVE: menu '$(last menu)'"
[ ! -e "$entries/spirited-drive-appimage.desktop" ] && [ ! -e "$entries/spirited-drive-manager-appimage.desktop" ] || fail "REMOVE left an entry"

run page_setup
[ "$(last menu)" = "removed" ] || fail "the next start: menu '$(last menu)'"
[ ! -e "$entries/spirited-drive-appimage.desktop" ] || fail "the next start made the entry again"

run page_setup setup_menu
[ "$(last menu)" = "added" ] || fail "after ADD: menu '$(last menu)'"
[ -e "$entries/spirited-drive-manager-appimage.desktop" ] || fail "ADD made no entry"

echo "ok"
