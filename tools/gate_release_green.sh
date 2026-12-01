#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# What a release asks of the tagged commit (release.yml), which builds and checks the packages but runs no tests itself: a green Gate on it (a batch's candidate run,
# the one main requires, or a full Gate on main) and a green Checks run by hand on it (every test on Windows and macOS: tools/gate_candidate.sh dispatches it; the
# push to main runs none). The nightly runs (full Gate, Nightly Checks) are not required: when the last one on main is red, a warning says so.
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

candidate=$("$gh" run list -w gate.yml --branch gate-candidate -e push --commit "$sha" --status success -L 5 --json databaseId -q length) || unknown
number "$candidate"
if [ "$candidate" -eq 0 ]; then
    sh "$(dirname "$0")/gate_full_green.sh" "$sha"
    rc=$?
    [ "$rc" -ne 2 ] || exit 2
    [ "$rc" -eq 0 ] || { echo "gate_release_green: no green Gate on $sha (neither a candidate's nor a full one)" >&2; exit 1; }
fi
checks=$("$gh" run list -w checks.yml -e workflow_dispatch --commit "$sha" --status success -L 5 --json databaseId -q length) || unknown
number "$checks"
[ "$checks" -ne 0 ] || { echo "gate_release_green: no green Checks run by hand on $sha (Actions > Checks > Run workflow)" >&2; exit 1; }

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
