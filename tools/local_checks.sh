#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# What stays on this Mac once the GitHub Gate replaces the local one: the tests CI cannot run. editor_real_workspace_* need a copy of the owner's migrated workspace;
# editor_ui_io(_light) are macOS tests the Gate runs only with its macOS shards (macos=true). Each must run and pass: ctest calls a skipped test a success, this does not.
# usage: nix develop -c sh tools/local_checks.sh [BUILD_DIR]   (default build/release, configured with the CD data in original/)
set -u
cd "$(dirname "$0")/.." || exit 2
build=${1:-build/release}
[ -f "$build/CMakeCache.txt" ] || { echo "local_checks: $build is not configured"; exit 2; }
tests="editor_real_workspace_ansx editor_real_workspace_ldiabl editor_real_workspace_tracks editor_ui_io editor_ui_io_light"
"${CMAKE:-cmake}" --build "$build" || { echo "local_checks: the build failed"; exit 1; }
out=$("${CTEST:-ctest}" --test-dir "$build" -R "^($(echo "$tests" | tr ' ' '|'))\$" -j 3 --output-on-failure 2>&1)
printf '%s\n' "$out"
status=0
for t in $tests; do
    printf '%s\n' "$out" | grep -qE "Test +#[0-9]+: $t \.+ +Passed " || { echo "local_checks: NOT PASSED: $t"; status=1; }
done
[ "$status" -eq 0 ] && echo "local_checks: ok, 5 of 5 passed"
exit $status
