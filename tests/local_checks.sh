#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# tools/local_checks.sh with a made-up cmake and ctest: it passes only when every one of its tests ran and passed. A skipped one (ctest's own status is 0 then), a missing one
# or a failing build fails it. No game, no CD data.
# usage: local_checks.sh REPO
set -u
repo=${1:?usage: local_checks.sh REPO}
work=$(mktemp -d)
trap 'rm -rf "${work:?}"' EXIT
failures=0
fail() { echo "FAIL: $*"; failures=$((failures + 1)); }
mkdir -p "$work/build"
: > "$work/build/CMakeCache.txt"
cat > "$work/ctest" <<'SH'
#!/bin/sh
i=0
for n in editor_real_workspace_ansx editor_real_workspace_ldiabl editor_real_workspace_tracks editor_ui_io editor_ui_io_light; do
    i=$((i + 1)); r="   Passed"
    if [ "$n" = "${FAKE_NAME:-none}" ]; then r=$FAKE_RESULT; fi
    [ -z "$r" ] || echo "$i/5 Test #$i: $n ......$r    1.00 sec"
done
SH
printf '#!/bin/sh\nexit "${FAKE_BUILD:-0}"\n' > "$work/cmake"
chmod +x "$work/ctest" "$work/cmake"
run() { out=$(env CMAKE="$work/cmake" CTEST="$work/ctest" "$@" sh "$repo/tools/local_checks.sh" "$work/build" 2>&1); rc=$?; }
run FAKE_NAME=none
[ $rc -eq 0 ] || fail "all passed is status $rc: $out"
for bad in "***Skipped" "***Failed" "***Not Run" ""; do
    run FAKE_NAME=editor_real_workspace_tracks "FAKE_RESULT=$bad"
    [ $rc -ne 0 ] || fail "a test '$bad' (empty: not run at all) passed: $out"
    case $out in *"NOT PASSED: editor_real_workspace_tracks"*) ;; *) fail "the test '$bad' is not named: $out" ;; esac
done
run FAKE_BUILD=1
[ $rc -ne 0 ] || fail "a failing build passed: $out"
[ "$failures" -eq 0 ] && echo "local_checks: ok"
exit "$failures"
