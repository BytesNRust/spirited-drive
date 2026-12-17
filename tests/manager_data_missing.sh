#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The data folder location.cfg names is not there (a drive unplugged), headless: the Manager says so, with its path, on SETUP instead of the first start's steps, takes
# no CD, and writes nothing there. The home folder is a temporary one (macOS and Linux find the default folder under it).
# usage: manager_data_missing.sh <tnfs-launcher>
set -eu
manager=$1
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_data_missing.XXXXXX")
work=$(cd "$work" && pwd -P)
trap 'rm -rf "${work:?}"' EXIT
export SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy TNFS_NO_SEND=1
export HOME="$work/home" CFFIXED_USER_HOME="$work/home" XDG_DATA_HOME="$work/home/share"
unset TNFS_PREF_DIR || true
cd "$work"

fail() { echo "FAIL: $1" >&2; cat "$work/out" >&2; exit 1; }
case $(uname) in
    Darwin) base="$work/home/Library/Application Support/Spirited Drive" ;;
    *) base="$work/home/share/Spirited Drive" ;;
esac
mkdir -p "$base" "$work/cd"
gone="$work/drive/Spirited Drive/"
printf '%s\n' "$gone" > "$base/location.cfg"

"$manager" --game "$work/no-game" --frames 3 --click "drop:$work/cd" > "$work/out" 2>&1 || fail "the Manager did not run"
grep -qxF "page: setup" "$work/out" || fail "not on SETUP"
grep -qxF "data missing: $gone" "$work/out" || fail "no word that the data folder is not found"
! grep -q '^assistant: ' "$work/out" || fail "the first start's steps are offered"
[ ! -e "$work/drive" ] || fail "something was made where the data folder was"
[ "$(cat "$base/location.cfg")" = "$gone" ] || fail "location.cfg was changed"
echo ok
