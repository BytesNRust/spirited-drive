#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The Windows installer on a Windows machine (the CI runner is disposable; do not run this on a PC whose installed game you care about: it installs into, updates and
# removes %LOCALAPPDATA%\Programs\Spirited Drive and Spirited Drive's Start menu entry):
#   1. silent install into the default folder: the program, its data and the Start menu shortcut are there, and no administrator was needed; the publisher
#      Windows shows (the Installed apps list's, the installer's CompanyName) is "Bytes & Rust", the & kept as written
#   2. the installed program starts (--mods-list, no window, exit 0), and with WITH_MANAGER=1 the installed Manager does (three frames)
#   3. an update over it (the same installer run again) removes what the program carried before and the new one does not (a stale file in data\, a stale DLL, the old tnfs.exe),
#      and leaves what is not the program's (a file of the player's beside the program)
#   4. the uninstaller removes the program and the shortcut and keeps the player's folder (%APPDATA%\Spirited Drive, here a marker file); when
#      location.cfg there says the data folder was moved, what it says about the kept files (in its log: a silent run shows no box) names that folder
#
#   tools/installer_smoke.sh SETUP.EXE        (MSYS2's shell; leaves nothing installed when it passes)
set -u
[ $# -eq 1 ] && [ -f "$1" ] || { echo "usage: $0 SETUP.EXE" >&2; exit 2; }
SETUP=$(cd "$(dirname "$1")" && pwd)/$(basename "$1")
export MSYS2_ARG_CONV_EXCL='*'   # /VERYSILENT and the like are options, not paths: MSYS must not turn them into paths
APP="$(cygpath -u "$LOCALAPPDATA")/Programs/Spirited Drive"
SHORTCUT="$(cygpath -u "$APPDATA")/Microsoft/Windows/Start Menu/Programs/Spirited Drive.lnk"
USER_DIR="$(cygpath -u "$APPDATA")/Spirited Drive"
WORK=$(mktemp -d "${TMPDIR:-/tmp}/installer_smoke.XXXXXX")
failures=0
fail() { echo "FAIL: $*" >&2; failures=$((failures + 1)); }
done_or_stop() { [ "$failures" -eq 0 ] || { echo "installer_smoke: $failures failure(s)" >&2; tail -40 "$WORK"/*.log 2>/dev/null >&2; exit 1; }; }

[ ! -e "$APP" ] || { echo "installer_smoke: $APP already exists: not touching a machine with the game installed" >&2; exit 2; }
[ ! -e "$USER_DIR" ] || { echo "installer_smoke: $USER_DIR already exists: not touching a machine with the game's data" >&2; exit 2; }

# 1. install
timeout -k 5 300 "$SETUP" /VERYSILENT /SUPPRESSMSGBOXES /NORESTART "/LOG=$(cygpath -w "$WORK/install.log")"
rc=$?
[ "$rc" -eq 0 ] || fail "the installer ended with status $rc"
[ -f "$APP/Spirited Drive.exe" ] || fail "no Spirited Drive.exe in $APP"
if [ "${WITH_MANAGER:-0}" = 1 ]; then
    [ -f "$APP/Spirited Drive Manager.exe" ] || fail "no Spirited Drive Manager.exe in $APP"
fi
[ -f "$APP/SDL3.dll" ] || fail "no SDL3.dll in $APP"
[ -d "$APP/data/car_masks" ] || fail "no data/car_masks in $APP"
[ -f "$APP/unins000.exe" ] || fail "no uninstaller in $APP"
[ -f "$SHORTCUT" ] || fail "no Start menu shortcut at $SHORTCUT"
publisher='Bytes & Rust'
system32="$(cygpath -u "$SYSTEMROOT")/System32"
listed=$("$system32/reg.exe" query 'HKCU\Software\Microsoft\Windows\CurrentVersion\Uninstall\{920C49EB-3A70-4CEF-85E8-1C6EC5005CB2}_is1' /v Publisher | tr -d '\r' | sed -n 's/^ *Publisher *REG_SZ *//p')
[ "$listed" = "$publisher" ] || fail "the Installed apps list names the publisher '$listed', not '$publisher'"
company=$("$system32/WindowsPowerShell/v1.0/powershell.exe" -NoProfile -Command "(Get-Item -LiteralPath '$(cygpath -w "$SETUP")').VersionInfo.CompanyName.Trim()" | tr -d '\r')
[ "$company" = "$publisher" ] || fail "the installer's CompanyName is '$company', not '$publisher'"
echo "publisher: Installed apps '$listed', CompanyName '$company'"
# what Explorer may read as something it is not: no file of the install starts like a zip ("PK"), and the folder's top level is listed in the log
zips=$(find "$APP" -type f -exec sh -c 'for f; do [ "$(head -c 2 "$f")" = "PK" ] && echo "$f"; done' _ {} +)
[ -z "$zips" ] || fail "files of the install start like a zip (Explorer may ask for the last disk of a multi-volume set): $zips"
echo "installed folder (top level):"; ls -la "$APP"
done_or_stop

# 2. the installed program starts
export SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy SDL_AUDIODRIVER=dummy
timeout -k 5 60 "$APP/Spirited Drive.exe" --user "$(cygpath -w "$WORK/user")" --mods-list > "$WORK/run.log" 2>&1
rc=$?
[ "$rc" -eq 0 ] || fail "the installed program ended with status $rc: $(tail -3 "$WORK/run.log")"
[ -s "$WORK/user/logs/spirited-drive-command.log" ] || fail "the installed program left no log"
if [ "${WITH_MANAGER:-0}" = 1 ]; then   # with only Windows' own folders on PATH: a DLL the install lacks fails the load here
    timeout -k 5 60 env PATH=/c/Windows/System32:/c/Windows "$APP/Spirited Drive Manager.exe" --user "$(cygpath -w "$WORK/user")" --frames 3 > "$WORK/manager.log" 2>&1
    rc=$?
    [ "$rc" -eq 0 ] || fail "the installed Manager ended with status $rc: $(tail -3 "$WORK/manager.log")"
fi
done_or_stop

# 3. an update over it (the same folder, no folder below it)
mkdir -p "$APP/data" && echo old > "$APP/data/stale.txt" && echo old > "$APP/stale.dll" && echo mine > "$APP/player-file.bin" && echo old > "$APP/tnfs.exe"
timeout -k 5 300 "$SETUP" /VERYSILENT /SUPPRESSMSGBOXES /NORESTART "/LOG=$(cygpath -w "$WORK/update.log")"
rc=$?
[ "$rc" -eq 0 ] || fail "the update ended with status $rc"
[ -f "$APP/Spirited Drive.exe" ] && [ -d "$APP/data/car_masks" ] || fail "the update left the program incomplete"
[ ! -d "$APP/Spirited Drive" ] || fail "the update went one level below: $APP/Spirited Drive exists"   # same folder as the first install, no nesting
[ ! -e "$APP/data/stale.txt" ] || fail "the update kept data/stale.txt: what the new version does not carry stays"
[ ! -e "$APP/stale.dll" ] || fail "the update kept stale.dll"
[ ! -e "$APP/tnfs.exe" ] || fail "the update kept tnfs.exe (the program's old name: it would start the old version)"
[ -f "$APP/player-file.bin" ] || fail "the update deleted a file that is not the program's"
done_or_stop
rm -f "$APP/player-file.bin"

# 4. uninstall: the program goes, the player's folder stays
mkdir -p "$USER_DIR" && echo kept > "$USER_DIR/marker.txt"
moved="$WORK/Données"   # not ASCII: location.cfg is UTF-8
mkdir -p "$moved" && cygpath -w "$moved" > "$USER_DIR/location.cfg"
timeout -k 5 300 "$APP/unins000.exe" /VERYSILENT /SUPPRESSMSGBOXES /NORESTART "/LOG=$(cygpath -w "$WORK/uninstall.log")"
for _ in $(seq 1 60); do [ -e "$APP/Spirited Drive.exe" ] || break; sleep 1; done   # the uninstaller's first process may return before its second one has finished
[ ! -e "$APP/Spirited Drive.exe" ] || fail "the uninstaller left the program in $APP"
[ ! -e "$APP/Spirited Drive Manager.exe" ] || fail "the uninstaller left the Manager in $APP"
[ ! -e "$APP/data" ] || fail "the uninstaller left $APP/data"
[ ! -e "$SHORTCUT" ] || fail "the uninstaller left the Start menu shortcut"
[ -f "$USER_DIR/marker.txt" ] || fail "the uninstaller touched the player's folder: $USER_DIR/marker.txt is gone"
named=$(cygpath -w "$moved")
for _ in $(seq 1 30); do grep -qF "$named" "$WORK/uninstall.log" && break; sleep 1; done
grep -qF "$named" "$WORK/uninstall.log" || fail "the uninstaller does not name the moved data folder $named"
rm -rf "$USER_DIR"
done_or_stop
rm -rf "$WORK"
echo "installer_smoke: ok"
