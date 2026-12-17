#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# A system with no file chooser (Linux with neither a desktop portal nor zenity), headless: the first start says so under the step, with the way out, where CHOOSE and
# CHANGE used to do nothing. "nochooser:" answers the file dialog as SDL does when it cannot show one. The home folder is a temporary one.
# usage: manager_no_chooser.sh <tnfs-launcher>
set -eu
manager=$1
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_no_chooser.XXXXXX")
work=$(cd "$work" && pwd -P)
trap 'rm -rf "${work:?}"' EXIT
export SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy TNFS_NO_SEND=1
export HOME="$work/home" CFFIXED_USER_HOME="$work/home" XDG_DATA_HOME="$work/home/share"
unset TNFS_PREF_DIR || true
cd "$work"
mkdir -p "$work/cd"

fail() { echo "FAIL: $1" >&2; cat "$work/out" >&2; exit 1; }
run() { "$manager" --game "$work/no-game" --frames 3 "$@" > "$work/out" 2>&1 || fail "the Manager did not run ($*)"; }

run --click nochooser:cd
grep -q '^message: .*file chooser.*drop the .*ISO' "$work/out" || fail "step 1 says nothing about the missing chooser"
case $(uname) in
    Linux) grep -q '^message: .*zenity' "$work/out" || fail "Linux is not told about zenity" ;;
esac

# the way out it names works, and the word goes with it, on this step and the next; `after` is what the Manager says last, a block per page it shows
after() { awk '/^page: /{block=""} {block = block $0 "\n"} END {printf "%s", block}' "$work/out"; }
run --click nochooser:cd --click "drop:$work/cd"
after | grep -q '^assistant: 1 cd=/' || fail "the dropped CD was not taken"
! after | grep -q '^message: ' || fail "the word stays after the CD was dropped"
run --click nochooser:cd --click "drop:$work/cd" --click assist_next
! after | grep -q '^message: ' || fail "the word is carried to step 2"

run --click "drop:$work/cd" --click assist_next --click nochooser:data
grep -q '^message: .*file chooser' "$work/out" || fail "step 2 says nothing about the missing chooser"
echo ok
