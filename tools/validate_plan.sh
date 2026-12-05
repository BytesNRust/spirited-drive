#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# What a run of validate.yml does, as a line for GITHUB_OUTPUT: run=true, or run=false when this commit is already validated: it has a green Validate run that covers this one, or a green
# full Gate (the night's: every test with the CD data on Linux and Apple Silicon, the long net_* ones too, tools/gate_full_green.sh). A run with `slow` off is covered by any green Validate;
# a run with `slow` on only by a green Validate that had it on (its run name is "Validate · slow"), or by the full Gate: the long scripts must have run on the commit. A doubt (gh fails) runs it.
# usage: validate_plan.sh      from the environment: GITHUB_SHA (all forty digits), SLOW (true when the run has the slow input), GH (the gh command, tests/gate_nightly_*.sh)
set -u
gh=${GH:-gh}
name() { sh "$(dirname "$0")/ci_name.sh" "$1"; }   # tests/ci/workflows.txt
validate_wf=$(name validate_workflow) && slow_title=$(name validate_slow_title) || { echo "validate_plan: the names of the CI (tests/ci/workflows.txt) are not known" >&2; exit 1; }
sha=${GITHUB_SHA:-}
case $sha in *[!0-9a-f]*) sha= ;; esac
[ ${#sha} -eq 40 ] || { echo "validate_plan: no commit given" >&2; exit 1; }
titles=$("$gh" run list -w "$validate_wf" --commit "$sha" --status success -L 50 --json displayTitle -q '.[].displayTitle' 2> /dev/null)
if [ "${SLOW:-}" = true ]; then
    n=$(printf '%s\n' "$titles" | grep -cxF "$slow_title")
else
    n=$(printf '%s\n' "$titles" | grep -c .)
fi
if [ "$n" -gt 0 ]; then
    echo "validate_plan: this commit has a green Validate already: nothing to do" >&2
    echo "run=false"
    exit 0
fi
if sh "$(dirname "$0")/gate_full_green.sh" "$sha"; then
    echo "validate_plan: this commit has a green full Gate already: nothing to do" >&2
    echo "run=false"
    exit 0
fi
echo "run=true"
