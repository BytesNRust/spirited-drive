#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# A test zip for 64-bit ARM Linux (a Raspberry Pi, a handheld with its "ports" folder): Spirited-Drive-<version>-linux-aarch64-handheld-test.zip.
# Not a release: Build Test only. No installer and no Manager: the player copies their CD's files into spiriteddrive/gamedata and runs the start script.
#
#   tools/package_linux_handheld.sh BUILD_DIR OUT_DIR
#
# Needs SDL_LICENSE (SDL's LICENSE.txt, from the sources it was built from). BUILD_DIR as for tools/package_appimage.sh: SDL3 linked statically.
# The working folder is a new OUT_DIR/handheld.XXXXXX each run and is left there: this script removes nothing.
set -eu

[ $# -eq 2 ] || { echo "usage: $0 BUILD_DIR OUT_DIR" >&2; exit 2; }
BUILD_DIR=$(cd "$1" && pwd)
mkdir -p "$2"
OUT_DIR=$(cd "$2" && pwd)
SRC_DIR=$(cd "$(dirname "$0")/.." && pwd)
. "$SRC_DIR/tools/linux_arch.sh"
[ "$ARCH_NAME" = aarch64 ] || { echo "the handheld zip is packed on 64-bit ARM only (this is $ARCH_NAME)" >&2; exit 1; }
EXE="$BUILD_DIR/tnfs"
VERSION_C="$BUILD_DIR/generated/tnfs_version.c"
: "${SDL_LICENSE:?set SDL_LICENSE to the LICENSE.txt of the SDL sources the program was built with}"
[ -f "$EXE" ] || { echo "no tnfs in $BUILD_DIR" >&2; exit 1; }
[ -f "$VERSION_C" ] || { echo "no generated/tnfs_version.c in $BUILD_DIR" >&2; exit 1; }
[ -f "$SDL_LICENSE" ] || { echo "no SDL licence at $SDL_LICENSE" >&2; exit 1; }
VERSION=$(sed -n 's/^const char tnfs_version\[\] = "\(.*\)";.*/\1/p' "$VERSION_C")
[ -n "$VERSION" ] || { echo "cannot read the version from $VERSION_C" >&2; exit 1; }
if readelf -d "$EXE" | grep -q 'NEEDED.*libSDL3'; then
    echo "$EXE wants a libSDL3.so from the system: build SDL3 with SDL_STATIC=ON SDL_SHARED=OFF" >&2
    exit 1
fi

# handhelds' Linux is old (ArkOS has glibc 2.30): the program must not need a newer one (tools/build_linux_old.sh builds it so)
NEEDS=$(readelf -V "$EXE" | grep -o 'GLIBC_[0-9][0-9.]*' | sed 's/^GLIBC_//' | sort -uV | tail -1)
[ -n "$NEEDS" ] || { echo "cannot read which glibc $EXE needs" >&2; exit 1; }
[ "$(printf '%s\n2.30\n' "$NEEDS" | sort -V | tail -1)" = 2.30 ] || { echo "$EXE needs glibc $NEEDS; the handhelds have 2.30" >&2; exit 1; }

STAGE=$(mktemp -d "$OUT_DIR/handheld.XXXXXX")
APP="$STAGE/spiriteddrive"
mkdir -p "$APP/gamedata" "$APP/licenses/third-party/SDL3"
cp "$EXE" "$APP/tnfs"
strip "$APP/tnfs"
# our own data: only the files git tracks under data/
(cd "$SRC_DIR" && git ls-files -z -- data | tar --null -T - -cf -) | (cd "$APP" && tar -xf -)
[ -d "$APP/data/car_masks" ] || { echo "the package has no data/car_masks" >&2; exit 1; }
cp "$SRC_DIR/LICENSE" "$SRC_DIR/NOTICE.md" "$APP/licenses/"
cp "$SRC_DIR"/LICENSES/* "$APP/licenses/"
cp "$SDL_LICENSE" "$APP/licenses/third-party/SDL3/LICENSE.txt"

cat > "$APP/gamedata/README.txt" <<'EOF'
Copy the files of your own CD of The Need for Speed Special Edition (PC, 1996) here: the folders FRONTEND, GAMEDATA and SIMDATA.
EOF
cat > "$APP/README.txt" <<EOF
Spirited Drive $VERSION: test zip for 64-bit ARM Linux (Raspberry Pi 3, handhelds such as the R36S)

A test build, not a release. It needs a 64-bit system (uname -m says aarch64) with glibc $NEEDS or newer.

1. Copy "Spirited Drive.sh" and the folder spiriteddrive to the device (on a handheld with PortMaster, its ports folder).
2. Copy your own CD's files into spiriteddrive/gamedata. The zip has no game data.
3. Run "Spirited Drive.sh".

The log is spiriteddrive/log.txt: it also notes how evenly the frames come in a race (send it with a report about speed). Your settings and records are in
spiriteddrive/user. The first start uses the 3D scale 1x; Graphics Detail changes it.
EOF
cat > "$STAGE/Spirited Drive.sh" <<'EOF'
#!/bin/sh
here=$(cd "$(dirname "$0")" && pwd -P)/spiriteddrive
cd "$here" || exit 1
if [ ! -d gamedata/SIMDATA ]; then
    echo "gamedata has no SIMDATA folder: copy the files of your CD into $here/gamedata" | tee log.txt >&2
    exit 1
fi
TNFS_HANDHELD=1 TNFS_FRAME_STATS=1 exec ./tnfs --data gamedata --user "$here/user" "$@" >log.txt 2>&1
EOF
chmod 755 "$STAGE/Spirited Drive.sh" "$APP/tnfs"

ZIP="$OUT_DIR/Spirited-Drive-$VERSION-linux-$ARCH_NAME-handheld-test.zip"
(cd "$STAGE" && cmake -E tar cf "$ZIP" --format=zip "Spirited Drive.sh" spiriteddrive)
echo "$ZIP"
