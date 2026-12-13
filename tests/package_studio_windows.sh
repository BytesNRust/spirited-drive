#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# tools/package_studio_windows.sh adds Studio to the game's Windows zip: stand-in programs, DLLs, and made-up ldd and pacman (no MSYS2 here).
#   tests/package_studio_windows.sh SRC_DIR
set -eu
SRC=$1
command -v cmake >/dev/null || { echo "skip: no cmake"; exit 77; }
T=$(mktemp -d "${TMPDIR:-/tmp}/studio-win-XXXXXX")
trap 'rm -rf "${T:?}"' EXIT

mkdir -p "$T/game/Spirited Drive/data" "$T/game/Spirited Drive/LICENSES" "$T/ucrt64/bin" "$T/bin" "$T/share/licenses/gcc-libs"
echo game > "$T/game/Spirited Drive/Spirited Drive.exe"
echo sdl > "$T/game/Spirited Drive/SDL3.dll"
echo keep > "$T/game/Spirited Drive/data/keep.txt"
(cd "$T/game" && cmake -E tar cf "$T/game.zip" --format=zip "Spirited Drive")
echo studio > "$T/tnfs-track-editor.exe"
echo sdl > "$T/ucrt64/bin/SDL3.dll"
echo cxx > "$T/ucrt64/bin/libstdc++-6.dll"
echo licence > "$T/share/licenses/gcc-libs/COPYING3"

cat > "$T/bin/ldd" <<EOF
#!/bin/sh
echo "	SDL3.dll => $T/ucrt64/bin/SDL3.dll (0x1)"
echo "	libstdc++-6.dll => $T/ucrt64/bin/libstdc++-6.dll (0x2)"
echo "	KERNEL32.DLL => /c/Windows/System32/KERNEL32.DLL (0x3)"
EOF
cat > "$T/bin/pacman" <<EOF
#!/bin/sh
case \$1 in
    -Qoq) echo gcc-libs ;;
    -Ql) echo "gcc-libs $T/share/licenses/gcc-libs/COPYING3" ;;
esac
EOF
chmod +x "$T/bin/ldd" "$T/bin/pacman"

PATH="$T/bin:$PATH" "$SRC/tools/package_studio_windows.sh" "$T/game.zip" "$T/tnfs-track-editor.exe" "$T/out" abc123 >/dev/null
ZIP="$T/out/spirited-drive-studio-windows-abc123.zip"
[ -f "$ZIP" ] || { echo "no zip" >&2; exit 1; }
mkdir "$T/unpacked" && (cd "$T/unpacked" && cmake -E tar xf "$ZIP")
D="$T/unpacked/spirited-drive-studio-windows-abc123"
for f in "Spirited Drive.exe" tnfs-track-editor.exe SDL3.dll libstdc++-6.dll GENERIC.FAM data/keep.txt tools/car_mask_from_psd.py tools/dash_mask_from_psd.py \
         LICENSES/third-party/gcc-libs/COPYING3; do
    [ -f "$D/$f" ] || { echo "missing: $f" >&2; exit 1; }
done
[ ! -e "$D/KERNEL32.DLL" ] || { echo "a system DLL was packed" >&2; exit 1; }
grep -q 'tools/package_studio_windows.sh' "$SRC/.github/workflows/build-test.yml" || { echo "Build Test does not run the script" >&2; exit 1; }
grep -q 'spirited-drive-studio-windows-' "$SRC/.github/workflows/build-test.yml" || { echo "Build Test uploads no Windows Studio artifact" >&2; exit 1; }
echo ok
