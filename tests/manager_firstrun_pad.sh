#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The Manager's first opening on a handheld (a Steam Deck: TNFS_HANDHELD=1, full screen), driven by the pad alone, no mouse: the welcome, its NEXT, the question about the anonymous
# counts (Yes or No, each reachable), and Play. Every button of the path takes a pad press to get to and one to press, and each answer is kept as the pad gave it.
# usage: manager_firstrun_pad.sh <tnfs-launcher> <the CD's folder>
set -eu
manager=$1
cd_files=$2
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_firstrun_pad.XXXXXX")
trap 'find "${work:?}" -type l -delete; rm -rf "${work:?}"' EXIT
export SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy TNFS_STATS_DRYRUN=9.9.9 TNFS_NO_SEND=1 TNFS_HANDHELD=1
fail() { echo "FAIL: $1" >&2; cat "$work/out" >&2; echo "GATE-LOG: manager_firstrun_pad: $1"; exit 1; }
# the last "focus:" line of the run is where the pad ended
last_focus() { grep '^focus: ' "$work/out" | tail -1; }
player() { rm -rf "${work:?}/$1"; mkdir -p "$work/$1"; ln -s "$cd_files" "$work/$1/gamedata"; }
# each run is a first opening of a new folder
run() { dir=$1; shift; player "$dir"; clicks=; for w in "$@"; do clicks="$clicks --click pad:$w"; done
    # shellcheck disable=SC2086
    "$manager" --user "$work/$dir" --first-play --game "$work/no-game" --frames 60 $clicks > "$work/out" 2>&1 || fail "the Manager did not run ($dir $*)"; }
flag() { grep -qx "$2=1" "$work/$1/stats.cfg" 2> /dev/null; }

# the welcome: a press to the right reaches NEXT
run welcome right
[ "$(last_focus)" = "focus: welcome_next" ] || fail "the pad did not reach NEXT of the welcome ($(last_focus))"
# NEXT pressed: the question is asked
run welcome right a
grep -qxF "copy: ask-usage" "$work/out" || fail "NEXT by the pad did not ask the question"
# the question opens with no button chosen: the first press lands on No, a second one back on Yes
run welcome right a right
[ "$(last_focus)" = "focus: setup_usage_no" ] || fail "the pad did not reach No ($(last_focus))"
run welcome right a right left
[ "$(last_focus)" = "focus: setup_usage_yes" ] || fail "the pad did not reach Yes ($(last_focus))"

# Yes by the pad: counted, the consent kept, and Play is the page with its button under the pad
run yes right a right left a
flag yes usage_yes || fail "Yes by the pad was not counted"
[ -f "$work/yes/usage.cfg" ] || fail "Yes by the pad kept no consent"
grep -qxF "page: Drive" "$work/out" || fail "after Yes the Manager is not on Play"
[ "$(last_focus)" = "focus: play" ] || fail "after Yes the pad is not on the Play button ($(last_focus))"

# No by the pad: counted as No, no consent, and the same Play
run no right a right a
flag no usage_no || fail "No by the pad was not counted"
! flag no usage_yes || fail "No by the pad counted a Yes"
[ ! -e "$work/no/usage.cfg" ] || fail "No by the pad kept a consent"
[ "$(last_focus)" = "focus: play" ] || fail "after No the pad is not on the Play button ($(last_focus))"
# and Play pressed by the pad starts the game's run: the Manager leaves the Play page's button pressed without an error
run no right a right a a
grep -qxF "page: Drive" "$work/out" || fail "Play by the pad left the Drive page"
