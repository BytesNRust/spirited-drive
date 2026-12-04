#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# What a run of validate.yml does, as a line for GITHUB_OUTPUT: run=true, or run=false when this commit is already validated: it has a green Validate run, or a green full Gate (the night's:
# every test with the CD data on Linux and Apple Silicon, tools/gate_full_green.sh). A doubt (gh fails) runs it: never skipped on a guess.
# usage: validate_plan.sh      from the environment: GITHUB_SHA (all forty digits), GH (the gh command, tests/gate_nightly.sh)
set -u
gh=${GH:-gh}
sha=${GITHUB_SHA:-}
case $sha in *[!0-9a-f]*) sha= ;; esac
[ ${#sha} -eq 40 ] || { echo "validate_plan: no commit given" >&2; exit 1; }
n=$("$gh" run list -w validate.yml --commit "$sha" --status success -L 5 --json databaseId -q length 2> /dev/null)
case $n in '' | *[!0-9]*) n=0 ;; esac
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
