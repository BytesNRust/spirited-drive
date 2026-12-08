#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Validate.yml's and windows-pictures.yml's shapes (their triggers, the CD data, the job windows-cd)
# The shared part (the made-up gh's, the CI's names, fail()) is tests/gate_nightly_lib.sh; the other topics of the nightly full Gate's scripts are tests/gate_nightly_*.sh.
# usage: gate_nightly_validate_wf.sh REPO
set -u
repo=${1:?usage: gate_nightly_validate_wf.sh REPO}
. "$repo/tests/gate_nightly_lib.sh"
# windows-pictures.yml: called by the Nightly, and by hand (workflow_dispatch, on main), the CD data from the environment cd-data and its action first, nothing uploaded, nothing printed but the checks' own lines,
# the CD data deleted in a step that always runs, no job named gate
wp=$repo/.github/workflows/windows-pictures.yml
[ -f "$wp" ] || fail "no .github/workflows/windows-pictures.yml"
has "$wp" 'name: Windows pictures'
has "$wp" '  workflow_call:'
has "$wp" '  workflow_dispatch:'
[ "$(grep -v '^ *#' "$wp" | grep -cE '^  (push|pull_request|pull_request_target|merge_group|schedule):')" -eq 0 ] || fail "windows-pictures.yml has a trigger beyond the call and the hand run: it must never run on a pull request (the CD data)"
has "$wp" 'environment: cd-data'
has "$wp" 'runs-on: windows-2025'
has "$wp" 'uses: ./.github/actions/cd-data'
awk '/uses: .\/.github\/actions\/cd-data/ { c = 1 } /msys2\/setup-msys2/ { if (!c) exit 1 }' "$wp" || fail "windows-pictures.yml runs a third-party action before the step that holds the key"
grep -v '^ *#' "$wp" | grep -qE 'upload-artifact|actions/cache/save|--output-on-failure|ctest|-VV|CTEST_OUTPUT_ON_FAILURE' && fail "windows-pictures.yml uploads, saves a cache or prints test output: the repository is public"
awk '/name: Delete the CD data/ { on = 1 } on && /if: always\(\)/ { a = 1 } on && /rm -rf .*GITHUB_WORKSPACE.*\/original/ { r = 1 } END { exit !(a && r) }' "$wp" || fail "windows-pictures.yml does not delete original/ in a step that always runs"
has "$wp" 'sh tools/gate_pictures.sh '
[ "$(grep -cE '^  gate:|name: gate$' "$wp")" -eq 0 ] || fail "windows-pictures.yml has a job named gate: main's required check is ${wf_gate}'s"

# validate.yml: by hand only, the plan decides, `slow` is off by default, the Macs run the CD's tests in 2 shards, Windows builds and tests, and `result` sums them up; no job is named gate
val=$repo/.github/workflows/${wf_validate}
[ -f "$val" ] || fail "no .github/workflows/${wf_validate}"
has "$val" 'name: Validate'
has "$val" "run-name: \${{ inputs.slow && '${t_validate_slow}' || 'Validate' }}"
has "$val" 'SLOW: ${{ inputs.slow }}'
has "$val" 'workflow_dispatch:'
has "$val" 'workflow_call:'
has "$val" 'group: validate-${{ github.event_name }}-${{ github.sha }}'
awk '/^  workflow_call:$/ { on = 1 } on && /default: true/ { f = 1 } END { exit !f }' "$val" || fail "${wf_validate}'s call from the Nightly does not have slow on by default"
[ "$(grep -v '^ *#' "$val" | grep -cE '^  (push|pull_request|pull_request_target|merge_group|schedule):')" -eq 0 ] || fail "${wf_validate} starts on an event other than a run by hand"
awk '/^      slow:$/ { on = 1 } on && /default: false/ { f = 1 } END { exit !f }' "$val" || fail "${wf_validate}'s slow input is not off by default"
has "$val" 'sh tools/validate_plan.sh >> "${GITHUB_OUTPUT:?}"'
has "$val" "if: needs.plan.outputs.run == 'true'"
has "$val" 'shard: [1, 2]'
has "$val" 'environment: cd-data'
has "$val" 'runs-on: windows-2025'
has "$val" 'name: validate · result'
has "$val" 'sh tools/ci_queue_skip.sh tests/ci/queue-skip-macos-asan.txt'
# its job mac: the tests of tests/ci/macos-skip.txt stay out always, with or without slow (read before the `slow` test), and the list says why
mac=$(awk '/^  mac:$/ { on = 1; print; next } /^  [a-z][a-z0-9-]*:$/ { on = 0 } on' "$val")
awk '/tests\/ci\/macos-skip.txt/ { m = NR } /if \[ "\$SLOW" != true \]/ { s = NR } END { exit !(m && s && m < s) }' <<EOF || fail "validate.yml's mac does not skip the tests of tests/ci/macos-skip.txt in every run"
$mac
EOF
[ "$(grep -c "^#" "$repo/tests/ci/macos-skip.txt")" -ge 2 ] || fail "tests/ci/macos-skip.txt has no note on what it is for"
[ "$(grep -cE '^  gate:|name: gate$' "$val")" -eq 0 ] || fail "${wf_validate} has a job named gate: main's required check is ${wf_gate}'s"

# its job windows-cd has the CD's data: the environment cd-data and the action first, no upload, no test output, no cache save, original/ deleted in an always() step, ctest's own lines
wcd=$(awk '/^  windows-cd:$/ { on = 1; print; next } /^  [a-z][a-z0-9-]*:$/ { on = 0 } on' "$val")
[ -n "$wcd" ] || fail "validate.yml has no job windows-cd"
printf '%s\n' "$wcd" | grep -qF 'environment: cd-data' || fail "validate.yml's windows-cd does not take the environment cd-data"
printf '%s\n' "$wcd" | grep -qF 'uses: ./.github/actions/cd-data' || fail "validate.yml's windows-cd does not use the action cd-data"
printf '%s\n' "$wcd" | awk '/uses: .\/.github\/actions\/cd-data/ { c = 1 } /msys2\/setup-msys2/ { if (!c) exit 1 }' || fail "validate.yml's windows-cd runs a third-party action before the step that holds the key"
printf '%s\n' "$wcd" | grep -v '^ *#' | grep -qE 'upload-artifact|actions/cache/save|--output-on-failure|-VV?( |$)|CTEST_OUTPUT_ON_FAILURE|LastTest' && fail "validate.yml's windows-cd uploads, saves a cache or prints test output: the repository is public"
printf '%s\n' "$wcd" | awk '/name: Delete the CD data/ { on = 1 } on && /if: always\(\)/ { a = 1 } on && /rm -rf .*GITHUB_WORKSPACE.*\/original/ { r = 1 } END { exit !(a && r) }' || fail "validate.yml's windows-cd does not delete original/ in a step that always runs"
case $wcd in *'sh tools/ci_skipped_parts.sh build tests/ci/skipped-parts.txt windows'*) ;; *) fail "validate.yml's windows-cd does not check the skipped parts" ;; esac
# windows-cd is part of `result` (a red one turns the Validate run red), and has no continue-on-error: that would hide it
awk '/^  result:$/ { on = 1; next } /^  [a-z][a-z0-9-]*:$/ { on = 0 } on && /needs:.*windows-cd/ { f = 1 } END { exit !f }' "$val" || fail "validate.yml's result does not wait for windows-cd"
awk '/^  result:$/ { on = 1; next } /^  [a-z][a-z0-9-]*:$/ { on = 0 } on && /needs\.windows-cd\.result.*= success/ { f = 1 } END { exit !f }' "$val" || fail "validate.yml's result does not require windows-cd to be green"
awk '/^  result:$/ { on = 1; next } /^  [a-z][a-z0-9-]*:$/ { on = 0 } on && /needs\.windows-cd\.result.*= skipped/ { f = 1 } END { exit !f }' "$val" || fail "validate.yml's result does not expect windows-cd skipped when the plan skips the jobs"
printf '%s\n' "$wcd" | grep -qE '^    continue-on-error:' && fail "validate.yml's windows-cd has continue-on-error: it is in result, so a red one must show"

# windows-cd: the long net_* scripts stay out unless `slow` (the Macs' rule), and the tests of tests/ci/windows-skip.txt always, in every run; each skipped name has a reason there
case $wcd in *'tools/ci_queue_skip.sh tests/ci/windows-skip.txt'*) ;; *) fail "validate.yml's windows-cd does not skip the tests of tests/ci/windows-skip.txt" ;; esac
case $wcd in *'tools/ci_queue_skip.sh tests/ci/queue-skip-macos-asan.txt'*) ;; *) fail "validate.yml's windows-cd does not skip the long net_* scripts of tests/ci/queue-skip-macos-asan.txt without slow" ;; esac
case $wcd in *'-E "$skip"'*) ;; *) fail "validate.yml's windows-cd does not pass the skipped tests to ctest with -E" ;; esac
awk '/windows-skip.txt/ { w = NR } /if \[ "\$SLOW" != true \]/ { s = NR } /queue-skip-macos-asan.txt/ { q = NR } END { exit !(w && s && q && w < s && s < q) }' <<EOF || fail "validate.yml's windows-cd skips the long scripts of the queue's list outside the test for no slow, or the Windows list after it"
$wcd
EOF
# the list may be empty (a Windows runner passes every test); a name in it needs its reason
[ "$(grep -c "^#" "$repo/tests/ci/windows-skip.txt")" -ge 2 ] || fail "tests/ci/windows-skip.txt has no note on what it is for"

gn_done validate_wf
