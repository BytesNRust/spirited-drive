#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# A late scheduled Nightly does nothing when the day has another run of it (tools/nightly_ran_today.sh, nightly.yml's plan): GitHub
# delivers the schedule hours late, and a night started by hand before it would run twice. A green or running night of the day counts; this run, red or cancelled runs, other days and other branches do not.
set -u
repo=${1:?usage: gate_nightly_same_day.sh REPO}
. "$repo/tests/gate_nightly_lib.sh"
# the made-up gh: FAKE_RUNS is the lines its query gives (id created conclusion), FAKE_GH_FAILS=1 fails
cat > "$work/gh_day" <<'EOF'
#!/bin/sh
echo "$*" >> "$W/asked"
[ "${FAKE_GH_FAILS:-}" = 1 ] && exit 1
[ -n "${FAKE_RUNS:-}" ] && printf '%s\n' "$FAKE_RUNS"
exit 0
EOF
chmod +x "$work/gh_day"
today() {   # today RUN_ID DAY ENV...: nightly_ran_today.sh's status in $rc, its output in $out
    me=$1 d=$2; shift 2
    rm -f "$work/asked"
    out=$(env W="$work" GH="$work/gh_day" "$@" sh "$repo/tools/nightly_ran_today.sh" "$me" "$d" 2>&1)
    rc=$?
}
nl='
'
today 9 2026-12-08 "FAKE_RUNS=9 2026-12-08T11:19:46Z ${nl}5 2026-12-08T02:00:10Z success"
[ $rc -eq 0 ] || fail "a hand night earlier the same day does not count (status $rc): $out"
grep -qF -e "run list" "$work/asked" && grep -qF -e "-w ${wf_nightly}" "$work/asked" && grep -qF -e "--branch main" "$work/asked" || fail "gh was not asked for the Nightly's runs on main: $(cat "$work/asked")"
today 9 2026-12-08 "FAKE_RUNS=9 2026-12-08T11:19:46Z ${nl}5 2026-12-08T02:00:10Z "
[ $rc -eq 0 ] || fail "a night still running the same day does not count (status $rc): $out"
today 9 2026-12-08 "FAKE_RUNS=9 2026-12-08T11:19:46Z ${nl}5 2026-12-08T02:00:10Z failure"
[ $rc -eq 1 ] || fail "a red night the same day counts: the late night would not run again (status $rc): $out"
today 9 2026-12-08 "FAKE_RUNS=9 2026-12-08T11:19:46Z "
[ $rc -eq 1 ] || fail "the run itself counts (status $rc): $out"
today 9 2026-12-08 "FAKE_RUNS=9 2026-12-08T11:19:46Z ${nl}5 2026-12-07T09:01:27Z failure"
[ $rc -eq 1 ] || fail "the day before counts (status $rc): $out"
today 9 2026-12-08 "FAKE_RUNS=9 2026-12-08T11:19:46Z ${nl}5 2026-12-08T02:00:10Z cancelled"
[ $rc -eq 1 ] || fail "a cancelled night counts (status $rc): $out"
today 9 2026-12-08 FAKE_RUNS=
[ $rc -eq 1 ] || fail "no run at all is status $rc: $out"
today 9 2026-12-08 FAKE_GH_FAILS=1
[ $rc -eq 2 ] || fail "a gh that fails is status $rc, not 2: $out"
today "" 2026-12-08 "FAKE_RUNS=5 2026-12-08T02:00:10Z success"
[ $rc -eq 2 ] && [ ! -f "$work/asked" ] || fail "no run id was asked about (status $rc): $out"
today 9 08-12-2026 "FAKE_RUNS=5 2026-12-08T02:00:10Z success"
[ $rc -eq 2 ] && [ ! -f "$work/asked" ] || fail "a day not YYYY-MM-DD was asked about (status $rc): $out"
# nightly.yml's plan asks it on a scheduled night only, with this run's id, before the green-commit check
night=$repo/.github/workflows/${wf_nightly}
grep -qF 'sh tools/nightly_ran_today.sh "$GITHUB_RUN_ID"' "$night" || fail "${wf_nightly}'s plan does not ask tools/nightly_ran_today.sh with this run's id"
awk '/if \[ "\$EVENT" = schedule \]; then/ { s = 1 } s && /nightly_ran_today\.sh/ { ok = 1 } END { exit !ok }' "$night" || fail "${wf_nightly} asks nightly_ran_today.sh outside a scheduled night"
gn_done same_day
