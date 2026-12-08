#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# tools/candidate_plan.sh: a scheduled Candidate runs only when main has moved and the Macs are free; a run by hand always runs; a failed look runs (a made-up gh answers)
# usage: candidate_plan.sh REPO
set -u
repo=${1:?usage: candidate_plan.sh REPO}
work=$(mktemp -d) || exit 1
trap 'rm -rf "$work"' EXIT
failures=0
fail() { echo "FAIL: $*"; failures=$((failures + 1)); }
name() { sh "$repo/tools/ci_name.sh" "$1"; }
wf_cand=$(name candidate_workflow) && wf_release=$(name release_workflow) && wf_nightly=$(name nightly_workflow) && wf_gate=$(name gate_workflow) || { echo "candidate_plan: no CI names" >&2; exit 1; }
export wf_cand wf_release wf_nightly wf_gate
sha=1111111111111111111111111111111111111111
# the made-up gh: notes what it was asked; answers FAKE_RAN (the head's finished Candidates), FAKE_RELEASE, FAKE_NIGHTLY, FAKE_GATE (busy runs); "fail" fails
cat > "$work/gh" <<'SH'
#!/bin/sh
echo "$*" >> "$W/asked"
case "$*" in
*"-w ${wf_cand} "*) a=${FAKE_RAN-0} ;;
*"-w ${wf_release} "*) a=${FAKE_RELEASE-0} ;;
*"-w ${wf_nightly} "*) a=${FAKE_NIGHTLY-0} ;;
*"-w ${wf_gate} "*) a=${FAKE_GATE-0} ;;
*) a=0 ;;
esac
[ "$a" != fail ] || exit 1
echo "$a"
SH
chmod +x "$work/gh"
plan() {   # plan ENV...: the plan's answer in $out, its words in $why
    : > "$work/asked"
    out=$(env W="$work" GH="$work/gh" SHA=$sha RUN_ID=42 "$@" sh "$repo/tools/candidate_plan.sh" 2>"$work/why")
    why=$(cat "$work/why")
}
plan EVENT=workflow_dispatch FAKE_RAN=1 FAKE_NIGHTLY=1
[ "$out" = run=true ] || fail "a run by hand did not run: $out ($why)"
plan EVENT=schedule
[ "$out" = run=true ] || fail "a moved main with free Macs did not run: $out ($why)"
grep -qF -e "run list -w $wf_cand --branch main --commit $sha " "$work/asked" || fail "gh was not asked for the head's Candidates on main: $(cat "$work/asked")"
grep -qF 'select(.databaseId != 42 and .status == "completed" and (.conclusion == "success" or .conclusion == "failure"))' "$work/asked" ||
    fail "the head's Candidates are not those that ran to the end, this run left out: $(cat "$work/asked")"
plan EVENT=schedule FAKE_RAN=1
[ "$out" = run=false ] || fail "main has not moved and it ran: $out ($why)"
printf '%s' "$why" | grep -q 'has not moved' || fail "the answer not to run does not say main has not moved: $why"
for w in RELEASE NIGHTLY GATE; do
    plan EVENT=schedule "FAKE_$w=1"
    [ "$out" = run=false ] || fail "a busy $w did not hold the run: $out ($why)"
done
grep -qF -e "run list -w $wf_gate " "$work/asked" || fail "gh was not asked for the Gate's runs: $(cat "$work/asked")"
plan EVENT=schedule FAKE_RAN=fail
[ "$out" = run=true ] || fail "a failed look at the Candidates did not run: $out ($why)"
plan EVENT=schedule FAKE_RAN=x
[ "$out" = run=true ] || fail "an answer that is no count did not run: $out ($why)"
plan EVENT=schedule FAKE_NIGHTLY=fail
[ "$out" = run=true ] || fail "a failed look at the Nightly did not run: $out ($why)"
plan EVENT=schedule SHA=nothex
[ "$out" = run=true ] || fail "no commit given did not run: $out ($why)"
# the busy look's jq: a queued or in-progress run of the last AGE seconds counts; a waiting, a completed or an older one does not
jqx=$(sed -n "s/^busy='\(.*\)'\$/\1/p" "$repo/tools/candidate_plan.sh")
[ -n "$jqx" ] || fail "tools/candidate_plan.sh has no busy= line"
if command -v jq >/dev/null 2>&1 && command -v python3 >/dev/null 2>&1; then
    runs() {
        python3 -I -c '
import json, sys, time
print(json.dumps([{"status": s, "createdAt": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime(time.time() - int(a)))} for s, a in (x.split(":") for x in sys.argv[1:])]))' "$@"
    }
    q=$(echo "$jqx" | sed 's/AGE/21600/')
    [ "$(runs waiting:600 completed:600 in_progress:25000 | jq "$q")" = 0 ] || fail "the busy look counts a waiting, a completed or an old run"
    [ "$(runs in_progress:18000 queued:60 | jq "$q")" = 2 ] || fail "the busy look does not count a queued and an in-progress run of the last 6 hours"
fi
[ "$failures" -eq 0 ] || exit 1
echo "candidate_plan: ok"
