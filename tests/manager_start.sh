#!/bin/sh
# The game opens Spirited Drive Manager when a player's start cannot run (no CD data, an NFS_WIN.EXE it cannot use) or with --manager, and only then. A copy of
# the game beside a stand-in Manager, run from a folder with no original/.
# usage: tests/manager_start.sh <tnfs> <test_data_folder, which tells whether the data folder can be taken alone>
set -u
tnfs=$1 probe=$2
case "$tnfs" in *.exe) echo "manager_start: skipped, the stand-in is a shell script"; exit 77 ;; esac
work=$(mktemp -d)
trap 'rm -rf "${work:?}"' EXIT
fails=0
fail() { echo "FAIL: $*" >&2; fails=$((fails + 1)); }
cp "$tnfs" "$work/tnfs"
# `slow`: the Manager is open for longer than the game waits to see it fail, then writes `closed`
printf '#!/bin/sh\nw="%s"\necho "$@" >> "$w/opened"\n[ ! -f "$w/slow" ] || { sleep 4; "%s" alone "$w/u" && : > "$w/free"; : > "$w/closed"; }\n[ ! -f "$w/broken" ]\n' "$work" "$probe" > "$work/tnfs-launcher"
chmod +x "$work/tnfs-launcher"
# a video driver that does not exist: nothing can show here, and a start that goes on past the Manager ends by itself instead of waiting for someone
unset APPIMAGE
export SDL_VIDEO_DRIVER=none SDL_VIDEODRIVER=none ASAN_OPTIONS=detect_leaks=0
run() { rm -f "$work/opened"; (cd "$work" && ./tnfs "$@" > "$work/log" 2>&1); rc=$?; }
opened() { cat "$work/opened" 2>/dev/null; }

run --user "$work/u" --managed-updates
[ "$rc" = 0 ] || fail "no CD data: exit $rc: $(tail -3 "$work/log")"
[ "$(opened)" = "--user $work/u --managed-updates" ] || fail "no CD data: the Manager got '$(opened)'"

: > "$work/broken"
run --user "$work/u"
[ -n "$(opened)" ] || fail "the failing Manager was not started"
[ "$rc" != 0 ] || fail "a Manager that fails ended the start well"
grep -q 'CD' "$work/log" || fail "with a Manager that fails the game's own setup did not run: $(tail -3 "$work/log")"
rm -f "$work/broken"

mkdir -p "$work/copy/gamedata"
dd if=/dev/zero of="$work/copy/gamedata/NFS_WIN.EXE" bs=1 count=0 seek=1069056 2>/dev/null   # the right size, so it counts as installed; not the program
run --user "$work/copy"
[ "$rc" = 0 ] || fail "an unusable NFS_WIN.EXE: exit $rc: $(tail -3 "$work/log")"
[ "$(opened)" = "--user $work/copy --first-play" ] || fail "an unusable NFS_WIN.EXE: the Manager got '$(opened)'"   # a new install with a copy: the first opening, which the Manager's own checks then follow
# the same copy once the first opening was asked: the Manager only for the exe's problem, as before
printf 'usage_asked=1\n' > "$work/copy/stats.cfg"
run --user "$work/copy"
[ "$(opened)" = "--user $work/copy" ] || fail "an unusable NFS_WIN.EXE after the first opening: the Manager got '$(opened)'"

run --user "$work/u" --data "$work/nothing"
[ -z "$(opened)" ] || fail "--data opened the Manager"

export SDL_VIDEO_DRIVER=dummy SDL_VIDEODRIVER=dummy
run --user "$work/u"
[ -z "$(opened)" ] || fail "a headless run opened the Manager"
export SDL_VIDEO_DRIVER=none SDL_VIDEODRIVER=none

run --user "$work/u" --data "$work/nothing" --manager
[ "$rc" = 0 ] && [ "$(opened)" = "--user $work/u" ] || fail "--manager: exit $rc, the Manager got '$(opened)'"

# RecompLauncher counts play time, sends crash reports and syncs saves by the program it started: under --managed-updates that program stays while the Manager is open
: > "$work/slow"
rm -f "$work/closed" "$work/free"
run --user "$work/u" --data "$work/nothing" --manager --managed-updates
[ "$rc" = 0 ] && [ -f "$work/closed" ] || fail "--managed-updates: the game ended (exit $rc) with the Manager still open"
[ -f "$work/free" ] || fail "--managed-updates: the waiting game still holds the data folder: a move from that Manager would be refused"
rm -f "$work/closed"
run --user "$work/u" --data "$work/nothing" --manager
[ "$rc" = 0 ] && [ ! -f "$work/closed" ] || fail "without --managed-updates the game waited for the Manager (exit $rc)"
sleep 4   # the Manager left open ends before its folder goes
# an AppImage is unmounted when the program it started ends (the Manager does not keep it mounted): there the game stays too
rm -f "$work/closed"
export APPIMAGE="$work/x.AppImage"
run --user "$work/u" --data "$work/nothing" --manager
[ "$rc" = 0 ] && [ -f "$work/closed" ] || fail "in an AppImage the game ended (exit $rc) with the Manager still open"
unset APPIMAGE
rm -f "$work/slow"

[ "$fails" = 0 ] || exit 1
echo ok
