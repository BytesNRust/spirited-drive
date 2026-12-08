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
[ "$(grep -c 'sh tools/ctest_retry_once.sh' "$gate")" -eq 3 ] || fail "${wf_gate} retries flaky tests somewhere else than the release and tests shards and the net smoke"
has "$chk" "|| sh tools/ctest_retry_once.sh build tests/ci/retry-once.txt nix develop -c ctest"
# the macOS job of pr.yml runs only by hand: in a pull request or a queue group it took the macOS slots the Gate waits for (the Gate's macOS shards cover it)
has "$chk" "github.event_name == 'workflow_dispatch' && "

# the label signal (CMakeLists.txt) replaces the queue's skip list: the games that talk to each other (tools/link_loopback.sh) are in tests/ci/signal.txt, each a net_ test, and a test that takes
# the lock link_loopback without being there (or among the script's own checks) stops the configure
mac=$repo/.github/workflows/${wf_main}
cm=$repo/CMakeLists.txt
has "$cm" 'set_property(TEST ${t} APPEND PROPERTY LABELS signal)'
has "$cm" '"link_loopback" IN_LIST tnfs_lock AND NOT t IN_LIST TNFS_SIGNAL_TESTS AND NOT t IN_LIST TNFS_LOOPBACK_SCRIPT_TESTS'
has "$cm" 'file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/tests/ci/signal.txt" TNFS_SIGNAL_TESTS'
[ "$(grep -c '^#' "$repo/tests/ci/signal.txt")" -ge 2 ] || fail "tests/ci/signal.txt has no note on what it is for"
for name in $(grep -v '^[[:space:]]*#' "$repo/tests/ci/signal.txt"); do
    case $name in net_*) ;; *) fail "tests/ci/signal.txt names $name: not a net_ test" ;; esac
done
# macOS leaves the queue (2026-12-03, notes/ci-redesign-2026-12-03.md): the group runs on Linux, so no macOS job (the tests, the Intel pictures) runs for merge_group and the job gate expects them
# skipped there, and success everywhere else
has "$gate" "    if: needs.plan.outputs.run == 'true' && needs.plan.outputs.macos == 'true'"
[ "$(grep -c "if: needs.plan.outputs.run == 'true' && needs.plan.outputs.macos == 'true'" "$gate")" -eq 2 ] || fail "${wf_gate}: test-macos and pictures-intel do not both wait for the plan's macos"
has "$gate" '[ "${{ github.event_name }}" != merge_group ] || want=skipped'
has "$gate" 'test "${{ needs.pictures-intel.result }}" = "$want"'
has "$gate" 'test "${{ needs.test-macos.result }}" = "$want"'
# main.yml and main-macos.yml: every push to main (and by hand), one run at a time each (the run in progress is never cancelled: with every landing cancelling it, no run finished on main); they build and save the caches and nothing else: no test, no CD data, no secret, no issue.
# macOS is its own workflow, its own concurrency group: a Mac that waited 75 min for a runner held the Linux and Windows jobs of the next push behind it when they shared one
macm=$repo/.github/workflows/${wf_main_macos}
for f in "$mac" "$macm"; do
    n=$(basename "$f")
    f_on=$(grep -v '^ *#' "$f" | awk '/^on:$/ { on = 1; next } /^[a-z]/ { on = 0 } on')
    [ "$f_on" = "$(printf '  push:\n    branches: [main]\n  workflow_dispatch:')" ] || fail "$n runs on something else than a push to main and a run by hand: $f_on"
    grep -v '^ *#' "$f" | grep -qE '^  cancel-in-progress: *true' && fail "$n cancels the run in progress: a landing every half hour would cancel every run and none would finish"
    grep -v '^ *#' "$f" | grep -qE '^  cancel-in-progress: *false' || fail "$n has no cancel-in-progress: false"
    grep -v '^ *#' "$f" | grep -qE 'environment:|cd-data|secrets\.|ctest|issues: write' && fail "$n tests, reads the CD data or a secret, or opens an issue"
    grep -v '^ *#' "$f" | grep -qE '^  gate:|name: gate$' && fail "$n has a job named gate: the check main requires is ${wf_gate}'s"
    awk '/^      - name: Build$/ { b = 1; next } b && /actions\/cache\/save/ { ok = 1; exit } END { exit !ok }' "$f" || fail "$n does not save the ccache after the build"
done
has "$mac" "  group: main"
has "$macm" "  group: main-macos"
# Main builds and saves the caches of Linux and Windows, and no Mac job (main-macos.yml has them): three jobs, three saves
for j in "linux · build + cache" "linux · sanitizers · build + cache" "windows · build + cache"; do has "$mac" "    name: $j"; done
grep -v '^ *#' "$mac" | grep -q 'macos' && fail "${wf_main} has a macOS job: it is ${wf_main_macos}'s, so that a Mac waiting for a runner holds nothing else"
[ "$(grep -vE '^ *#' "$mac" | grep -c 'name: Save the ccache')" -eq 3 ] || fail "${wf_main} does not save the ccache in each of its three build jobs"
# main-macos.yml builds both macOS configurations
has "$macm" "    name: macos · build + cache"
# a release running or waiting holds the Macs for the signed build: the cache builds are skipped while release.yml has a run that is not finished
has "$macm" "    name: macos · is a release running"
has "$macm" "    needs: release-busy"
has "$macm" "    if: needs.release-busy.outputs.busy != 'true'"
has "$macm" "--workflow ${wf_release} "
# the look at the release's runs counts only a run that is queued or in progress and started in the last 2 hours: a run waiting at the environment's approval holds no Mac (v0.14.1 waited hours), and a hung one must stop counting
jqx=$(grep -v '^ *#' "$macm" | sed -n "s/.*--jq '\(.*\)') || n=0.*/\1/p")
[ -n "$jqx" ] || fail "${wf_main_macos}: no jq expression in the release look"
if command -v jq >/dev/null 2>&1 && command -v python3 >/dev/null 2>&1; then
    runs=$(python3 -I -c '
import json, time
def run(status, age):
    return {"status": status, "createdAt": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime(time.time() - age))}
print(json.dumps([run("waiting", 600), run("completed", 600), run("in_progress", 3 * 3600), run("queued", 4 * 3600)]))')
    [ "$(printf '%s' "$runs" | jq "$jqx")" = 0 ] || fail "${wf_main_macos}: the release look counts a waiting, a completed or an old run"
    runs=$(python3 -I -c '
import json, time
def run(status, age):
    return {"status": status, "createdAt": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime(time.time() - age))}
print(json.dumps([run("waiting", 600), run("in_progress", 600), run("queued", 60)]))')
    [ "$(printf '%s' "$runs" | jq "$jqx")" = 2 ] || fail "${wf_main_macos}: the release look does not count a queued and an in-progress run of the last 2 hours"
fi
has "$macm" "    runs-on: macos-15"
has "$macm" "        build: [sanitizers, tests]"
has "$macm" "      - name: Restore the ccache"
has "$macm" "      - name: Save the ccache"
has "$macm" "          key: ccache-macos-15-\${{ matrix.cache }}-\${{ github.sha }}"
has "$rel" "Validate"

# the net smoke (gate.yml's job net-smoke): a queue group that touches the network (the plan's slow) runs the tests labelled net_smoke, in release, each tried twice at most;
# no other run has the job, and the job gate wants it green there and skipped everywhere else
smoke=$(awk '$0 == "  net-smoke:" { on = 1; next } /^  [a-z][a-z0-9-]*:$/ { on = 0 } on' "$gate")
[ -n "$smoke" ] || fail "${wf_gate} has no job net-smoke"
printf '%s\n' "$smoke" | grep -qxF "    if: github.event_name == 'merge_group' && needs.plan.outputs.run == 'true' && needs.plan.outputs.slow == 'true'" ||
    fail "${wf_gate}'s job net-smoke does not run only in a queue group that touches the network"
printf '%s\n' "$smoke" | grep -qF -- '-DCMAKE_BUILD_TYPE=Release ' || fail "${wf_gate}'s net smoke is not a release build"
printf '%s\n' "$smoke" | grep -qF "ctest --test-dir build -L '^net_smoke\$' --timeout 900 --no-tests=error || sh tools/ctest_retry_once.sh build tests/ci/retry-once.txt nix develop -c ctest" ||
    fail "${wf_gate}'s net smoke does not run the label net_smoke with one retry through tools/ctest_retry_once.sh (a pass on the second try must warn: its flaky issue)"
printf '%s\n' "$smoke" | grep -q -- '--repeat' && fail "${wf_gate}'s net smoke retries with ctest --repeat: a second-try pass would leave no warning and no flaky issue"
printf '%s\n' "$smoke" | grep -v '^ *#' | grep -qE -- '--output-on-failure|ctest .* -V( |$)|--verbose' && fail "${wf_gate}'s net smoke prints the tests' output: the log is public"
printf '%s\n' "$smoke" | grep -q 'actions: write' && fail "${wf_gate}'s net smoke has more rights than contents: read"
has "$gate" "test \"\${{ needs.net-smoke.result }}\" = \"\${{ github.event_name == 'merge_group' && needs.plan.outputs.slow == 'true' && 'success' || 'skipped' }}\""
# the label's set: each a signal test that CMakeLists.txt registers, at most 3 (a red one stops a group), and as many as the job wants (a test the configure did not register must not pass by not running)
set=$(sed -n 's/^set(TNFS_NET_SMOKE_TESTS \(.*\))$/\1/p' "$cm")
sig=$(grep -v '^[[:space:]]*#' "$repo/tests/ci/signal.txt")
[ -n "$set" ] || fail "CMakeLists.txt has no TNFS_NET_SMOKE_TESTS"
for t in $set; do
    printf '%s\n' $sig | grep -qx "$t" || fail "the net smoke names $t, which is not a signal test"
    grep -qE "add_test\(NAME $t " "$cm" || fail "the net smoke names $t, which CMakeLists.txt does not register"
done
n=$(printf '%s\n' $set | wc -l | tr -d ' ')
[ "$n" -le 3 ] || fail "the net smoke has $n tests: at most 3, it stops a queue group"
printf '%s\n' "$smoke" | grep -qF "test \"\$n\" = $n " || fail "${wf_gate}'s net smoke does not want the label's $n tests"
has "$cm" 'set_property(TEST ${t} APPEND PROPERTY LABELS net_smoke)'

gn_done queue
