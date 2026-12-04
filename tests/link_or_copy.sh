#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# tools/link_or_copy.sh: a symlink where symlinks work, a copy under MSYS2/Cygwin/Git Bash (a `uname` shim stands in for them here).
# usage: tests/link_or_copy.sh      Exit 0 = pass.
set -u
repo=$(cd "$(dirname "$0")/.." && pwd)
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_linkcopy.XXXXXX")
trap 'rm -rf "${work:?}"' EXIT
failures=0
fail() { echo "FAIL: $*"; failures=$((failures + 1)); }
mkdir -p "$work/src/sub" "$work/shim"
echo one > "$work/src/a.txt"
echo two > "$work/src/sub/b.txt"

# the real system: a symlink, to a file and to a folder
(
    . "$repo/tools/link_or_copy.sh"
    mkdir -p "$work/real"
    link_or_copy "$work/src/a.txt" "$work/real/a.txt"
    link_or_copy "$work/src/sub" "$work/real/sub"
) || fail "link_or_copy failed on this system"
[ -L "$work/real/a.txt" ] && [ -L "$work/real/sub" ] || fail "a symlink was not made here"
[ "$(cat "$work/real/sub/b.txt")" = two ] || fail "the link to a folder does not reach its files"

# a Windows shell (uname says MINGW64_NT-10.0): copies, not links
printf '#!/bin/sh\necho MINGW64_NT-10.0\n' > "$work/shim/uname"
chmod +x "$work/shim/uname"
(
    PATH="$work/shim:$PATH"
    . "$repo/tools/link_or_copy.sh"
    mkdir -p "$work/win"
    link_or_copy "$work/src/a.txt" "$work/win/a.txt"
    link_or_copy "$work/src/sub" "$work/win/sub"
) || fail "link_or_copy failed under the MINGW shim"
if [ -L "$work/win/a.txt" ] || [ -L "$work/win/sub" ]; then fail "a symlink was made where the shell says Windows"; fi
[ "$(cat "$work/win/a.txt")" = one ] && [ "$(cat "$work/win/sub/b.txt")" = two ] || fail "the copies do not hold the files"
echo three > "$work/src/a.txt"
[ "$(cat "$work/win/a.txt")" = one ] || fail "the copy follows the source (it is a link)"

[ "$failures" -eq 0 ] || exit 1
echo "link_or_copy: ok"
