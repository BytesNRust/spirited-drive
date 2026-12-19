#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The Manager under RecompLauncher: it says on Setup that the launcher keeps the player's files there, headless. The launcher is known by its environment
# (RECOMPLAUNCHER=1), by --managed-updates, or by the recompdata folder beside the Manager that it keeps the game's data in. Outside one, no such line.
# usage: manager_setup_launcher.sh <tnfs-launcher>
set -eu
manager=$1
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_manager.XXXXXX")
trap 'rm -rf "${work:?}"' EXIT
export SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy TNFS_NO_SEND=1
unset APPIMAGE APPDIR RECOMPLAUNCHER TNFS_PREF_DIR
cd "$work"

fail() { echo "FAIL: $1" >&2; cat "$work/out" >&2; exit 1; }
last() { sed -n "s/^$1: //p" "$work/out" | tail -1; }
installed() {   # an installed game: the rows are not the first-start assistant's
    mkdir -p "$1/gamedata"
    : > "$1/gamedata/NFS_WIN.EXE"
    : > "$1/gamedata/.accepted"
}
run() {
    exe=$1
    shift
    "$exe" --frames 3 --click page_setup "$@" > "$work/out" 2>&1 || fail "the Manager did not run ($*)"
}
installed "$work/player"

run "$manager" --user "$work/player" --game "$work/no-game"
[ -z "$(last 'files kept by')" ] || fail "a launcher is named with none: '$(last 'files kept by')'"

RECOMPLAUNCHER=1 run "$manager" --user "$work/player" --game "$work/no-game"
[ "$(last 'files kept by')" = "RecompLauncher" ] || fail "RECOMPLAUNCHER=1: '$(last 'files kept by')'"

RECOMPLAUNCHER=0 run "$manager" --user "$work/player" --game "$work/no-game"
[ -z "$(last 'files kept by')" ] || fail "RECOMPLAUNCHER=0 names the launcher"

run "$manager" --user "$work/player" --game "$work/no-game" --managed-updates
[ "$(last 'files kept by')" = "RecompLauncher" ] || fail "--managed-updates: '$(last 'files kept by')'"

# the Manager opened by hand from the install folder: the recompdata beside it is the player's folder, and the launcher's
mkdir "$work/install"
cp "$manager" "$work/install/tnfs-launcher"
installed "$work/install/recompdata"
run "$work/install/tnfs-launcher" --game "$work/no-game"
[ "$(last 'files kept by')" = "RecompLauncher" ] || fail "recompdata beside the Manager: '$(last 'files kept by')'"
case "$(last 'player data')" in "$work/install/recompdata"*) ;; *) fail "the player data is not the recompdata: '$(last 'player data')'" ;; esac

echo "ok"
