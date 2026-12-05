#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# What gate.yml's picture jobs compare the menus with, as lines for GITHUB_ENV: REF_BASE, the previous main's commit (BASE when given, as a merge queue group's base_sha is; on a push origin/main; else the last green
# Gate on main: the newest green run of the Queue, of the Nightly or of gate.yml by hand), and REF_EXPECTED, the menus meant to differ (on a push or a merge group the "Expected-Menus:" lines of the batch's commits; else EXPECTED when given; else, in a full Gate, those
# lines of every commit since REF_BASE: each was said when its batch came in).
# usage: gate_base.sh      from the environment: EVENT (github.event_name), FULL, BASE, EXPECTED, GITHUB_REPOSITORY, GH_TOKEN; GH as gate_full_green.sh. In the checkout, with history.
set -u
gh=${GH:-gh}
# the CI's names (tests/ci/workflows.txt, tools/ci_name.sh): a rename is made there, not in this script
name() { sh "$(dirname "$0")/ci_name.sh" "$1"; }
wf_gate=$(name gate_workflow) &&
    wf_queue=$(name queue_workflow) &&
    wf_nightly=$(name nightly_workflow) || { echo "gate_base: tests/ci/workflows.txt lacks a name" >&2; exit 2; }
base=${BASE:-}
if [ -z "$base" ] && [ "${EVENT:-}" = push ]; then base=$(git rev-parse origin/main); fi
if [ -z "$base" ]; then
    # the last green Gate on main is a green run of the Queue (its group's branch is gh-readonly-queue/main/..., and its commit is the one main took), of the Nightly (on main), or of gate.yml started by hand
    # on main: gate.yml's calls by the other two are not listed as its own runs. The newest of them by time that is an ancestor of HEAD; each line is "time sha"
    runs() {   # runs WORKFLOW FILTER: the green runs of one workflow that the filter keeps, as "time sha" lines
        "$gh" run list ${GITHUB_REPOSITORY:+-R "$GITHUB_REPOSITORY"} --workflow "$1" --status success --limit 10 --json createdAt,headSha,headBranch,event --jq ".[] | select($2) | \"\(.createdAt) \(.headSha)\""
    }
    candidates=$({
        runs "$wf_queue" '.headBranch | startswith("gh-readonly-queue/main/")'
        runs "$wf_nightly" '.headBranch == "main"'
        runs "$wf_gate" '.headBranch == "main" and .event == "workflow_dispatch"'
    } | sort -r | sed 's/^.* //')
    # the newest one that is in this checkout's history: a green run of a commit that is not (a discarded queue group, a run of another line of history) is not a reference
    for c in $candidates; do
        case $c in ''|*[!0-9a-f]*) continue ;; esac
        if git merge-base --is-ancestor "$c" HEAD 2> /dev/null; then base=$c; break; fi
    done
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
