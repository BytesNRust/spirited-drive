#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Gate_release_green.sh for the queue's group: its Gate and Checks and macOS green from Validate
# The shared part (the made-up gh's, the CI's names, fail()) is tests/gate_nightly_lib.sh; the other topics of the nightly full Gate's scripts are tests/gate_nightly_*.sh.
# usage: gate_nightly_release_queue.sh REPO
set -u
repo=${1:?usage: gate_nightly_release_queue.sh REPO}
. "$repo/tests/gate_nightly_lib.sh"
# the queue's run (queue.yml, which calls the Gate) is Linux only: its release tests come from a PR run by hand (or the night), and macOS green from a Validate run (or the Macs of a full Gate)
release FAKE_QUEUE=1 FAKE_CHECKS=1 FAKE_MAC=1
[ $rc -eq 0 ] || fail "the queue's Gate and Checks and a green Validate are status $rc: $out"
for word in "-w ${wf_queue} -e merge_group --commit $sha --status success" "-w ${wf_checks} -e workflow_dispatch --commit $sha --status success" "-w ${wf_validate} --commit $sha --status success"; do
    grep -qF -e "$word" "$work/asked" || fail "gh was not asked with '$word': $(cat "$work/asked")"
done
release FAKE_QUEUE=1 FAKE_CHECKS=1
[ $rc -eq 1 ] || fail "released with no macOS run on the commit (status $rc): $out"
printf '%s\n' "$out" | grep -q 'no green macOS' || fail "a missing macOS run is not said: $out"
printf '%s\n' "$out" | grep -qF 'gh workflow run '"${wf_validate}"' --ref vX.Y.Z' || fail "the refusal does not give the command that runs Validate on the tag: $out"
grep -q 'workflow run' "$work/asked" && fail "the check dispatched a workflow itself (a backtick in its message ran as a command): $(cat "$work/asked")"
release FAKE_QUEUE=1 FAKE_CHECKS=1 "FAKE_TITLES=${t_gate_full}"
[ $rc -eq 0 ] || fail "the Macs of a full Gate do not count for macOS (status $rc): $out"
release FAKE_QUEUE=1 FAKE_MAC=1 FAKE_NIGHTLY=1
[ $rc -eq 0 ] || fail "the Nightly on the commit gives the release tests and the Macs, with the queue's run (status $rc): $out"
release FAKE_QUEUE=1 FAKE_MAC=1
[ $rc -eq 1 ] || fail "released with no Checks run (status $rc): $out"
release FAKE_CHECKS=1 FAKE_MAC=1
[ $rc -eq 1 ] || fail "released with no Gate (status $rc): $out"
release FAKE_QUEUE=1 FAKE_CHECKS=1 FAKE_MAC=x
[ $rc -eq 2 ] || fail "an answer that is no count passed for macOS (status $rc): $out"

gn_done release_queue
