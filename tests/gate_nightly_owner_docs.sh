#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Owner_ok.sh (needs-owner holds a pull request) and checks_docs_only.sh (a docs-only pull request)
# The shared part (the made-up gh's, the CI's names, fail()) is tests/gate_nightly_lib.sh; the other topics of the nightly full Gate's scripts are tests/gate_nightly_*.sh.
# usage: gate_nightly_owner_docs.sh REPO
set -u
repo=${1:?usage: gate_nightly_owner_docs.sh REPO}
. "$repo/tests/gate_nightly_lib.sh"
# the check that holds a pull request that carries needs-owner (owner_ok.sh), with a made-up gh that answers the labels
owner() {   # owner ENV...: owner_ok.sh's status in $rc, its words in $out
    rm -f "$work/asked_labels"
    out=$(env -u EVENT -u PR -u LABEL W="$work" GH="$work/gh_labels" GITHUB_REPOSITORY=o/r "$@" sh "$repo/tools/owner_ok.sh" 2>&1)
    rc=$?
}
owner EVENT=pull_request_target PR=7 FAKE_LABELS="bug docs"
[ $rc -eq 0 ] || fail "a pull request with no needs-owner is held (status $rc): $out"
grep -qF 'repos/o/r/issues/7/labels' "$work/asked_labels" || fail "owner_ok did not read the pull request's labels from GitHub: $(cat "$work/asked_labels")"
owner EVENT=pull_request_target PR=7 "FAKE_LABELS=bug needs-owner"
[ $rc -eq 1 ] || fail "a pull request with needs-owner passed (status $rc): $out"
owner EVENT=pull_request_target PR=7 "FAKE_LABELS=not-needs-owner needs-owner-later"
[ $rc -eq 0 ] || fail "a label that only contains the word holds the pull request (status $rc): $out"
owner EVENT=pull_request_target PR=7 FAKE_GH_FAILS=1
[ $rc -eq 1 ] || fail "labels that cannot be read passed (status $rc): $out"
owner EVENT=pull_request_target PR= FAKE_LABELS=
[ $rc -eq 1 ] || fail "no pull request number passed (status $rc): $out"
owner EVENT=pull_request_target 'PR=7/../x' FAKE_LABELS=
[ $rc -eq 1 ] && [ ! -f "$work/asked_labels" ] || fail "a number that is no number was asked about (status $rc): $out"
owner EVENT=merge_group PR= "FAKE_LABELS=needs-owner"
[ $rc -eq 0 ] && [ ! -f "$work/asked_labels" ] || fail "the queue's run is not just a report (status $rc): $out"
owner EVENT=pull_request_target PR=7 LABEL=held "FAKE_LABELS=held"
[ $rc -eq 1 ] || fail "the label name is not LABEL (status $rc): $out"

# Checks on a pull request: docs-only (checks_docs_only.sh) skips the three required jobs; anything else, and any doubt, runs them
docs() {   # docs ENV...: checks_docs_only.sh's line in $out
    rm -f "$work/asked_files"
    out=$(env -u EVENT -u PR W="$work" GH="$work/gh_files" GITHUB_REPOSITORY=o/r "$@" sh "$repo/tools/checks_docs_only.sh" 2>&1)
    rc=$?
}
docs EVENT=pull_request PR=9 "FAKE_FILES=README.md
docs/a/b.md
notes/x.txt
docs/img.png"
[ "$out" = docs_only=true ] || fail "a docs-only pull request is not docs_only: $out"
grep -qF 'repos/o/r/pulls/9/files' "$work/asked_files" || fail "the pull request's files were not asked from GitHub"
docs EVENT=pull_request PR=9 "FAKE_FILES=docs/a.md
game/main.c"
[ "$out" = docs_only=false ] || fail "a pull request with code is docs_only: $out"
docs EVENT=pull_request PR=9 "FAKE_FILES=mymd
docs.md.c
notesx/a.md.c"
[ "$out" = docs_only=false ] || fail "a name that only looks like docs is docs_only: $out"
docs EVENT=pull_request PR=9 "FAKE_FILES=a/b/README.md"
[ "$out" = docs_only=true ] || fail "a .md file in a folder is not docs_only: $out"
docs EVENT=pull_request PR=9 FAKE_FILES=
[ "$out" = docs_only=false ] || fail "an empty file list is docs_only: $out"
docs EVENT=pull_request PR=9 FAKE_GH_FAILS=1
[ "$out" = docs_only=false ] || fail "a file list that cannot be read is docs_only: $out"
docs EVENT=merge_group PR= "FAKE_FILES=docs/a.md"
[ "$out" = docs_only=false ] && [ ! -f "$work/asked_files" ] || fail "the queue's group skips the Checks: $out"
docs EVENT=pull_request 'PR=9/../x' "FAKE_FILES=docs/a.md"
[ "$out" = docs_only=false ] || fail "a number that is no number was asked about: $out"

gn_done owner_docs
