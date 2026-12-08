#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Candidate's plan (candidate.yml): does this run test main's head, or has it nothing to do? Prints run=true or run=false (for $GITHUB_OUTPUT), and why on stderr.
# A run by hand always runs. A scheduled one (every 4 hours) has nothing to do when
#   - main has not moved: its head already has a Candidate that ran to the end, green or red (a red head is not tried again until main moves, or by hand); a cancelled one does not count;
#   - the Macs are busy: a release (release.yml: queued or in progress and started in the last 2 hours, as main-macos.yml counts it), a Nightly (nightly.yml) or a Gate run of its own
#     (gate.yml: gate-candidate's or a full one by hand; the queue's runs are queue.yml's and have no Macs) is queued or in progress, started in the last 6 hours (a hung one stops counting).
# candidate.yml then cancels its own run: a run with nothing to do must never end green (tools/gate_release_green.sh counts a green Candidate) nor red.
# A look that fails is no answer: the run goes ahead (tools/release_wait.sh still waits for a release before Validate).
# usage: candidate_plan.sh      from the environment: EVENT (github.event_name), SHA (the commit, all forty digits), RUN_ID (this run's id); GH the gh command
set -u
gh=${GH:-gh}
event=${EVENT:-}
sha=${SHA:-}
run_id=${RUN_ID:-0}
name() { sh "$(dirname "$0")/ci_name.sh" "$1"; }
go() { echo "candidate_plan: $1" >&2; echo "run=$2"; exit 0; }
[ "$event" = schedule ] || go "a run by hand ($event) always runs" true
case $sha in *[!0-9a-f]*) sha= ;; esac
[ ${#sha} -eq 40 ] || go "no commit given: it runs" true
cand_wf=$(name candidate_workflow) && release_wf=$(name release_workflow) && nightly_wf=$(name nightly_workflow) && gate_wf=$(name gate_workflow) ||
    go "the CI's names (tests/ci/workflows.txt) are not known: it runs" true
# count ARGS... JQ: what gh says, as a count; empty when gh fails or says no count
count() {
    n=$("$@") || n=
    case $n in '' | *[!0-9]*) n= ;; esac
    echo "$n"
}
ran=$(count "$gh" run list -w "$cand_wf" --branch main --commit "$sha" -L 20 --json databaseId,status,conclusion \
    -q "[.[] | select(.databaseId != $run_id and .status == \"completed\" and (.conclusion == \"success\" or .conclusion == \"failure\"))] | length")
[ -n "$ran" ] || go "the Candidate runs could not be listed: it runs" true
[ "$ran" -eq 0 ] || go "main has not moved: its head $sha has a Candidate already" false
busy='[.[] | select((.status == "queued" or .status == "in_progress") and ((now - (.createdAt | fromdateiso8601)) < AGE))] | length'
for wa in "$release_wf 7200" "$nightly_wf 21600" "$gate_wf 21600"; do
    w=${wa% *} age=${wa#* }
    n=$(count "$gh" run list -w "$w" -L 20 --json status,createdAt -q "$(echo "$busy" | sed "s/AGE/$age/")")
    [ -n "$n" ] || continue
    [ "$n" -eq 0 ] || go "the Macs are busy: $n run(s) of $w queued or in progress" false
done
go "main's head $sha has no Candidate yet and the Macs are free" true
