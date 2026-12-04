#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# What gate.yml's picture jobs compare the menus with, as lines for GITHUB_ENV: REF_BASE, the previous main's commit (BASE when given, as a merge queue group's base_sha is; on a push origin/main; else the last green
# Gate on main), and REF_EXPECTED, the menus meant to differ (on a push or a merge group the "Expected-Menus:" lines of the batch's commits; else EXPECTED when given; else, in a full Gate, those
# lines of every commit since REF_BASE: each was said when its batch came in).
# usage: gate_base.sh      from the environment: EVENT (github.event_name), FULL, BASE, EXPECTED, GITHUB_REPOSITORY, GH_TOKEN; GH as gate_full_green.sh. In the checkout, with history.
set -u
gh=${GH:-gh}
# the CI's names (tests/ci/workflows.txt, tools/ci_name.sh): a rename is made there, not in this script
name() { sh "$(dirname "$0")/ci_name.sh" "$1"; }
wf_gate=$(name gate_workflow) || { echo "gate_base: tests/ci/workflows.txt lacks a name" >&2; exit 2; }
base=${BASE:-}
if [ -z "$base" ] && [ "${EVENT:-}" = push ]; then base=$(git rev-parse origin/main); fi
if [ -z "$base" ]; then
    base=$("$gh" run list ${GITHUB_REPOSITORY:+-R "$GITHUB_REPOSITORY"} --workflow ${wf_gate} --branch main --status success --limit 1 --json headSha --jq '.[0].headSha // empty')
fi
case $base in ''|*[!0-9a-f]*) echo "::error::no reference commit: no green Gate on main yet, give the input base" >&2; exit 1 ;; esac
git merge-base --is-ancestor "$base" HEAD || { echo "::error::the reference is not in this branch's history" >&2; exit 1; }
base=$(git rev-parse "$base") || exit 1
said() {   # said FROM: the menus the commits since FROM name, on any line of a message as tools/gate_candidate.sh reads them (git's trailers are the last paragraph only)
    git log --format=%B "$1..HEAD" | sed -n 's/^Expected-Menus:[[:space:]]*//p' | tr '\n' ' ' | sed 's/^ *//; s/  */ /g; s/ *$//'
}
expected=$(printf '%s' "${EXPECTED:-}" | tr '\n' ' ')
if [ "${EVENT:-}" = push ]; then
    expected=$(said origin/main)
elif [ "${EVENT:-}" = merge_group ]; then
    expected=$(said "$base")   # the group's own commits since its base (the group before it, or main)
elif [ -z "$expected" ] && [ "${FULL:-}" = true ]; then
    expected=$(said "$base")
fi
echo "gate_base: reference $base, menus meant to differ: ${expected:-none}" >&2
printf '%s\n' "REF_BASE=$base" "REF_EXPECTED=$expected"
