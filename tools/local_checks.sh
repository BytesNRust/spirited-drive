#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# A fallback to run by hand, NOT a step of the push procedure (tools/gate_candidate.sh GREEN is what lets a batch reach main): for when GitHub cannot be used, or has no Intel
# runner any more. On the very commit given, on the owner's Intel Mac:
#   a clean build with no compiler warning (nix's clang, newer than the Gate's Intel runner's);
#   editor_real_workspace_* (on the copy of the workspace that stays on the disk) and editor_ui_io(_light), on x86_64: the Gate runs them on Apple Silicon and, the first three, on
#   Linux. Each must run and pass: ctest calls a skipped test a success, this does not;
#   the golden frames, the render bands and a window run with bands (tools/gate_pictures.sh without the menus), as the Gate's Intel job.
# usage: nix develop -c sh tools/local_checks.sh HASH [BUILD_DIR]   (HASH must be checked out with a clean tree; BUILD_DIR default build/release, configured from this tree, CD data in original/)
set -u
usage="usage: local_checks.sh HASH [BUILD_DIR]"
given=${1:?$usage}
cd "$(dirname "$0")/.." || exit 2
build=${2:-build/release}
h=$(git rev-parse --verify -q "$given^{commit}") || { echo "local_checks: no commit '$given'"; exit 2; }
same_tree() { [ "$(git rev-parse HEAD)" = "$h" ] && [ -z "$(git status --porcelain)" ]; }
same_tree || { echo "local_checks: $h is not what is checked out with a clean tree (HEAD $(git rev-parse HEAD))"; exit 2; }
[ -f "$build/CMakeCache.txt" ] || { echo "local_checks: $build is not configured"; exit 2; }
# a build folder of another worktree would build and test that tree's sources, whatever is checked out here
home=$(sed -n 's/^CMAKE_HOME_DIRECTORY:INTERNAL=//p' "$build/CMakeCache.txt")
[ -n "$home" ] && [ "$(cd "$home" 2>/dev/null && pwd -P)" = "$(pwd -P)" ] || { echo "local_checks: $build is configured from '$home', not from $(pwd -P)"; exit 2; }
work=$(mktemp -d) || exit 2
status=1
trap 'if [ "$status" -eq 0 ]; then rm -rf "${work:?}"; else echo "local_checks: the build and picture logs are in $work"; fi' EXIT
# a clean build: an incremental one shows only the warnings of the files it compiles again, and a second run none
"${CMAKE:-cmake}" --build "$build" --clean-first > "$work/build.log" 2>&1 || { grep -m20 -E 'error|FAILED' "$work/build.log"; echo "local_checks: the build failed"; exit 1; }
status=0
# the linker's own warnings aside, as Checks does; central_draw.c's as the local gate did
warnings=$(grep 'warning:' "$work/build.log" | grep -v '^ld: warning' | grep -v 'central_draw\.c' | sort -u)
if [ -n "$warnings" ]; then printf '%s\n' "$warnings" | head -20; echo "local_checks: compiler warnings"; status=1; fi
tests="editor_real_workspace_ansx editor_real_workspace_ldiabl editor_real_workspace_tracks editor_ui_io editor_ui_io_light"
out=$("${CTEST:-ctest}" --test-dir "$build" -R "^($(echo "$tests" | tr ' ' '|'))\$" -j 3 --output-on-failure 2>&1)
printf '%s\n' "$out"
for t in $tests; do
    printf '%s\n' "$out" | grep -qE "Test +#[0-9]+: $t \.+ +Passed " || { echo "local_checks: NOT PASSED: $t"; status=1; }
done
sh tools/gate_pictures.sh - "$build" "$work/pictures" || { echo "local_checks: pictures FAILED"; status=1; }
same_tree || { echo "local_checks: the tree changed while it ran"; status=1; }
[ "$status" -eq 0 ] && echo "local_checks: ok $h: 5 of 5 tests, no warnings, pictures ok"
exit $status
