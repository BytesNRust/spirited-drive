#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The Manager's Catalogue, Editions, Tournaments and Mods pages are part of a plain build (both CMake switches ON), so the Gate and the Nightly test what
# a release ships; no workflow sets the switches, and Build Test has no option for them.
# usage: tests/build_test_catalogue.sh <repo root>
set -u
repo=$1
fails=0
fail() { echo "FAIL: $*" >&2; fails=$((fails + 1)); }

for o in TNFS_CONTENT_PAGES TNFS_CATALOGUE; do
    grep -q "^ *option($o \".*\" ON)" "$repo/CMakeLists.txt" || fail "$o is not ON by default"
done
for f in "$repo"/.github/workflows/*.yml; do
    grep -q 'TNFS_CATALOGUE\|TNFS_CONTENT_PAGES' "$f" && fail "$(basename "$f") sets a page of the Manager"
    grep -q 'inputs\.catalogue\|^      catalogue:$' "$f" && fail "$(basename "$f") still has the catalogue option"
done

[ "$fails" -eq 0 ] && echo "build_test_catalogue: ok"
[ "$fails" -eq 0 ]
