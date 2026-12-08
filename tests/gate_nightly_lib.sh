# SPDX-License-Identifier: GPL-3.0-or-later
# What the tests/gate_nightly_*.sh share: the scratch directory, fail(), the CI's names (tests/ci/workflows.txt), the made-up gh's and the helpers that more than one topic uses.
# Sourced, not run: . "$repo/tests/gate_nightly_lib.sh" with $repo set; a topic ends with `gn_done NAME`.
work=$(mktemp -d)
# a failure says in a GATE-LOG line (tools/ci_gate_notes.sh prints it in the CD jobs' public log, where no test output is printed) which check it was (our own words up to the first colon), how it ended,
# or that a signal ended it: these tests failed in seconds on a Mac runner of the slow Validate and the log said nothing
trap 'rc=$?; [ "$rc" = 0 ] || echo "GATE-LOG: ${0##*/}: ended with status $rc"; rm -rf "${work:?}"' EXIT
trap 'echo "GATE-LOG: ${0##*/}: got a signal"; exit 143' HUP INT TERM
failures=0
fail() { echo "FAIL: $*"; failures=$((failures + 1)); echo "GATE-LOG: ${0##*/}: ${*%%:*}"; }
# the CI's names (tests/ci/workflows.txt, tools/ci_name.sh): a rename is made there, not in this script
name() { sh "$repo/tools/ci_name.sh" "$1"; }
wf_gate=$(name gate_workflow) &&
    wf_checks=$(name checks_workflow) &&
    wf_release=$(name release_workflow) &&
    wf_validate=$(name validate_workflow) &&
    wf_cand=$(name candidate_workflow) &&
    wf_nightly=$(name nightly_workflow) &&
    wf_nchecks=$(name nightly_checks_workflow) &&
    wf_main=$(name main_workflow) &&
    wf_main_macos=$(name main_macos_workflow) &&
    wf_queue=$(name queue_workflow) &&
    wf_build_test=$(name build_test_workflow) &&
    t_gate_full=$(name gate_full_title) &&
    t_validate_slow=$(name validate_slow_title) &&
    l_nightly=$(name nightly_label) || { echo "gate_nightly: tests/ci/workflows.txt lacks a name" >&2; exit 2; }
export wf_gate wf_checks wf_release wf_validate wf_cand wf_nightly wf_nchecks wf_main wf_main_macos wf_queue wf_build_test   # the made-up gh's below read them
sha=1111111111111111111111111111111111111111
# the workflow files, and the check that a file has a line
gate=$repo/.github/workflows/${wf_gate}
rel=$repo/.github/workflows/${wf_release}
bt=$repo/.github/workflows/${wf_build_test}
chk=$repo/.github/workflows/${wf_checks}
nightly=$repo/.github/workflows/${wf_nchecks}
qu=$repo/.github/workflows/${wf_queue}
nchk=$repo/.github/workflows/${wf_nchecks}
ngt=$repo/.github/workflows/${wf_nightly}
mac=$repo/.github/workflows/${wf_main}
macm=$repo/.github/workflows/${wf_main_macos}
wp=$repo/.github/workflows/windows-pictures.yml
val=$repo/.github/workflows/${wf_validate}
cm=$repo/CMakeLists.txt
has() { grep -qF -e "$2" "$1" || fail "$(basename "$1") has no '$2'"; }
# the made-up gh's: each notes what it was asked, and answers as its test's environment says
fakes() {
# the made-up gh: notes what it was asked; prints the titles of the green runs it was given
cat > "$work/gh" <<'SH'
#!/bin/sh
echo "$*" >> "$W/asked"
[ "${FAKE_GH_FAILS:-}" != 1 ] || exit 1
case "$*" in
"run view"*) echo "${FAKE_NIGHT_GATE-success}" ;;   # a green night's full Gate verdict job
*"-w ${wf_nightly}"*) i=0; while [ "$i" -lt "${FAKE_NIGHTLY-0}" ]; do i=$((i + 1)); echo "70$i"; done ;;   # the Nightly's green runs on a commit: FAKE_NIGHTLY ids
*) [ -z "${FAKE_TITLES:-}" ] || printf '%s\n' "$FAKE_TITLES" ;;
esac
SH
chmod +x "$work/gh"
cat > "$work/gh_validate" <<'SH'
#!/bin/sh
echo "$*" >> "$W/asked"
[ "${FAKE_GH_FAILS:-}" != 1 ] || exit 1
case $* in
"run view"*) echo "${FAKE_NIGHT_GATE-success}" ;;
*"-w ${wf_nightly}"*) i=0; while [ "$i" -lt "${FAKE_NIGHTLY-0}" ]; do i=$((i + 1)); echo "70$i"; done ;;
*"${wf_validate}"*) [ -z "${FAKE_VAL:-}" ] || printf '%s\n' "$FAKE_VAL" ;;
*) [ -z "${FAKE_TITLES:-}" ] || printf '%s\n' "$FAKE_TITLES" ;;
esac
SH
chmod +x "$work/gh_validate"
cat > "$work/gh_rel" <<'SH'
#!/bin/sh
echo "$*" >> "$W/asked"
[ "${FAKE_GH_FAILS:-}" != 1 ] || exit 1
case "$*" in
"run view"*) echo "${FAKE_NIGHT_GATE-success}" ;;
*"-w ${wf_nightly}"*"--commit"*) i=0; while [ "$i" -lt "${FAKE_NIGHTLY-0}" ]; do i=$((i + 1)); echo "70$i"; done ;;
*"-w ${wf_cand}"*) echo "${FAKE_CAND-0}" ;;
*"-w ${wf_validate}"*) echo "${FAKE_MAC-0}" ;;
*"-w ${wf_checks}"*) echo "${FAKE_CHECKS:-0}" ;;
*"-w ${wf_queue} -e merge_group"*) echo "${FAKE_QUEUE-0}" ;;
*"--branch gate-candidate"*) echo "${FAKE_CANDIDATE-0}" ;;
*"--commit"*) [ -z "${FAKE_TITLES:-}" ] || echo "$FAKE_TITLES" ;;
*) [ -z "${FAKE_NIGHT:-}" ] || echo "$FAKE_NIGHT" ;;
esac
SH
chmod +x "$work/gh_rel"
cat > "$work/gh_labels" <<'SH'
#!/bin/sh
echo "$*" >> "$W/asked_labels"
[ "${FAKE_GH_FAILS:-}" != 1 ] || exit 1
printf '%s\n' $FAKE_LABELS
SH
chmod +x "$work/gh_labels"
cat > "$work/gh_files" <<'SH'
#!/bin/sh
echo "$*" >> "$W/asked_files"
[ "${FAKE_GH_FAILS:-}" != 1 ] || exit 1
[ -z "${FAKE_FILES:-}" ] || printf '%s\n' "$FAKE_FILES"
SH
chmod +x "$work/gh_files"
# the fake gh of the night's issue (red_issue.sh): its calls go to $W/asked
cat > "$work/gh_issue" <<'SH'
#!/bin/sh
echo "$*" >> "$W/asked"
case "$*" in
"run list"*) [ -z "${FAKE_LAST:-}" ] || echo "$FAKE_LAST" ;;
"issue list"*) [ -z "${FAKE_OPEN:-}" ] || echo "$FAKE_OPEN" ;;
"run view"*)   # FAKE_JOBS_JSON: the run's jobs as JSON, filtered with the -q the script gave (jq); FAKE_JOBS: lines as that filter would print
    if [ -n "${FAKE_JOBS_JSON:-}" ]; then
        q= prev=
        for a in "$@"; do [ "$prev" = -q ] && q=$a; prev=$a; done
        printf '%s' "$FAKE_JOBS_JSON" | jq -r "$q"
    elif [ -n "${FAKE_JOBS:-}" ]; then printf '%s\n' "$FAKE_JOBS"; fi ;;
esac
SH
chmod +x "$work/gh_issue"

}
fakes
# the plan's helpers (gate_plan.sh): used by the plan and by the reference's topics
plan() {   # plan ENV...: gate_plan.sh's lines in $out
    rm -f "$work/asked"
    out=$(env -u EVENT -u FULL -u MACOS -u LEAKS W="$work" GH="$work/gh" GITHUB_SHA=$sha "$@" sh "$repo/tools/gate_plan.sh" 2>"$work/err")
    rc=$?
}
says() {   # says LINE...: the plan has exactly these among its lines
    for line in "$@"; do printf '%s\n' "$out" | grep -qxF -e "$line" || fail "the plan has no '$line': $out"; done
}
arm='runners=["macos-15"]'
both='runners=["macos-15","macos-15-intel"]'
# the Linux shards: the release build in 5 and the sanitizers in 12 (a night, a candidate, a run by hand), as the strategy's JSON
nshards() {   # nshards BUILD: how many entries of that build the plan's matrix has
    printf '%s\n' "$out" | grep '^matrix=' | grep -o "\"build\":\"$1\"" | wc -l | tr -d ' '
}
release() {   # release ENV...: gate_release_green.sh on $sha; its status in $rc, its output in $out
    rm -f "$work/asked"
    out=$(env W="$work" GH="$work/gh_rel" "$@" sh "$repo/tools/gate_release_green.sh" $sha 2>&1)
    rc=$?
}
gn_done() {   # gn_done NAME: the end of a topic
    [ "$failures" -eq 0 ] && echo "gate_nightly_$1: ok"
    exit "$failures"
}
