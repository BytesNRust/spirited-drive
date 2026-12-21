#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Spirited Drive Manager's Mods page, headless: a zip dropped on the window is installed (and the page comes up), the rows say the version, the editions that use the
# mod and its backups, Remove asks first, Previous version brings the last backup back (of a removed mod too), a bad zip is named and says why, and a folder
# the game cannot read is shown and can be moved aside.
# An update that changes how a track races says its records start anew (needs the CD's files in <repo>/original; left out without them).
# usage: manager_installed.sh <tnfs-launcher> <repo>
set -eu
manager=$1
repo=$2
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_manager.XXXXXX")
trap 'rm -rf "${work:?}"' EXIT
export SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy
player="$work/player"

fail() { echo "FAIL: $1" >&2; cat "$work/out" >&2; exit 1; }
has() { grep -qxF "$1" "$work/out" || fail "no line '$1'"; }
rows_are() {
    got=$(sed -n 's/^row: //p' "$work/out" | tr '\n' ' ')
    [ "$got" = "$1" ] || fail "the rows were '$got', expected '$1'"
}
# run <clicks...>: the Manager on the Mods page with these clicks ("drop:FILE" drops a file on the window)
run() {
    clicks="--click page_installed"
    for w in "$@"; do clicks="$clicks --click $w"; done
    # shellcheck disable=SC2086
    "$manager" --data "$work" --user "$player" --game "$work/no game" --frames 3 $clicks > "$work/out" 2>&1 || fail "the Manager did not run ($*)"
}
# zip_of <file> <version> [format]: a tweak "twk" at that version
zip_of() {
    python3 -I -c '
import sys, zipfile
with zipfile.ZipFile(sys.argv[1], "w") as z:
    z.writestr("mod.ini", "id=twk\nname=Night Lights\nauthor=Ann\nlicence=CC-BY-4.0\nversion=%s\nformat=%s\n" % (sys.argv[2], sys.argv[3]))
    z.writestr("track_light/TR1B.txt", "track TR1 B %s\n" % sys.argv[2])
' "$1" "$2" "${3:-1}"
}

mkdir -p "$player"
printf 'profile=restomod\n' > "$player/port.cfg"   # these check Restomod's editions; a fresh install is Restored
zip_of "$work/one.zip" 0.1
zip_of "$work/two.zip" 0.2
zip_of "$work/newer.zip" 0.3 9
echo "not a zip" > "$work/bad.zip"

run
rows_are ""

# a zip dropped on another page: the Mods page comes up, with what the install said
"$manager" --data "$work" --user "$work/dropped" --game "$work/no game" --frames 3 --click "drop:$work/one.zip" > "$work/out" 2>&1 || fail "the Manager did not run (drop on Play)"
[ "$(sed -n 's/^page: //p' "$work/out" | tail -n 1)" = Mods ] || fail "a zip dropped on Play did not show the Mods page"
has "install: Installed Night Lights 0.1."

run "drop:$work/one.zip"
has "install: Installed Night Lights 0.1."
rows_are "twk|0.1|ok|used=0|backups=0 "
has "licence: twk: CC-BY-4.0"   # the card's licence, as the page shows it under the author

mkdir -p "$player/editions"
printf 'profile=restomod\n' > "$player/port.cfg"   # these check Restomod's editions; a fresh install is Restored
printf 'name=Alpha\ncars=viper\ntracks=alpine\ntweaks=twk\n' > "$player/editions/alpha.ini"
run "drop:$work/two.zip"
has "install: Updated Night Lights from 0.1 to 0.2."
rows_are "twk|0.2|ok|used=1|backups=1 "
has "used_by: twk: Alpha"   # the column names the editions

run previous_twk
rows_are "twk|0.1|ok|used=1|backups=1 "

run remove_twk remove_no
rows_are "twk|0.1|ok|used=1|backups=1 "
run remove_twk remove_yes
rows_are "twk|0.1|removed|used=1|backups=2 "
has "licence: twk: CC-BY-4.0"
run previous_twk
rows_are "twk|0.1|ok|used=1|backups=1 "

run "drop:$work/bad.zip"
grep -q '^install: bad\.zip: .*not a zip' "$work/out" || fail "a file that is no zip went unsaid, or went without its name"
rows_are "twk|0.1|ok|used=1|backups=1 "
run "drop:$work/newer.zip"
grep -q '^install: newer\.zip: .*format 9' "$work/out" || fail "a newer format went unsaid"

# a format 2 mod takes files from the player's own copy of the CD (made by the game, <player folder>/gamedata)
python3 -I - "$work/two2.zip" "$player/gamedata" <<'PY'
import hashlib, os, sys, zipfile
light = b"track TR1 B\n"
os.makedirs(sys.argv[2] + "/SIMDATA/MISC")
open(sys.argv[2] + "/NFS_WIN.EXE", "wb").write(b"stand-in")
open(sys.argv[2] + "/.accepted", "w").write("accepted\n")
open(sys.argv[2] + "/SIMDATA/MISC/LIGHT.TXT", "wb").write(light)
with zipfile.ZipFile(sys.argv[1], "w") as z:
    z.writestr("mod.ini", "id=cdmod\nname=From CD\nversion=1\nformat=2\n")
    z.writestr("files.ini", "track_light/TR1B.txt = cd SIMDATA/MISC/light.txt %s\n" % hashlib.sha256(light).hexdigest())
PY
printf 'name=Beta\ncars=viper\ntracks=alpine\ntweaks=twk\n' > "$player/editions/beta.ini"
run
has "used_by: twk: Alpha, Beta"
rm "$player/editions/beta.ini"
run "drop:$work/two2.zip"
has "install: Installed From CD 1."
run remove_cdmod remove_yes

mkdir -p "$player/mods/later"
printf 'profile=restomod\n' > "$player/port.cfg"   # these check Restomod's editions; a fresh install is Restored
printf 'id=later\nname=Later\nversion=1\nformat=9\n' > "$player/mods/later/mod.ini"
run
rows_are "later||unreadable|used=0|backups=0 twk|0.1|ok|used=1|backups=1 cdmod|1|removed|used=0|backups=1 "
grep -q '^why: later: .*format 9' "$work/out" || fail "the folder that cannot be read has no reason"

# Remove works on it too: it is asked first, and the folder is moved aside, not deleted
run remove_later remove_no
[ -f "$player/mods/later/mod.ini" ] || fail "Keep it moved the folder"
run remove_later remove_yes
has "install: Moved later to mods_unreadable/later in the player folder."
rows_are "twk|0.1|ok|used=1|backups=1 cdmod|1|removed|used=0|backups=1 "
[ -f "$player/mods_unreadable/later/mod.ini" ] && [ ! -e "$player/mods/later" ] || fail "the folder was not moved aside"

# a track piece made of the CD's CY1 under its own stem: <file> <version> <card lines>
piece_of() {
    python3 -I -c '
import sys, zipfile
out, version, lines, simdata = sys.argv[1:]
with zipfile.ZipFile(out, "w") as z:
    z.writestr("mod.ini", "id=loop\nname=Loop\nversion=%s\ntype=track\nstem=LOOPRUN\n%s\n" % (version, lines))
    for folder, end, mine in (("MISC", ".TRI", ".TRI"), ("MISC", "INFO", "INFO"), ("ETRACKFM", "_001.FAM", "_001.FAM"), ("GTRACKFM", "_001.FAM", "_001.FAM")):
        z.write("%s/%s/CY1%s" % (simdata, folder, end), "SIMDATA/%s/LOOPRUN1%s" % (folder, mine))
' "$1" "$2" "$3" "$repo/original/SIMDATA"
}
if [ -f "$repo/original/SIMDATA/MISC/CY1.TRI" ]; then
    player="$work/player2"
    rules=": its rules changed, new records start (the old ones are kept)."
    piece_of "$work/loop1.zip" 1 "edge=grass"
    piece_of "$work/loop2.zip" 2 "edge=gravel"
    piece_of "$work/loop3.zip" 3 "edge=gravel"
    run "drop:$work/loop1.zip"
    has "install: Installed Loop 1."
    run "drop:$work/loop2.zip"
    has "install: Updated Loop from 1 to 2$rules"
    run "drop:$work/loop3.zip"
    has "install: Updated Loop from 2 to 3."
else
    echo "manager_installed: no CD in original/, the records notice not checked" >&2
fi

# a mod just installed that no edition uses is off: the page offers to add it to one
player="$work/player3"
mkdir -p "$player"
printf 'profile=restomod\n' > "$player/port.cfg"   # these check Restomod's editions; a fresh install is Restored
run "drop:$work/one.zip" add_to_edition add_new
has "added: twk|edition"
has "page: Editions"
grep -q '^tweaks *=.*twk' "$player/editions/edition.ini" || fail "the new edition does not have the mod"
player="$work/player4"
mkdir -p "$player/editions"
printf 'profile=restomod\n' > "$player/port.cfg"   # these check Restomod's editions; a fresh install is Restored
printf 'name=Alpha\ncars=viper\ntracks=alpine\n' > "$player/editions/alpha.ini"
run "drop:$work/one.zip" add_to_edition add_in_alpha
has "added: twk|alpha"
grep -q '^tweaks *=.*twk' "$player/editions/alpha.ini" || fail "the edition chosen does not have the mod"
# one an edition uses already is not offered
if "$manager" --data "$work" --user "$player" --game "$work/no game" --frames 3 --click "drop:$work/one.zip" --click add_to_edition > "$work/out" 2>&1; then
    fail "a mod an edition uses was offered to be added"
fi
grep -q "no widget 'add_to_edition'" "$work/out" || fail "the run failed for another reason"
# and on any later run, a mod that no edition uses is offered on its row, whenever it was installed
player="$work/player6"
mkdir -p "$player/editions"
printf 'profile=restomod\n' > "$player/port.cfg"   # these check Restomod's editions; a fresh install is Restored
printf 'name=Alpha\ncars=viper\ntracks=alpine\n' > "$player/editions/alpha.ini"
run "drop:$work/one.zip"
run use_twk add_in_alpha
has "added: twk|alpha"
grep -q '^tweaks *=.*twk' "$player/editions/alpha.ini" || fail "the edition chosen on the row does not have the mod"
player="$work/player7"
mkdir -p "$player"
printf 'profile=restomod\n' > "$player/port.cfg"   # these check Restomod's editions; a fresh install is Restored
run "drop:$work/one.zip"
run use_twk add_new
has "added: twk|edition"
has "page: Editions"
# used by one now: the row does not offer it
if "$manager" --data "$work" --user "$player" --game "$work/no game" --frames 3 --click page_installed --click use_twk > "$work/out" 2>&1; then
    fail "the row of a mod an edition uses offered to add it"
fi
grep -q "no widget 'use_twk'" "$work/out" || fail "the run failed for another reason"
# nor does a removed one, which only comes back by Previous version
run remove_twk remove_yes
if "$manager" --data "$work" --user "$player" --game "$work/no game" --frames 3 --click page_installed --click use_twk > "$work/out" 2>&1; then
    fail "the row of a removed mod offered to add it"
fi
# removing the one car of the chosen edition says so at once; bringing it back takes the word away
player="$work/player5"
mkdir -p "$player/mods/kart" "$player/editions"
printf 'profile=restomod\n' > "$player/port.cfg"   # these check Restomod's editions; a fresh install is Restored
printf 'id=kart\nname=Kart\nversion=1\ntype=car\nformat=1\n' > "$player/mods/kart/mod.ini"
printf 'name=Karting\ncars=kart\ntracks=alpine\n' > "$player/editions/karting.ini"
run page_play edition edition_karting
! grep -q '^notice:' "$work/out" || fail "an edition with its car had a notice"
run page_play edition edition_karting page_installed remove_kart remove_yes
[ "$(tail -n 20 "$work/out" | grep -c '^notice: Karting has no car left')" -ge 1 ] || fail "removing the edition's only car went unsaid"
run page_play edition edition_karting page_installed previous_kart
grep -q '^notice:' "$work/out" || fail "a removed car was not said on the next start"
[ "$(sed -n '/^page: /h; /^notice: /H; ${x;p;}' "$work/out" | grep -c '^notice:')" = 0 ] || fail "the car came back and the notice stayed"
echo "ok"
