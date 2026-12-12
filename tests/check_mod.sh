#!/bin/sh
# tnfs --check-mod FILE.zip: the validator of --install without installing, what the catalogue's intake runs on a submitted zip. A good tweak
# says "ok <id> <version> <type> <format>"; a tweak carrying a TRI, a card that is not one and a file that is no zip are refused with a reason
# and status 1; nothing is installed either way. No CD is needed.
# usage: check_mod.sh TNFS PYTHON
set -u
tnfs=$1
python=$2
work=$(mktemp -d)
trap 'find "$work" -delete' EXIT
failures=0
fail() { echo "FAIL: $*" >&2; failures=$((failures + 1)); }
export SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy ASAN_OPTIONS=detect_leaks=0
"$python" - "$work" <<'EOF'
import sys, zipfile
work = sys.argv[1]
def zip_of(name, files):
    with zipfile.ZipFile(f"{work}/{name}.zip", "w") as z:
        for n, data in files.items():
            z.writestr(n, data)
card = "id=my-tweak\nname=My tweak\nversion=1.0\n"
zip_of("good", {"mod.ini": card, "readme.txt": "hi\n"})
zip_of("tri", {"mod.ini": card, "SIMDATA/DRIVEDAT/AL1.TRI": "x"})
zip_of("card", {"mod.ini": "name=No id\n"})
open(f"{work}/junk.zip", "w").write("not a zip\n")
EOF
cmd() { "$tnfs" --user "$work/user" --check-mod "$1" >"$work/out" 2>"$work/err"; }
cmd "$work/good.zip" || fail "the good zip is refused: $(cat "$work/err")"
[ "$(cat "$work/out")" = "ok my-tweak 1.0 tweak 1" ] || fail "the good zip says: $(cat "$work/out")"
for z in tri card junk missing; do
    cmd "$work/$z.zip"
    status=$?
    [ $status -eq 1 ] || fail "$z: status $status, not 1"
    grep -q "^tnfs: " "$work/err" || fail "$z: no reason on stderr: $(cat "$work/err")"
    [ ! -s "$work/out" ] || fail "$z: says on stdout: $(cat "$work/out")"
done
[ ! -e "$work/user/mods" ] || fail "a check installed something: $(find "$work/user/mods")"
[ $failures -eq 0 ]
