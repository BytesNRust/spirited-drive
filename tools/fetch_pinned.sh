#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The external downloads of the packages, pinned here, kept in a folder the workflows cache (Build Test saves it, the release only restores it). What a cache gives back
# is used only after it is checked against the pin: appimagetool and its runtime by their SHA256, SDL's sources by git's own object hashes (only the pack file is
# kept, and it is indexed again, so every object is what its name says). Anything else is downloaded again.
# usage: fetch_pinned.sh appimage DIR           DIR/appimagetool and DIR/runtime
#        fetch_pinned.sh sdl CACHE_DIR DEST     SDL's sources at SDL_COMMIT checked out in DEST (a new folder)
# The *_URL, *_SHA256 and FETCH_PAUSE variables are for tests/fetch_pinned.sh.
set -eu

# the AppImage pair of this machine's architecture (FETCH_ARCH for tests/fetch_pinned.sh)
FETCH_ARCH=${FETCH_ARCH:-$(uname -m)}
case $FETCH_ARCH in
x86_64 | arm64) tool_pin=ed4ce84f0d9caff66f50bcca6ff6f35aae54ce8135408b3fa33abfc3cb384eb0   # arm64 is a Mac's name for itself: it packs no AppImage, the pins only have to be there
    runtime_pin=2fca8b443c92510f1483a883f60061ad09b46b978b2631c807cd873a47ec260d
    appimage_arch=x86_64 ;;
aarch64) tool_pin=f0837e7448a0c1e4e650a93bb3e85802546e60654ef287576f46c71c126a9158
    runtime_pin=00cbdfcf917cc6c0ff6d3347d59e0ca1f7f45a6df1a428a0d6d8a78664d87444
    appimage_arch=aarch64 ;;
*) tool_pin= runtime_pin= appimage_arch= ;;
esac
APPIMAGETOOL_URL=${APPIMAGETOOL_URL:-https://github.com/AppImage/appimagetool/releases/download/1.9.1/appimagetool-$appimage_arch.AppImage}
APPIMAGETOOL_SHA256=${APPIMAGETOOL_SHA256:-$tool_pin}
RUNTIME_URL=${RUNTIME_URL:-https://github.com/AppImage/type2-runtime/releases/download/20251108/runtime-$appimage_arch}
RUNTIME_SHA256=${RUNTIME_SHA256:-$runtime_pin}
SDL_URL=${SDL_URL:-https://github.com/libsdl-org/SDL.git}

sha256() { if command -v sha256sum >/dev/null 2>&1; then sha256sum "$1"; else shasum -a 256 "$1"; fi | cut -d' ' -f1; }

# one FILE URL SHA256
one() {
    if [ -f "$1" ] && [ "$(sha256 "$1")" = "$3" ]; then echo "fetch_pinned: $1 from the cache"; return 0; fi
    curl -fsSL --retry 5 --retry-all-errors -o "$1" "$2"
    [ "$(sha256 "$1")" = "$3" ] || { echo "fetch_pinned: $2 is not the pinned content" >&2; return 1; }
}

# from_cache CACHE DEST: the cached pack, indexed again and checked out; fails when there is none or it does not hold the commit whole
from_cache() {
    set -- "$1" "$2" "$1"/*.pack
    [ $# -eq 3 ] && [ -f "$3" ] || return 1
    git init -q "$2" &&
        cp "$3" "$2/.git/objects/pack/pinned.pack" &&
        git -C "$2" index-pack .git/objects/pack/pinned.pack >/dev/null 2>&1 &&
        echo "$SDL_COMMIT" > "$2/.git/shallow" &&
        git -C "$2" checkout -q "$SDL_COMMIT" 2>/dev/null
}

case ${1:-} in
appimage)
    [ $# -eq 2 ] || { echo "usage: $0 appimage DIR" >&2; exit 2; }
    [ -n "$appimage_arch" ] || { echo "fetch_pinned: no pin for $FETCH_ARCH" >&2; exit 1; }
    mkdir -p "$2"
    one "$2/appimagetool" "$APPIMAGETOOL_URL" "$APPIMAGETOOL_SHA256"
    one "$2/runtime" "$RUNTIME_URL" "$RUNTIME_SHA256"
    chmod +x "$2/appimagetool"
    ;;
sdl)
    [ $# -eq 3 ] || { echo "usage: $0 sdl CACHE_DIR DEST" >&2; exit 2; }
    : "${SDL_COMMIT:?set SDL_COMMIT}"
    cache=$2 dest=$3
    [ ! -e "$dest" ] || { echo "fetch_pinned: $dest is there already" >&2; exit 1; }
    mkdir -p "$cache"
    if from_cache "$cache" "$dest"; then echo "fetch_pinned: SDL from the cache"; exit 0; fi
    rm -rf "${dest:?}"
    rm -f "${cache:?}"/*.pack "${cache:?}"/*.idx "${cache:?}"/*.rev
    git init -q "$dest"
    n=0
    until git -C "$dest" fetch -q --depth 1 "$SDL_URL" "$SDL_COMMIT"; do
        n=$((n + 1))
        [ "$n" -lt 5 ] || { echo "fetch_pinned: SDL could not be fetched" >&2; exit 1; }
        sleep "$((n * ${FETCH_PAUSE:-5}))"
    done
    git -C "$dest" checkout -q "$SDL_COMMIT"
    pack_to=$(cd "$cache" && pwd)
    echo "$SDL_COMMIT" | git -C "$dest" pack-objects -q --revs "$pack_to/sdl" >/dev/null
    ;;
*)
    echo "usage: $0 appimage DIR | sdl CACHE_DIR DEST" >&2
    exit 2
    ;;
esac
