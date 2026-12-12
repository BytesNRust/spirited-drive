#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Spirited Drive Manager's Installed page, headless: a zip dropped on the window is installed, the rows say the version, the editions that use the
# mod and its backups, Remove asks first, Previous version brings the last backup back (of a removed mod too), a bad zip says why and a folder
# the game cannot read is shown.
# usage: manager_installed.sh <tnfs-launcher>
set -eu
manager=$1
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
# run <clicks...>: the Manager on the Installed page with these clicks ("drop:FILE" drops a file on the window)
run() {
    clicks="--click page_installed"
    for w in "$@"; do clicks="$clicks --click $w"; done
    # shellcheck disable=SC2086
    "$manager" --user "$player" --game "$work/no game" --frames 3 $clicks > "$work/out" 2>&1 || fail "the Manager did not run ($*)"
}
# zip_of <file> <version> [format]: a tweak "twk" at that version
zip_of() {
    python3 -I -c '
import sys, zipfile
with zipfile.ZipFile(sys.argv[1], "w") as z:
    z.writestr("mod.ini", "id=twk\nname=Night Lights\nauthor=Ann\nversion=%s\nformat=%s\n" % (sys.argv[2], sys.argv[3]))
    z.writestr("track_light/TR1B.txt", "track TR1 B %s\n" % sys.argv[2])
' "$1" "$2" "${3:-1}"
}

mkdir -p "$player"
zip_of "$work/one.zip" 0.1
zip_of "$work/two.zip" 0.2
zip_of "$work/newer.zip" 0.3 9
echo "not a zip" > "$work/bad.zip"

run
rows_are ""

run "drop:$work/one.zip"
has "install: Installed Night Lights 0.1."
rows_are "twk|0.1|ok|used=0|backups=0 "

mkdir -p "$player/editions"
printf 'name=Alpha\ncars=viper\ntracks=alpine\ntweaks=twk\n' > "$player/editions/alpha.ini"
run "drop:$work/two.zip"
has "install: Updated Night Lights from 0.1 to 0.2."
rows_are "twk|0.2|ok|used=1|backups=1 "

run previous_twk
rows_are "twk|0.1|ok|used=1|backups=1 "

run remove_twk remove_no
rows_are "twk|0.1|ok|used=1|backups=1 "
run remove_twk remove_yes
rows_are "twk|0.1|removed|used=1|backups=2 "
run previous_twk
rows_are "twk|0.1|ok|used=1|backups=1 "

run "drop:$work/bad.zip"
grep -q '^install: .*not a zip' "$work/out" || fail "a file that is no zip went unsaid"
rows_are "twk|0.1|ok|used=1|backups=1 "
run "drop:$work/newer.zip"
grep -q '^install: .*format 9' "$work/out" || fail "a newer format went unsaid"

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
run "drop:$work/two2.zip"
has "install: Installed From CD 1."
run remove_cdmod remove_yes

mkdir -p "$player/mods/later"
printf 'id=later\nname=Later\nversion=1\nformat=9\n' > "$player/mods/later/mod.ini"
run
rows_are "later||unreadable|used=0|backups=0 twk|0.1|ok|used=1|backups=1 cdmod|1|removed|used=0|backups=1 "
grep -q '^why: later: .*format 9' "$work/out" || fail "the folder that cannot be read has no reason"
echo "ok"
