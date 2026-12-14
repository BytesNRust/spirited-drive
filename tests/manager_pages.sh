#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Spirited Drive Manager, headless: it opens on Play, which says what to do, each row of the sidebar opens its page, and Settings shows the player folder (--user, as in the game;
# its button opens it) and the game's program: --game, else the tnfs beside the Manager.
# usage: manager_pages.sh <tnfs-launcher>
set -eu
manager=$1
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_manager.XXXXXX")
trap 'rm -rf "${work:?}"' EXIT
export SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy

fail() { echo "FAIL: $1" >&2; cat "$work/out" >&2; exit 1; }
has() { grep -qxF "$1" "$work/out" || fail "no line '$1'"; }

mkdir "$work/player" "$work/beside"
: > "$work/a game"
"$manager" --user "$work/player" --game "$work/a game" --frames 3 \
    --click page_editions --click page_installed --click page_settings --click page_play > "$work/out" 2>&1 || fail "the Manager did not run"
pages=$(sed -n 's/^page: //p' "$work/out" | tr '\n' ' ')
[ "$pages" = "Play Editions Installed Settings Play " ] || fail "the pages were: $pages"
has "player folder: $work/player"
has "game: $work/a game"

# the first page tells a new player what to do
"$manager" --user "$work/player" --frames 3 --click play_hint > "$work/out" 2>&1 || fail "the Play page does not say what to do"

# Settings opens the player folder; a scripted run says which instead of opening the system's file manager
"$manager" --user "$work/player" --game "$work/a game" --frames 3 --click page_settings --click open_folder > "$work/out" 2>&1 || fail "the Manager did not run"
has "open folder: $work/player"

# no --game: the program beside the Manager
cp "$manager" "$work/beside/tnfs-launcher"
: > "$work/beside/tnfs"
"$work/beside/tnfs-launcher" --user "$work/player" --frames 3 --click page_settings > "$work/out" 2>&1 || fail "the Manager did not run"
grep -q '^game: .*/beside/tnfs$' "$work/out" || fail "the game beside the Manager was not found"

# as the Windows package names them: the game beside the Manager is "Spirited Drive.exe"
: > "$work/beside/Spirited Drive.exe"
"$work/beside/tnfs-launcher" --user "$work/player" --frames 3 > "$work/out" 2>&1 || fail "the Manager did not run"
grep -q '^game: .*/beside/Spirited Drive\.exe$' "$work/out" || fail "the packaged game beside the Manager was not found"

# a click on a widget that is not there fails the run
if "$manager" --user "$work/player" --frames 3 --click page_nowhere > "$work/out" 2>&1; then fail "a click on nothing passed"; fi
echo "ok"
