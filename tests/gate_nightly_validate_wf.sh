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
has "$val" 'SLOW: ${{ inputs.slow }}'   # the plan's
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
# its job mac: the tests labelled signal stay out in every run (the Nightly's job signal runs them), and the shards balance on the costs less them; the old skip lists are gone
mac=$(awk '/^  mac:$/ { on = 1; print; next } /^  [a-z][a-z0-9-]*:$/ { on = 0 } on' "$val")
case $mac in *"ctest --test-dir build -I \"\$select\" -LE '^signal\$'"*) ;; *) fail "validate.yml's mac does not leave out the tests labelled signal" ;; esac
case $mac in *"ctest --test-dir build -N -L '^signal\$' | sh tools/ci_slow_costs.sh"*) ;; *) fail "validate.yml's mac does not balance its shards on the costs less the signal tests" ;; esac
for f in .github/workflows/${wf_validate} .github/workflows/${wf_gate}; do
    grep -v '^ *#' "$repo/$f" | grep -qE 'queue-skip-macos-asan|macos-skip.txt|SLOW" != true' && fail "$f still reads a skip list or changes its tests on slow: the label signal replaces them"
done
[ ! -e "$repo/tests/ci/macos-skip.txt" ] && [ ! -e "$repo/tests/ci/queue-skip-macos-asan.txt" ] || fail "a skip list the label signal replaced is back in tests/ci"
# pr.yml's test steps (Linux, macOS, Windows) leave them out too: a pull request and Candidate (which calls it) are blocking runs
[ "$(grep -v '^ *#' "$chk" | grep -c "ctest --test-dir build -LE '^signal\$' ")" -eq 3 ] || fail "${wf_checks}'s three test steps (linux, macos, windows) do not all leave out the tests labelled signal"
[ "$(grep -v '^ *#' "$chk" | grep -E 'ctest --test-dir build' | grep -vcF -e "-LE '^signal\$'" -e '-N ' -e '-L docs')" -eq 0 ] || fail "${wf_checks} has a ctest run that does not leave out the tests labelled signal"
# gate.yml's blocking test steps (Linux, macOS) leave out the signal tests too
has "$gate" "ctest --test-dir build -I \"\$select\" -LE '^signal\$'"
has "$gate" 'nix develop -c ctest --test-dir build -I "$select" -LE "^($out)\$"'
has "$gate" '          out=signal'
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

# windows-cd: the tests labelled signal stay out (the Macs' rule), and the tests of tests/ci/windows-skip.txt, in every run; each skipped name has a reason there
case $wcd in *'tools/ci_queue_skip.sh tests/ci/windows-skip.txt'*) ;; *) fail "validate.yml's windows-cd does not skip the tests of tests/ci/windows-skip.txt" ;; esac
case $wcd in *"set -- -I \"\$select\" -LE '^signal\$'"*) ;; *) fail "validate.yml's windows-cd does not leave out the tests labelled signal" ;; esac
# windows-cd runs in 3 shards balanced by the Windows times (tests/ci/costs-windows.txt); a red shard does not cancel the others
printf '%s\n' "$wcd" | grep -qF 'shard: [1, 2, 3]' || fail "validate.yml's windows-cd is not a matrix of 3 shards"
printf '%s\n' "$wcd" | grep -qF 'fail-fast: false' || fail "validate.yml's windows-cd lets a red shard cancel the others"
case $wcd in *'tools/ci_queue_skip.sh tests/ci/windows-skip.txt tests/ci/costs-windows.txt'*) ;; *) fail "validate.yml's windows-cd does not take the skipped tests out of the Windows costs" ;; esac
case $wcd in *'tools/ci_shards.py tests.json "$RUNNER_TEMP/costs-windows.txt" 3 ${{ matrix.shard }}'*) ;; *) fail "validate.yml's windows-cd does not pick its shard by the Windows costs" ;; esac
[ -s "$repo/tests/ci/costs-windows.txt" ] || fail "tests/ci/costs-windows.txt is missing"
case $wcd in *'-E "$skip"'*) ;; *) fail "validate.yml's windows-cd does not pass the skipped tests to ctest with -E" ;; esac
# the list may be empty (a Windows runner passes every test); a name in it needs its reason
[ "$(grep -c "^#" "$repo/tests/ci/windows-skip.txt")" -ge 2 ] || fail "tests/ci/windows-skip.txt has no note on what it is for"

# the Studio's tests warn only where a release is decided: the Candidate asks for it, a pull request never does, and every ctest run of Validate and PR goes through
# tools/ctest_studio.sh (which runs the command as given unless STUDIO_WARN is true); flaky.yml opens the issue of a red one once the run ends
cand=$repo/.github/workflows/${wf_cand}
[ "$(grep -c '^      studio_warn: true$' "$cand")" -eq 2 ] || fail "${wf_cand} does not ask both PR and Validate to only warn on a red Studio test"
has "$repo/.github/workflows/$(name flaky_workflow)" 'run: sh tools/studio_red_issue.sh'   # not a job of the Candidate's: it keeps no issues: write, and an issue that fails turns no run red
[ "$(grep -c '^      studio_warn:$' "$val")" -eq 2 ] || fail "${wf_validate} does not take studio_warn by hand and when called"
[ "$(grep -c '^      studio_warn:$' "$chk")" -eq 2 ] || fail "${wf_checks} does not take studio_warn by hand and when called"
for f in "$val" "$chk"; do
    runs=$(grep -v '^ *#' "$f" | grep -E 'ctest --test-dir build ' | grep -v -e ' -N ' -e ' --show-only' -e '-L docs')
    [ "$(printf '%s\n' "$runs" | grep -c .)" -eq 3 ] || fail "$(basename "$f") no longer has 3 test runs: check that each goes through tools/ctest_studio.sh"
    [ "$(printf '%s\n' "$runs" | grep -vc 'sh tools/ctest_studio.sh ')" -eq 0 ] || fail "$(basename "$f") has a test run that does not go through tools/ctest_studio.sh"
    [ "$(grep -c '^      STUDIO_WARN: \${{ inputs.studio_warn }}$' "$f")" -eq 3 ] || fail "$(basename "$f")'s three test jobs do not all take STUDIO_WARN from the input"
done

gn_done validate_wf
