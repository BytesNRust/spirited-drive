#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# A first start through the Spirited Drive Manager with the keyboard only, headless, on the real CD files (the folder stands for the file dialog's answer): the
# usage question is answered with the arrows and Enter, the Manager goes to Play with PLAY focused, and Enter plays.
# usage: manager_keys_start.sh <tnfs-launcher> <the CD's folder>
set -eu
manager=$1
cd_files=$2
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_manager.XXXXXX")
trap 'rm -rf "${work:?}"' EXIT
export SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy TNFS_STATS_DRYRUN=9.9.9 TNFS_NO_SEND=1
cd "$work"
game="$work/a game"

fail() { echo "FAIL: $1" >&2; cat "$work/out" >&2; [ ! -f "$work/args" ] || cat "$work/args" >&2; exit 1; }
has() { grep -qxF "$1" "$work/out" || fail "no line '$1'"; }
last() { sed -n "s/^$1: //p" "$work/out" | tail -1; }
mkdir "$work/player"
# the stand-in game writes its arguments, and whether it found a session's mark (it would count it as a crash)
printf '#!/bin/sh\nprintf "%%s\\n" "$@" > "%s"\n[ ! -e "$2/running.cfg" ] || echo mark > "%s"\nexit 0\n' "$work/args" "$work/mark" > "$game"
chmod +x "$game"

# Right to NEXT, Enter, Enter on INSTALL; then Right to No, Left to Yes, Right to No again, Enter; then Enter on PLAY
"$manager" --user "$work/player" --game "$game" --frames 3 --click "drop:$cd_files" --click key:Right --click key:Return --click key:Return --click key:Right --click key:Left --click key:Right --click key:Return --click key:Return > "$work/out" 2>&1 \
    || fail "the Manager did not run"
has "copy: ask-usage"
has "copy: done"
walked=$(sed -n '/^copy: ask-usage$/,$s/^focus: //p' "$work/out" | head -3 | tr '\n' ' ')
[ "$walked" = "setup_usage_no setup_usage_yes setup_usage_no " ] || fail "the arrows on the usage question: $walked"
grep -qx "usage_no=1" "$work/player/stats.cfg" 2>/dev/null || fail "the answer was not counted"
[ -f "$work/args" ] || fail "Enter on PLAY did not play"
[ "$(last page)" = "Drive" ] || fail "the answer did not lead to Play: $(last page)"
grep -qx "profile=restored" "$work/player/port.cfg" 2>/dev/null || fail "the game's own icon would not start in the Manager's mode"

# Yes, then PLAY with the Manager open: the game finds no mark of a session that ended badly
rm -f "$work/args"
mkdir "$work/yes"
"$manager" --user "$work/yes" --game "$game" --frames 3 --click "drop:$cd_files" --click key:Right --click key:Return --click key:Return --click key:Right --click key:Left --click key:Return --click key:Return > "$work/out" 2>&1 \
    || fail "the Manager did not run (yes)"
grep -q '^share=1' "$work/yes/usage.cfg" 2>/dev/null || fail "Yes was not kept"
[ -f "$work/args" ] || fail "Enter on PLAY did not play (yes)"
[ ! -e "$work/mark" ] || fail "the game found the Manager's session mark: a false crash"
echo ok
