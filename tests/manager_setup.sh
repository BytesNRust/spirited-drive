#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Spirited Drive Manager's Setup tab, headless: with no copy of the CD the Manager opens on Setup, and no other tab opens (the menu greys
# them, L1 and R1 included); Choose asks for the CD, a folder that is not the game is refused and counted, and once the copy is there
# the steps are ticked and everything opens (a real copy made here: manager_setup_copy.sh). The steps come from the files, so they are right on any start.
# usage: manager_setup.sh <tnfs-launcher>
set -eu
manager=$1
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_manager.XXXXXX")
trap 'rm -rf "${work:?}"' EXIT
export SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy
cd "$work"   # a development build takes an original/ of the current folder for the CD
game="$work/a game"

fail() { echo "FAIL: $1" >&2; cat "$work/out" >&2; [ ! -f "$work/args" ] || cat "$work/args" >&2; exit 1; }
has() { grep -qxF "$1" "$work/out" || fail "no line '$1'"; }
last() { sed -n "s/^$1: //p" "$work/out" | tail -1; }
# an event's flag, written when it is sent (each once per install)
counted() { grep -qx "$1=1" "$work/player/stats.cfg" 2>/dev/null; }
# run <clicks...>
run() {
    rm -f "$work/args"
    clicks=
    for w in "$@"; do clicks="$clicks --click $w"; done
    # shellcheck disable=SC2086
    "$manager" --user "$work/player" --game "$game" --frames 3 $clicks > "$work/out" 2>&1 || fail "the Manager did not run ($*)"
}
# the game: its arguments kept, then what its wizard leaves ($1: copy | nothing), and exit $2
stub() {
    {
        echo '#!/bin/sh'
        echo "printf '%s\\n' \"\$@\" > \"$work/args\""
        if [ "$1" = copy ]; then
            echo "mkdir -p \"$work/player/gamedata\""
            echo ": > \"$work/player/gamedata/NFS_WIN.EXE\""
            echo ": > \"$work/player/gamedata/.accepted\""
            echo ": > \"$work/player/port.cfg\""
        fi
        echo "exit $2"
    } > "$game"
    chmod +x "$game"
}

mkdir "$work/player"
stub nothing 1

# a player with no copy of the CD: Setup first, on the assistant's welcome, nothing else to go to
run
has "assistant: welcome"
[ "$(last page)" = "Setup" ] || fail "it did not open on Setup: $(last page)"
has "setup: 1=todo 2=waits 3=waits 4=waits"
for tab in page_play page_editions page_installed; do
    run "$tab"
    [ "$(last page)" = "Setup" ] || fail "$tab opened with no copy of the CD: $(last page)"
done
run pad:r1
[ "$(last page)" = "Setup" ] || fail "R1 left Setup with no copy of the CD: $(last page)"
run pad:l1
[ "$(last page)" = "Setup" ] || fail "L1 left Setup with no copy of the CD: $(last page)"
[ ! -f "$work/args" ] || fail "the game was started with no copy of the CD"

# NEXT goes to the CD; BACK there returns to the welcome
run assist_next
has "assistant: 1 cd=- button=CHOOSE"
has "page title: 1. COPY ORIGINAL CD"   # the steps are numbered, and every sub-page has a title
run assist_next assist_back
[ "$(last assistant)" = "welcome" ] || fail "BACK on step 1: $(last assistant)"

# Choose asks for the CD's folder or an image of it: the game is not started
run assist_next setup_choose setup_choose_folder
has "choose: folder"
run assist_next setup_choose setup_choose_iso
has "choose: image"
[ ! -f "$work/args" ] || fail "Choose started the game"

# CANCEL closes the question of which the CD is
run assist_next setup_choose setup_choose_cancel
[ "$(last focus)" = "setup_choose" ] || fail "CANCEL did not close the CD question: $(last focus)"
! grep -q '^choose:' "$work/out" || fail "CANCEL chose a CD"

# the assistant: the CD chosen (dropped on the welcome too) copies nothing yet; NEXT shows where the data goes, with the free space; BACK goes back a step and keeps the CD
mkdir "$work/chosen"
run "drop:$work/chosen"
has "assistant: 1 cd=$work/chosen button=CHANGE"
! grep -q '^copy: ' "$work/out" || fail "the CD was copied before INSTALL"
# --user named the player folder: there is no data step, so NEXT at the CD goes straight to the copy (an empty folder is not a CD: refused, back at the CD)
run "drop:$work/chosen" assist_next
has "copy: refused"
! grep -q '^assistant: 2' "$work/out" || fail "the data step came with --user: $(grep '^assistant' "$work/out")"
[ "$(last assistant)" = "1 cd=$work/chosen button=CHANGE" ] || fail "--user: $(last assistant)"
run "drop:$work/chosen" assist_back
[ "$(last assistant)" = "welcome" ] || fail "BACK on step 1 with the CD chosen: $(last assistant)"
run "drop:$work/chosen" assist_back assist_next
[ "$(last assistant)" = "1 cd=$work/chosen button=CHANGE" ] || fail "the CD chosen was forgotten on the way back: $(last assistant)"

# EXIT, the menu's last row, closes the Manager, with no copy of the CD too: nothing after it is pressed
run page_exit report_link
has "exit asked"
! grep -q '^open page:' "$work/out" || fail "the Manager went on after EXIT"

# the status block and its links are under Setup too
run report_link
# with no copy there is nothing Play would start: the profile and the edition are dashes
grep -qE '^status: Not installed\|[^|]*\|—\|—$' "$work/out" || fail "the status block with no copy: $(grep '^status' "$work/out" | tail -1)"
has "open page: https://github.com/BytesNRust/spirited-drive/issues/new/choose"

# statistics turned off in the old settings layout are honoured: the old files move before anything is counted
mkdir "$work/old"
printf 'update_check=0\n' > "$work/old/extras.cfg"
printf 'laps=5\n' > "$work/old/port.cfg"   # an old layout: port.cfg still holds settings
TNFS_STATS_DRYRUN=9.9.9 TNFS_NO_SEND=1 "$manager" --user "$work/old" --game "$game" --frames 3 --click "pad:l1" > "$work/out" 2>&1 || fail "the Manager did not run (old settings)"
[ -e "$work/old/extras.cfg.bak" ] || fail "the old settings were not moved"
! grep -qx "first_start=1" "$work/old/stats.cfg" 2>/dev/null || fail "counted with statistics off"

# a folder that is not the game: refused with why, nothing to use as it is, and the player's first start counted once
mkdir "$work/junk"
: > "$work/junk/readme.txt"
export TNFS_STATS_DRYRUN=9.9.9 TNFS_NO_SEND=1
run "drop:$work/junk" assist_next assist_next
has "copy: refused"
[ "$(last assistant)" = "1 cd=$work/junk button=CHANGE" ] || fail "a refused CD did not come back to step 1: $(last assistant)"
has "why: The game's files are not there."
counted first_start || fail "the first start was not counted"
counted wizard_rejected_missing || fail "the refusal was not counted on closing"

# an image that cannot be read
echo "not an image" > "$work/bad.iso"
run "drop:$work/bad.iso" assist_next assist_next
has "why: That image cannot be read."
unset TNFS_STATS_DRYRUN

# a copy half made: given, not whole
mkdir "$work/player/gamedata"
: > "$work/player/gamedata/SIMDATA"
run
has "setup: 1=done 2=todo 3=waits 4=waits"
rm -r "${work:?}/player/gamedata"

# a zip dropped before there is a copy: Setup stays
: > "$work/car.zip"
run "drop:$work/car.zip"
[ "$(last page)" = "Setup" ] || fail "a dropped zip left Setup: $(last page)"
has "zip refused: set up first"

# a copy with no mode picked yet: a click on a mode ticks the third step at once
mkdir "$work/player/gamedata"
: > "$work/player/gamedata/NFS_WIN.EXE"
: > "$work/player/gamedata/.accepted"
run page_setup
has "setup: 1=done 2=done 3=todo 4=waits"
run mode_stock page_setup
has "setup: 1=done 2=done 3=done 4=todo"   # port.cfg now holds the pick, but the game has not run: no log
mkdir -p "$work/player/logs"
: > "$work/player/logs/spirited-drive-command.log"   # a --help run is not a start of the game
run mode_stock page_setup
has "setup: 1=done 2=done 3=done 4=todo"
: > "$work/player/logs/spirited-drive-20261218-101500.log"   # a run's log, rotated to its time-stamped name
run mode_stock page_setup
has "setup: 1=done 2=done 3=done 4=done"
rm -r "${work:?}/player/logs"
: > "$work/player/spirited-drive.log"   # an older version's, beside the player files
run mode_stock page_setup
has "setup: 1=done 2=done 3=done 4=done"
rm "$work/player/spirited-drive.log"
rm -r "${work:?}/player/gamedata"
rm -f "$work/player/manager.ini" "$work/player/port.cfg"

# a copy already made: every step ticked, the tabs open, the next start is on Play
mkdir "$work/player/gamedata"
: > "$work/player/gamedata/NFS_WIN.EXE"
: > "$work/player/gamedata/.accepted"
: > "$work/player/port.cfg"
mkdir -p "$work/player/logs"
: > "$work/player/logs/spirited-drive.log"   # the game has run
run page_editions
[ "$(last page)" = "Editions" ] || fail "Editions did not open: $(last page)"
run
[ "$(last page)" = "Drive" ] || fail "an installed game did not open on Play: $(last page)"
run page_setup
[ "$(last page)" = "Setup" ] || fail "Setup is gone once installed: $(last page)"
has "setup: 1=done 2=done 3=done 4=done"

# once installed: where the copy of the CD is, how big, its button opens it (a scripted run says which), and the Manager's version
printf '0123456789' > "$work/player/gamedata/SIMDATA"
mkdir "$work/player/gamedata/FRONTEND"
dd if=/dev/zero of="$work/player/gamedata/FRONTEND/ART" bs=1024 count=2048 2>/dev/null
run page_setup setup_open_game
has "game data: $work/player/gamedata (2.0 MB)"
has "open folder: $work"
grep -q '^versions: Manager [0-9]' "$work/out" || fail "no version line"
# the program's folder and the player's own folder, which is measured without the CD copy
printf '%01024d' 0 > "$work/player/notes.txt"
run page_setup
has "game installed in: $work"
# the player data row says ONE size, the CD copy included, and that --user named the folder (so it cannot be moved from Setup)
has "player data: $work/player (2.0 MB in all)"
has "player data can be moved: no"
run page_setup setup_open_user
grep -q "^your data: $work/player ([0-9]* KB)$" "$work/out" || fail "your data: $(grep '^your data' "$work/out")"
has "open folder: $work/player"
# not on a first install
grep -q '^setup: 1=done' "$work/out" || fail "no steps"
rm -r "${work:?}/player/gamedata"
run
! grep -q '^game data:' "$work/out" || fail "a data folder with no copy of the CD"

# game data given with --data (not a copy of ours): no Setup first, and the game is given the same folder
rm -rf "${work:?}/player"
mkdir "$work/player" "$work/given"
stub nothing 0
rm -f "$work/args"
"$manager" --user "$work/player" --data "$work/given" --game "$game" --frames 3 --click play > "$work/out" 2>&1 || fail "the Manager did not run (--data)"
[ "$(last page)" = "Drive" ] || fail "--data opened on $(last page)"
grep -q '^status: Installed|' "$work/out" || fail "the status block with --data: $(grep '^status' "$work/out" | tail -1)"
"$manager" --user "$work/player" --data "$work/given" --game "$game" --frames 3 --click page_setup > "$work/out.given" 2>&1 || fail "the Manager did not run (--data, Setup)"
grep -qxF "game data: $work/given (not copied by us)" "$work/out.given" || { cp "$work/out.given" "$work/out"; fail "the folder given with --data is not said to be the player's"; }
[ "$(tr '\n' ' ' < "$work/args")" = "--user $work/player --data $work/given " ] || fail "the game got: $(tr '\n' ' ' < "$work/args")"

echo "ok"
