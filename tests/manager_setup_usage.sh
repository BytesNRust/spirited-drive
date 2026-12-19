#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Setup's USAGE DATA row, headless: it says whether anonymous usage data is shared; TURN ON and TURN OFF change the player's answer (usage.cfg), the next start keeps it,
# and with the update check off (the one control for both) the button is shaded and does nothing.
# usage: manager_setup_usage.sh <tnfs-launcher>
set -eu
manager=$1
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_manager.XXXXXX")
trap 'rm -rf "${work:?}"' EXIT
export SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy TNFS_NO_SEND=1
unset APPIMAGE APPDIR RECOMPLAUNCHER TNFS_PREF_DIR
cd "$work"

fail() { echo "FAIL: $1" >&2; cat "$work/out" >&2; exit 1; }
last() { sed -n "s/^$1: //p" "$work/out" | tail -1; }
run() {
    clicks=
    for w in "$@"; do clicks="$clicks --click $w"; done
    # shellcheck disable=SC2086
    "$manager" --user "$work/player" --game "$work/no-game" --frames 3 --click page_setup $clicks > "$work/out" 2>&1 || fail "the Manager did not run ($*)"
}
mkdir -p "$work/player/gamedata"
: > "$work/player/gamedata/NFS_WIN.EXE"
: > "$work/player/gamedata/.accepted"

run
[ "$(last 'usage data')" = "off" ] || fail "a new player shares: '$(last 'usage data')'"
[ ! -e "$work/player/usage.cfg" ] || fail "a start wrote usage.cfg"

run setup_usage
[ "$(last 'usage data')" = "on" ] || fail "after TURN ON: '$(last 'usage data')'"
grep -qx 'share=1' "$work/player/usage.cfg" || fail "TURN ON kept no consent: $(cat "$work/player/usage.cfg" 2>&1)"

run
[ "$(last 'usage data')" = "on" ] || fail "the next start forgot the answer: '$(last 'usage data')'"

run setup_usage
[ "$(last 'usage data')" = "off" ] || fail "after TURN OFF: '$(last 'usage data')'"
! grep -qx 'share=1' "$work/player/usage.cfg" 2>/dev/null || fail "TURN OFF kept the consent: $(cat "$work/player/usage.cfg" 2>&1)"

# the update check off (an old layout's extras.cfg, which the Manager moves first) wins over a consent: nothing is shared, and TURN ON is shaded
mkdir -p "$work/old/gamedata"
: > "$work/old/gamedata/NFS_WIN.EXE"
: > "$work/old/gamedata/.accepted"
printf 'update_check=0\n' > "$work/old/extras.cfg"
printf 'laps=5\n' > "$work/old/port.cfg"
"$manager" --user "$work/old" --game "$work/no-game" --frames 3 --click page_setup --click setup_usage > "$work/out" 2>&1 || fail "the Manager did not run (update check off)"
[ "$(last 'usage data')" = "off" ] || fail "with the update check off: '$(last 'usage data')'"
[ ! -e "$work/old/usage.cfg" ] || fail "a shaded TURN ON wrote usage.cfg"

echo "ok"
