#!/bin/sh
# check_dmg_contents.sh DMG STUDIO [MANAGER]: mounts the DMG read only and checks what is in it: "Spirited Drive.app" and the Applications
# link, "Spirited Drive Manager.app" (and its program inside the game's app) only when MANAGER is 1 (Build Test; the downloads do not have it), and "Spirited Drive Studio.app" only when STUDIO is 1 (Build Test's `studio` input). The downloads never have Studio. Exit 1 on any
# other content.
set -eu
[ $# -eq 2 ] || [ $# -eq 3 ] || { echo "usage: $0 DMG STUDIO(0|1) [MANAGER(0|1)]" >&2; exit 2; }
manager=${3:-0}
dmg=$1
studio=$2
mnt=$(mktemp -d)
trap 'hdiutil detach -quiet "$mnt" >/dev/null 2>&1 || true; rmdir "$mnt" 2>/dev/null || true' EXIT
hdiutil attach -quiet -nobrowse -readonly -mountpoint "$mnt" "$dmg"
found=$(ls -1 "$mnt" | LC_ALL=C sort)
want="Applications"
[ "$manager" != 1 ] || want="$want
Spirited Drive Manager.app"
[ "$studio" != 1 ] || want="$want
Spirited Drive Studio.app"
want="$want
Spirited Drive.app"
echo "in $dmg:"
echo "$found" | sed 's/^/  /'
if [ "$found" != "$want" ]; then
    echo "FAIL: the DMG should hold exactly:" >&2
    echo "$want" | sed 's/^/  /' >&2
    exit 1
fi
[ -x "$mnt/Spirited Drive.app/Contents/MacOS/tnfs" ] || { echo "FAIL: no game binary in Spirited Drive.app" >&2; exit 1; }
[ "$manager" != 1 ] || [ -x "$mnt/Spirited Drive Manager.app/Contents/MacOS/tnfs-launcher" ] || { echo "FAIL: no program in Spirited Drive Manager.app" >&2; exit 1; }
[ "$manager" != 1 ] || [ -x "$mnt/Spirited Drive.app/Contents/MacOS/tnfs-launcher" ] || { echo "FAIL: no Manager program inside Spirited Drive.app" >&2; exit 1; }
[ "$manager" = 1 ] || [ ! -e "$mnt/Spirited Drive.app/Contents/MacOS/tnfs-launcher" ] || { echo "FAIL: the Manager's program is inside Spirited Drive.app" >&2; exit 1; }
echo "ok"
