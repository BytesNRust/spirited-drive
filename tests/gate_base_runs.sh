#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Where the pictures' reference comes from when no base is given (tools/gate_base.sh): the newest green run, by time, of the Queue (its group's branch is gh-readonly-queue/main/..., the commit is the one main
# took), of the Nightly (on main) or of gate.yml started by hand on main. gate.yml's calls by the other two are not its own runs. With a made-up gh that answers from canned run lists and applies
# the --jq filter it is given (jq), so the filters are what is tested.
# usage: gate_base_runs.sh REPO
set -u
repo=${1:?usage: gate_base_runs.sh REPO}
if ! command -v jq > /dev/null 2>&1 || ! command -v git > /dev/null 2>&1; then
    echo "gate_base_runs: ok (no jq or git: not run)"
    exit 0
fi
work=$(mktemp -d)
trap 'rm -rf "${work:?}"' EXIT
failures=0
fail() { echo "FAIL: $*"; failures=$((failures + 1)); }

# a scratch repository of four commits, the last the checkout
export GIT_AUTHOR_NAME=t GIT_AUTHOR_EMAIL=t@t GIT_COMMITTER_NAME=t GIT_COMMITTER_EMAIL=t@t GIT_CONFIG_GLOBAL=/dev/null GIT_CONFIG_NOSYSTEM=1
git init -q "$work/r"
for n in 1 2 3 4; do git -C "$work/r" commit -q --allow-empty -m "c$n"; eval "c$n=$(git -C "$work/r" rev-parse HEAD)"; done

# the made-up gh: `run list --workflow NAME ... --jq FILTER` answers FILTER applied to $W/runs_NAME.json (no file: no run); every call is noted
cat > "$work/gh" <<'SH'
#!/bin/sh
echo "$*" >> "$W/asked"
wf= filter=
while [ $# -gt 0 ]; do
    case $1 in --workflow) wf=$2; shift ;; --jq) filter=$2; shift ;; esac
    shift
done
[ -f "$W/runs_$wf.json" ] || exit 0
jq -r "$filter" "$W/runs_$wf.json"
SH
chmod +x "$work/gh"

run() {   # run WORKFLOW TIME SHA BRANCH EVENT: one green run in the workflow's list
    printf '{"createdAt":"%s","headSha":"%s","headBranch":"%s","event":"%s"}\n' "$2" "$3" "$4" "$5" >> "$work/runs_$1.lines"
    jq -s . "$work/runs_$1.lines" > "$work/runs_$1.json"
}
clear() { rm -f "$work"/runs_*; : > "$work/asked"; }
ref() {   # ref ENV...: gate_base.sh's lines on a night (no base given); its status in $rc, its lines in $out
    out=$(cd "$work/r" && env -u EVENT -u FULL -u BASE -u EXPECTED -u GITHUB_REPOSITORY -u CI_NAMES W="$work" GH="$work/gh" EVENT=schedule FULL=true "$@" sh "$repo/tools/gate_base.sh" 2> "$work/err")
    rc=$?
}
want() {   # want SHA WHY: the reference is SHA
    [ $rc -eq 0 ] && printf '%s\n' "$out" | grep -qx "REF_BASE=$1" || fail "$2: reference is not $1 (status $rc): $out $(cat "$work/err")"
}
Q=gh-readonly-queue/main/pr-1-aaaa

clear
run queue.yml 2026-12-05T03:00:00Z "$c3" "$Q" merge_group
run nightly.yml 2026-12-05T02:00:00Z "$c2" main schedule
run gate.yml 2026-12-05T01:00:00Z "$c1" main workflow_dispatch
ref
want "$c3" "the newest run is the Queue's"
grep -q -e '--workflow queue.yml' "$work/asked" && grep -q -e '--workflow nightly.yml' "$work/asked" && grep -q -e '--workflow gate.yml' "$work/asked" || fail "not all three workflows were asked: $(cat "$work/asked")"

clear
run queue.yml 2026-12-05T01:00:00Z "$c1" "$Q" merge_group
run nightly.yml 2026-12-05T03:00:00Z "$c3" main schedule
run gate.yml 2026-12-05T02:00:00Z "$c2" main workflow_dispatch
ref
want "$c3" "the newest run is the Nightly's"

clear
run queue.yml 2026-12-05T01:00:00Z "$c1" "$Q" merge_group
run nightly.yml 2026-12-05T02:00:00Z "$c2" main workflow_dispatch
run gate.yml 2026-12-05T03:00:00Z "$c3" main workflow_dispatch
ref
want "$c3" "the newest run is gate.yml's, by hand"

# what is not on main is not a reference: a queue group of another branch, a candidate's push, a run of gate.yml that is not by hand, another branch's run of the Nightly
clear
run queue.yml 2026-12-05T04:00:00Z "$c4" gh-readonly-queue/other/pr-9-bbbb merge_group
run gate.yml 2026-12-05T04:00:00Z "$c4" gate-candidate push
run gate.yml 2026-12-05T04:00:00Z "$c4" main push
run gate.yml 2026-12-05T04:00:00Z "$c4" feature workflow_dispatch
run nightly.yml 2026-12-05T04:00:00Z "$c4" feature workflow_dispatch
run queue.yml 2026-12-05T01:00:00Z "$c1" "$Q" merge_group
ref
want "$c1" "runs that are not on main were taken"

# a green run of a commit that is not in this history is skipped: the newest one that is, is taken (a discarded queue group is a commit of no branch)
off=$(git -C "$work/r" commit-tree -m off "$(git -C "$work/r" rev-parse "HEAD^{tree}")")
clear
run queue.yml 2026-12-05T05:00:00Z "$off" "$Q" merge_group
run nightly.yml 2026-12-05T02:00:00Z "$c2" main schedule
ref
want "$c2" "a newer green run off the history was taken"
clear
run queue.yml 2026-12-05T05:00:00Z "$c3" "$Q" merge_group
run nightly.yml 2026-12-05T06:00:00Z "$off" main schedule
ref
want "$c3" "a newer green Nightly off the history was taken"
clear
run queue.yml 2026-12-05T05:00:00Z "$off" "$Q" merge_group
ref
[ $rc -ne 0 ] && ! printf '%s\n' "$out" | grep -q '^REF_BASE=' || fail "only a run off the history, yet a reference: $out"
clear
run queue.yml 2026-12-05T05:00:00Z "$c4" "$Q" merge_group
run nightly.yml 2026-12-05T04:00:00Z "$off" main schedule
ref
want "$c4" "a green run on the history (the checkout itself) was not taken"

# no green run anywhere (or gh cannot answer): no reference, never a guess
clear
ref
[ $rc -ne 0 ] && ! printf '%s\n' "$out" | grep -q '^REF_BASE=' || fail "no green run, yet a reference: $out"
ref GH=/nonexistent/gh
[ $rc -ne 0 ] && ! printf '%s\n' "$out" | grep -q '^REF_BASE=' || fail "gh cannot run, yet a reference: $out"

# a given base wins, and no run is asked for
clear
run queue.yml 2026-12-05T03:00:00Z "$c3" "$Q" merge_group
ref "BASE=$c2"
want "$c2" "a given base"
[ ! -s "$work/asked" ] || fail "a given base still asked for runs: $(cat "$work/asked")"

# the names come from the table: a renamed workflow is the one asked
printf 'gate_workflow g.yml\nqueue_workflow q.yml\nnightly_workflow n.yml\n' > "$work/names.txt"
clear
run q.yml 2026-12-05T03:00:00Z "$c3" "$Q" merge_group
run queue.yml 2026-12-05T04:00:00Z "$c4" "$Q" merge_group
ref CI_NAMES="$work/names.txt"
want "$c3" "the renamed Queue"
grep -q -e '--workflow q.yml' "$work/asked" && grep -q -e '--workflow n.yml' "$work/asked" && grep -q -e '--workflow g.yml' "$work/asked" || fail "the renamed workflows were not asked: $(cat "$work/asked")"
printf 'gate_workflow g.yml\n' > "$work/names2.txt"
ref CI_NAMES="$work/names2.txt"
[ $rc -eq 2 ] || fail "a table without the Queue's or the Nightly's name is status 2, not a guess (status $rc): $out"

[ "$failures" -eq 0 ] && echo "gate_base_runs: ok"
exit "$failures"
