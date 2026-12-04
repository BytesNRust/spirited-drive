#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# tests/ci/flaky.txt: every line has its six fields, its test is registered (in this build, or named in CMakeLists.txt: a build without the CD data lacks some), its dates and state make sense, no test twice. A line past its `by` date is named on stdout (OVERDUE), not failed:
# the rule is the week's, the date is the maintainers'. No CD data.
# usage: ci_flaky.sh CTEST BUILD REPO
set -eu
ctest=${1:?ctest} build=${2:?build} repo=${3:?repo}
file="$repo/tests/ci/flaky.txt"
work=$(mktemp -d)
trap 'rm -rf "${work:?}"' EXIT
failures=0
fail() { echo "FAIL: $*"; failures=$((failures + 1)); }
"$ctest" --test-dir "$build" -N | sed -n 's/^ *Test *#[0-9]*: \([^ ]*\).*/\1/p' | sort > "$work/all"
[ -s "$work/all" ] || { echo "FAIL: ctest lists no test"; exit 1; }
today=$(date +%F)
n=0
: > "$work/seen"
while IFS= read -r line; do
    case $line in '' | '#'*) continue ;; esac
    n=$((n + 1))
    fields=$(printf '%s' "$line" | awk -F'|' '{ print NF }')
    [ "$fields" -eq 6 ] || { fail "$line: $fields fields, expected 6"; continue; }
    name=$(printf '%s' "$line" | cut -d'|' -f1) first=$(printf '%s' "$line" | cut -d'|' -f2) ref=$(printf '%s' "$line" | cut -d'|' -f3)
    state=$(printf '%s' "$line" | cut -d'|' -f4) by=$(printf '%s' "$line" | cut -d'|' -f5)
    # registered in this build, or named in CMakeLists.txt outside a comment (a build without the CD's data does not register the tests that need it)
    grep -qx "$name" "$work/all" || grep -v '^ *#' "$repo/CMakeLists.txt" | grep -qw -e "$name" || fail "$name: not a registered test"
    grep -qx "$name" "$work/seen" && fail "$name: listed twice"
    echo "$name" >> "$work/seen"
    printf '%s' "$first" | grep -Eq '^20[0-9]{2}-(0[1-9]|1[0-2])-(0[1-9]|[12][0-9]|3[01])$' || fail "$name: first seen '$first' is not YYYY-MM-DD"
    printf '%s' "$ref" | grep -Eq '^(-|#[0-9]+)$' || fail "$name: reference '$ref' is - or #N"
    case $state in
    open | quarantined)
        printf '%s' "$by" | grep -Eq '^20[0-9]{2}-(0[1-9]|1[0-2])-(0[1-9]|[12][0-9]|3[01])$' || fail "$name: $state needs a YYYY-MM-DD date to fix or quarantine by, not '$by'"
        [ "$by" \< "$today" ] && echo "OVERDUE: $name ($state, by $by)"
        ;;
    fixed) [ "$by" = - ] || fail "$name: fixed takes - as its date, not '$by'" ;;
    *) fail "$name: state '$state' is open, quarantined or fixed" ;;
    esac
done < "$file"
[ "$failures" -eq 0 ] || exit 1
echo "ci_flaky: $n listed"   # none is the goal state: the doc deletes a fixed line after 14 days
