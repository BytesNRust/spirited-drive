#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Spirited Drive Manager with a gamepad, headless: a virtual pad is plugged in after the start (--click pad:BUTTON presses and releases one, through SDL's own gamepad path), Play has the focus
# at the start, Start plays from anywhere, the D-pad moves the focus along the Play bar, L1 and R1 change the page, and a pad button sets pad mode (same size: the design has no larger one) until the mouse moves.
# usage: manager_pad.sh <tnfs-launcher>
set -eu
manager=$1
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_manager.XXXXXX")
trap 'rm -rf "${work:?}"' EXIT
export SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy
game="$work/a game"

fail() { echo "FAIL: $1" >&2; cat "$work/out" >&2; [ ! -f "$work/args" ] || cat "$work/args" >&2; exit 1; }
has() { grep -qxF "$1" "$work/out" || fail "no line '$1'"; }
last() { grep "^$1" "$work/out" | tail -1; }
run() {
    rm -f "$work/args"
    clicks=
    for w in "$@"; do clicks="$clicks --click $w"; done
    # shellcheck disable=SC2086
    "$manager" --user "$work/player" --game "$game" --frames 3 $clicks > "$work/out" 2>&1 || fail "the Manager did not run ($*)"
}
mkdir -p "$work/player/gamedata"
printf 'mode=restomod\n' > "$work/player/manager.ini"   # these check Restomod's editions; a fresh install is Restored
: > "$work/player/gamedata/NFS_WIN.EXE"   # a copy of the CD: Setup does not hold the Manager
mkdir -p "$work/player/editions"   # an edition besides Standard: the edition is offered
printf 'name=Alpha\ncars=viper\ntracks=alpine\n' > "$work/player/editions/alpha.ini"
: > "$work/player/gamedata/.accepted"
printf '#!/bin/sh\nprintf "%%s\\n" "$@" > "%s"\nexit 0\n' "$work/args" > "$game"
chmod +x "$game"

# the start: no pad, normal targets, and Play has the focus (a pad needs no first move to reach it)
run
has "pad mode: 0"
has "focus: play"

# A plays at once, no move first
run pad:a
[ -f "$work/args" ] || fail "A did not play at the start"

# Start plays from anywhere
run pad:start
[ -f "$work/args" ] || fail "Start did not play"
[ "$(tr '\n' ' ' < "$work/args")" = "--user $work/player --mode restomod --edition original " ] || fail "Start played with: $(tr '\n' ' ' < "$work/args")"

# the D-pad: left from PLAY to the edition, up from it to the profile radios
run pad:left
[ "$(last 'focus: ')" = "focus: edition" ] || fail "left from Play: $(last 'focus: ')"
run pad:left pad:up
[ "$(last 'focus: ')" = "focus: mode_restomod" ] || fail "left then up from Play: $(last 'focus: ')"
run pad:left pad:up pad:down
[ "$(last 'focus: ')" = "focus: edition" ] || fail "down from the Restomod radio: $(last 'focus: ')"
run pad:left pad:right
[ "$(last 'focus: ')" = "focus: play" ] || fail "left then right: $(last 'focus: ')"

# L1 and R1 go through the sidebar's pages, round
run pad:r1
[ "$(last 'page: ')" = "page: Setup" ] || fail "R1 from Play: $(last 'page: ')"
run pad:r1 pad:r1 pad:r1 pad:r1
[ "$(last 'page: ')" = "page: Drive" ] || fail "R1 round the pages: $(last 'page: ')"
run pad:l1
[ "$(last 'page: ')" = "page: Mods" ] || fail "L1 from Play: $(last 'page: ')"

# a pad button sets pad mode and keeps the size, the mouse ends it
run pad:r1
has "pad mode: 1"
has "scale: 1.00"
run pad:r1 page_play
[ "$(last 'pad mode: ')" = "pad mode: 0" ] || fail "the mouse did not end pad mode"
# with a popup open, Start does not play and L1 and R1 do not change the page (which would drop the popup)
run edition pad:start
[ ! -f "$work/args" ] || fail "Start played with the editions popup open"
run edition pad:r1
[ "$(last 'page: ')" = "page: Drive" ] || fail "R1 with a popup open: $(last 'page: ')"
run edition pad:l1
[ "$(last 'page: ')" = "page: Drive" ] || fail "L1 with a popup open: $(last 'page: ')"

# the left stick past its dead zone sets pad mode as a button does, a drifting one does not
run pad:stick_down
has "pad mode: 1"
run pad:stick_drift
has "pad mode: 0"
echo ok
