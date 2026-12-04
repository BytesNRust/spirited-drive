#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The update test builds (the update notice's local part in Nightly Checks, its live part in check-app-update-infra.yml) stamp an OLD version over a release configuration, and
# CMakeLists.txt refuses that on a tagged commit ("a tag is a release, never an update test"). main's tip is a tag after every release, so those jobs would fail then
# (Nightly Checks 47019366640, 2026-12-02). The guard stays as it is, for the release builds; the update test jobs drop the tags that point at the commit they build, in the
# checkout of the job, before they configure. This test pins: (1) every configure line with -DTNFS_UPDATE_TEST_VERSION in those two workflows is in a step that
# runs the drop first; (2) no other workflow drops tags (a release workflow must still see its tag); (3) the drop does what it says in a real repository, and only to
# the tags at HEAD.
# usage: update_test_untagged.sh REPO
set -u
repo=${1:?usage: update_test_untagged.sh REPO}
# the CI's names (tests/ci/workflows.txt, tools/ci_name.sh): a rename is made there, not in this script
name() { sh "$repo/tools/ci_name.sh" "$1"; }
wf_nightly=$(name nightly_checks_workflow) &&
    wf_check_app_update=$(name check_app_update_workflow) || { echo "update_test_untagged: tests/ci/workflows.txt lacks a name" >&2; exit 2; }
command -v git > /dev/null || { echo "skip: no git"; exit 77; }
failures=0
fail() { echo "FAIL: $*"; failures=$((failures + 1)); }
DROP='for t in $(git tag --points-at HEAD); do git tag -d "$t"; done'

for wf in ${wf_nightly} ${wf_check_app_update}; do
    f=$repo/.github/workflows/$wf
    [ -f "$f" ] || { fail "no $f"; continue; }
    # per step ("- name:" starts one): the drop must come before the configure line
    bad=$(awk -v drop="$DROP" '
        /^ *- (name|uses):/ { dropped = 0 }
        index($0, drop) { dropped = 1 }
        /^ *[^#]*-DTNFS_UPDATE_TEST_VERSION/ { n++; if (!dropped) printf "line %d; ", NR }
        END { if (!n) printf "no configure line at all; " }' "$f")
    [ -z "$bad" ] || fail "$wf: an update test configure with no tag drop before it in its step: $bad"
done
for f in "$repo"/.github/workflows/*.yml; do
    case $f in */${wf_nightly} | */${wf_check_app_update}) continue ;; esac
    if grep -q "git tag -d" "$f"; then fail "$(basename "$f") drops tags: a release build must keep the tag of its commit"; fi
done

work=$(mktemp -d) || exit 1
trap 'rm -rf "${work:?}"' EXIT
export GIT_AUTHOR_NAME=t GIT_AUTHOR_EMAIL=t@t GIT_COMMITTER_NAME=t GIT_COMMITTER_EMAIL=t@t GIT_CONFIG_GLOBAL=/dev/null GIT_CONFIG_NOSYSTEM=1
git init -q "$work/r" && cd "$work/r" || exit 1
git commit -q --allow-empty -m one && git tag v0.1.0
git commit -q --allow-empty -m two && git tag v0.2.0 && git tag v0.2.1
git describe --tags --exact-match --match "v[0-9]*" > /dev/null 2>&1 || fail "the test repository's tip is not tagged"
sh -c "$DROP" > /dev/null 2>&1
if git describe --tags --exact-match --match "v[0-9]*" > /dev/null 2>&1; then fail "after the drop the commit is still tagged"; fi
git rev-parse -q --verify refs/tags/v0.1.0 > /dev/null || fail "the drop took a tag of an earlier commit"
sh -c "$DROP" > /dev/null 2>&1 || fail "the drop fails on an untagged commit"

[ "$failures" -eq 0 ] && echo "update_test_untagged: ok"
exit "$failures"
