#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# tools/release_wait.sh: Candidate's Validate waits while a release runs (a made-up gh answers the counts), and the look's jq counts only a queued or in-progress run of the last 2 hours
# usage: release_wait.sh REPO
set -u
repo=${1:?usage: release_wait.sh REPO}
work=$(mktemp -d) || exit 1
trap 'rm -rf "$work"' EXIT
failures=0
fail() { echo "FAIL: $*"; failures=$((failures + 1)); }
release_wf=$(sh "$repo/tools/ci_name.sh" release_workflow) || { echo "release_wait: no release workflow name" >&2; exit 1; }
# the made-up gh: notes what it was asked; answers the next line of $W/answers ("fail" makes it fail), then 0 when they run out
cat > "$work/gh" <<'SH'
#!/bin/sh
echo "$*" >> "$W/asked"
n=$(wc -l < "$W/asked")
a=$(sed -n "${n}p" "$W/answers")
[ "$a" != fail ] || exit 1
echo "${a:-0}"
SH
chmod +x "$work/gh"
# wait ANSWERS...: release_wait.sh with those answers; its status in $rc, its output in $out, the number of looks in $looks
wait_for() {
    : > "$work/asked"
    printf '%s\n' "$@" > "$work/answers"
    out=$(W=$work GH="$work/gh" REPO=owner/name POLL=1 LIMIT=${LIMIT:-60} sh "$repo/tools/release_wait.sh" 2>&1)
    rc=$?
    looks=$(wc -l < "$work/asked" | tr -d ' ')
}
wait_for 0
[ "$rc" -eq 0 ] && [ "$looks" -eq 1 ] || fail "no release: status $rc after $looks looks: $out"
grep -qF -e "run list --repo owner/name --workflow $release_wf " "$work/asked" || fail "gh was not asked for the release's runs: $(cat "$work/asked")"
wait_for 1 2 0
[ "$rc" -eq 0 ] && [ "$looks" -eq 3 ] || fail "a release that ends: status $rc after $looks looks (3): $out"
wait_for fail
[ "$rc" -eq 0 ] || fail "a failed look does not count as no release (status $rc): $out"
wait_for x
[ "$rc" -eq 0 ] || fail "an answer that is no count does not count as no release (status $rc): $out"
LIMIT=2 wait_for 1 1 1 1 1
[ "$rc" -eq 1 ] || fail "a release that never ends did not give up red (status $rc): $out"
printf '%s\n' "$out" | grep -q '::error::' || fail "giving up says no error: $out"
# the look's jq (the same as main-macos.yml's): a waiting, a completed or an old run does not count; a queued and an in-progress one of the last 2 hours do
jqx=$(sed -n "s/^filter='\(.*\)'\$/\1/p" "$repo/tools/release_wait.sh")
[ -n "$jqx" ] || fail "tools/release_wait.sh has no filter= line"
if command -v jq >/dev/null 2>&1 && command -v python3 >/dev/null 2>&1; then
    runs() {
        python3 -I -c '
import json, sys, time
print(json.dumps([{"status": s, "createdAt": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime(time.time() - int(a)))} for s, a in (x.split(":") for x in sys.argv[1:])]))' "$@"
    }
    [ "$(runs waiting:600 completed:600 in_progress:10800 queued:14400 | jq "$jqx")" = 0 ] || fail "the look counts a waiting, a completed or an old run"
    [ "$(runs waiting:600 in_progress:600 queued:60 | jq "$jqx")" = 2 ] || fail "the look does not count a queued and an in-progress run of the last 2 hours"
    macjq=$(grep -v '^ *#' "$repo/.github/workflows/main-macos.yml" | sed -n "s/.*--jq '\(.*\)') || n=0.*/\1/p")
    [ "$macjq" = "$jqx" ] || fail "the look's jq is not main-macos.yml's"
fi
[ "$failures" -eq 0 ] || exit 1
echo "release_wait: ok"
