#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Gate_release_green.sh: what a release asks of the tagged commit (a candidate's or a full Gate, Checks, a night's warning)
# The shared part (the made-up gh's, the CI's names, fail()) is tests/gate_nightly_lib.sh; the other topics of the nightly full Gate's scripts are tests/gate_nightly_*.sh.
# usage: gate_nightly_release.sh REPO
set -u
repo=${1:?usage: gate_nightly_release.sh REPO}
. "$repo/tests/gate_nightly_lib.sh"
# what a release asks of the tagged commit (gate_release_green.sh): a green Gate (the queue's, a candidate's, or a full one on main), a green Checks run (by hand, or a green Candidate's) and macOS green (Validate's run, a green Candidate's, or the Macs of a candidate's or a full Gate)
release FAKE_CANDIDATE=1 FAKE_CHECKS=1
[ $rc -eq 0 ] || fail "a green candidate Gate and Checks are status $rc: $out"
for word in "-w ${wf_gate} --branch gate-candidate -e push --commit $sha --status success" "-w ${wf_checks} -e workflow_dispatch --commit $sha --status success"; do
    grep -qF -e "$word" "$work/asked" || fail "gh was not asked with '$word': $(cat "$work/asked")"
done
printf '%s\n' "$out" | grep -q '::warning::' && fail "a warning with no red night: $out"
release FAKE_CHECKS=1 "FAKE_TITLES=${t_gate_full}"
[ $rc -eq 0 ] || fail "a green full Gate on the commit does not count (status $rc): $out"
release FAKE_CHECKS=1 FAKE_TITLES=Gate
[ $rc -eq 1 ] || fail "released with no green Gate (status $rc): $out"
release FAKE_CANDIDATE=1
[ $rc -eq 1 ] || fail "released with no green Checks (status $rc): $out"
release FAKE_GH_FAILS=1
[ $rc -eq 2 ] || fail "a gh that fails is status $rc, not 2: $out"
release FAKE_CANDIDATE=1 FAKE_CHECKS=1 "FAKE_NIGHT=failure 123 abcdef"
[ $rc -eq 0 ] || fail "a red night blocks the release (status $rc): $out"
printf '%s\n' "$out" | grep -q '::warning::.*Nightly.*failure.*123' || fail "a red night is not said: $out"
release FAKE_CANDIDATE=1 FAKE_CHECKS=1 "FAKE_NIGHT=success 124 abcdef"
printf '%s\n' "$out" | grep -q '::warning::' && fail "a warning for a green night: $out"
release FAKE_CHECKS=1 FAKE_NIGHTLY=1
[ $rc -eq 0 ] || fail "a green Nightly on the commit does not count as a green night (status $rc): $out"
grep -qF -e "-w ${wf_nightly} --branch main --commit $sha --status success" "$work/asked" || fail "gh was not asked for the Nightly's runs: $(cat "$work/asked")"
release FAKE_CANDIDATE= FAKE_CHECKS=1
[ $rc -eq 2 ] || fail "an answer that is no count passed for a green Gate (status $rc): $out"
release FAKE_CANDIDATE=1 FAKE_CHECKS=x
[ $rc -eq 2 ] || fail "an answer that is no count passed for green Checks (status $rc): $out"
# a green Candidate (candidate.yml: PR and Validate called every 4 hours on main's head) holds the Linux release tests and macOS, not the Gate
release FAKE_QUEUE=1 FAKE_CAND=1
[ $rc -eq 0 ] || fail "the queue's Gate and a green Candidate are status $rc: $out"
grep -qF -e "-w ${wf_cand} --branch main --commit $sha --status success" "$work/asked" || fail "gh was not asked for the Candidate's runs on main: $(cat "$work/asked")"
release FAKE_CAND=1
[ $rc -eq 1 ] || fail "released on a green Candidate with no green Gate (status $rc): $out"
release FAKE_QUEUE=1 FAKE_CHECKS=1
[ $rc -eq 1 ] || fail "released on the queue's Gate and Checks with no macOS (status $rc): $out"
release FAKE_QUEUE=1 FAKE_CHECKS=1 FAKE_MAC=1
[ $rc -eq 0 ] || fail "the queue's Gate, Checks and a green Validate are status $rc: $out"
release FAKE_QUEUE=1 FAKE_CAND=x
[ $rc -eq 2 ] || fail "an answer that is no count passed for a green Candidate (status $rc): $out"

gn_done release
