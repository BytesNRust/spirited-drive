#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# A first start through the Spirited Drive Manager, headless, on the real CD files: given the folder, it is checked and copied behind
# the progress screen, the usage data question is asked once the copy is there, and the first start is counted once. CANCEL leaves nothing installed.
# usage: manager_setup_copy.sh <tnfs-launcher> <the CD's folder>
set -eu
manager=$1
cd_files=$2
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_manager.XXXXXX")
trap 'rm -rf "${work:?}"' EXIT
export SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy TNFS_STATS_DRYRUN=9.9.9 TNFS_NO_SEND=1
cd "$work"

fail() { echo "FAIL: $1" >&2; cat "$work/out" >&2; exit 1; }
has() { grep -qxF "$1" "$work/out" || fail "no line '$1'"; }
last() { sed -n "s/^$1: //p" "$work/out" | tail -1; }
# an event's flag, written when it is sent (each once per install)
counted() { grep -qx "$1=1" "$work/player/stats.cfg" 2>/dev/null; }
has_line() { grep -qxF "$1" "$work/out"; }
run() {
    clicks=
    for w in "$@"; do clicks="$clicks --click $w"; done
    # shellcheck disable=SC2086
    "$manager" --user "$work/player" --game "$work/no-game" --frames 3 $clicks > "$work/out" 2>&1 || fail "the Manager did not run ($*)"
}
mkdir "$work/player"

run "drop:$cd_files" assist_next assist_next now:gauge_cancel
has "copy: running"
has "copy: cancelled"
[ ! -e "$work/player/gamedata/NFS_WIN.EXE" ] || fail "a cancelled copy was installed"
counted first_start || fail "the first start was not counted"

# a copy that cannot be written, in a player folder with a long name: the reason stays inside the panel, above its buttons
long="$work/a player folder with a very long name, one of those that go on and on/and another one inside it, just as long as that"
mkdir -p "$long"
chmod a-w "$long"
"$manager" --user "$long" --game "$work/no-game" --frames 3 --click "drop:$cd_files" --click assist_next --click assist_next --click pad:up > "$work/out" 2>&1 || fail "the Manager did not run (failed copy)"
chmod u+w "$long"
has "copy: failed"
box=$(sed -n 's/^error box: //p' "$work/out" | tail -1)
[ -n "$box" ] || fail "the failed copy's reason is not shown"
echo "$box" | awk -F'|' '{ exit !($2 >= 190 && $2 + $4 <= 410 && $1 + $3 <= 936) }' || fail "the reason runs out of its panel: $box"

# the fade to black comes at the assistant -> progress screen cut, and at progress -> the final question (the alpha is in the run's lines: "fade: A", per frame)
TNFS_MANAGER_FADE=1 "$manager" --user "$work/fading" --game "$work/no-game" --frames 3 --click "drop:$cd_files" --click assist_next --click assist_next --click pad:up > "$work/out" 2>&1 || fail "the Manager did not run (fade)"
for at in "copy: running" "copy: ask-usage"; do
    sed -n "/^$at\$/,\$p" "$work/out" | grep -q '^fade: [1-9]' || fail "no fade at '$at'"
done

# the status block says the CD is there as soon as it is copied, while the question is still open
mkdir "$work/asking"
"$manager" --user "$work/asking" --game "$work/no-game" --frames 3 --click "drop:$cd_files" --click assist_next --click assist_next --click pad:up > "$work/out" 2>&1 || fail "the Manager did not run (asking)"
has "copy: ask-usage"
! has_line "copy: done" || fail "the question was answered by itself"
grep -q '^status: Installed|' "$work/out" || fail "the status block while asking: $(grep '^status' "$work/out" | tail -1)"

# the question's two buttons sit side by side: a pad's left and right move between them, No is answered with it, and the Manager goes to Play with PLAY focused
run "drop:$cd_files" assist_next assist_next pad:right pad:left pad:right pad:a
walked=$(sed -n '/^copy: ask-usage$/,$s/^focus: //p' "$work/out" | head -3 | tr '\n' ' ')
[ "$walked" = "setup_usage_no setup_usage_yes setup_usage_no " ] || fail "the pad on the usage question: $walked"
[ "$(last page)|$(last focus)" = "Drive|play" ] || fail "the answer did not lead to PLAY: page $(last page), focus $(last focus)"
grep -q '^status: Installed|' "$work/out" || fail "the status block after the copy: $(grep '^status' "$work/out" | tail -1)"
has "copy: ask-usage"
has "copy: done"
has "setup: 1=done 2=done 3=done 4=todo"   # port.cfg holds the mode, saved with the copy; the game has not run (no log)
[ -e "$work/player/gamedata/NFS_WIN.EXE" ] || fail "no copy made"
counted usage_no || fail "the answer was not counted"
grep -q '^share=1' "$work/player/usage.cfg" 2>/dev/null && fail "No was kept as Yes"

run
[ "$(last page)" = "Drive" ] || fail "an installed game did not open on Play: $(last page)"
echo "ok"
