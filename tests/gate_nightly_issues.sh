#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Red_issue.sh: the issue a red night or a red nightly opens
# The shared part (the made-up gh's, the CI's names, fail()) is tests/gate_nightly_lib.sh; the other topics of the nightly full Gate's scripts are tests/gate_nightly_*.sh.
# usage: gate_nightly_issues.sh REPO
set -u
repo=${1:?usage: gate_nightly_issues.sh REPO}
. "$repo/tests/gate_nightly_lib.sh"
# the night's issue (red_issue.sh, KIND=night, the only kind: main.yml opens none, tools/macos_main_issue.sh is gone; from gate.yml's job night-report): the date in the title, the failed jobs, the commits since the last green full Gate, the line that says who takes it, nobody @-mentioned;
# a comment on the open one when a night is red again; no issue for a date or a commit that is not one
gate=$repo/.github/workflows/${wf_gate}
night() {   # night ENV...: red_issue.sh KIND=night on $sha; its status in $rc, its output in $out
    rm -f "$work/asked"
    out=$(cd "$repo" && env W="$work" GH="$work/gh_issue" KIND=night SHA=$sha RUN_ID=4242 DATE=2026-12-05 RUN_URL=https://example.invalid/run/2 REPO=o/r "$@" sh "$repo/tools/red_issue.sh" 2>&1)
    rc=$?
}
night FAKE_JOBS='- linux · sanitizers + CD · 4/12'
[ $rc -eq 0 ] && grep -qF -e '--label tech-debt' "$work/asked" && grep -q '^issue create ' "$work/asked" && grep -qF -e "--title The night's full Gate is red on 2026-12-05" "$work/asked" || fail "a red night did not open an issue (status $rc): $out $(cat "$work/asked")"
grep -qF -e '- linux · sanitizers + CD · 4/12' "$work/asked" && grep -qF -e 'We assign someone to it.' "$work/asked" || fail "the night's issue does not name the failed job and who takes it: $(cat "$work/asked")"
grep -q '@' "$work/asked" && fail "the night's issue mentions someone with @: $(grep '@' "$work/asked")"
grep -qF -e ''"${wf_gate}"'' "$work/asked" && grep -qF -e 'run view 4242' "$work/asked" || fail "the night's issue did not look for the last green full Gate and the run's jobs: $(cat "$work/asked")"
if command -v jq > /dev/null 2>&1; then   # the filter itself: a failed job, a cancelled one marked, a passed one left out
    night FAKE_JOBS_JSON='{"jobs":[{"name":"A job","conclusion":"failure"},{"name":"B mac","conclusion":"cancelled"},{"name":"C ok","conclusion":"success"}]}'
    grep -qF -e '- A job' "$work/asked" && grep -qF -e '- B mac (cancelled)' "$work/asked" && ! grep -qF -e 'C ok' "$work/asked" ||
        fail "the night's issue does not list a failed and a cancelled job and only those: $(cat "$work/asked")"
fi
night
grep -qF -e 'could not be listed' "$work/asked" || fail "a night whose jobs cannot be listed did not say so: $(cat "$work/asked")"
night FAKE_OPEN=9
[ $rc -eq 0 ] && grep -q '^issue comment 9 ' "$work/asked" && ! grep -q '^issue create' "$work/asked" || fail "a second red night did not add to the open issue (status $rc): $out $(cat "$work/asked")"
night DATE=5-12-2026
[ $rc -eq 1 ] && [ ! -s "$work/asked" ] || fail "a date that is not YYYY-MM-DD was taken (status $rc): $out"
night KIND=macos
[ $rc -eq 1 ] && [ ! -s "$work/asked" ] || fail "a KIND of the removed macos path was taken (status $rc): $out"
[ ! -e "$repo/tools/macos_main_issue.sh" ] || fail "tools/macos_main_issue.sh is back: nothing calls it"
# the Nightly's own issue (KIND=nightly, from nightly.yml's issue job): its own title, the last green nightly.yml run (not the Gate's), the run's failed jobs of the called workflows
night KIND=nightly FAKE_JOBS='- validate / macOS tests (cancelled)'
[ $rc -eq 0 ] && grep -qF -e '--label tech-debt' "$work/asked" && grep -q '^issue create ' "$work/asked" && grep -qF -e "--title The nightly is red on 2026-12-05" "$work/asked" || fail "a red nightly did not open its issue (status $rc): $out $(cat "$work/asked")"
grep -qF -e 'run list' "$work/asked" && grep -qF -e '-w nightly.yml' "$work/asked" && ! grep -qF -e '-w '"${wf_gate}"'' "$work/asked" || fail "the nightly's last green run is not looked up in nightly.yml: $(cat "$work/asked")"
grep -qF -e '- validate / macOS tests (cancelled)' "$work/asked" && grep -qF -e 'The nightly (' "$work/asked" || fail "the nightly's issue does not name its failed job or say what failed: $(cat "$work/asked")"
grep -qF -e 'We assign someone to it.' "$work/asked" || fail "the nightly's issue does not say who takes it"
grep -q '@' "$work/asked" && fail "the nightly's issue mentions someone with @: $(grep '@' "$work/asked")"
night KIND=nightly FAKE_OPEN=11
[ $rc -eq 0 ] && grep -q '^issue comment 11 ' "$work/asked" && ! grep -q '^issue create' "$work/asked" || fail "a second red nightly did not add to the open issue (status $rc): $out"
grep -qF -e 'The nightly is red in:title' "$work/asked" || fail "the nightly looks for the open issue by another title: $(cat "$work/asked")"
night KIND=nightly NIGHTLY_WORKFLOW=other.yml
grep -qF -e '-w other.yml' "$work/asked" || fail "NIGHTLY_WORKFLOW is not used: $(cat "$work/asked")"
night KIND=nightly DATE=5-12-2026
[ $rc -eq 1 ] && [ ! -s "$work/asked" ] || fail "a nightly's date that is not YYYY-MM-DD was taken (status $rc): $out"
# the signal job's own issue (KIND=signal, from nightly.yml's job signal-issue): its own title, the job named, no last green run looked up (the job's red leaves its run green), says it holds nothing
night KIND=signal
[ $rc -eq 0 ] && grep -qF -e '--label tech-debt' "$work/asked" && grep -q '^issue create ' "$work/asked" && grep -qF -e "--title The signal tests are red on 2026-12-05" "$work/asked" || fail "a red signal job did not open its issue (status $rc): $out $(cat "$work/asked")"
grep -qF -e '- nightly · signal · linux' "$work/asked" && grep -qF -e 'holds neither the queue nor a release' "$work/asked" && grep -qF -e 'We assign someone to it.' "$work/asked" || fail "the signal issue does not name its job, say it holds nothing or say who takes it: $(cat "$work/asked")"
grep -qF -e 'run list' "$work/asked" && fail "the signal issue looked up a last green run: $(cat "$work/asked")"
night KIND=signal FAKE_OPEN=12
[ $rc -eq 0 ] && grep -q '^issue comment 12 ' "$work/asked" && grep -qF -e 'The signal tests are red in:title' "$work/asked" || fail "a second red signal job did not add to its open issue (status $rc): $out"
# the red machines (RED_MACHINES, from signal-issue): each one's job named, Linux left out when it passed; a word that is not a machine's is dropped
night KIND=signal RED_MACHINES='macos mac-intel'
[ $rc -eq 0 ] && grep -qF -e '- nightly · signal · macos' "$work/asked" && grep -qF -e '- nightly · signal · mac-intel' "$work/asked" || fail "the signal issue does not name the red Macs' jobs (status $rc): $(cat "$work/asked")"
grep -qF -e '- nightly · signal · linux' "$work/asked" && fail "the signal issue names Linux, which passed: $(cat "$work/asked")"
night KIND=signal RED_MACHINES='linux x;y @all'
grep -qF -e '- nightly · signal · linux' "$work/asked" && ! grep -qF -e 'x;y' "$work/asked" && ! grep -q '@' "$work/asked" || fail "the signal issue took a word that is no machine's: $(cat "$work/asked")"
night KIND=signal RED_MACHINES='mac-intel' FAKE_OPEN=12
[ $rc -eq 0 ] && grep -q '^issue comment 12 ' "$work/asked" && grep -qF -e 'nightly · signal · mac-intel' "$work/asked" || fail "the comment on the open signal issue does not name the red machine (status $rc): $(cat "$work/asked")"
night SHA=xyz
[ $rc -eq 1 ] && [ ! -s "$work/asked" ] || fail "a night's commit that is no hash was taken (status $rc): $out"

gn_done issues
