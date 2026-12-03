#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# What a release asks of the tagged commit (release.yml), which builds and checks the packages but runs no tests itself: both of
#   - a green Gate on it: the merge queue's group run (what put it on main), a batch's candidate run (tools/gate_candidate.sh), or a full Gate on main; and a green Checks run on it
#     (the queue's, or one by hand);
#   - macOS green on it: macos-main.yml's run on main (the queue's Gate is Linux only), or, as before the queue's change, a candidate's Gate or a full Gate, which ran the Macs themselves.
# The nightly runs (full Gate, Nightly Checks) are not required: when the last one on main is red, a warning says so. macos-main.yml runs one at a time and a push that waits is replaced by a newer one, so a commit
# that landed in a burst can have no macOS run; one without cannot be released from macOS on main (a run by hand starts on a branch's newest commit, not on an older one): release main's newest commit, or push the older one to gate-candidate (tools/gate_candidate.sh), whose Gate runs the Macs.
# usage: gate_release_green.sh SHA      (all forty digits)      GH: the gh command (tests/gate_nightly.sh)
# Exit 0 yes, 1 no, 2 not known (gh failed, or no commit given).
set -u
gh=${GH:-gh}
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
candidate=$(runs gate.yml --branch gate-candidate -e push) || exit 2
queue=$(runs gate.yml -e merge_group) || exit 2
if [ "$candidate" -eq 0 ] && [ "$queue" -eq 0 ] && ! fullgreen; then
    echo "gate_release_green: no green Gate on $sha (not the queue's, a candidate's or a full one)" >&2
    exit 1
fi
checks=$(runs checks.yml -e workflow_dispatch) || exit 2
checks_queue=$(runs checks.yml -e merge_group) || exit 2
[ $((checks + checks_queue)) -ne 0 ] || { echo "gate_release_green: no green Checks run on $sha (the queue's, or by hand: Actions > Checks > Run workflow)" >&2; exit 1; }
# macOS: the Macs ran in a candidate's Gate and in a full one; the queue's group has none, so macos-main.yml's run on main has to
if [ "$candidate" -eq 0 ]; then
    mac=$(runs macos-main.yml) || exit 2
    if [ "$mac" -eq 0 ] && ! fullgreen; then
        echo "gate_release_green: no green macOS on $sha (macos-main.yml runs on a push to main, one at a time, and a newer push replaces one that waits: release a main commit that has a run, such as the newest, or push this one to gate-candidate with tools/gate_candidate.sh, whose Gate runs the Macs)" >&2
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
last 'full Gate' '.displayTitle == "Gate · full" and' -w gate.yml
# Nightly Checks is what builds and tests the downloads' own configuration (TNFS_RELEASE=ON without Studio) and Intel Macs
last 'Nightly Checks' '' -w nightly-checks.yml
exit 0
