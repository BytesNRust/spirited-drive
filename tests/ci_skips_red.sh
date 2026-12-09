#!/bin/sh
# tools/ci_skips_red.sh: a skipped or not run test that is not listed turns it red; the listed ones and a run with none pass; a log with no ctest summary is red.
# usage: tests/ci_skips_red.sh <repo root>
set -u
repo=${1:?usage: ci_skips_red.sh REPO}
work=$(mktemp -d)
trap 'find "${work:?}" -delete' EXIT
fails=0
fail() { echo "FAIL: $*" >&2; fails=$((fails + 1)); }
printf '# a comment\nlinux-x skipped_one\nlinux-x gone_one\n' > "$work/list"
printf '1/3 Test #1: ok_one ....................   Passed    0.1 sec\n2/3 Test #2: skipped_one ..............***Skipped   0.0 sec\n3/3 Test #3: gone_one ................***Not Run (Disabled)   0.0 sec\n\n100%% tests passed, 0 tests failed out of 3\n' > "$work/listed"
sh "$repo/tools/ci_skips_red.sh" "$work/listed" "$work/list" linux-x > "$work/o" 2>&1 || fail "the listed ones turned it red: $(cat "$work/o")"
sh "$repo/tools/ci_skips_red.sh" "$work/listed" "$work/list" macos-x > "$work/o" 2>&1 && fail "the same skips on another system passed"
grep -q "NOT EXPECTED on macos-x: skipped_one" "$work/o" || fail "the red line does not name the test: $(cat "$work/o")"
printf '1/2 Test #1: ok_one ....................   Passed    0.1 sec\n2/2 Test #2: new_skip ................***Skipped   0.0 sec\n\n100%% tests passed, 0 tests failed out of 2\n' > "$work/new"
sh "$repo/tools/ci_skips_red.sh" "$work/new" "$work/list" linux-x > "$work/o" 2>&1 && fail "a new skip passed"
printf '1/1 Test #1: ok_one ....................   Passed    0.1 sec\n\n100%% tests passed, 0 tests failed out of 1\n' > "$work/none"
sh "$repo/tools/ci_skips_red.sh" "$work/none" "$work/list" linux-x > "$work/o" 2>&1 || fail "a run with no skip turned red"
printf 'nothing\n' > "$work/nosum"
sh "$repo/tools/ci_skips_red.sh" "$work/nosum" "$work/list" linux-x > "$work/o" 2>&1 && fail "an output with no summary passed"
[ "$fails" = 0 ] && echo "ok: ci_skips_red"
exit $((fails != 0))
