#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The merge queue's speed and the macOS jobs: the queue's cancel, the flaky retry, the skip list, macOS out of the queue, main.yml
# The shared part (the made-up gh's, the CI's names, fail()) is tests/gate_nightly_lib.sh; the other topics of the nightly full Gate's scripts are tests/gate_nightly_*.sh.
# usage: gate_nightly_queue.sh REPO
set -u
repo=${1:?usage: gate_nightly_queue.sh REPO}
. "$repo/tests/gate_nightly_lib.sh"
# the queue's speed (2026-12-03): a red Gate job in the queue cancels the run at once (both test jobs, with the right to cancel and nothing more), only in the queue
for job in test test-macos; do
    awk -v job="  $job:" '$0 == job { on = 1; next } /^  [a-z][a-z0-9-]*:$/ { on = 0 } on && /^      actions: write/ { w = 1 } on && /if: failure\(\) && github.event_name == .merge_group.$/ { i = 1 } on && /run: gh run cancel "\$RUN" -R "\$REPO"/ { c = 1 } END { exit !(w && i && c) }' "$gate" ||
        fail "${wf_gate}'s job $job does not cancel the run when it fails in the queue"
done
[ "$(grep -c 'actions: write' "$gate")" -eq 2 ] || fail "${wf_gate} grants actions: write outside its two test jobs"
# listed flaky tests get one more try in the Gate's shards and in Checks' Linux job, never more
has "$gate" "|| { [ \"\${{ matrix.build }}\" = release ] && sh tools/ctest_retry_once.sh build tests/ci/retry-once.txt nix develop -c ctest; }"
has "$gate" "|| { [ \"\${{ matrix.build }}\" = tests ] && sh tools/ctest_retry_once.sh build tests/ci/retry-once.txt ctest; }"
[ "$(grep -c 'sh tools/ctest_retry_once.sh' "$gate")" -eq 2 ] || fail "${wf_gate} retries flaky tests somewhere else than the release and tests shards"
has "$chk" "|| sh tools/ctest_retry_once.sh build tests/ci/retry-once.txt nix develop -c ctest"
# the macOS job of pr.yml runs only by hand: in a pull request or a queue group it took the macOS slots the Gate waits for (the Gate's macOS shards cover it)
has "$chk" "github.event_name == 'workflow_dispatch' && "

# the long net_* loopback scripts (tests/ci/queue-skip-macos-asan.txt) are left out of the Linux shards of a queue group (gate.yml) and of Validate's macOS shards, and only of those: macOS
# release, a push to gate-candidate, the night and a run by hand run every test. The list names tests that exist, net_* ones, that cost 60 s or more on those runners.
skiplist="$repo/tests/ci/queue-skip-macos-asan.txt"
mac=$repo/.github/workflows/${wf_main}
[ -f "$skiplist" ] || fail "no tests/ci/queue-skip-macos-asan.txt"
for name in $(grep -v '^[[:space:]]*#' "$skiplist"); do
    case $name in net_*) ;; *) fail "the macOS skip list names $name: not a net_ test" ;; esac
    awk -v n="$name" '$2 == n && $1 + 0 >= 60 { f = 1 } END { exit !f }' "$repo/tests/ci/costs-macos-asan.txt" || fail "$name is not in costs-macos-asan.txt at 60 s or more"
done
# macOS leaves the queue (2026-12-03, notes/ci-redesign-2026-12-03.md): the group runs on Linux, so no macOS job (the tests, the Intel pictures) runs for merge_group and the job gate expects them
# skipped there, and success everywhere else
has "$gate" "    if: needs.plan.outputs.run == 'true' && needs.plan.outputs.macos == 'true'"
[ "$(grep -c "if: needs.plan.outputs.run == 'true' && needs.plan.outputs.macos == 'true'" "$gate")" -eq 2 ] || fail "${wf_gate}: test-macos and pictures-intel do not both wait for the plan's macos"
has "$gate" '[ "${{ github.event_name }}" != merge_group ] || want=skipped'
has "$gate" 'test "${{ needs.pictures-intel.result }}" = "$want"'
has "$gate" 'test "${{ needs.test-macos.result }}" = "$want"'
# main.yml: every push to main (and by hand), one run at a time (the run in progress is never cancelled: with every landing cancelling it, no run finished on main), it builds and saves the caches and nothing else: no test, no CD data, no secret, no issue
mac_on=$(grep -v '^ *#' "$mac" | awk '/^on:$/ { on = 1; next } /^[a-z]/ { on = 0 } on')
[ "$mac_on" = "$(printf '  push:\n    branches: [main]\n  workflow_dispatch:')" ] || fail "${wf_main} runs on something else than a push to main and a run by hand: $mac_on"
has "$mac" "  group: main"
grep -v '^ *#' "$mac" | grep -qE '^  cancel-in-progress: *true' && fail "${wf_main} cancels the run in progress: a landing every half hour would cancel every run and none would finish"
grep -v '^ *#' "$mac" | grep -qE '^  cancel-in-progress: *false' || fail "${wf_main} has no cancel-in-progress: false"
# it builds both macOS configurations and saves their ccache, and nothing else: no test, no CD data, no secret, no issue (the night's Gate and Validate are where macOS is tested)
grep -v '^ *#' "$mac" | grep -qE 'environment:|cd-data|secrets\.|ctest|issues: write' && fail "${wf_main} still tests, reads the CD data or a secret, or opens an issue"
has "$mac" "    runs-on: macos-15"
# Main builds and saves the caches of every platform (the jobs pr.yml had for a push to main), and tests nothing
for j in "linux · build + cache" "linux · sanitizers · build + cache" "windows · build + cache" "macos · build + cache"; do has "$mac" "    name: $j"; done
[ "$(grep -vE '^ *#' "$mac" | grep -c 'name: Save the ccache')" -eq 4 ] || fail "${wf_main} does not save the ccache in each of its four build jobs"
has "$mac" "        build: [sanitizers, tests]"
has "$mac" "      - name: Restore the ccache"
has "$mac" "      - name: Save the ccache"
has "$mac" "          key: ccache-macos-15-\${{ matrix.cache }}-\${{ github.sha }}"
awk '/^      - name: Build$/ { b = 1; next } b && /actions\/cache\/save/ { ok = 1; exit } END { exit !ok }' "$mac" || fail "${wf_main} does not save the ccache after the build"
grep -v '^ *#' "$mac" | grep -qE '^  gate:|name: gate$' && fail "${wf_main} has a job named gate: the check main requires is ${wf_gate}'s"
has "$rel" "Validate"

gn_done queue
