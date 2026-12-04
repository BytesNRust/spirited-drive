#!/bin/sh
# abs(): the scripts' helper that makes a path absolute must keep a Windows drive-letter path (C:/x, C:/x) as it is: a path starting only with / was taken for a relative one
# on Windows, which built a wrong path, thought there was no CD and skipped the test (27 tests, the Windows pilot). usage: abs_drive_letter.sh REPO
set -eu
repo=${1:?usage: abs_drive_letter.sh REPO}
n=0
for f in $(cd "$repo" && grep -l '^abs() {' tests/*.sh tools/*.sh); do
    n=$((n + 1))
    eval "$(grep '^abs() {' "$repo/$f" | sed 's/   #.*//')"
    [ "$(abs /a/b)" = /a/b ] || { echo "$f: abs /a/b = $(abs /a/b)"; exit 1; }
    [ "$(abs C:/a/b)" = C:/a/b ] || { echo "$f: abs C:/a/b = $(abs C:/a/b)"; exit 1; }
    [ "$(abs a/b)" = "$PWD/a/b" ] || { echo "$f: abs a/b = $(abs a/b)"; exit 1; }
done
[ "$n" -ge 10 ] || { echo "only $n scripts define abs(): the list moved"; exit 1; }
echo "abs_drive_letter: ok ($n scripts)"
