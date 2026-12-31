#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Build Test's `catalogue` option: a test package whose Manager has the Catalogue page, for the catalogue's internal tests; never in a release.
# usage: tests/build_test_catalogue.sh <repo root>
set -u
repo=$1
name() { sh "$repo/tools/ci_name.sh" "$1"; }
wf_build_test=$(name build_test_workflow) || { echo "build_test_catalogue: tests/ci/workflows.txt lacks a name" >&2; exit 2; }
wf=$repo/.github/workflows/${wf_build_test}
fails=0
fail() { echo "FAIL: $*" >&2; fails=$((fails + 1)); }

# the option: offered by hand and to a caller, off unless asked for
[ "$(grep -A3 '^      catalogue:$' "$wf" | grep -c 'default: false')" = 2 ] || fail "no catalogue input, off by default, for both workflow_call and workflow_dispatch"

# every job that packages the Manager turns the page on after its tests and before its package, with both switches, and marks the artifact
for os in macos windows linux; do
    job=$(awk -v j="  $os:" '$0 == j {f=1; print; next} f && /^  [a-z]/ {exit} f' "$wf")
    line() { printf '%s\n' "$job" | grep -n -- "$1" | head -1 | cut -d: -f1; }
    on=$(line '- name: The Catalogue page on (test package)')
    pkg=$(line '- name: Package')
    build=$(line '- name: Build the game')
    if [ -z "$on" ] || [ -z "$pkg" ] || [ -z "$build" ]; then
        fail "$os has no step that turns the Catalogue page on"
        continue
    fi
    [ "$build" -lt "$on" ] && [ "$on" -lt "$pkg" ] || fail "$os turns the page on outside the span between the build and the package"
    tests=$(line 'run: ctest ')
    [ -z "$tests" ] || [ "$tests" -lt "$on" ] || fail "$os runs its tests with the page on: they test the shipped Manager"
    step=$(printf '%s\n' "$job" | awk '/- name: The Catalogue page on/ {f=1; print; next} f && /^      - / {exit} f')
    printf '%s\n' "$step" | grep -q '^        if: inputs.catalogue$' || fail "$os turns the page on without being asked"
    printf '%s\n' "$step" | grep -q -- '-DTNFS_CATALOGUE=ON -DTNFS_CONTENT_PAGES=ON' || fail "$os does not turn on both pages"
    printf '%s\n' "$step" | grep -q -- '--target tnfs-launcher' || fail "$os does not rebuild the Manager"
    printf '%s\n' "$step" | grep -qE -- '--target tnfs( |$)' || fail "$os does not rebuild the game, which installs edition mods only with the pages on"
    printf '%s\n' "$job" | grep -q "name: spirited-drive-$os-.*inputs.catalogue && 'CATALOGUE-TEST-'" || fail "$os's artifact does not say it is a catalogue test"
done

# only this workflow: nothing that releases or gates can turn the page on
for f in "$repo"/.github/workflows/*.yml; do
    [ "$f" = "$wf" ] && continue
    grep -q 'TNFS_CATALOGUE\|TNFS_CONTENT_PAGES' "$f" && fail "$(basename "$f") sets a page of the Manager"
    grep -q '^ *catalogue: ' "$f" && fail "$(basename "$f") asks Build Test for the catalogue"
done

[ "$fails" = 0 ] || exit 1
echo "build_test_catalogue: ok"
