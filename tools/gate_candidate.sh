#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The GitHub Gate on a batch before it reaches main: pushes HASH to the branch gate-candidate (one of the branches whose jobs get the CD data), runs gate.yml there with the current
# origin/main as the pictures' base, waits, and prints GREEN or RED with the exact hash tested. GREEN means: a successful run of that very hash, with its pictures job, in which
# every job that ran took the CD data. It never pushes to main: after GREEN, `git push origin HASH:refs/heads/main` (refused if main moved, then run this again).
# usage: gate_candidate.sh [HASH [gh workflow run's own arguments, e.g. -f macos=true -f expected_menus="content"]]      (HASH: default HEAD)
# Exit 0 GREEN, 1 RED, 2 nothing was run. GH (the gh command), GATE_POLL_SECONDS and GATE_POLL_TRIES are for tests/gate_candidate.sh.
set -u
gh=${GH:-gh}
branch=gate-candidate
h=$(git rev-parse --verify -q "${1:-HEAD}^{commit}") || { echo "gate_candidate: no commit '${1:-HEAD}'"; exit 2; }
[ $# -gt 0 ] && shift
pause=${GATE_POLL_SECONDS:-60}
tries=${GATE_POLL_TRIES:-20}   # how often the new run is looked for before it is given up
work=$(mktemp -d) || exit 2
trap 'rm -rf "${work:?}"' EXIT

git fetch -q origin main || { echo "gate_candidate: cannot fetch origin/main"; exit 2; }
base=$(git rev-parse FETCH_HEAD)
[ "$base" != "$h" ] && git merge-base --is-ancestor "$base" "$h" || { echo "gate_candidate: $h is not ahead of origin/main ($base): rebase first"; exit 2; }

runs() { "$gh" run list -w gate.yml -b $branch -L 20 --json databaseId,headSha -q '.[] | "\(.databaseId) \(.headSha)"'; }
last=$(runs | sort -n | tail -1 | cut -d' ' -f1)

there=$(git ls-remote origin "refs/heads/$branch" | cut -f1)   # the lease: what the branch holds now, or that it is not there
git push -q --force-with-lease="refs/heads/$branch:$there" origin "$h:refs/heads/$branch" || { echo "gate_candidate: the push to $branch failed"; exit 2; }
"$gh" workflow run gate.yml --ref $branch -f base="$base" "$@" || { echo "gate_candidate: the Gate was not dispatched"; exit 2; }

verdict() { echo "$1 $h${2}"; }
id=
n=0
while [ "$n" -lt "$tries" ]; do
    id=$(runs | awk -v h="$h" -v last="${last:-0}" '$2 == h && $1 + 0 > last + 0 { print $1; exit }')
    [ -n "$id" ] && break
    n=$((n + 1))
    sleep "$pause"
done
[ -n "$id" ] || { verdict RED ": no run of this hash appeared (look at the Actions page)"; exit 1; }
echo "gate_candidate: run $id on $h, base $base"
until [ "$("$gh" run view "$id" --json status -q .status)" = completed ]; do sleep "$pause"; done

red=
conclusion=$("$gh" run view "$id" --json conclusion -q .conclusion)
"$gh" run view "$id" --json jobs -q '.jobs[] | "\(.conclusion)\t\(.name)"' > "$work/jobs"
"$gh" run view "$id" --log > "$work/log"
if [ "$conclusion" != success ]; then
    red="the run ended in $conclusion: $(awk -F'\t' '$1 != "success" && $1 != "skipped" && $2 != "gate" { printf "%s; ", $2 }' "$work/jobs")"
fi
# every job that ran, the summary "gate" aside, says the data was unpacked (fetch.sh's one line)
without=$(awk -F'\t' '
    NR == FNR { if ($0 ~ /Z cd-data: unpacked$/) got[$1] = 1; next }
    $1 != "skipped" && $2 != "gate" { n++; if (!($2 in got)) printf "%s; ", $2 }
    END { if (!n) printf "no job ran; " }' "$work/log" "$work/jobs")
[ -z "$without" ] || red="${red:+$red }no CD data in: $without"
grep -q "^success	gate · pictures$" "$work/jobs" || red="${red:+$red }no successful pictures job"

if [ -n "$red" ]; then verdict RED ": $red(run $id, base $base)"; exit 1; fi
verdict GREEN " (run $id, base $base)"
