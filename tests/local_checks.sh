#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# tools/local_checks.sh with a made-up cmake, ctest and picture check, in a scratch repository: it passes only for the commit it was given, with a clean tree, a clean build with no
# warning, every one of its tests run and passed, and the pictures ok. A skipped test is not a pass (ctest's own status is 0 then). No game, no CD data.
# usage: local_checks.sh REPO
set -u
repo=${1:?usage: local_checks.sh REPO}
command -v git >/dev/null || { echo "skip: no git"; exit 77; }
work=$(mktemp -d)
trap 'rm -rf "${work:?}"' EXIT
failures=0
fail() { echo "FAIL: $*"; failures=$((failures + 1)); }
export GIT_AUTHOR_NAME=t GIT_AUTHOR_EMAIL=t@t GIT_COMMITTER_NAME=t GIT_COMMITTER_EMAIL=t@t GIT_CONFIG_GLOBAL=/dev/null GIT_CONFIG_NOSYSTEM=1
r=$work/repo
mkdir -p "$r/tools" "$r/build/release"
cp "$repo/tools/local_checks.sh" "$r/tools/"
printf 'echo "$*" >> "$W/pictures.args"\necho "gate_pictures: made up"\nexit "${FAKE_PICTURES:-0}"\n' > "$r/tools/gate_pictures.sh"
printf 'build/\n' > "$r/.gitignore"
echo "CMAKE_HOME_DIRECTORY:INTERNAL=$r" > "$r/build/release/CMakeCache.txt"
git init -q -b main "$r" && git -C "$r" add . && git -C "$r" commit -q -m one || exit 1
one=$(git -C "$r" rev-parse HEAD)
cat > "$work/ctest" <<'SH'
#!/bin/sh
i=0
for n in editor_real_workspace_ansx editor_real_workspace_ldiabl editor_real_workspace_tracks editor_ui_io editor_ui_io_light; do
    i=$((i + 1)); r="   Passed"
    if [ "$n" = "${FAKE_NAME:-none}" ]; then r=$FAKE_RESULT; fi
    [ -z "$r" ] || echo "$i/5 Test #$i: $n ......$r    1.00 sec"
done
SH
cat > "$work/cmake" <<'SH'
#!/bin/sh
echo "$*" >> "$W/cmake.args"
[ -z "${FAKE_WARNING:-}" ] || echo "$FAKE_WARNING"
exit "${FAKE_BUILD:-0}"
SH
chmod +x "$work/cmake" "$work/ctest"
run() {   # run HASH ENV...: the script's output in $out, its status in $rc
    hash=$1; shift
    rm -f "$work/cmake.args" "$work/pictures.args"
    out=$(env W="$work" CMAKE="$work/cmake" CTEST="$work/ctest" "$@" sh "$r/tools/local_checks.sh" "$hash" 2>&1)
    rc=$?
}
red() {   # red WORDS ENV...: not status 0, WORDS said, no ok line
    words=$1; shift
    run "$one" "$@"
    [ $rc -ne 0 ] || fail "$* passed: $out"
    case $out in *"$words"*) ;; *) fail "$* does not say '$words': $out" ;; esac
    case $out in *"local_checks: ok"*) fail "$* says ok too: $out" ;; esac
}
run "$one" FAKE_NOTHING=1
[ $rc -eq 0 ] || fail "a good run is status $rc: $out"
printf '%s\n' "$out" | grep -qx "local_checks: ok $one: 5 of 5 tests, no warnings, pictures ok" || fail "no ok line with the commit: $out"
grep -q -- "--clean-first" "$work/cmake.args" || fail "the build is not a clean one (a second run would see no warnings): $(cat "$work/cmake.args")"
grep -q "^- build/release " "$work/pictures.args" || fail "the picture checks are not run without the menus: $(cat "$work/pictures.args" 2>/dev/null)"
run "$one" "FAKE_WARNING=ld: warning: ignoring duplicate libraries"
[ $rc -eq 0 ] || fail "the linker's own warning fails it: $out"
red "NOT PASSED: editor_real_workspace_tracks" FAKE_NAME=editor_real_workspace_tracks "FAKE_RESULT=***Skipped"
red "NOT PASSED: editor_ui_io" FAKE_NAME=editor_ui_io "FAKE_RESULT=***Failed"
red "NOT PASSED: editor_ui_io_light" FAKE_NAME=editor_ui_io_light FAKE_RESULT=
red "the build failed" FAKE_BUILD=1
red "compiler warnings" "FAKE_WARNING=/x/a.c:1:2: warning: unused variable [-Wunused-variable]"
red "pictures FAILED" FAKE_PICTURES=1
kept=$(printf '%s\n' "$out" | sed -n 's/^local_checks: the build and picture logs are in //p')
[ -f "$kept/build.log" ] || fail "a failed run does not keep its logs: $out"
[ -z "$kept" ] || rm -rf "${kept:?}"
# a build folder configured from another tree, or one that does not say: nothing is built
for from in "CMAKE_HOME_DIRECTORY:INTERNAL=$work" "OTHER=1"; do
    echo "$from" > "$r/build/release/CMakeCache.txt"
    run "$one" FAKE_NOTHING=1
    [ $rc -ne 0 ] && [ ! -f "$work/cmake.args" ] || fail "a build folder with '$from' was used: $out"
done
echo "CMAKE_HOME_DIRECTORY:INTERNAL=$r" > "$r/build/release/CMakeCache.txt"
# another commit, or a tree that is not the commit's: nothing is built
echo x > "$r/new.c"
run "$one" FAKE_NOTHING=1
[ $rc -ne 0 ] && [ ! -f "$work/cmake.args" ] || fail "a dirty tree was checked: $out"
rm "$r/new.c"
git -C "$r" commit -q --allow-empty -m two
run "$one" FAKE_NOTHING=1
[ $rc -ne 0 ] && [ ! -f "$work/cmake.args" ] || fail "a commit that is not checked out was checked: $out"
run no-such-commit FAKE_NOTHING=1
[ $rc -ne 0 ] || fail "no such commit passed: $out"
[ "$failures" -eq 0 ] && echo "local_checks: ok"
exit "$failures"
