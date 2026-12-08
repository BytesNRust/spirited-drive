#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The label slow: gate.yml's use of it, ci_slow_costs.sh, ci_queue_skip.sh and CMakeLists.txt's label
# The shared part (the made-up gh's, the CI's names, fail()) is tests/gate_nightly_lib.sh; the other topics of the nightly full Gate's scripts are tests/gate_nightly_*.sh.
# usage: gate_nightly_slow.sh REPO
set -u
repo=${1:?usage: gate_nightly_slow.sh REPO}
. "$repo/tests/gate_nightly_lib.sh"
# gate.yml's Linux shards (release and ASan) leave out the tests labelled slow (tests/ci/costs-release.txt, 50 s and more) in a queue group that does not touch the network (the plan's slow output), and
# never otherwise; the skip list is no longer gate.yml's (nor its macOS job's, which never skips)
[ "$(grep -v '^ *#' "$gate" | grep -c 'queue-skip-macos-asan')" -eq 0 ] || fail "${wf_gate} still names the skip list"
has "$gate" 'slow: ${{ steps.plan.outputs.slow }}'
has "$gate" 'if [ "${{ github.event_name }}" = merge_group ] && [ "${{ needs.plan.outputs.slow }}" != true ]; then'
has "$gate" "            out='signal|slow'"
has "$gate" 'ctest --test-dir build -N -L "^($out)\$" | sh tools/ci_slow_costs.sh'
has "$gate" '-LE "^($out)\$"'
# the Linux shards come from the plan (8 sanitizer shards in a queue group, 5 release + 12 sanitizer otherwise), and the build's flags from a step, not from the matrix
has "$gate" 'matrix: ${{ fromJSON(needs.plan.outputs.matrix'
has "$gate" 'matrix: ${{ steps.plan.outputs.matrix }}'
has "$gate" 'flags=(-DCMAKE_BUILD_TYPE=Release)'
has "$gate" '"${flags[@]}"'
awk '/^  test:$/ { on = 1; next } /^  [a-z][a-z0-9-]*:$/ { on = 0 } on && /matrix\.cmake/ { f = 1 } END { exit f }' "$gate" || fail "${wf_gate}'s job test still reads matrix.cmake"
awk '/^  test:$/ { on = 1; next } /^  [a-z][a-z0-9-]*:$/ { on = 0 } on && /ci_slow_costs/ { f = 1 } END { exit !f }' "$gate" || fail "${wf_gate}'s job test does not use the slow label"
# the helper: the costs less the tests the label names, the notes kept
printf '10 a_one\n20 net_a\n# note\n30 net_b-1\n' > "$work/costs_s"
printf '  Test #1: net_a\n  Test  #22: net_b-1\n\nTotal Tests: 2\n' | sh "$repo/tools/ci_slow_costs.sh" "$work/costs_s" "$work/costs.slow" || fail "ci_slow_costs.sh failed"
[ "$(cat "$work/costs.slow")" = "$(printf '10 a_one\n# note')" ] || fail "ci_slow_costs.sh left these costs: $(cat "$work/costs.slow")"
[ "$(grep -v '^ *#' "$mac" | grep -c 'queue-skip-macos-asan')" -eq 0 ] || fail "${wf_main} runs no test, so it has no skip list"
# the helper: the regex of the names, the costs less them (a comment kept), nothing for an empty list, a refusal for a name that is a pattern
printf '10 a_one\n20 net_b\n# note\n30 net_c\n' > "$work/costs"
printf '# a note\nnet_b\n\nnet_c\n' > "$work/list"
out=$(sh "$repo/tools/ci_queue_skip.sh" "$work/list" "$work/costs" "$work/costs.out")
[ "$out" = '^(net_b|net_c)$' ] || fail "ci_queue_skip.sh printed '$out'"
[ "$(cat "$work/costs.out")" = "$(printf '10 a_one\n# note')" ] || fail "ci_queue_skip.sh left these costs: $(cat "$work/costs.out")"
printf '# nothing\n' > "$work/empty"
out=$(sh "$repo/tools/ci_queue_skip.sh" "$work/empty" "$work/costs" "$work/costs.all")
[ -z "$out" ] && cmp -s "$work/costs" "$work/costs.all" || fail "ci_queue_skip.sh with an empty list printed '$out' or changed the costs"
printf 'net_.*\n' > "$work/bad"
sh "$repo/tools/ci_queue_skip.sh" "$work/bad" "$work/costs" "$work/costs.bad" > /dev/null 2>&1 && fail "ci_queue_skip.sh took a pattern for a test name"

# the label `slow` (CMakeLists.txt): from the 50 s lines of the release costs file, only for tests that exist; both costs files are configure dependencies
cm=$repo/CMakeLists.txt
has "$cm" 'APPEND PROPERTY LABELS slow'
has "$cm" 'file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/tests/ci/costs-release.txt"'
has "$cm" 'APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS'
has "$cm" 'tests/ci/costs-asan.txt"'
has "$cm" '[A-Za-z0-9_.-]+'
has "$cm" 'tnfs_cost_whole GREATER_EQUAL 50'
has "$cm" 'if(TEST ${t})'

gn_done slow
