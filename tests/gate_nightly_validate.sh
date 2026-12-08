#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Gate_full_green.sh (is there a green full Gate?) and validate_plan.sh (does Validate run?)
# The shared part (the made-up gh's, the CI's names, fail()) is tests/gate_nightly_lib.sh; the other topics of the nightly full Gate's scripts are tests/gate_nightly_*.sh.
# usage: gate_nightly_validate.sh REPO
set -u
repo=${1:?usage: gate_nightly_validate.sh REPO}
. "$repo/tests/gate_nightly_lib.sh"
green() {   # green SHA ENV...: gate_full_green.sh; its status in $rc, its output in $out
    s=$1; shift
    rm -f "$work/asked"
    out=$(env W="$work" GH="$work/gh" "$@" sh "$repo/tools/gate_full_green.sh" "$s" 2>&1)
    rc=$?
}
green $sha "FAKE_TITLES=${t_gate_full}"
[ $rc -eq 0 ] || fail "a green full run is status $rc: $out"
for word in "run list" "${wf_gate}" "--branch main" "--commit $sha" "--status success"; do
    grep -qF -e "$word" "$work/asked" || fail "gh was not asked with '$word': $(cat "$work/asked")"
done
green $sha FAKE_NIGHTLY=1
[ $rc -eq 0 ] || fail "a green Nightly is status $rc: $out"
grep -qF -e "run view 701 --json jobs" "$work/asked" && grep -qF -e "$(sh "$repo/tools/ci_name.sh" nightly_gate_job)" "$work/asked" || fail "the green Nightly's full Gate verdict was not asked: $(cat "$work/asked")"
green $sha FAKE_NIGHTLY=1 FAKE_NIGHT_GATE=skipped
[ $rc -eq 1 ] || fail "a green Nightly whose plan ran nothing (its full Gate skipped) counts (status $rc): $out"
green $sha FAKE_NIGHTLY=1 FAKE_NIGHT_GATE=
[ $rc -eq 1 ] || fail "a green Nightly with no full Gate verdict job counts (status $rc): $out"
green $sha FAKE_NIGHTLY=2 FAKE_NIGHT_GATE=skipped "FAKE_TITLES=${t_gate_full}"
[ $rc -eq 0 ] || fail "a skipped night hides a green full Gate by hand (status $rc): $out"
green $sha FAKE_TITLES=Gate
[ $rc -eq 1 ] || fail "a green run that was not full counts (status $rc): $out"
green $sha FAKE_TITLES=
[ $rc -eq 1 ] || fail "no run at all is status $rc: $out"
green $sha FAKE_GH_FAILS=1
[ $rc -eq 2 ] || fail "a gh that fails is status $rc, not 2: $out"
green abc123 "FAKE_TITLES=${t_gate_full}"
[ $rc -eq 2 ] && [ ! -f "$work/asked" ] || fail "a short hash was asked about (status $rc): $out"

# validate.yml's plan (tools/validate_plan.sh): a no-op when the commit has a green Validate or a green full Gate; a doubt runs it
vplan() {   # vplan ENV...: validate_plan.sh's line in $out
    rm -f "$work/asked"
    out=$(env -u SLOW W="$work" GH="$work/gh_validate" GITHUB_SHA=$sha "$@" sh "$repo/tools/validate_plan.sh" 2>"$work/err")   # -u SLOW: a Validate run with slow on (the Nightly's) has it in the ctest step's environment; a case sets it itself
    rc=$?
}
vplan FAKE_VAL=Validate
[ $rc -eq 0 ] && [ "$out" = run=false ] || fail "a commit with a green Validate runs again (status $rc): $out"
grep -qF -e "${wf_validate}" "$work/asked" && grep -qF -e "--commit $sha" "$work/asked" || fail "validate_plan.sh did not ask for this commit's Validate runs: $(cat "$work/asked")"
vplan FAKE_VAL="${t_validate_slow}"
[ "$out" = run=false ] || fail "a green slow Validate does not cover a run without slow: $out"
vplan FAKE_VAL=Validate SLOW=true
[ "$out" = run=true ] || fail "a green Validate without slow covers a run with slow: $out"
vplan FAKE_VAL="${t_validate_slow}" SLOW=true
[ "$out" = run=false ] || fail "a green slow Validate does not cover a run with slow: $out"
vplan FAKE_VAL=Validate SLOW=true "FAKE_TITLES=${t_gate_full}"
[ "$out" = run=false ] || fail "a green full Gate does not cover a run with slow: $out"
vplan "FAKE_TITLES=${t_gate_full}"
[ "$out" = run=false ] || fail "a commit with a green full Gate runs Validate: $out"
vplan FAKE_TITLES=Gate
[ "$out" = run=true ] || fail "a Gate that was not full skips Validate: $out"
vplan FAKE_TITLES=
[ "$out" = run=true ] || fail "a commit with nothing green does not run Validate: $out"
vplan FAKE_GH_FAILS=1
[ "$out" = run=true ] || fail "a gh that fails skips Validate: $out"
vplan FAKE_GH_FAILS=1 SLOW=true
[ "$out" = run=true ] || fail "a gh that fails skips Validate with slow: $out"
vplan GITHUB_SHA=abc123
[ $rc -eq 1 ] || fail "a short hash was taken (status $rc): $out"

gn_done validate
