#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# tools/fetch_pinned.sh, with made-up downloads (file:// and a local repository, no network): what comes back from a cache is used only when it is the pinned
# content, and then nothing is downloaded; anything else is fetched again, and a download that is not the pinned content fails.
# usage: fetch_pinned.sh REPO
set -u
repo=${1:?usage: fetch_pinned.sh REPO}
work=$(mktemp -d)
trap 'rm -rf "${work:?}"' EXIT
failures=0
fail() { echo "FAIL: $*"; failures=$((failures + 1)); }
sha() { if command -v sha256sum >/dev/null 2>&1; then sha256sum "$1"; else shasum -a 256 "$1"; fi | cut -d' ' -f1; }
export GIT_AUTHOR_NAME=t GIT_AUTHOR_EMAIL=t@t GIT_COMMITTER_NAME=t GIT_COMMITTER_EMAIL=t@t GIT_CONFIG_GLOBAL=/dev/null GIT_CONFIG_NOSYSTEM=1

printf 'tool\n' > "$work/tool"
printf 'runtime\n' > "$work/run"
app() {   # app DIR ENV...: the AppImage pair into DIR; status in $rc, output in $out
    d=$1; shift
    out=$(env APPIMAGETOOL_URL="file://$work/tool" APPIMAGETOOL_SHA256="$(sha "$work/tool")" RUNTIME_URL="file://$work/run" RUNTIME_SHA256="$(sha "$work/run")" "$@" \
        sh "$repo/tools/fetch_pinned.sh" appimage "$d" 2>&1)
    rc=$?
}
app "$work/a"
[ $rc -eq 0 ] && [ -x "$work/a/appimagetool" ] && [ -f "$work/a/runtime" ] || fail "the first fetch (status $rc): $out"
app "$work/a" APPIMAGETOOL_URL=file:///nowhere RUNTIME_URL=file:///nowhere
[ $rc -eq 0 ] || fail "good cached files were downloaded again (status $rc): $out"
printf 'poison\n' > "$work/a/appimagetool"
app "$work/a"
[ $rc -eq 0 ] && [ "$(cat "$work/a/appimagetool")" = tool ] || fail "a changed cached file was used (status $rc): $out"
printf 'other\n' > "$work/other"
app "$work/b" APPIMAGETOOL_URL="file://$work/other"
[ $rc -ne 0 ] || fail "a download that is not the pinned content passed: $out"

# the pinned pair follows the machine's architecture: a made-up curl records what would be downloaded
mkdir -p "$work/bin"
printf '#!/bin/sh\nfor a in "$@"; do case $a in http*) echo "$a" >> "%s/urls";; esac; done\nexit 1\n' "$work" > "$work/bin/curl"
chmod +x "$work/bin/curl"
for arch in x86_64 aarch64; do
    : > "$work/urls"
    out=$(env PATH="$work/bin:$PATH" FETCH_ARCH=$arch sh "$repo/tools/fetch_pinned.sh" appimage "$work/$arch" 2>&1)
    grep -q "appimagetool-$arch.AppImage$" "$work/urls" || fail "$arch: appimagetool is not this architecture's: $(cat "$work/urls") $out"
done
out=$(env PATH="$work/bin:$PATH" FETCH_ARCH=riscv64 sh "$repo/tools/fetch_pinned.sh" appimage "$work/riscv" 2>&1) && fail "an architecture with no pin passed: $out"
printf '%s' "$out" | grep -q 'no pin for riscv64' || fail "an architecture with no pin does not say so: $out"

git init -q "$work/up"
printf 'licence\n' > "$work/up/LICENSE.txt"
git -C "$work/up" add LICENSE.txt
git -C "$work/up" commit -q -m old
printf 'two\n' > "$work/up/two"
git -C "$work/up" add two
git -C "$work/up" commit -q -m pinned
commit=$(git -C "$work/up" rev-parse HEAD)
sdl() {   # sdl CACHE DEST URL: status in $rc, output in $out
    out=$(env FETCH_PAUSE=0 SDL_URL="$3" SDL_COMMIT="$commit" sh "$repo/tools/fetch_pinned.sh" sdl "$1" "$2" 2>&1)
    rc=$?
}
sdl "$work/cache" "$work/src1" "file://$work/up"
[ $rc -eq 0 ] && [ "$(git -C "$work/src1" rev-parse HEAD)" = "$commit" ] && [ -f "$work/src1/two" ] || fail "the first SDL fetch (status $rc): $out"
ls "$work/cache"/*.pack >/dev/null 2>&1 || fail "nothing was left to cache"
sdl "$work/cache" "$work/src2" file:///nowhere
[ $rc -eq 0 ] && [ -f "$work/src2/LICENSE.txt" ] && [ -f "$work/src2/two" ] || fail "the cached sources were not used offline (status $rc): $out"
for pack in "$work/cache"/*.pack; do chmod u+w "$pack"; printf 'poison' > "$pack"; done
sdl "$work/cache" "$work/src3" "file://$work/up"
[ $rc -eq 0 ] && [ -f "$work/src3/two" ] || fail "a damaged cache was not fetched again (status $rc): $out"
sdl "$work/cache" "$work/src4" file:///nowhere
[ $rc -eq 0 ] || fail "the damaged cache was not replaced (status $rc): $out"
sdl "$work/empty" "$work/src5" file:///nowhere
[ $rc -ne 0 ] || fail "no cache and no source, yet success: $out"

[ "$failures" -eq 0 ] && echo "fetch_pinned: ok"
exit "$failures"
