#!/bin/sh
# The internal Studio test folder for Linux (Build Test's `studio` input; not part of any release): the game, Studio beside it, what Studio reads beside its program
# (GENERIC.FAM, data/, the PSD scripts) and the licences, as spirited-drive-studio-linux-<id>.tar.gz. A tar, because an artifact's zip loses the executable bit.
# usage: package_studio.sh GAME_EXE STUDIO_EXE OUT_DIR ID        SDL_LICENSE (SDL's LICENSE.txt, from the sources both were built with) in the environment.
# STRIP names the strip program (the test's stand-ins are scripts).
set -eu
[ $# -eq 4 ] || { echo "usage: $0 GAME_EXE STUDIO_EXE OUT_DIR ID" >&2; exit 2; }
GAME=$1
STUDIO=$2
OUT=$3
ID=$4
SRC_DIR=$(cd "$(dirname "$0")/.." && pwd)
: "${SDL_LICENSE:?set SDL_LICENSE to the LICENSE.txt of the SDL sources the programs were built with}"
for f in "$GAME" "$STUDIO" "$SDL_LICENSE" "$SRC_DIR/editor/art/GENERIC.FAM"; do
    [ -f "$f" ] || { echo "no $f" >&2; exit 1; }
done
git -C "$SRC_DIR" rev-parse --is-inside-work-tree >/dev/null 2>&1 || { echo "$SRC_DIR is not a git checkout: no data/ in the package" >&2; exit 1; }

# SDL must be inside the programs: a libSDL3.so wanted from the system is missing on most distributions
if command -v readelf >/dev/null 2>&1; then
    for exe in "$GAME" "$STUDIO"; do
        if readelf -d "$exe" 2>/dev/null | grep -q 'NEEDED.*libSDL3'; then
            echo "$exe wants a libSDL3.so from the system: build SDL3 with SDL_STATIC=ON SDL_SHARED=OFF" >&2
            exit 1
        fi
    done
fi

mkdir -p "$OUT"
NAME="spirited-drive-studio-linux-$ID"
STAGE=$(mktemp -d "$OUT/stage.XXXXXX")
trap 'rm -rf "${STAGE:?}"' EXIT
DIR="$STAGE/$NAME"
mkdir -p "$DIR/tools" "$DIR/LICENSES/third-party/SDL3"
cp "$GAME" "$DIR/tnfs"
cp "$STUDIO" "$DIR/tnfs-track-editor"
chmod 755 "$DIR/tnfs" "$DIR/tnfs-track-editor"
"${STRIP:-strip}" "$DIR/tnfs" "$DIR/tnfs-track-editor"
cp "$SRC_DIR/editor/art/GENERIC.FAM" "$DIR/"
# our own data: only the files git tracks under data/ (a dev machine's untracked files never ship)
(cd "$SRC_DIR" && git ls-files -z -- data | tar --null -T - -cf -) | tar -xf - -C "$DIR"
for script in car_mask_from_psd.py dash_mask_from_psd.py; do cp "$SRC_DIR/tools/$script" "$DIR/tools/"; done
for doc in LICENSE NOTICE.md; do cp "$SRC_DIR/$doc" "$DIR/"; done
cp -R "$SRC_DIR"/LICENSES/. "$DIR/LICENSES/"
cp "$SDL_LICENSE" "$DIR/LICENSES/third-party/SDL3/LICENSE.txt"
tar -czf "$OUT/$NAME.tar.gz" -C "$STAGE" "$NAME"
echo "$OUT/$NAME.tar.gz"
