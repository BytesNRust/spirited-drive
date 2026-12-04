#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The gate's shards (tools/ci_shards.py, .github/workflows/gate.yml): ctest runs every registered test in exactly one shard, and a fixture's tests stay together. Asks ctest itself
# what each shard's -I runs; and the cost file a shard writes for ctest (it starts the longest tests first) lists that shard's tests. No CD data.
# usage: ci_shards.sh CTEST BUILD REPO PYTHON
set -eu
ctest=${1:?ctest} build=${2:?build} repo=${3:?repo} python=${4:?python}
work=$(mktemp -d)
trap 'rm -rf "${work:?}"' EXIT
"$ctest" --test-dir "$build" --show-only=json-v1 > "$work/tests.json"
names() { sed -n 's/^ *Test *#[0-9]*: \([^ ]*\).*/\1/p'; }
"$ctest" --test-dir "$build" -N | names | sort > "$work/all"
[ -s "$work/all" ] || { echo "FAIL: ctest lists no test"; exit 1; }
for pair in "release 5" "asan 12" "release 2" "macos-asan 3"; do   # gate.yml's: Linux's two, and macOS's two
  set -- $pair
  costs="$repo/tests/ci/costs-$1.txt" n=$2
  : > "$work/ran"
  k=1
  while [ "$k" -le "$n" ]; do
    select=$("$python" "$repo/tools/ci_shards.py" "$work/tests.json" "$costs" "$n" "$k" "$work/$1/$k/CTestCostData.txt")
    # -FA .*: without the fixtures ctest would add by itself, so a setup left in another shard shows
    "$ctest" --test-dir "$build" -N -FA '.*' -I "$select" | names > "$work/shard"
    "$ctest" --test-dir "$build" -N -I "$select" | names | sort > "$work/with_fixtures"
    sort "$work/shard" | cmp -s - "$work/with_fixtures" || { echo "FAIL: $1 shard $k needs a fixture's setup from another shard"; exit 1; }
    # "name runs seconds" per test and "---": ctest's own file
    [ "$(tail -n 1 "$work/$1/$k/CTestCostData.txt")" = "---" ] || { echo "FAIL: $1 shard $k's cost file does not end with ---"; exit 1; }
    sed '$d' "$work/$1/$k/CTestCostData.txt" | awk 'NF != 3 || $2 != 1 || $3 + 0 <= 0 { exit 1 } { print $1 }' | sort > "$work/costed" || { echo "FAIL: $1 shard $k's cost file has a bad line"; exit 1; }
    cmp -s "$work/costed" "$work/with_fixtures" || { echo "FAIL: $1 shard $k's cost file does not list the shard's tests"; exit 1; }
    cat "$work/shard" >> "$work/ran"
    k=$((k + 1))
  done
  sort "$work/ran" | cmp -s - "$work/all" || {
    echo "FAIL: the $n $1 shards do not run every test exactly once:"
    sort "$work/ran" | diff "$work/all" - | head -20
    exit 1
  }
  echo "$1: $(wc -l < "$work/all") tests in $n shards, each once"
done

# the Intel Mac's sample (tests/ci/intel-tests.txt, intel-menus.txt): each test is one the Gate's Linux run registered, each menu a target menu_walk.sh has, none twice, and the tests cost
# no more than INTEL_BUDGET seconds there. They are not asked of this build's ctest: a build without the CD's data does not register the tests that need it
INTEL_BUDGET=600
list() { sed -e 's/[[:space:]]*#.*$//' -e '/^[[:space:]]*$/d' "$1"; }
list "$repo/tests/ci/intel-tests.txt" > "$work/intel_tests"
list "$repo/tests/ci/intel-menus.txt" > "$work/intel_menus"
[ -s "$work/intel_tests" ] || { echo "FAIL: tests/ci/intel-tests.txt lists no test"; exit 1; }
[ -s "$work/intel_menus" ] || { echo "FAIL: tests/ci/intel-menus.txt lists no menu"; exit 1; }
[ -z "$(sort "$work/intel_tests" | uniq -d)" ] || { echo "FAIL: intel-tests.txt lists a test twice: $(sort "$work/intel_tests" | uniq -d | tr '\n' ' ')"; exit 1; }
[ -z "$(sort "$work/intel_menus" | uniq -d)" ] || { echo "FAIL: intel-menus.txt lists a menu twice: $(sort "$work/intel_menus" | uniq -d | tr '\n' ' ')"; exit 1; }
spent=0
while read -r t; do
  cost=$(awk -v t="$t" '$1 !~ /^#/ && $2 == t { print $1; exit }' "$repo/tests/ci/costs-release.txt")
  [ -n "$cost" ] || { echo "FAIL: intel-tests.txt: $t is not a test of tests/ci/costs-release.txt"; exit 1; }
  spent=$(awk -v a="$spent" -v b="$cost" 'BEGIN { print a + b }')
done < "$work/intel_tests"
awk -v s="$spent" -v m="$INTEL_BUDGET" 'BEGIN { exit !(s <= m) }' || { echo "FAIL: the Intel sample costs $spent s on Linux, more than $INTEL_BUDGET s"; exit 1; }
while read -r m; do
  grep -q "^$m)" "$repo/tools/menu_walk.sh" || { echo "FAIL: intel-menus.txt: $m is not a target of tools/menu_walk.sh"; exit 1; }
done < "$work/intel_menus"
echo "intel: $(wc -l < "$work/intel_tests" | tr -d ' ') tests ($spent s on Linux) and $(wc -l < "$work/intel_menus" | tr -d ' ') menus, all known"
