#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# RecompLauncher's Easy Setup step as it runs: `tnfs --setup-cd --user DIR --cd-from=PATH`, no window, no question, no setting written. A CD that is not the PC Special
# Edition's: the last line is "wrong-input game <why>" and the exit code 2; no CD and no copy: 1; the right one: "progress" lines, the copy in DIR/gamedata, exit 0; again with
# the copy there and no --cd-from (keeps_copy): 0. The first start and the usage question are the game's own at its first start (stats_funnel_data).
# usage: setup_cd_flow.sh <tnfs> <repository>   (exit 77: no CD data here)
set -eu
game=$1
repo=$2
[ -f "$repo/original/NFS_WIN.EXE" ] || { echo "no original/ here"; exit 77; }
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_setup_cd.XXXXXX")
trap 'rm -rf "${work:?}"' EXIT
export SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy TNFS_NO_SEND=1
export HOME="$work/home" CFFIXED_USER_HOME="$work/home" XDG_DATA_HOME="$work/home/share"
unset TNFS_PREF_DIR || true
fail() { echo "FAIL: $1" >&2; cat "$work/out" >&2; echo "GATE-LOG: setup_cd_flow: $1"; exit 1; }
user="$work/u"
mkdir -p "$user"
run() { rc=0; "$game" --setup-cd --user "$user" "$@" > "$work/out" 2>&1 < /dev/null || rc=$?; }

# a folder that is not a CD
mkdir -p "$work/other"
echo hello > "$work/other/README"
run "--cd-from=$work/other"
[ "$rc" = 2 ] || fail "a wrong CD ended with $rc, not 2"
tail -n 1 "$work/out" | grep -q '^wrong-input game ' || fail "a wrong CD: the last line is not wrong-input game"
[ ! -e "$user/gamedata/NFS_WIN.EXE" ] || fail "a wrong CD was copied"

# an incomplete CD (the exe is right, the rest is not there): refused, and the reason says what to do
mkdir -p "$work/part"
cp "$repo/original/NFS_WIN.EXE" "$work/part/"
run "--cd-from=$work/part"
[ "$rc" = 2 ] || fail "an incomplete CD ended with $rc, not 2"
tail -n 1 "$work/out" | grep -q '^wrong-input game .*Choose the whole CD' || fail "an incomplete CD: the reason does not say what to do"
[ ! -e "$user/gamedata/NFS_WIN.EXE" ] || fail "an incomplete CD was copied"

# nothing given, nothing there
run
[ "$rc" = 1 ] || fail "no CD and no copy ended with $rc, not 1"

# the right one
run "--cd-from=$repo/original"
[ "$rc" = 0 ] || fail "the CD ended with $rc"
[ -f "$user/gamedata/NFS_WIN.EXE" ] || fail "the copy was not made"
tail -n 1 "$work/out" | grep -q '^progress 1.00 ' || fail "the last line is not progress 1.00"
grep -qv '^progress [01]\.[0-9][0-9] ' "$work/out" && fail "a line that is not a progress line"
for settings in port.cfg stock.cfg restored.cfg restomod.cfg extras.cfg config.dat usage.cfg stats.cfg; do
    [ ! -e "$user/$settings" ] || fail "the step wrote $settings: the first start must still find a new install"
done

# the launcher runs it again with the copy gone: the argument with the CD left out
run
[ "$rc" = 0 ] || fail "the step with the copy there and no CD ended with $rc"
[ "$(tail -n 1 "$work/out")" = "progress 1 Already built" ] || fail "the repeat: the last line is not the guide's progress 1 Already built"
