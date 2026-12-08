#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The CI's names table (tools/ci_name.sh) and a rename reaching the scripts
# The shared part (the made-up gh's, the CI's names, fail()) is tests/gate_nightly_lib.sh; the other topics of the nightly full Gate's scripts are tests/gate_nightly_*.sh.
# usage: gate_nightly_names.sh REPO
set -u
repo=${1:?usage: gate_nightly_names.sh REPO}
. "$repo/tests/gate_nightly_lib.sh"
for f in "$wf_gate" "$wf_checks" "$wf_release" "$wf_validate" "$wf_nightly" "$wf_nchecks" "$wf_main" "$wf_queue" "$wf_build_test"; do
    [ -f "$repo/.github/workflows/$f" ] || fail "tests/ci/workflows.txt names $f, which is not in .github/workflows"
done
# tools/ci_name.sh: the value is the rest of the line (a title has spaces), a key that is not there is status 1 and nothing said on the output, another table by CI_NAMES
printf '# a comment\nwhole_title Gate · full\n  \nsome_file some-file.yml\n' > "$work/names.txt"
[ "$(CI_NAMES="$work/names.txt" sh "$repo/tools/ci_name.sh" whole_title)" = "Gate · full" ] || fail "ci_name.sh does not give a title with spaces whole"
[ "$(CI_NAMES="$work/names.txt" sh "$repo/tools/ci_name.sh" some_file)" = some-file.yml ] || fail "ci_name.sh does not give a file's name"
out=$(CI_NAMES="$work/names.txt" sh "$repo/tools/ci_name.sh" no_such_key 2> /dev/null); rc=$?
[ $rc -eq 1 ] && [ -z "$out" ] || fail "a key that is not in the table is status 1 with nothing on the output (status $rc): $out"
out=$(CI_NAMES="$work/none.txt" sh "$repo/tools/ci_name.sh" some_file 2> /dev/null); rc=$?
[ $rc -eq 2 ] || fail "no table is status 2 (status $rc)"

# a rename in the table reaches the scripts: gate_full_green.sh asks the renamed workflow, and a table without a name is not a guess
printf 'gate_workflow renamed-gate.yml\ngate_full_title Renamed full\nnightly_workflow nightly.yml\nnightly_gate_job nightly · full gate / gate\n' > "$work/renamed.txt"
: > "$work/asked"
out=$(W="$work" GH="$work/gh" FAKE_TITLES="Renamed full" CI_NAMES="$work/renamed.txt" sh "$repo/tools/gate_full_green.sh" "$sha" 2>&1); rc=$?
[ $rc -eq 0 ] || fail "gate_full_green.sh does not take the renamed full Gate title (status $rc): $out"
grep -qF -e "-w renamed-gate.yml" "$work/asked" || fail "gate_full_green.sh did not ask for the renamed workflow: $(cat "$work/asked")"
out=$(W="$work" GH="$work/gh" CI_NAMES="$work/none.txt" sh "$repo/tools/gate_full_green.sh" "$sha" 2>&1); rc=$?
[ $rc -eq 2 ] || fail "gate_full_green.sh with no names is status 2, not a guess (status $rc): $out"

gn_done names
