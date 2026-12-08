#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The commit a release tags: the newest of main's last N commits (its first-parent line: what each merge put there) for which
# tools/gate_release_green.sh says yes. Prints "HASH SUBJECT" of that commit; each newer commit's reason it is not green goes to stderr, one line each.
# Fetches origin's main first, unless REF is given (a ref or commit to start from: tests/last_green.sh).
# LAST_GREEN_CHECK: the command asked about each commit (default sh tools/gate_release_green.sh; it gets the whole hash and answers 0 yes, 1 no, 2 not known).
# usage: last_green.sh [N [REF]]   (default 20 commits from origin/main), from a checkout of the repository
# Exit 0 found, 1 none of the N is green, 2 not known (git or gh failed: an older commit is not given when a newer one could not be asked about).
set -u
n=${1:-20}
case $n in '' | *[!0-9]* | 0) echo "usage: last_green.sh [N [REF]]" >&2; exit 2 ;; esac
tools=$(cd "$(dirname "$0")" && pwd)   # git and gh work on the checkout this is run from
check() { if [ -n "${LAST_GREEN_CHECK:-}" ]; then $LAST_GREEN_CHECK "$1"; else sh "$tools/gate_release_green.sh" "$1"; fi; }
if [ -n "${2:-}" ]; then
    ref=$2
else
    git fetch -q origin main || { echo "last_green: origin's main could not be fetched" >&2; exit 2; }
    ref=origin/main
fi
commits=$(git rev-list --first-parent -n "$n" "$ref") && [ -n "$commits" ] || { echo "last_green: no commits from $ref" >&2; exit 2; }
out=$(mktemp) || exit 2
trap 'rm -f "$out"' EXIT
for sha in $commits; do
    check "$sha" > "$out" 2>&1
    rc=$?
    case $rc in
    0)
        grep -a '::warning::' "$out" >&2   # the checker's note on a red night, once, for the commit given
        echo "$sha $(git log -1 --format=%s "$sha")"
        exit 0 ;;
    1) echo "last_green: $(echo "$sha" | cut -c1-8): $(grep -av '::warning::' "$out" | tail -1)" >&2 ;;
    *)
        echo "last_green: $(echo "$sha" | cut -c1-8) could not be asked about (status $rc): $(tail -1 "$out")" >&2
        exit 2 ;;
    esac
done
echo "last_green: none of main's last $n commits is green" >&2
exit 1
