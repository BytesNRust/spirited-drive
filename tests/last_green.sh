#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# tools/last_green.sh: the newest of main's first-parent commits that the release's check (here a made-up one) calls green; the newer ones' reasons on stderr;
# a commit that could not be asked about stops the walk
# usage: last_green.sh REPO
set -u
repo=${1:?usage: last_green.sh REPO}
work=$(mktemp -d)
trap 'find "$work" -delete' EXIT
failures=0
fail() { echo "FAIL: $*" >&2; failures=$((failures + 1)); }

# a history: c1, then a side branch s1 merged as m2 (its first parent c1), then c3, c4 (the newest)
g() { git -C "$work/git" -c user.name=t -c user.email=t@t -c commit.gpgsign=false -c core.hooksPath=/dev/null "$@"; }   # no hook of the machine's adds to a message
mkdir "$work/git"
g init -q -b main
c() { echo "$1" > "$work/git/f"; g add f; g commit -q -m "$1"; g rev-parse HEAD; }
c1=$(c c1)
g switch -q -c side
s1=$(c s1)
g switch -q main
g merge -q --no-ff -m m2 side
m2=$(g rev-parse HEAD)
c3=$(c c3)
c4=$(c c4)

# the made-up check: green for the hashes in $work/green, not known for those in $work/unknown, else no (with its reason), and a night's warning on stdout
cat > "$work/check" <<'EOF'
#!/bin/sh
echo "::warning::the last Nightly on main ended in failure 1 abc"
grep -qx "$1" "$FAKE_DIR/green" 2>/dev/null && exit 0
grep -qx "$1" "$FAKE_DIR/unknown" 2>/dev/null && { echo "gate_release_green: the runs could not be listed" >&2; exit 2; }
echo "gate_release_green: no green Gate on $1" >&2
exit 1
EOF
export FAKE_DIR="$work" LAST_GREEN_CHECK="sh $work/check"
run() {   # run N [lines green] -- [lines unknown]: out (stdout), err, rc
    : > "$work/green"
    : > "$work/unknown"
    n=$1
    shift
    to=green
    for a in "$@"; do
        [ "$a" = -- ] && { to=unknown; continue; }
        echo "$a" >> "$work/$to"
    done
    out=$(cd "$work/git" && sh "$repo/tools/last_green.sh" "$n" main 2> "$work/err")
    rc=$?
    err=$(cat "$work/err")
}

run 10 "$c4" "$c3"
[ $rc -eq 0 ] && [ "$out" = "$c4 c4" ] || fail "the newest green is not given (status $rc): $out"
[ -z "$(printf '%s\n' "$err" | grep -v '::warning::')" ] || fail "a reason for a commit that is green: $err"
printf '%s\n' "$out" | grep -q warning && fail "the night's warning went to stdout: $out"
run 10 "$m2"
[ $rc -eq 0 ] && [ "$out" = "$m2 m2" ] || fail "the merge, third newest and green, is not given (status $rc): $out"
[ "$(printf '%s\n' "$err" | grep -c '^last_green: ')" -eq 2 ] || fail "not one reason line each for c4 and c3: $err"
printf '%s\n' "$err" | grep -q "$(echo "$c3" | cut -c1-8): gate_release_green: no green Gate" || fail "c3's reason is not said: $err"
run 10 "$s1"
[ $rc -eq 1 ] && [ -z "$out" ] || fail "the side branch's commit, not on main's first-parent line, was given (status $rc): $out"
run 10
[ $rc -eq 1 ] && [ -z "$out" ] || fail "with none green, status $rc: $out"
printf '%s\n' "$err" | grep -q "none of main's last 10 commits is green" || fail "none green is not said: $err"
run 2 "$m2"
[ $rc -eq 1 ] || fail "a green commit past the N asked for was taken (status $rc): $out"
run 10 "$m2" -- "$c3"
[ $rc -eq 2 ] && [ -z "$out" ] || fail "an older commit was given past one that could not be asked about (status $rc): $out"
printf '%s\n' "$err" | grep -q "$(echo "$c3" | cut -c1-8) could not be asked about (status 2)" || fail "the commit not asked about is not said: $err"
run x "$c4"
[ $rc -eq 2 ] || fail "N 'x' is status $rc, not 2"
out=$(cd "$work/git" && sh "$repo/tools/last_green.sh" 5 no-such-ref 2>&1)
[ $? -eq 2 ] || fail "a ref that is not there is not status 2: $out"

[ "$failures" = 0 ] || exit 1
echo ok
