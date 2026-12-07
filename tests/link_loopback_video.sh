#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# tools/link_loopback.sh gives the host a window on Windows in hostclose only: the host's window is closed from outside (taskkill posts WM_CLOSE to windows, and a game on the dummy video driver has none, so no
# goodbye left; Validate run 47714092546 passed with the windows driver). Everywhere else, and for every other machine and mode, the video driver stays dummy.
# A fake game writes the video driver it was started with; a fake uname makes the script think it runs on Windows. A stand-in timeout
# runs the fake game: the macOS runners have no timeout command, and without one the game never started (Nightly 47785807244).
# usage: link_loopback_video.sh REPO      Exit 0 = pass.
set -u
repo=${1:?usage: link_loopback_video.sh REPO}
work=$(mktemp -d)
trap 'find "$work" -delete' EXIT
mkdir -p "$work/build" "$work/bin" "$work/tools"
printf '#!/bin/sh\n# timeout -k K DURATION COMMAND...: the fake game ends at once\nshift 3\nexec "$@"\n' > "$work/tools/timeout"
chmod +x "$work/tools/timeout"
# the fake game: the machine it is (its --user folder is OUT/NAME/mods/user) writes the drivers it was started with to seen.NAME.PID
printf '#!/bin/sh\nwhile [ $# -gt 0 ] && [ "$1" != --user ]; do shift; done\necho "$SDL_VIDEO_DRIVER $SDL_RENDER_DRIVER" > "$(dirname "$0")/../seen.$(basename "$(dirname "$(dirname "$2")")").$$"\nexit 1\n' > "$work/build/tnfs"
chmod +x "$work/build/tnfs"
printf '#!/bin/sh\necho MINGW64_NT-10.0\n' > "$work/bin/uname"
chmod +x "$work/bin/uname"
failures=0
fail() { echo "FAIL: $*"; failures=$((failures + 1)); echo "GATE-LOG: link_loopback_video: ${*%%:*}"; }
# run MODE WINDOWS(0/1) -> the host's "video render" (its seen.host.*: the first guest starts with the host, so the files are not the host's alone)
run() {
    rm -rf "$work/out" "$work"/seen.*
    local path="$work/tools:$PATH"
    [ "$2" = 1 ] && path="$work/bin:$path"
    env PATH="$path" STEP_TIMEOUT=10 RACE_TIMEOUT=10 OVERALL=20 BASE_PORT=15930 sh "$repo/tools/link_loopback.sh" "$work/build" "$1" "$work/out" > "$work/run.out" 2>&1
    cat "$work"/seen.host.* 2> /dev/null | head -1
}
[ "$(run hostclose 1)" = "windows software" ] || fail "hostclose on Windows: the host did not start with the windows video driver"
[ "$(run hostclose 0)" = "dummy " ] || fail "hostclose elsewhere: the host did not keep the dummy video driver"
[ "$(run finish 1)" = "dummy " ] || fail "another mode on Windows: the host did not keep the dummy video driver"
[ $failures -eq 0 ] || exit 1
echo "link_loopback_video: ok"
