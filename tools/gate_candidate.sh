#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The GitHub Gate on a batch before it reaches main: pushes HASH to the branch gate-candidate (one of the branches whose jobs get the CD data), where that push starts gate.yml
# (main's required check "gate" counts only a run a push started), with origin/main as the pictures' base and the macOS jobs; once those jobs hold macOS runners (GitHub gives 5 at
# once: the long ones first; GATE_SLOT_POLLS polls at most, default 5), dispatches pr.yml there too (the PR run main would have: its Mac has no coreutils and no CD data, which the Gate does not show), waits, and prints GREEN
# or RED with the exact hash tested. A batch that touches what the packages are made of (CMake files, the packaging scripts, what they copy, the release workflows) gets Build
# Test too: no other step builds the packages before a tag. GREEN means: a successful Checks run of that very hash with its linux, macos and windows jobs, and a successful Gate run of it, with its two pictures jobs (Linux and Intel Mac), in which
# every job that ran took the CD data, every test job gave ctest's summary, each kind ran at least as many tests as tests/ci/test-counts.txt says, and no test was skipped but those in tests/ci/skipped-tests.txt ("linux name" / "macos name"); it says
# whether macOS ran (linux) / (linux+macos). It never pushes to main: after GREEN, `git push origin HASH:refs/heads/main` (refused if main moved, then run this again).
# usage: gate_candidate.sh [HASH]      (default HEAD). A push has no inputs: menus meant to differ are named in a commit of the batch, in a line "Expected-Menus: content".
# Exit 0 GREEN, 1 RED, 2 nothing was run. GATE_WAIT_POLLS bounds the wait for the run's end (default 180, a poll a minute). GH (the gh command), GATE_POLL_SECONDS and
# GATE_POLL_TRIES are for tests/gate_candidate.sh.
set -u
export LC_ALL=C   # a log holds any bytes: a multibyte locale's awk stops at one it cannot decode
gh=${GH:-gh}
# the CI's names (tests/ci/workflows.txt, tools/ci_name.sh): a rename is made there, not in this script
name() { sh "$(dirname "$0")/ci_name.sh" "$1"; }
wf_gate=$(name gate_workflow) &&
    wf_checks=$(name checks_workflow) &&
    wf_release=$(name release_workflow) &&
    wf_build_test=$(name build_test_workflow) &&
    j_plan=$(name job_plan) &&
    j_pictures=$(name job_pictures) &&
    j_intel=$(name job_pictures_intel) &&
    m_mac=$(name machine_macos) &&
    m_intel=$(name machine_intel) || { echo "gate_candidate: tests/ci/workflows.txt lacks a name" >&2; exit 2; }
mac_shards="^($m_mac|$m_intel) · (tests|sanitizers) "   # a Mac's test shard: "macos · tests + CD · 1/2" (its pictures job, "mac-intel · menu pictures", is not one)
branch=gate-candidate
h=$(git rev-parse --verify -q "${1:-HEAD}^{commit}") || { echo "gate_candidate: no commit '${1:-HEAD}'"; exit 2; }
[ $# -le 1 ] || { echo "gate_candidate: only the hash is given (menus meant to differ: a commit's line Expected-Menus:)"; exit 2; }
pause=${GATE_POLL_SECONDS:-60}
tries=${GATE_POLL_TRIES:-20}   # how often the new run is looked for before it is given up
work=$(mktemp -d) || exit 2
trap 'rm -rf "${work:?}"' EXIT

git fetch -q origin main || { echo "gate_candidate: cannot fetch origin/main"; exit 2; }
base=$(git rev-parse FETCH_HEAD)
[ "$base" != "$h" ] && git merge-base --is-ancestor "$base" "$h" || { echo "gate_candidate: $h is not ahead of origin/main ($base): rebase first"; exit 2; }

# the batch's own gate.yml, cd-data action, shards and lists are what runs: say it when it changes them
own=$(git diff --name-only "$base" "$h" -- .github 'tools/ci_*' 'tools/gate_*' tools/golden_frames.sh tools/frame_compare.sh tools/menu_compare.sh \
    tools/menu_walk.sh tests/golden tests/ci flake.nix flake.lock | tr '\n' ' ')
[ -z "$own" ] || echo "NOTE: the batch changes the Gate itself: $own"

# runs WORKFLOW: the branch's runs of it that count, "id hash" a line: the Gate's of a push, the others' dispatched
# no -b and no -e: GitHub's lists with a branch or an event filter leave out a run that is still queued or has just started (the Gate's run of a push was missed for the
# whole wait on 2026-12-02 while it was queued), the list of the workflow alone has it: the branch and the event are picked here
runs() { event=workflow_dispatch; [ "$1" != ${wf_gate} ] || event=push; "$gh" run list -w "$1" -L 50 --json databaseId,headSha,headBranch,event -q ".[] | select(.headBranch == \"$branch\" and .event == \"$event\") | \"\(.databaseId) \(.headSha)\""; }
newest() { printf '%s\n' "$1" | sort -n | tail -1 | cut -d' ' -f1; }
# without this list an earlier run of the same hash would pass for the new one: nothing is run
before=$(runs ${wf_gate}) || { echo "gate_candidate: cannot list the Gate's runs"; exit 2; }
last=$(newest "$before")
before=$(runs ${wf_checks}) || { echo "gate_candidate: cannot list the Checks runs"; exit 2; }
last_checks=$(newest "$before")
# Build Test, when the batch touches what the packages are made of
packaged=$(git diff --name-only "$base" "$h" -- CMakeLists.txt '*/CMakeLists.txt' cmake packaging 'tools/package_*' 'tools/*_smoke.sh' tools/check_dmg_contents.sh \
    tools/release_checksums.sh tools/spirited_icon.py tools/studio_icon.py data LICENSE NOTICE.md LICENSES game/sys/spirited.rc.in 'game/tnfs_version.*' \
    .github/workflows/${wf_build_test} .github/workflows/${wf_release} | head -1)
last_pack=
if [ -n "$packaged" ]; then
    before=$(runs ${wf_build_test}) || { echo "gate_candidate: cannot list the Build Test runs"; exit 2; }
    last_pack=$(newest "$before")
fi

there=$(git ls-remote origin "refs/heads/$branch" | cut -f1)   # the lease: what the branch holds now, or that it is not there
# the branch holds this hash already (a second run of the same batch): a push of it would change nothing and start nothing, so the branch is removed first
if [ "$there" = "$h" ]; then
    git push -q --force-with-lease="refs/heads/$branch:$there" origin ":refs/heads/$branch" || { echo "gate_candidate: $branch could not be removed"; exit 2; }
    there=
fi
git push -q --force-with-lease="refs/heads/$branch:$there" origin "$h:refs/heads/$branch" || { echo "gate_candidate: the push to $branch failed"; exit 2; }

verdict() { echo "$1 $h${2}"; }
# appeared WORKFLOW LAST: the id of the run of this hash that is newer than LAST, looked for a while
appeared() {
    n=0
    while [ "$n" -lt "$tries" ]; do
        found=$(runs "$1" | awk -v h="$h" -v last="${2:-0}" '$2 == h && $1 + 0 > last + 0 { print $1; exit }')
        [ -n "$found" ] && { echo "$found"; return 0; }
        n=$((n + 1))
        sleep "$pause"
    done
    return 1
}
# completed ID: waits for the run's end, a bounded while
completed() {
    n=0
    until [ "$("$gh" run view "$1" --json status -q .status)" = completed ]; do
        n=$((n + 1))
        [ "$n" -lt "${GATE_WAIT_POLLS:-180}" ] || return 1
        sleep "$pause"
    done
}
id=$(appeared ${wf_gate} "$last") || { verdict RED ": no run of this hash appeared (look at the Actions page)"; exit 1; }
# the other runs' Mac jobs would take runners the Gate's long macOS shards are waiting for, and set the whole wait: they go after those have started, or after a bounded while
n=0
while [ "$n" -lt "${GATE_SLOT_POLLS:-5}" ]; do
    "$gh" run view "$id" --json jobs -q '.jobs[] | "\(.status)\t\(.name)"' |
        awk -F'\t' -v mac="$mac_shards" '$2 ~ mac { n++; if ($1 != "in_progress" && $1 != "completed") waiting++ } END { exit !(n && !waiting) }' && break
    n=$((n + 1))
    sleep "$pause"
done
"$gh" workflow run ${wf_checks} --ref $branch || { echo "gate_candidate: Checks was not dispatched (the Gate's run $id goes on)"; exit 2; }
if [ -n "$packaged" ]; then
    echo "gate_candidate: the batch touches the packages ($packaged, ...): Build Test too"
    "$gh" workflow run ${wf_build_test} --ref $branch || { echo "gate_candidate: Build Test was not dispatched"; exit 2; }
fi
checks=$(appeared ${wf_checks} "$last_checks") || { verdict RED ": no Checks run of this hash appeared (look at the Actions page)"; exit 1; }
pack=
if [ -n "$packaged" ]; then
    pack=$(appeared ${wf_build_test} "$last_pack") || { verdict RED ": no Build Test run of this hash appeared (look at the Actions page)"; exit 1; }
fi
echo "gate_candidate: run $id, Checks run $checks${pack:+, Build Test run $pack} on $h, base $base"
for r in "$id" "$checks" $pack; do
    completed "$r" || { verdict RED ": gave up waiting for run $r to finish (gh failing, or the run still going)"; exit 1; }
done

red=
conclusion=$("$gh" run view "$id" --json conclusion -q .conclusion)
fetched=1
"$gh" run view "$id" --json jobs -q '.jobs[] | "\(.conclusion)\t\(.name)"' > "$work/jobs" || fetched=0
"$gh" run view "$id" --log > "$work/log" || fetched=0
if [ "$conclusion" != success ]; then
    red="the run ended in $conclusion: $(awk -F'\t' '$1 != "success" && $1 != "skipped" && $2 != "gate" { printf "%s; ", $2 }' "$work/jobs")"
fi
[ "$fetched" = 1 ] || red="${red:+$red }the run's jobs or log could not be fetched; "
# every job that ran, the plan and the summary "gate" aside, says the data was unpacked (fetch.sh's one line)
without=$(awk -F'\t' -v plan="$j_plan" '
    NR == FNR { if ($0 ~ /Z cd-data: unpacked$/) got[$1] = 1; next }
    $1 != "skipped" && $2 != "gate" && $2 != plan { n++; if (!($2 in got)) printf "%s; ", $2 }
    END { if (!n) printf "no job ran; " }' "$work/log" "$work/jobs") || without="(the log could not be read); "
[ -z "$without" ] || red="${red:+$red }no CD data in: $without"
grep -qxF "success	$j_pictures" "$work/jobs" || red="${red:+$red }no successful pictures job"
grep -qxF "success	$j_intel" "$work/jobs" || red="${red:+$red }no successful pictures intel job; "

# the tests: each test job's summary from ctest (summed by kind), and the skipped and not run ones by name
git show "$h:tests/ci/skipped-tests.txt" > "$work/allowed" 2>/dev/null || : > "$work/allowed"
awk -F'\t' -v plan="$j_plan" -v pic="$j_pictures" -v intel="$j_intel" -v mac="$mac_shards" '
    FILENAME == ARGV[1] { if ($1 != "skipped" && $2 != "gate" && $2 != plan && $2 != pic && $2 != intel) test_job[$2] = 1; next }
    FILENAME == ARGV[2] { split($0, w, " "); if (w[1] == "linux" || w[1] == "macos") allowed[w[1] " " w[2]] = 1; next }
    !($1 in test_job) { next }
    {
        os = ($1 ~ mac) ? "macos" : "linux"
        if ($3 ~ /[0-9]+% tests passed(, [0-9]+ tests? failed)? out of [0-9]+/) {
            n = $3; sub(/.*out of /, "", n); summary[$1] = 1
            kind = ($1 ~ /sanitizers/) ? "sanitizers" : "tests"; total[(os == "macos" ? "macos " : "") kind] += n
        }
        if (match($3, /Test +#[0-9]+: [A-Za-z0-9_.-]+ [. ]*\*\*\*(Skipped|Not Run)/)) {
            name = substr($3, RSTART, RLENGTH); sub(/Test +#[0-9]+: /, "", name); what = name; sub(/ .*/, "", name)
            if (what ~ /Not Run/) print "notrun " name
            else { skipped[name] = 1; if (!((os " " name) in allowed)) print "unexpected " name }
        }
    }
    END {
        for (j in test_job) if (!(j in summary)) print "nosummary " j
        for (k in total) print "total " total[k] " " k
        for (s in skipped) print "skipped " s
    }' "$work/jobs" "$work/allowed" "$work/log" > "$work/raw" || red="${red:+$red }the tests in the log could not be read (awk failed); "
sort -u "$work/raw" > "$work/tests" || red="${red:+$red }the tests could not be sorted; "
pick() { sed -n "s/^$1 //p" "$work/tests" | tr '\n' ' ' | sed 's/ $//'; }
[ -z "$(pick unexpected)" ] || red="${red:+$red }skipped and not expected: $(pick unexpected); "
[ -z "$(pick notrun)" ] || red="${red:+$red }not run: $(pick notrun); "
sed -n 's/^nosummary //p' "$work/tests" > "$work/nosummary"
[ ! -s "$work/nosummary" ] || red="${red:+$red }no test summary in: $(tr '\n' ';' < "$work/nosummary") "
totals=$(sed -n 's/^total //p' "$work/tests" | sort -k2 -r | tr '\n' ',' | sed 's/,$//; s/,/, /g')
skipped=$(pick skipped)
echo "tests run: ${totals:-none}; skipped: ${skipped:-none}"
if awk -F'\t' -v mac="$mac_shards" '$1 != "skipped" && $2 ~ mac { found = 1 } END { exit !found }' "$work/jobs"; then ran="linux+macos"; else ran=linux; fi

# a test that is no longer registered fails nothing: each kind ran at least its count (raise the counts as tests are added)
git show "$h:tests/ci/test-counts.txt" > "$work/counts" 2>/dev/null || : > "$work/counts"
short=$(awk -v ran="$ran" '
    FILENAME == ARGV[1] { if ($1 == "total") { n = $2; sub(/^total [0-9]+ /, ""); got[$0] = n } next }
    $1 == "linux" || ($1 == "macos" && ran == "linux+macos") {
        k = ($1 == "macos" ? "macos " : "") $2; listed[k] = 1
        if (got[k] + 0 < $3 + 0) printf "%s ran %d, expected %d; ", k, got[k], $3
    }
    END {
        split("tests,sanitizers" (ran == "linux+macos" ? ",macos tests,macos sanitizers" : ""), need, ",")
        for (i in need) if (!(need[i] in listed)) printf "no expected count for %s; ", need[i]
    }' "$work/tests" "$work/counts") || short="(the counts could not be compared); "
[ -z "$short" ] || red="${red:+$red }fewer tests than tests/ci/test-counts.txt: $short"

[ "$ran" = linux+macos ] || red="${red:+$red }the macOS jobs did not run; "
# whole WHAT ID SUFFIX: that run of the same hash is successful as a whole, and its job of each of the three systems (the system's name and SUFFIX) is too
whole() {
    ended=$("$gh" run view "$2" --json conclusion -q .conclusion)
    "$gh" run view "$2" --json jobs -q '.jobs[] | "\(.conclusion)\t\(.name)"' > "$work/other" || : > "$work/other"
    [ "$ended" = success ] || red="${red:+$red }$1 run $2 ended in $ended: $(awk -F'\t' '$1 != "success" && $1 != "skipped" { printf "%s; ", $2 }' "$work/other") "
    for system in linux macos windows; do
        grep -qx "success	$system$3" "$work/other" || red="${red:+$red }no successful $1 job for $system; "
    done
}
whole Checks "$checks" " · build + tests"
[ -z "$pack" ] || whole "Build Test" "$pack" ""

# any line of the messages, not git's trailers: those are the last paragraph only, and a Co-Authored-By paragraph comes after
menus=$(git log --format=%B "$base..$h" | sed -n 's/^Expected-Menus:[[:space:]]*//p' | tr '\n' ' ' | sed 's/^ *//; s/ *$//')
if [ -n "$red" ]; then verdict RED ": ${red% } (run $id, base $base, checks $checks${pack:+, packages $pack})"; exit 1; fi
verdict GREEN " ($ran) (run $id, base $base, checks $checks${pack:+, packages $pack})${menus:+ expected menus: $menus}"
