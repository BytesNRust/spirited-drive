#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Has this commit a green night on main? The Nightly (nightly.yml), or a full Gate by hand (gate.yml with `full`, the run named "Gate · full"): every test with the CD data on
# Linux and both Macs, leaks, the packages. tools/gate_release_green.sh asks when a tagged commit has no green candidate Gate;
# tools/gate_plan.sh asks so a night with an unchanged main runs nothing.
# usage: gate_full_green.sh SHA      (all forty digits)      GH: the gh command (tests/gate_nightly_*.sh)
# Exit 0 yes, 1 no, 2 not known (gh failed, or no commit given).
set -u
gh=${GH:-gh}
name() { sh "$(dirname "$0")/ci_name.sh" "$1"; }   # tests/ci/workflows.txt
gate_wf=$(name gate_workflow) && gate_full=$(name gate_full_title) && nightly_wf=$(name nightly_workflow) && nightly_gate=$(name nightly_gate_job) || { echo "gate_full_green: the names of the CI (tests/ci/workflows.txt) are not known" >&2; exit 2; }
sha=${1:-}
case $sha in *[!0-9a-f]*) sha= ;; esac
[ ${#sha} -eq 40 ] || { echo "gate_full_green: give the commit's whole hash" >&2; exit 2; }
# the Nightly (nightly.yml) calls the full Gate, so a green night leaves a green run of its own and none of gate.yml's; a full Gate by hand (gate.yml, "Gate · full") counts too.
# A green night counts only when its full Gate's verdict job passed: a night whose plan ran nothing (the commit, or the day, had a night already) is green too, with that job skipped
ids=$("$gh" run list -w "$nightly_wf" --branch main --commit "$sha" --status success -L 5 --json databaseId -q '.[].databaseId') ||
    { echo "gate_full_green: the Nightly's runs could not be listed" >&2; exit 2; }
for id in $ids; do
    case $id in *[!0-9]*) echo "gate_full_green: the Nightly's runs could not be listed" >&2; exit 2 ;; esac
    verdict=$("$gh" run view "$id" --json jobs -q ".jobs[] | select(.name == \"$nightly_gate\") | .conclusion") ||
        { echo "gate_full_green: the Nightly's run $id could not be read" >&2; exit 2; }
    [ "$verdict" = success ] && exit 0
done
titles=$("$gh" run list -w "$gate_wf" --branch main --commit "$sha" --status success -L 50 --json displayTitle -q '.[].displayTitle') ||
    { echo "gate_full_green: the Gate's runs could not be listed" >&2; exit 2; }
printf '%s\n' "$titles" | grep -qxF "$gate_full"
