#!/bin/sh
# check_dmg_manager.sh DMG: mounts the DMG read only and starts the Manager inside "Spirited Drive.app" (no window: SDL's dummy driver, a few frames, a
# folder of its own for the player's files). It has to run and to name that app's own game. Exit 1 on any difference. Build Test runs it.
set -eu
[ $# -eq 1 ] || { echo "usage: $0 DMG" >&2; exit 2; }
work=$(mktemp -d)
mp=$work/mount
mkdir "$mp" "$work/user"
trap 'hdiutil detach "$mp" -quiet 2> /dev/null || :; rm -rf "${work:?}"' EXIT
hdiutil attach "$1" -mountpoint "$mp" -nobrowse -readonly -quiet
mp=$(cd "$mp" && pwd -P)
inner="$mp/Spirited Drive.app/Contents/MacOS/tnfs-launcher"
[ -x "$inner" ] || { echo "no Manager inside the game's app" >&2; exit 1; }
SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy SDL_AUDIODRIVER=dummy "$inner" --user "$work/user" --frames 3 > "$work/out.txt" || { cat "$work/out.txt"; echo "the Manager inside the game's app did not run" >&2; exit 1; }
cat "$work/out.txt"
# the Manager writes the path as it built it (…/Contents/Resources/../MacOS/tnfs): compared by folder
game=$(sed -n 's/^game: //p' "$work/out.txt")
dir=$(cd "$(dirname "$game")" 2> /dev/null && pwd -P) || dir=
[ "$dir/${game##*/}" = "$mp/Spirited Drive.app/Contents/MacOS/tnfs" ] || { echo "the Manager inside the game's app does not name that app's game" >&2; exit 1; }
