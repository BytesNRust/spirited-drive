#!/bin/sh
# tools/package_macos.sh with WITH_MANAGER=1: the Manager is a second app and its program is also inside the game's app (the Manager is there when only
# the game was dragged over), pointed at the bundle's SDL and signed before the app. Without it the game's app has none. Stand-ins for the Mac's tools.
# usage: tests/package_macos_manager.sh <repo root>
set -u
repo=$1
git -C "$repo" rev-parse --is-inside-work-tree >/dev/null 2>&1 || { echo "package_macos_manager: skipped, no git checkout"; exit 77; }
command -v cpio >/dev/null 2>&1 || { echo "package_macos_manager: skipped, no cpio"; exit 77; }
work=$(mktemp -d)
trap 'rm -rf "${work:?}"' EXIT
fails=0
fail() { echo "FAIL: $*" >&2; fails=$((fails + 1)); }
mkdir -p "$work/bin" "$work/build/generated"
tool() { name=$1; shift; { echo '#!/bin/sh'; echo "$*"; } > "$work/bin/$name"; chmod +x "$work/bin/$name"; }
tool otool 'case "$1 $2" in "-L '"$work"'/build/"*) printf "\t'"$work"'/libSDL3.dylib (x)\n" ;; "-L "*) printf "\t@rpath/libSDL3.dylib (x)\n" ;; esac'
tool install_name_tool 'for last; do :; done; echo "$*" >> "'"$work"'/renamed"'
tool codesign 'for last; do :; done; case "$*" in *--verify*) ;; *) echo "$last" >> "'"$work"'/signed" ;; esac'
tool lipo 'echo arm64'
tool plutil 'exit 0'
tool hdiutil 'for last; do :; done; : > "$last"'
: > "$work/libSDL3.dylib"
for f in tnfs tnfs-launcher; do echo "$f" > "$work/build/$f"; chmod +x "$work/build/$f"; done
echo 'const char tnfs_version[] = "1.2.3";' > "$work/build/generated/tnfs_version.c"
pack() { env PATH="$work/bin:$PATH" SIGN_IDENTITY= GAME_ONLY=1 WITH_MANAGER="$1" sh "$repo/tools/package_macos.sh" "$work/build" "$work/$2" > "$work/log" 2>&1 || fail "package_macos.sh: $(cat "$work/log")"; }

pack 1 with
inner="$work/with/Spirited Drive.app/Contents/MacOS/tnfs-launcher"
[ -x "$inner" ] || fail "the game's app has no Manager program"
[ -x "$work/with/Spirited Drive Manager.app/Contents/MacOS/tnfs-launcher" ] || fail "no Manager app"
grep -qF -- "@executable_path/../Frameworks/libSDL3.0.dylib $inner" "$work/renamed" || fail "the inner Manager is not pointed at the bundle's SDL"
at() { grep -nxF "$1" "$work/signed" 2>/dev/null | head -1 | cut -d: -f1; }
i=$(at "$inner") a=$(at "$work/with/Spirited Drive.app")
[ -n "$i" ] && [ -n "$a" ] && [ "$i" -lt "$a" ] || fail "the inner Manager is not signed before the game's app"

pack 0 without
[ ! -e "$work/without/Spirited Drive.app/Contents/MacOS/tnfs-launcher" ] || fail "a download's game app holds the Manager"

[ "$fails" = 0 ] || exit 1
echo ok
