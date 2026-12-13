#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# A test build of Spirited Drive Studio for Windows: the game's zip (tools/package_windows.sh) with Studio added, as
# spirited-drive-studio-windows-<ID>.zip. For our testers, not a release asset.
#
#   tools/package_studio_windows.sh GAME_ZIP STUDIO_EXE OUT_DIR ID
#
# Run it in MSYS2's UCRT64 shell. The one folder holds what the game's zip holds, tnfs-track-editor.exe, GENERIC.FAM, the two mask scripts in tools/, and
# the DLLs Studio loads that the game does not (libstdc++), with their licences.
set -eu

[ $# -eq 4 ] || { echo "usage: $0 GAME_ZIP STUDIO_EXE OUT_DIR ID" >&2; exit 2; }
[ -f "$1" ] || { echo "no game zip at $1" >&2; exit 1; }
[ -f "$2" ] || { echo "no Studio program at $2" >&2; exit 1; }
GAME_ZIP=$(cd "$(dirname "$1")" && pwd)/$(basename "$1")
STUDIO=$2
mkdir -p "$3"
OUT=$(cd "$3" && pwd)
NAME="spirited-drive-studio-windows-$4"
SRC_DIR=$(cd "$(dirname "$0")/.." && pwd)

STAGE="$OUT/stage"
DIR="$STAGE/$NAME"
rm -rf "${STAGE:?}"
mkdir -p "$STAGE"
(cd "$STAGE" && cmake -E tar xf "$GAME_ZIP")
mv "$STAGE/Spirited Drive" "$DIR"
mkdir -p "$DIR/tools" "$DIR/LICENSES/third-party"
cp "$STUDIO" "$DIR/tnfs-track-editor.exe"
cp "$SRC_DIR/editor/art/GENERIC.FAM" "$DIR/"
for script in car_mask_from_psd.py dash_mask_from_psd.py; do cp "$SRC_DIR/tools/$script" "$DIR/tools/"; done

# the DLLs Studio loads from the UCRT64 tree that the folder does not have yet, and their packages' licence texts (as tools/package_windows.sh does)
ldd "$STUDIO" | awk '/=>/ {print $3}' | grep -i '/ucrt64/' | sort -u > "$STAGE/dlls.txt" || true
while IFS= read -r dll; do
    [ ! -f "$DIR/$(basename "$dll")" ] || continue
    cp "$dll" "$DIR/"
    pkg=$(pacman -Qoq "$dll") || { echo "pacman does not know which package owns $dll" >&2; exit 1; }
    found=0
    for lic in $(pacman -Ql "$pkg" | awk '$2 ~ /\/share\/licenses\// && $2 !~ /\/$/ {print $2}'); do
        mkdir -p "$DIR/LICENSES/third-party/$pkg"
        cp "$lic" "$DIR/LICENSES/third-party/$pkg/"
        found=1
    done
    [ "$found" = 1 ] || { echo "package $pkg (for $dll) installs no licence text under share/licenses" >&2; exit 1; }
done < "$STAGE/dlls.txt"

rm -f "$OUT/$NAME.zip"
(cd "$STAGE" && cmake -E tar cf "$OUT/$NAME.zip" --format=zip "$NAME")
rm -rf "${STAGE:?}"
echo "$OUT/$NAME.zip"
