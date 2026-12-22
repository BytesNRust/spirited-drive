#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The shapes of gate.yml, checks.yml, owner-ok.yml, nightly-checks.yml, build-test.yml and release.yml (triggers, concurrency, the jobs that wait for the plan)
# The shared part (the made-up gh's, the CI's names, fail()) is tests/gate_nightly_lib.sh; the other topics of the nightly full Gate's scripts are tests/gate_nightly_*.sh.
# usage: gate_nightly_workflows.sh REPO
set -u
repo=${1:?usage: gate_nightly_workflows.sh REPO}
. "$repo/tests/gate_nightly_lib.sh"
# the workflows
gate=$repo/.github/workflows/${wf_gate}
rel=$repo/.github/workflows/${wf_release}
bt=$repo/.github/workflows/${wf_build_test}
has() { grep -qF -e "$2" "$1" || fail "$(basename "$1") has no '$2'"; }
# gate.yml is called by queue.yml (the queue) and nightly.yml; it has no trigger of a pull request or of the queue itself (a pull request has pr.yml, whose `result` main requires)
grep -vE '^ *#' "$gate" | grep -qE '^  (merge_group|pull_request):' && fail "${wf_gate} starts on a pull request or a merge group itself: queue.yml and pr.yml are the triggers"
has "$gate" "  workflow_call:"
# a copy of the file that runs a job on a pull request (it has none now) still fails the job gate
# a failed plan is a red gate on the queue's group: after the pull request's early exit, the job gate wants the plan's success, and every job's result
awk '/if \[ "\$\{\{ github.event_name \}\}" = pull_request \]; then/ { pr = 1 } pr && /^          fi$/ { fi = 1; next } fi && /test "\$\{\{ needs.plan.result \}\}" = success/ { ok = 1 } END { exit !ok }' "$gate" || fail "${wf_gate}'s job gate does not want the plan's success after the pull request exit"
has "$gate" "    if: github.event_name != 'pull_request'"
has "$gate" 'if [ "${{ github.event_name }}" = pull_request ]; then'
has "$gate" 'test "$r" = skipped || { echo "a pull request ran a Gate job ($r)"; exit 1; }'
grep -vE '^ *#' "$gate" | grep -q 'pull_request_target' && fail "${wf_gate} is on pull_request_target: it holds the CD data"
for job in test test-macos pictures pictures-intel packages net-smoke; do
    awk -v job="  $job:" '$0 == job { on = 1; next } /^  [a-z][a-z0-9-]*:$/ { on = 0 } on && /^    needs: .*plan/ { found = 1 } END { exit !found }' "$gate" ||
        fail "${wf_gate}'s job $job does not need plan: on a pull request it would not be skipped"
done
has "$gate" "MACOS: \${{ github.event_name == 'push' || inputs.macos }}"
has "$gate" "BASE_SHA: \${{ github.event.merge_group.base_sha }}"
has "$gate" "needs.plan.outputs.packages == 'true'"
chk=$repo/.github/workflows/${wf_checks}
# the link game's Warrior cases run in Nightly Checks only, never in the Gate: one job there holds the CD's data, runs the script and prints no test's output
nightly=$repo/.github/workflows/${wf_nchecks}
has "$nightly" "  warrior-link:"
has "$nightly" "    environment: cd-data"
has "$nightly" "    if: github.ref == 'refs/heads/main'"
has "$nightly" 'run: nix develop -c bash tools/link_loopback_warrior.sh build'
[ "$(grep -c 'environment: cd-data' "$nightly")" -eq 1 ] || fail "${wf_nchecks} has another job with the CD's data than warrior-link"
[ "$(grep -c 'uses: ./.github/actions/cd-data' "$nightly")" -eq 1 ] || fail "${wf_nchecks} fetches the CD's data in more than one job"
wl=$(awk '/^  warrior-link:/ { on = 1; print; next } /^  [a-z][a-z0-9-]*:[[:space:]]*$/ { on = 0 } on' "$nightly" | grep -vE '^ *#')
printf '%s\n' "$wl" | grep -qE 'upload-artifact|--output-on-failure|cache/save|ctest| -VV? ' && fail "warrior-link prints a test's output, or saves something made from the data"
printf '%s\n' "$wl" | grep -A1 'Delete the CD data' | grep -q 'if: always()' || fail "warrior-link does not delete the CD's data when it fails"
printf '%s\n' "$wl" | awk '/uses: .\/.github\/actions\/cd-data/ { f = NR } /uses: actions\/checkout/ { c = NR } /cachix|actions\/cache/ { if (!x) x = NR } END { exit !(c && f && f > c && (!x || f < x)) }' || fail "warrior-link's data step is not right after the checkout and before any other action"
grep -q 'link_loopback_warrior' "$gate" && fail "${wf_gate} runs the Warrior's link cases: they are for ${l_nightly} only"
[ ! -f "$repo/tools/link_loopback_warrior.sh" ] || grep -q 'warrior' "$repo/tools/link_loopback.sh" || fail "tools/link_loopback_warrior.sh calls a mode link_loopback.sh does not have"
# the queue's group branches (gh-readonly-queue/...) get their merge_group run only: a workflow that runs on every branch push must leave them out, or its push run (same ref, same concurrency group)
# cancelled the queue's Checks and failed PR 18's first try; and no concurrency group lets anything cancel a queue run
for f in "$repo"/.github/workflows/*.yml; do
    if grep -vE '^ *#' "$f" | grep -qE "branches: \['\*\*'"; then
        grep -vE '^ *#' "$f" | grep -qF "'!gh-readonly-queue/**'" || fail "$(basename "$f") runs on every branch push but not without gh-readonly-queue/**"
    fi
done
# a queue group's run is keyed on its commit, not its ref: the queue reuses a group's branch name when a PR is queued again, and an older group's run still going held the new group's run pending
has "$chk" "  group: pr-\${{ github.workflow }}-\${{ github.event_name }}-\${{ github.ref }}"
has "$gate" "  group: gate-\${{ github.event_name == 'merge_group' && format('queue-{0}', github.sha) || github.ref }}"
# every workflow that runs on merge_group and has a concurrency group names the commit in it for that event, never the ref alone
for f in "$repo"/.github/workflows/*.yml; do
    grep -vE '^ *#' "$f" | grep -q '^  merge_group:' || continue
    g=$(grep -vE '^ *#' "$f" | grep -E '^  group:' || true)
    case $g in '') ;; *github.sha*) ;; *) fail "$(basename "$f")'s concurrency group keys a merge_group run on the ref: $g" ;; esac
done
# Gate: any run other than a queue group's stays one at a time per ref (the schedule's, gate-candidate's)
grep -vE '^ *#' "$gate" | grep -E '^  group:' | grep -qF '|| github.ref }}' || fail "${wf_gate}'s concurrency group no longer serialises the other runs by ref"
has "$chk" "  cancel-in-progress: true"
# a push is not this workflow's: a pull request's push started it twice (as a push and as the pull request), neither cancelling the other (the refs differ); a push to main is Main's (main.yml), and it has no condition on it
grep -v '^ *#' "$chk" | awk '/^on:$/ { on = 1; next } /^[a-z]/ { on = 0 } on' | grep -qE '^  push:' && fail "${wf_checks} runs on a push: a pull request's push would run it twice"
grep -vE '^ *#' "$chk" | grep -q "refs/heads/main" && fail "${wf_checks} still has a condition on a push to main: that is main.yml's"
grep -vE '^ *#' "$chk" | grep -q "Save the ccache" && fail "${wf_checks} saves a ccache: only Main does (a pull request restores, main.yml saves)"
for f in "$repo"/.github/workflows/*.yml; do
    # a workflow that cancels in progress and runs on merge_group must not cancel that event's run
    grep -vE '^ *#' "$f" | grep -q '^  merge_group:' || continue
    line=$(grep -vE '^ *#' "$f" | grep -E '^  cancel-in-progress:' || true)
    case $line in '' | *merge_group*) ;; *) fail "$(basename "$f") can cancel a merge_group run: $line" ;; esac
done
has "$chk" "run: sh tools/checks_docs_only.sh >> \"\${GITHUB_OUTPUT:?}\""
grep -A1 '^  pull_request:' "$chk" | grep -q paths-ignore && fail "${wf_checks} has a paths-ignore on pull_request: a docs-only PR would not report its required jobs"
# the three required jobs report on every pull request: each waits for "changes" and skips on docs only
for job in linux macos windows; do
    awk -v job="  $job:" '$0 == job { on = 1; next } /^  [a-z][a-z0-9-]*:$/ { on = 0 } on && /^    needs: changes$/ { n = 1 } on && /^    if: .*!cancelled\(\) .*!\(needs\.changes\.result == .success. && needs\.changes\.outputs\.docs_only == .true.\)/ { i = 1 } END { exit !(n && i) }' "$chk" ||
        fail "${wf_checks}'s job $job does not skip on a docs-only change, or does not fail closed (!cancelled() and a changes that succeeded)"
done
# pr.yml's windows job builds Studio too (compile only, a build folder of its own, a warning fails): nothing else stops the Windows port from breaking
awk '$0 == "  windows:" { on = 1; next } /^  [a-z][a-z0-9-]*:$/ { on = 0 } on && /cmake -S \. -B build\/studio .*-DTNFS_EDITOR=ON/ { a = 1 } on && /cmake --build build\/studio --target tnfs-track-editor/ { b = 1 } on && /grep .warning:. out\/build-studio\.log/ { c = 1 } END { exit !(a && b && c) }' "$chk" ||
    fail "${wf_checks}'s job windows does not build Studio (tnfs-track-editor, TNFS_EDITOR=ON) failing on a warning"
# mac · build: a pull request's Mac, build and warnings only (no tests, not required), skipped on docs-only; it must not run in the queue or on main
awk '$0 == "  mac-build:" { on = 1; next } /^  [a-z][a-z0-9-]*:$/ { on = 0 } on && /^    name: mac · build$/ { a = 1 } on && /^    needs: changes$/ { b = 1 } on && /^    if: .*github\.event_name == .pull_request. .*docs_only/ { c = 1 } on && /ctest/ { d = 1 } END { exit !(a && b && c && !d) }' "$chk" ||
    fail "${wf_checks}'s job mac-build is not named 'mac · build', does not wait for changes, does not run on pull_request only and skip docs-only, or runs tests"
# owner ok is a job of pr.yml (on a pull request only; a label change runs the workflow again) and of queue.yml (it only reports there), both through tools/owner_ok.sh; no workflow of its own
[ ! -e "$repo/.github/workflows/owner-ok.yml" ] || fail "owner-ok.yml is still there: owner ok is a job of pr.yml and queue.yml"
has "$chk" "    types: [opened, reopened, synchronize, labeled, unlabeled]"
has "$chk" "  owner-ok:"
has "$chk" "    name: owner ok"
has "$chk" "    if: github.event_name == 'pull_request'"
has "$chk" 'run: sh tools/owner_ok.sh'
grep -vE '^ *#' "$chk" | grep -q 'pull_request_target' && fail "${wf_checks} is on pull_request_target"   # it started no job on main (startup_failure, 2026-12-03)
# the required check: `result` in pr.yml and in queue.yml (one name for both moments), and no other job of them is named like the old required ones
qu=$repo/.github/workflows/${wf_queue}
for f in "$chk" "$qu"; do
    awk '$0 == "  result:" { on = 1; next } /^  [a-z][a-z0-9-]*:$/ { on = 0 } on && /^    name: result$/ { n = 1 } on && /^    if: always\(\)$/ { a = 1 } END { exit !(n && a) }' "$f" ||
        fail "$(basename "$f") has no job result named 'result' that runs always()"
done
awk '$0 == "  result:" { on = 1; next } /^  [a-z][a-z0-9-]*:$/ { on = 0 } on && /needs: \[changes, linux, windows, docs, owner-ok\]/ { f = 1 } on && /run: sh tools\/pr_result.sh/ { r = 1 } END { exit !(f && r) }' "$chk" || fail "${wf_checks}'s result does not need changes, linux, windows, docs and owner-ok and run tools/pr_result.sh"
# pr.yml's job docs: a docs-only pull request runs the tests that read docs (no build, no CD data); skipped on anything else, and only when changes succeeded
awk '$0 == "  docs:" { on = 1; next } /^  [a-z][a-z0-9-]*:$/ { on = 0 } on && /^    name: docs · tests$/ { a = 1 } on && /^    needs: changes$/ { b = 1 } on && /^    if: .*needs\.changes\.result == .success. && needs\.changes\.outputs\.docs_only == .true./ { c = 1 } on && /ctest --test-dir build -L docs/ { d = 1 } on && /--build|cmake --build|cd-data|secrets/ { e = 1 } END { exit !(a && b && c && d && !e) }' "$chk" ||
    fail "${wf_checks}'s job docs is not 'docs · tests', does not wait for changes, does not run only on a succeeded docs-only changes, does not run ctest -L docs, or builds or takes the CD data"
# result runs tools/pr_result.sh from the repository: it must check out first (a job without a checkout cannot open the script, and result would be red on every pull request)
awk '$0 == "  result:" { on = 1; next } /^  [a-z][a-z0-9-]*:$/ { on = 0 } on && /uses: actions\/checkout@[0-9a-f]{40}/ { co = NR } on && /run: sh tools\/pr_result.sh/ { run = NR } END { exit !(co && run && co < run) }' "$chk" ||
    fail "${wf_checks}'s result does not check out (a pinned actions/checkout) before it runs tools/pr_result.sh"
has "$qu" "  merge_group:"
has "$qu" "    uses: ./.github/workflows/${wf_gate}"
has "$qu" "  owner-ok:"
has "$qu" 'run: sh tools/owner_ok.sh'
has "$qu" "    needs: [owner-ok, linux]"
grep -vE '^ *#' "$qu" | grep -qE '^  (push|pull_request|pull_request_target|schedule|workflow_dispatch):' && fail "${wf_queue} has a trigger other than the merge queue"
# the CD data's secrets exist only in the environment cd-data: a called job gets one only when its caller passes it by name (unpassed it is an empty string, with no error). The callees declare both as required (a missing one fails loudly), every caller that
# runs on main or the queue passes both by name and nothing more (never `inherit`), and no pull request's workflow passes them (a pull request's code must never be handed the key)
for callee in "$gate" "$repo/.github/workflows/${wf_validate}" "$repo/.github/workflows/${wf_nchecks}" "$repo/.github/workflows/windows-pictures.yml"; do
    awk '/^  workflow_call:/ { on = 1; next } /^  [a-z_]+:/ { on = 0 } on && /^    secrets:/ { s = 1 } on && /^      CD_AGE_KEY:/ { k = 1; want = 1; next } on && /^      CD_REPO_TOKEN:/ { t = 1; want = 1; next } want && /required: true/ { r++; want = 0 } END { exit !(s && k && t && r == 2) }' "$callee" ||
        fail "$(basename "$callee") does not declare CD_AGE_KEY and CD_REPO_TOKEN as required secrets of its workflow_call"
done
passes() {   # passes FILE JOB: JOB's call passes CD_AGE_KEY and CD_REPO_TOKEN by name, and only them
    awk -v job="  $2:" '$0 == job { on = 1; next } /^  [a-z][a-z0-9-]*:$/ { on = 0 } on && /^    secrets:/ { s = 1; ins = 1; next } on && ins && /^      CD_AGE_KEY: \$\{\{ secrets\.CD_AGE_KEY \}\}/ { k = 1; next } on && ins && /^      CD_REPO_TOKEN: \$\{\{ secrets\.CD_REPO_TOKEN \}\}/ { t = 1; next } on && ins && /^      [A-Za-z_]+:/ { bad = 1 } on && ins && /^    [a-z]/ { ins = 0 } END { exit !(s && k && t && !bad) }' "$1"
}
passes "$qu" linux || fail "${wf_queue}'s call of gate.yml does not pass CD_AGE_KEY and CD_REPO_TOKEN by name (and only them)"
grep -vE '^ *#' "$qu" | grep -q 'secrets: inherit' && fail "${wf_queue} hands every secret to the call"
awk '/^  linux:$/ { on = 1; next } /^  [a-z][a-z0-9-]*:$/ { on = 0 } on && /^      macos: false/ { f = 1 } END { exit !f }' "$qu" || fail "${wf_queue} does not pass macos: false (the input's default is on: the queue's group would run the Macs)"
grep -vE '^ *#' "$chk" | grep -qE 'secrets\.CD_|secrets:|CD_AGE_KEY|CD_REPO_TOKEN|cd-data' && fail "${wf_checks} (a pull request's workflow) names the CD data's secrets or environment"
grep -vE '^ *#' "$qu" | grep -qE '^  group:' && fail "${wf_queue} has a concurrency group of its own: gate.yml's keys the group on the queue's commit"
awk '/^  linux:$/ { on = 1; next } /^  [a-z][a-z0-9-]*:$/ { on = 0 } on && /actions: write/ { f = 1 } END { exit !f }' "$qu" || fail "${wf_queue}'s call of gate.yml does not grant actions: write (its cancel step)"
[ "$(grep -vE '^ *#' "$qu" | grep -c 'issues: write')" -eq 0 ] || fail "${wf_queue} grants issues: write"
# main's ruleset asks for a check named "result": any workflow's job of that name would satisfy it, so only pr.yml and queue.yml have one (a job's check is its `name:`, or its key when it has none)
for f in "$repo"/.github/workflows/*.yml; do
    n=$(grep -vE '^ *#' "$f" | awk '/^    name:/ { v = $0; sub(/^    name:[[:space:]]*/, "", v); gsub(/["'"'"']/, "", v); sub(/[[:space:]]+$/, "", v); if (v == "result") c++ } END { print c + 0 }')
    k=$(grep -vE '^ *#' "$f" | awk '/^  result:[[:space:]]*$/ { on = 1; has = 0; next } /^  [a-z][a-z0-9-]*:[[:space:]]*$/ { if (on && !has) c++; on = 0 } on && /^    name:/ { has = 1 } END { if (on && !has) c++; print c + 0 }')
    case $(basename "$f") in
        "${wf_checks}" | "${wf_queue}") [ "$n" -eq 1 ] && [ "$k" -eq 0 ] || fail "$(basename "$f") has not exactly one job named result ($n named, $k by its key)" ;;
        *) [ "$n" -eq 0 ] && [ "$k" -eq 0 ] || fail "$(basename "$f") has a job named result: it would satisfy main's required check" ;;
    esac
done
# the workflow's jobs of the old required checks are renamed with them: nothing but gate.yml's join is named gate, and nothing else is named result
# tools/pr_result.sh, the verdict of pr.yml's result
presult() {   # presult ENV...: pr_result.sh's status in $rc, its words in $out
    out=$(env -u EVENT -u LINUX_ONLY -u REF -u CHANGES -u LINUX -u WINDOWS -u DOCS -u OWNER_OK -u DOCS_ONLY "$@" sh "$repo/tools/pr_result.sh" 2>&1)
    rc=$?
}
presult EVENT=pull_request CHANGES=success DOCS_ONLY=false LINUX=success WINDOWS=success DOCS=skipped OWNER_OK=success
[ $rc -eq 0 ] || fail "a pull request with every job green is red (status $rc): $out"
presult EVENT=pull_request CHANGES=success DOCS_ONLY=true LINUX=skipped WINDOWS=skipped DOCS=success OWNER_OK=success
[ $rc -eq 0 ] || fail "a docs-only pull request is red (status $rc): $out"
presult EVENT=pull_request CHANGES=success DOCS_ONLY=false LINUX=skipped WINDOWS=success DOCS=skipped OWNER_OK=success
[ $rc -eq 1 ] || fail "a skipped linux job passed for a pull request that is not docs-only (status $rc): $out"
presult EVENT=pull_request CHANGES=success DOCS_ONLY=false LINUX=success WINDOWS=failure DOCS=skipped OWNER_OK=success
[ $rc -eq 1 ] || fail "a red windows passed (status $rc): $out"
presult EVENT=pull_request CHANGES=success DOCS_ONLY=false LINUX=success WINDOWS=success DOCS=skipped OWNER_OK=failure
[ $rc -eq 1 ] || fail "a pull request that carries needs-owner passed (status $rc): $out"
presult EVENT=pull_request CHANGES=success DOCS_ONLY=true LINUX=skipped WINDOWS=skipped DOCS=success OWNER_OK=failure
[ $rc -eq 1 ] || fail "a docs-only pull request that carries needs-owner passed (status $rc): $out"
presult EVENT=pull_request CHANGES=failure DOCS_ONLY= LINUX=skipped WINDOWS=skipped DOCS=skipped OWNER_OK=success
[ $rc -eq 1 ] || fail "a failed changes job passed (status $rc): $out"
presult EVENT=pull_request CHANGES=success DOCS_ONLY=false LINUX=cancelled WINDOWS=success DOCS=skipped OWNER_OK=success
[ $rc -eq 1 ] || fail "a cancelled linux job passed (status $rc): $out"
presult EVENT=push REF=refs/heads/some-branch CHANGES=success DOCS_ONLY=false LINUX=success WINDOWS=skipped DOCS=skipped OWNER_OK=skipped
[ $rc -eq 0 ] || fail "a branch push (linux only) is red (status $rc): $out"
presult EVENT=push REF=refs/heads/some-branch CHANGES=success DOCS_ONLY=false LINUX=success WINDOWS=success DOCS=skipped OWNER_OK=skipped
[ $rc -eq 1 ] || fail "a branch push that ran windows passed (a job ran that should not have) (status $rc): $out"
presult EVENT=workflow_dispatch REF=refs/heads/x CHANGES=success DOCS_ONLY=false LINUX=success WINDOWS=success DOCS=skipped OWNER_OK=skipped
[ $rc -eq 0 ] || fail "a run by hand with linux and windows green is red (status $rc): $out"
presult EVENT=schedule LINUX_ONLY=true CHANGES=success DOCS_ONLY=false LINUX=success WINDOWS=skipped DOCS=skipped OWNER_OK=skipped
[ $rc -eq 0 ] || fail "Candidate's call (linux_only) with linux green is red (status $rc): $out"
presult EVENT=schedule LINUX_ONLY=true CHANGES=success DOCS_ONLY=false LINUX=skipped WINDOWS=skipped DOCS=skipped OWNER_OK=skipped
[ $rc -eq 1 ] || fail "Candidate's call (linux_only) with linux skipped passed (status $rc): $out"
presult EVENT=schedule LINUX_ONLY=true CHANGES=success DOCS_ONLY=false LINUX=success WINDOWS=success DOCS=skipped OWNER_OK=skipped
[ $rc -eq 1 ] || fail "Candidate's call (linux_only) that ran windows passed (a job ran that should not have) (status $rc): $out"
presult EVENT=schedule CHANGES=success DOCS_ONLY=false LINUX=success WINDOWS=skipped DOCS=skipped OWNER_OK=skipped
[ $rc -eq 1 ] || fail "a run that is not linux_only passed with windows skipped (status $rc): $out"
presult EVENT=pull_request CHANGES=success DOCS_ONLY=true LINUX=success WINDOWS=skipped DOCS=skipped OWNER_OK=success
[ $rc -eq 1 ] || fail "a docs-only pull request that ran linux passed: the jobs must match what the plan said (status $rc): $out"
presult EVENT=pull_request CHANGES=success DOCS_ONLY=true LINUX=skipped WINDOWS=skipped DOCS=failure OWNER_OK=success
[ $rc -eq 1 ] || fail "a docs-only pull request whose docs tests failed passed (status $rc): $out"
presult EVENT=pull_request CHANGES=success DOCS_ONLY=true LINUX=skipped WINDOWS=skipped DOCS=skipped OWNER_OK=success
[ $rc -eq 1 ] || fail "a docs-only pull request whose docs tests were skipped passed (status $rc): $out"
presult EVENT=pull_request CHANGES=success DOCS_ONLY=false LINUX=success WINDOWS=success DOCS=success OWNER_OK=success
[ $rc -eq 1 ] || fail "a pull request with code that ran the docs job passed: the jobs must match what the plan said (status $rc): $out"
has "$gate" "run-name: \${{ (github.event_name == 'schedule' || inputs.full) && '${t_gate_full}' || 'Gate' }}"
has "$gate" "FULL: \${{ github.event_name == 'schedule' || inputs.full }}"
has "$gate" 'sh tools/gate_plan.sh >> "${GITHUB_OUTPUT:?}"'
has "$gate" 'a queue group that changes only docs runs only the docs tests'
has "$gate" 'nothing ran but the docs tests: the group changes only docs'
has "$gate" 'ctest --test-dir build -L docs'
grep -q "needs\.plan\.outputs\.run == 'false'" "$gate" || fail "the docs job does not run on the plan's run=false"
# the ctest label `docs` is the tests that read a docs path (*.md, docs/, notes/): the set is named in CMakeLists.txt, and a test that reads one must be in it
has "$repo/CMakeLists.txt" 'set(TNFS_DOCS_TESTS check_release_notes readme_wording profile_tables profile_tables_sabotage docs_modding)'
has "$gate" 'test "$n" = 5 || { echo "the docs label has $n tests, not 5"; exit 1; }'   # the job counts the label's tests: the set's size
[ "$(sed -n 's/^set(TNFS_DOCS_TESTS \(.*\))$/\1/p' "$repo/CMakeLists.txt" | wc -w | tr -d ' ')" = 5 ] || fail "the docs label's set is not 5 tests: change the number in gate.yml's job docs"
for t in check_release_notes readme_wording profile_tables profile_tables_sabotage docs_modding; do
    grep -qE "add_test\(NAME $t " "$repo/CMakeLists.txt" || fail "the docs label names $t, which CMakeLists.txt does not register"
done
for f in $(cd "$repo" && for g in tests/*.sh tests/*.py; do grep -vE '^[[:space:]]*#' "$g" | grep -qE '(^|[^A-Za-z_.])(README\.md|RELEASE_NOTES\.md|docs/[A-Za-z0-9_.-]+\.md)' && echo "$g"; done); do   # a script that reads a docs file (not one that names it in a comment) is in the label
    case $f in tests/gate_nightly*.sh | tests/check_release_notes.sh | tests/docs_modding.sh | tests/readme_wording.py | tests/profile_tables.py | tests/mod_install.sh) ;; *) fail "$f names a docs file: add its test to the docs label (CMakeLists.txt) and to this check" ;; esac
done
has "$gate" "runner: \${{ fromJSON(needs.plan.outputs.runners) }}"
has "$gate" "uses: ./.github/workflows/${wf_build_test}"
has "$gate" "needs: [plan, test, test-macos, pictures, pictures-intel, packages, docs, net-smoke]"
has "$gate" 'sh tools/gate_base.sh >> "${GITHUB_ENV:?}"'
has "$gate" 'sh tools/gate_pictures.sh "${RUNNER_TEMP:?}/ref/build/tnfs" build'   # the Linux job walks the menus against the previous main's binary
has "$gate" 'sh tools/gate_pictures.sh - build'   # pictures-intel has no reference build and no ImageMagick: it only runs the picture checks
has "$gate" '[ "${{ github.event_name }}" = schedule ] && [ "${{ needs.plan.outputs.run }}" = false ]'
# an option read straight from the inputs would be empty on the schedule
direct=$(grep -nE 'inputs\.(macos|leaks)' "$gate" | grep -vE '^[0-9]+: *#' | grep -vE '^[0-9]+: +(MACOS|LEAKS):' || true)
[ -z "$direct" ] || fail "${wf_gate} reads an option past the plan: $direct"
# every job that does work waits for the plan's word
for job in test test-macos pictures pictures-intel packages net-smoke; do
    awk -v job="  $job:" '$0 == job { on = 1; next } /^  [a-z][a-z0-9-]*:$/ { on = 0 } on && /^    if: .*needs\.plan\.outputs\.run == .true./ { found = 1 } END { exit !found }' "$gate" ||
        fail "${wf_gate}'s job $job does not wait for needs.plan.outputs.run"
done
grep -q 'secrets: inherit' "$gate" && fail "${wf_gate} hands its secrets to a called workflow"
# the leak step edits tracked files: a "nix develop" whose output is searched for compiler warnings must not add its own "warning: Git tree ... is dirty" to it
dirty=$(grep -n 'nix develop .*tee build\.log' "$gate" | grep -v -- '--no-warn-dirty' || true)
[ -z "$dirty" ] || fail "${wf_gate}'s build log would hold nix's dirty-tree warning: $dirty"
has "$bt" "  workflow_call:"
# a run picks its platforms: three inputs, each on unless turned off (the Gate's call and the candidate's dispatch give none, so they build all three), a job per platform that
# runs only when its input is on after a check that at least one is
for platform in linux macos windows; do
    [ "$(awk -v p="      $platform:" '$0 == p { f = 1; next } f && /default:/ { print $2; f = 0 }' "$bt" | sort -u)" = true ] || fail "${wf_build_test}'s $platform input does not default to true in both triggers"
    [ "$(grep -c "^      $platform:\$" "$bt")" = 2 ] || fail "${wf_build_test}'s $platform input is not in both workflow_call and workflow_dispatch"
    want="    if: inputs.$platform"
    [ "$platform" != linux ] || want="    if: inputs.linux || inputs.linux_arm"
    awk -v job="  $platform:" -v want="$want" '$0 == job { on = 1; next } /^  [a-z][a-z0-9-]*:$/ { on = 0 } on && /^    needs: select$/ { n = 1 } on && $0 == want { i = 1 } END { exit !(n && i) }' "$bt" ||
        fail "${wf_build_test}'s job $platform does not wait for select and run only on inputs.$platform"
done
has "$bt" "No platform is selected: turn on linux, macos or windows"
# Linux on ARM: the same Linux job on GitHub's ARM runner, off unless a run asks for it (the Gate's call does not); its artifacts carry arm64 in their names,
# and it takes no part in the appimagetool cache the release restores (the cache key does not say the architecture)
[ "$(awk '$0 == "      linux_arm:" { f = 1; next } f && /default:/ { print $2; f = 0 }' "$bt" | sort -u)" = false ] || fail "${wf_build_test}'s linux_arm input does not default to false"
[ "$(grep -c '^      linux_arm:$' "$bt")" = 2 ] || fail "${wf_build_test}'s linux_arm input is not in both workflow_call and workflow_dispatch"
has "$bt" '"runner":"ubuntu-22.04-arm"'
has "$bt" 'runs-on: ${{ matrix.runner }}'
has "$bt" 'name: spirited-drive-linux-${{ matrix.art }}'
[ "$(grep -c "if: matrix.art == ''   # the key does not say the architecture" "$bt")" = 2 ] || fail "${wf_build_test}'s ARM job shares the x86_64 appimagetool cache"
bad=$(grep -nE 'environment:|cd-data|secrets\.' "$bt" || true)
[ -z "$bad" ] || fail "${wf_build_test}, called by the Gate, holds the data's names: $bad"
has "$rel" 'sh tools/gate_release_green.sh "$GITHUB_SHA"'
awk '/^  on-main:$/ { on = 1; next } /^  [a-z][a-z0-9-]*:$/ { on = 0 } on && /actions: read/ { p = 1 } on && /gate_release_green\.sh/ { g = 1 } END { exit !(p && g) }' "$rel" ||
    fail "${wf_release}'s job on-main does not ask for the commit's green runs with 'actions: read'"

# the Nightly (nightly.yml): the only schedule of the night. gate.yml, nightly-checks.yml and validate.yml are called by it and have none of their own; each can still be run by hand
nchk=$repo/.github/workflows/${wf_nchecks}
has "$nchk" 'runner: [ubuntu-24.04, ubuntu-24.04-arm]'
has "$nchk" 'uses: ./.github/workflows/build-test.yml'
has "$nchk" 'linux_arm: true'
ngt=$repo/.github/workflows/${wf_nightly}
for f in "$gate" "$nchk" "$val"; do
    has "$f" '  workflow_call:'
    grep -v '^ *#' "$f" | grep -q '^  schedule:' && fail "$(basename "$f") has a schedule of its own: the Nightly calls it"
done
has "$ngt" 'name: Nightly'
has "$ngt" "    - cron: '23 6 * * *'"
for call in gate nightly-checks validate windows-pictures; do has "$ngt" "    uses: ./.github/workflows/$call.yml"; done
# the Windows pictures have passed some nights: no continue-on-error anywhere in windows-pictures.yml, and the night's result waits for the call (in its needs and in its loop)
wpf=$repo/.github/workflows/windows-pictures.yml
grep -v '^ *#' "$wpf" | grep -q 'continue-on-error' && fail "windows-pictures.yml has continue-on-error: its failure must turn the night red"
awk '$0 == "  result:" { on = 1; next } /^  [a-z][a-z0-9-]*:$/ { on = 0 } on && /needs: .*windows-pictures/ { n = 1 } on && /needs\.windows-pictures\.result/ { l = 1 } END { exit !(n && l) }' "$ngt" || fail "nightly.yml's result does not wait for windows-pictures (its needs and its loop)"
for call in full-gate checks validate windows-pictures; do passes "$ngt" "$call" || fail "nightly.yml's job $call does not pass CD_AGE_KEY and CD_REPO_TOKEN by name (and only them)"; done
grep -v '^ *#' "$ngt" | grep -q 'secrets: inherit' && fail "nightly.yml hands every secret to a call"
has "$ngt" '      full: true'
has "$ngt" '      leaks: true'
has "$ngt" '      slow: true'
has "$ngt" 'sh tools/gate_full_green.sh "$GITHUB_SHA"'
# the called jobs' permissions: gate.yml's jobs ask for actions: write; issues: write is the issue job's alone
awk '/^  full-gate:$/ { on = 1; next } /^  [a-z][a-z0-9-]*:$/ { on = 0 } on && /actions: write/ { f = 1 } END { exit !f }' "$ngt" || fail "nightly.yml's call of gate.yml does not grant actions: write"
[ "$(grep -v '^ *#' "$ngt" | grep -c 'issues: write')" -eq 3 ] || fail "nightly.yml grants issues: write outside its jobs issue, signal-issue and flaky"
awk '/^ *#/ { next } /^  [a-z][a-z0-9-]*:$/ { job = $1 } /issues: write/ && job != "issue:" && job != "signal-issue:" && job != "flaky:" { f = 1 } END { exit f }' "$ngt" || fail "nightly.yml grants issues: write outside its jobs issue, signal-issue and flaky"
# the job flaky: after the jobs that retry (full-gate, checks, validate), whatever they ended in, it opens the issues of the tests that passed on a second try (tools/flaky_issue.sh);
# no CD data, out of result (it holds nothing)
flk=$(awk '/^  flaky:$/ { on = 1; print; next } /^  [a-z][a-z0-9-]*:$/ { on = 0 } on' "$ngt")
[ -n "$flk" ] || fail "nightly.yml has no job flaky"
for want in 'needs: [plan, full-gate, checks, validate]' 'always()' 'checks: read' 'actions: read' 'run: sh tools/flaky_issue.sh' 'RUN_ID: ${{ github.run_id }}'; do
    case $flk in *"$want"*) ;; *) fail "nightly.yml's job flaky has no '$want'" ;; esac
done
case $flk in *cd-data*|*CD_AGE_KEY*) fail "nightly.yml's job flaky takes the CD data: it reads warnings only" ;; esac
awk '$0 == "  result:" { on = 1; next } /^  [a-z][a-z0-9-]*:$/ { on = 0 } on && /needs:.*flaky|needs\.flaky/ { f = 1 } END { exit f }' "$ngt" || fail "nightly.yml's result waits for the job flaky: it holds nothing"
# the jobs signal (Linux) and signal-macos (both Macs): the tests labelled signal alone (ctest -L), release with the CD data (the environment, the action first, original/ deleted in an
# always() step, ctest's own lines), continue-on-error and out of result (a red one holds nothing); a red one opens its own issue (signal-issue: on main, scheduled or by hand, KIND: signal)
for job in signal signal-macos; do
    sig=$(awk -v j="  $job:" '$0 == j { on = 1; print; next } /^  [a-z][a-z0-9-]*:$/ { on = 0 } on' "$ngt")
    [ -n "$sig" ] || fail "nightly.yml has no job $job"
    case $sig in *"ctest --test-dir build -L '^signal\$'"*) ;; *) fail "nightly.yml's job $job does not run the tests labelled signal alone" ;; esac
    printf '%s\n' "$sig" | grep -qE '^    continue-on-error: true$' || fail "nightly.yml's job $job has no continue-on-error: true"
    printf '%s\n' "$sig" | awk '/name: Test \(the signal ones\)/ { on = 1; next } on && /^      - / { exit } on && /^        timeout-minutes: ([0-9]+|\$\{\{ .* \}\})$/ { f = 1 } END { exit !f }' || fail "nightly.yml's job $job has no step limit on its test: a job that runs out would open no issue"
    printf '%s\n' "$sig" | grep -qF 'environment: cd-data' || fail "nightly.yml's job $job does not take the environment cd-data"
    printf '%s\n' "$sig" | awk '/uses: .\/.github\/actions\/cd-data/ { c = 1 } /uses: / && !/actions\/checkout|actions\/cd-data/ { if (!c) exit 1 }' || fail "nightly.yml's job $job runs a third-party action before the step that holds the key"
    printf '%s\n' "$sig" | grep -v '^ *#' | grep -qE 'upload-artifact|actions/cache/save|--output-on-failure|-VV?( |$)|CTEST_OUTPUT_ON_FAILURE|LastTest' && fail "nightly.yml's job $job uploads, saves a cache or prints test output: the repository is public"
    printf '%s\n' "$sig" | awk '/name: Delete the CD data/ { on = 1 } on && /if: always\(\)/ { a = 1 } on && /rm -rf .*GITHUB_WORKSPACE.*\/original/ { r = 1 } END { exit !(a && r) }' || fail "nightly.yml's job $job does not delete original/ in a step that always runs"
    printf '%s\n' "$sig" | grep -qE '^    if: needs.plan.outputs.(run|macs_any) == .true.$' || fail "nightly.yml's job $job does not follow the plan (it would run on a night the plan leaves out)"
    printf '%s\n' "$sig" | awk '/name: Red$/ { on = 1; next } on && /^      - / { exit } on && /^        if: failure\(\) \|\| cancelled\(\)( |$)/ { f = 1 } END { exit !f }' || fail "nightly.yml's job $job does not mark itself red when it is cut short (cancelled): a job that runs out would open no issue"
done
awk '$0 == "  result:" { on = 1; next } /^  [a-z][a-z0-9-]*:$/ { on = 0 } on && /needs:.*signal|needs\.signal/ { f = 1 } END { exit f }' "$ngt" || fail "nightly.yml's result waits for a signal job: a red signal run must hold nothing"
# the job names carry the machine words (tools/test_pass_rate.sh reads them): linux, and macos or mac-intel on the two Macs (Apple Silicon, Intel)
grep -qE '^    name: nightly · signal · linux( |$)' "$ngt" || fail "nightly.yml's job signal does not say linux in its name"
sim=$(awk '$0 == "  signal-macos:" { on = 1; print; next } /^  [a-z][a-z0-9-]*:$/ { on = 0 } on' "$ngt")
for want in "if: needs.plan.outputs.macs_any == 'true'" 'matrix: ${{ fromJSON(needs.plan.outputs.macs) }}' 'name: nightly · signal · ${{ matrix.machine }}' 'runs-on: ${{ matrix.runner }}' 'fail-fast: false' \
            "red_macos: \${{ matrix.machine == 'macos' && steps.red.outputs.red || '' }}" "red_mac_intel: \${{ matrix.machine == 'mac-intel' && steps.red.outputs.red || '' }}" 'sysctl -n hw.ncpu'; do
    case $sim in *"$want"*) ;; *) fail "nightly.yml's job signal-macos has no '$want'" ;; esac
done
# the plan chooses the Macs (tools/signal_macs.sh, tested in gate_nightly_plan.sh: Intel weekly) and passes them on; a night by hand can ask for Intel
pln=$(awk '$0 == "  plan:" { on = 1; print; next } /^  [a-z][a-z0-9-]*:$/ { on = 0 } on' "$ngt")
for want in 'macs: ${{ steps.plan.outputs.macs }}' 'macs_any: ${{ steps.plan.outputs.any }}' 'INTEL: ${{ inputs.intel }}' 'RUN=$run INTEL_DONE=$intel_done sh tools/signal_macs.sh >> "${GITHUB_OUTPUT:?}"'; do
    case $pln in *"$want"*) ;; *) fail "nightly.yml's plan has no '$want': it chooses the signal job's Macs" ;; esac
done
grep -qE '^      intel:$' "$ngt" || fail "nightly.yml has no input intel (a night by hand on the Intel Mac too)"
# signal-issue: one issue for the three machines, opened when any is red, naming the red ones (RED_MACHINES)
sis=$(awk '$0 == "  signal-issue:" { on = 1; print; next } /^  [a-z][a-z0-9-]*:$/ { on = 0 } on' "$ngt")
for want in 'needs: [signal, signal-macos]' "github.ref == 'refs/heads/main'" "needs.signal.outputs.red == 'true'" "needs.signal-macos.outputs.red_macos == 'true'" \
            "needs.signal-macos.outputs.red_mac_intel == 'true'" 'RED_MACHINES:' 'KIND: signal' 'run: sh tools/red_issue.sh'; do
    case $sis in *"$want"*) ;; *) fail "nightly.yml's job signal-issue has no '$want': it must open the signal issue when any machine's signal job is red" ;; esac
done
awk '/^  issue:$/ { on = 1; next } /^  [a-z][a-z0-9-]*:$/ { on = 0 } on && /needs: \[result\]/ { n = 1 } on && /github.ref == .refs\/heads\/main./ { s = 1 } on && /needs.result.result == .failure/ { f = 1 } on && /issues: write/ { w = 1 } on && /KIND: nightly/ { k = 1 } on && /tools\/red_issue.sh/ { t = 1 } END { exit !(n && s && f && w && k && t) }' "$ngt" || \
    fail "nightly.yml's job issue does not open the issue when the night fails (needs: [result], on main (scheduled or by hand), failure or cancelled, issues: write, KIND: nightly, tools/red_issue.sh)"
# a night by hand on main opens its issues too: the schedule does nothing on a day that already had a Nightly, so a schedule-only issue job would never open one for it
for job in issue signal-issue; do
    awk -v j="  $job:" '$0 == j { on = 1; next } /^  [a-z][a-z0-9-]*:$/ { on = 0 } on && /^    if: .*event_name == .schedule./ { f = 1 } END { exit f }' "$ngt" || fail "nightly.yml's job $job opens its issue on scheduled nights only: a night by hand on main is left without one"
done
[ "$(grep -c 'night-report' "$gate")" -eq 0 ] || fail "gate.yml still has the night-report job: the Nightly's issue job does it for the whole night"
# Candidate (candidate.yml): every 4 hours (and by hand) calls PR (linux_only) and Validate on main's head (tools/gate_release_green.sh counts its green run for both); one run at a time, and the run in progress is never cancelled
# (a landing every half hour would cancel every Validate before it ends), only the newest waiting push runs next
cand=$repo/.github/workflows/$(name candidate_workflow)
awk '/^on:$/ { on = 1; next } /^[a-z]/ { on = 0 } on && /^  schedule:$/ { s = 1 } on && /^    - cron: .17 \*\/4 \* \* \*./ { c = 1 } on && /^  workflow_dispatch:/ { d = 1 } END { exit !(s && c && d) }' "$cand" ||
    fail "candidate.yml does not run every 4 hours and by hand"
grep -vE '^ *#' "$cand" | grep -qE '^  (push|pull_request|pull_request_target|merge_group|workflow_run):' && fail "candidate.yml runs on an event other than its schedule or by hand (the owner chose no push trigger)"
# its plan (tools/candidate_plan.sh, tests/candidate_plan.sh): a scheduled run with nothing to do (main has not moved, the Macs are busy) cancels itself, and fails if the cancel does not come:
# a skipped Candidate would be green, and a release counts a green one. Both calls wait for the plan
awk '/^  plan:$/ { on = 1; next } /^  [a-z][a-z0-9-]*:$/ { on = 0 } on && /run: sh tools\/candidate_plan.sh >> "\$\{GITHUB_OUTPUT:\?\}"/ { p = 1 } on && /if: steps.plan.outputs.run != .true./ { i = 1 } on && /gh run cancel "\$RUN_ID"/ { c = 1 } c && on && /^ +exit 1$/ { e = 1 } END { exit !(p && i && c && e) }' "$cand" ||
    fail "candidate.yml's plan does not run tools/candidate_plan.sh, or a run with nothing to do does not cancel itself and fail"
for job in checks validate release-wait; do
    awk -v job="  $job:" '$0 == job { on = 1; next } /^  [a-z][a-z0-9-]*:$/ { on = 0 } on && /^    needs: .*plan/ { n = 1 } on && /^    if: needs.plan.outputs.run == .true.$/ { i = 1 } END { exit !(n && i) }' "$cand" ||
        fail "candidate.yml's $job does not wait for the plan, or runs on more than its plan's run=true"
done
awk '/^  checks:$/ { on = 1; next } /^  [a-z][a-z0-9-]*:$/ { on = 0 } on && /^      linux_only: true$/ { f = 1 } END { exit !f }' "$cand" || fail "candidate.yml does not call ${wf_checks} with linux_only (Windows and macOS are Validate's)"
has "$chk" "      linux_only:"
[ "$(grep -v '^ *#' "$chk" | grep -c '!inputs.linux_only')" -eq 2 ] || fail "${wf_checks}'s macos and windows do not both skip on linux_only"
has "$chk" "          LINUX_ONLY: \${{ inputs.linux_only }}"
awk '/^concurrency:$/ { on = 1; next } /^[a-z]/ { on = 0 } on && /^  group: candidate$/ { g = 1 } on && /^  cancel-in-progress: false/ { c = 1 } END { exit !(g && c) }' "$cand" ||
    fail "candidate.yml's concurrency is not the group candidate with cancel-in-progress: false (cancelling the run in progress lets no run finish on a busy day)"
has "$cand" "    uses: ./.github/workflows/${wf_checks}"
has "$cand" "    uses: ./.github/workflows/${wf_validate}"
has "$chk" "  workflow_call:"
passes "$cand" validate || fail "candidate.yml's call of Validate does not pass CD_AGE_KEY and CD_REPO_TOKEN by name (and only them)"
awk '/^  checks:$/ { on = 1; next } /^  [a-z][a-z0-9-]*:$/ { on = 0 } on && /secrets/ { s = 1 } END { exit s }' "$cand" || fail "candidate.yml hands secrets to its call of ${wf_checks} (a pull request's workflow)"
grep -v '^ *#' "$cand" | grep -q 'secrets: inherit' && fail "candidate.yml hands every secret to a call"
awk '/^  validate:$/ { on = 1; next } /^  [a-z][a-z0-9-]*:$/ { on = 0 } on && /^      slow: false$/ { f = 1 } END { exit !f }' "$cand" || fail "candidate.yml does not pass slow: false to Validate (its default when called is on: the long net_* scripts are the Nightly's)"
awk '/^  validate:$/ { on = 1; next } /^  [a-z][a-z0-9-]*:$/ { on = 0 } on && /actions: read/ { f = 1 } END { exit !f }' "$cand" || fail "candidate.yml's call of Validate does not grant actions: read (its plan lists runs)"
awk '/^  checks:$/ { on = 1; next } /^  [a-z][a-z0-9-]*:$/ { on = 0 } on && /pull-requests: read/ { f = 1 } END { exit !f }' "$cand" || fail "candidate.yml's call of ${wf_checks} does not grant pull-requests: read (its job changes asks for it)"
[ "$(grep -vE '^ *#' "$cand" | grep -c 'write')" -eq 1 ] && awk '/^  plan:$/ { on = 1; next } /^  [a-z][a-z0-9-]*:$/ { on = 0 } on && /^      actions: write/ { f = 1 } END { exit !f }' "$cand" ||
    fail "candidate.yml grants a write permission other than its plan's actions: write (to cancel its own run)"
# Validate waits while a release runs (the Macs are the signed build's), never skips: a skipped call would leave the run green with no macOS (tools/release_wait.sh, tests/release_wait.sh)
awk '/^  validate:$/ { on = 1; next } /^  [a-z][a-z0-9-]*:$/ { on = 0 } on && /^    needs: \[plan, release-wait\]$/ { n = 1 } on && /^    if:/ { c++ } on && /^    if: needs.plan.outputs.run == .true.$/ { i = 1 } END { exit !(n && i && c == 1) }' "$cand" ||
    fail "candidate.yml's Validate does not wait for the plan and the job release-wait, or has an if: other than the plan's (a skipped Validate leaves the Candidate green with no macOS)"
awk '/^  release-wait:$/ { on = 1; next } /^  [a-z][a-z0-9-]*:$/ { on = 0 } on && /run: sh tools\/release_wait.sh/ { w = 1 } on && /continue-on-error/ { c = 1 } END { exit !(w && !c) }' "$cand" ||
    fail "candidate.yml's release-wait does not run tools/release_wait.sh, or goes on past an error"

# Flaky (flaky.yml): the end of a queue run, of a Validate run by hand or of a Candidate starts it (workflow_run, whatever the run ended in); it opens or updates the issues of the tests that passed on a
# second try (tools/flaky_issue.sh). The jobs that hold the CD's data never get issues: write: a called workflow cannot have more than its caller grants, and Validate is called by the Nightly and the Candidate
flk_wf=$repo/.github/workflows/$(name flaky_workflow)
has "$flk_wf" "  workflow_run:"
has "$flk_wf" "    types: [completed]"
has "$flk_wf" "    workflows: [Queue, Validate, Candidate]"
for f in "$repo/.github/workflows/${wf_queue}" "$repo/.github/workflows/${wf_validate}"; do
    n=$(sed -n 's/^name: //p' "$f")
    case ", Queue, Validate, Candidate," in *", $n,"*) ;; *) fail "flaky.yml's workflow_run does not name $(basename "$f")'s name: $n" ;; esac
    grep -vE '^ *#' "$f" | grep -qF 'issues: write' && fail "$(basename "$f") grants issues: write: flaky.yml opens the flaky issues"
done
[ ! -f "$repo/.github/workflows/candidate.yml" ] || [ "$(sed -n 's/^name: //p' "$repo/.github/workflows/candidate.yml")" = Candidate ] || fail "candidate.yml's name: is not Candidate, which flaky.yml's workflow_run names"
[ "$(grep -vE '^ *#' "$flk_wf" | grep -c 'write')" -eq 1 ] || fail "flaky.yml grants a write permission other than issues: write"
for want in 'issues: write' 'checks: read' 'actions: read' 'persist-credentials: false' 'RUN_ID: ${{ github.event.workflow_run.id }}' 'run: sh tools/flaky_issue.sh' \
    "if: github.event.workflow_run.head_repository.full_name == github.repository"; do
    has "$flk_wf" "$want"
done
grep -vE '^ *#' "$flk_wf" | grep -qE 'cd-data|CD_AGE_KEY|CD_REPO_TOKEN|secrets\.|ref:|head_sha|head_branch' && fail "flaky.yml takes the CD data or checks out the finished run's code: it reads warnings only, with main's script"

# A job that calls a workflow grants every permission that workflow's jobs ask for, and those of the workflows it calls in turn: GitHub checks it before any job
# starts, even for a job its `if` would skip, and the run ends in startup_failure with no job (Candidate's call of pr.yml lacked owner-ok's issues: read)
# wf_perms FILE: "JOB SCOPE LEVEL" for each grant (JOB - for the workflow's own), "JOB uses CALLED.yml" for each call
wf_perms() {
    awk '/^jobs:/ { jobs = 1; next }
         !jobs && /^permissions:/ { top = 1; next }
         !jobs && top && /^  [a-z-]+: *(read|write|none)/ { sub(/:$/, "", $1); print "- " $1 " " $2; next }
         !jobs && /^[a-z]/ { top = 0 }
         jobs && /^  [A-Za-z0-9_-]+:[[:space:]]*(#.*)?$/ { job = $1; sub(/:$/, "", job); perm = 0; next }
         jobs && /^    permissions:/ { perm = 1; next }
         jobs && perm && /^      [a-z-]+: *(read|write|none)/ { sub(/:$/, "", $1); print job " " $1 " " $2; next }
         jobs && /^    [a-z]/ { perm = 0 }
         jobs && /^    uses: \.\/\.github\/workflows\// { u = $2; sub(/.*\//, "", u); print job " uses " u }' "$1"
}
# wf_asks FILE [DEPTH]: "SCOPE LEVEL" for each permission any job of FILE asks for, its own or a called workflow's
wf_asks() {
    wf_perms "$1" | while read -r job scope level; do
        if [ "$scope" = uses ]; then
            [ "${2:-0}" -lt 4 ] && wf_asks "$(dirname "$1")/$level" $((${2:-0} + 1))
        else
            echo "$scope $level"
        fi
    done
}
level_rank() { case $1 in write) echo 2 ;; read) echo 1 ;; *) echo 0 ;; esac; }
short=$(for wf in "$repo"/.github/workflows/*.yml; do
    wf_perms "$wf" | while read -r job scope called; do
        [ "$scope" = uses ] || continue
        grants=$(wf_perms "$wf" | awk -v j="$job" '$1 == j && $2 != "uses" { print $2 " " $3 }')
        [ -n "$grants" ] || grants=$(wf_perms "$wf" | awk '$1 == "-" { print $2 " " $3 }')
        wf_asks "$(dirname "$wf")/$called" | sort -u | while read -r want level; do
            have=$(echo "$grants" | awk -v s="$want" '$1 == s { print $2 }')
            [ "$(level_rank "${have:-none}")" -ge "$(level_rank "$level")" ] ||
                echo "$(basename "$wf")'s job $job calls $called without $want: $level, which a job there asks for (the run would end in startup_failure)"
        done
    done
done)
# the loops above are pipelines (subshells): their findings are failed here
[ -z "$short" ] || while IFS= read -r line; do fail "$line"; done <<EOF
$short
EOF
gn_done workflows
