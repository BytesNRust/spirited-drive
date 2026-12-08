#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# What a release asks of the tagged commit (release.yml), which builds and checks the packages but runs no tests itself: both of
#   - a green Gate on it: the merge queue's run (queue.yml, which calls the Gate: what put it on main), a batch's candidate run (tools/gate_candidate.sh), or a full Gate on main; and the release
#     configuration's tests on Linux: a green PR run on it by hand (pr.yml), a green Candidate run (candidate.yml, every 4 hours on main's head), or the night's full Gate;
#   - macOS (and Windows) green on it: a green Validate run (validate.yml, by hand on this commit: the Macs' tests with the CD's data and the Windows tests), a green Candidate run (which called Validate), or the Macs of a candidate's Gate or of a full Gate (the night's), which ran them too.
# The nightly runs (full Gate, Nightly Checks) are not otherwise required: when the last one on main is red, a warning says so. A tag's Validate runs beside the release: a commit already validated, or with a green night, makes it a no-op that is green at once.
# usage: gate_release_green.sh SHA      (all forty digits)      GH: the gh command (tests/gate_nightly_*.sh)
# Exit 0 yes, 1 no, 2 not known (gh failed, or no commit given).
set -u
gh=${GH:-gh}
name() { sh "$(dirname "$0")/ci_name.sh" "$1"; }   # tests/ci/workflows.txt
gate_wf=$(name gate_workflow) && queue_wf=$(name queue_workflow) && checks_wf=$(name checks_workflow) && validate_wf=$(name validate_workflow) && cand_wf=$(name candidate_workflow) && nightly_wf=$(name nightly_workflow) &&
    nightly_label=$(name nightly_label) || { echo "gate_release_green: the names of the CI (tests/ci/workflows.txt) are not known" >&2; exit 2; }
sha=${1:-}
case $sha in *[!0-9a-f]*) sha= ;; esac
[ ${#sha} -eq 40 ] || { echo "gate_release_green: give the commit's whole hash" >&2; exit 2; }
unknown() { echo "gate_release_green: the runs could not be listed" >&2; exit 2; }

# number VALUE: an answer that is not a count is not an answer
number() { case $1 in '' | *[!0-9]*) unknown ;; esac; }
# runs WORKFLOW ARGS...: how many successful runs of the workflow on this commit (an answer that is not a count is not known)
runs() {
    w=$1
    shift
    n=$("$gh" run list -w "$w" "$@" --commit "$sha" --status success -L 5 --json databaseId -q length) || unknown
    number "$n"
    echo "$n"
}

# a full Gate on main (its night's, or by hand): the Macs ran in it too. Asked once, when something needs it
full=unasked
fullgreen() {
    if [ "$full" = unasked ]; then
        sh "$(dirname "$0")/gate_full_green.sh" "$sha"
        full=$?
        [ "$full" -ne 2 ] || exit 2
    fi
    [ "$full" -eq 0 ]
}
candidate=$(runs "$gate_wf" --branch gate-candidate -e push) || exit 2
queue=$(runs "$queue_wf" -e merge_group) || exit 2
if [ "$candidate" -eq 0 ] && [ "$queue" -eq 0 ] && ! fullgreen; then
    echo "gate_release_green: no green Gate on $sha (not the queue's, a candidate's or a full one)" >&2
    exit 1
fi
# a green Candidate on main (candidate.yml, every 4 hours on main's head) called PR and Validate on this commit: it holds both of the next two
cand=$(runs "$cand_wf" --branch main) || exit 2
# the release configuration's tests with Studio on Linux: a green PR run by hand on this commit (the queue runs the sanitizers only), a green Candidate, or the night's full Gate, which ran them
checks=$(runs "$checks_wf" -e workflow_dispatch) || exit 2
if [ "$checks" -eq 0 ] && [ "$cand" -eq 0 ] && ! fullgreen; then
    echo "gate_release_green: no green PR run on $sha (by hand: Actions > PR > Run workflow), no green Candidate and no green full Gate or Nightly" >&2
    exit 1
fi
# macOS: the Macs ran in a candidate's Gate, in a full one and in a green Candidate's Validate; the queue's group has none, so a green Validate on the commit has to
if [ "$candidate" -eq 0 ] && [ "$cand" -eq 0 ]; then
    mac=$(runs "$validate_wf") || exit 2
    if [ "$mac" -eq 0 ] && ! fullgreen; then
        echo "gate_release_green: no green macOS on $sha (no green Validate, candidate Gate or full Gate): run Validate on the tag (gh workflow run $validate_wf --ref vX.Y.Z: it tests the head of the ref it is dispatched on), wait for it to be green, then re-run the failed release jobs" >&2
        exit 1
    fi
fi

# last WHAT FILTER ARGS...: the newest finished run on main of those; a warning when it is not green (never a refusal)
last() {
    what=$1 filter=$2
    shift 2
    run=$("$gh" run list "$@" --branch main -L 40 --json displayTitle,status,conclusion,databaseId,headSha \
        -q "[.[] | select($filter .status == \"completed\")][0] | if . then \"\(.conclusion) \(.databaseId) \(.headSha)\" else empty end") || return 0
    case $run in
    '' | success\ *) ;;
    *) echo "::warning::the last $what on main ended in $run (conclusion, run, commit): it does not hold this release" ;;
    esac
}
# the Nightly is the full Gate, the downloads' own configuration (TNFS_RELEASE=ON without Studio), Intel Macs, and Validate
last "$nightly_label" '' -w "$nightly_wf"
exit 0
